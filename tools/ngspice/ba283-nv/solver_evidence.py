#!/usr/bin/env python3
"""Measure AS-15 fixed-step evidence. All generated files go outside the checkout."""

import argparse
import csv
import json
from pathlib import Path
import subprocess
import time

import numpy as np

import run as nv


GAINS = ("open", "330ohm", "120ohm")


def raw_probe(executable, out, name, args):
    path = out / (name + ".csv")
    start = time.perf_counter()
    with path.open("x") as stream:
        subprocess.run([executable, *map(str, args)], check=True, stdout=stream)
    elapsed = time.perf_counter() - start
    data = np.genfromtxt(path, delimiter=",", names=True)
    return data, elapsed


def types(data):
    counts = np.quantile(data["solves"], [0.5, 0.95, 0.99, 1], method="inverted_cdf")
    failed = data[data["status"] != 0]
    return {
        "points": len(data), "valid_waveform": len(failed) == 0,
        "failure_time_bounds_s": [float(failed["t"][0]), float(failed["t"][-1])] if len(failed) else None, "solves_p50_p95_p99_max": counts.astype(int).tolist(),
        "failures_by_status": {str(int(k)): int(np.count_nonzero(data["status"] == k))
                               for k in np.unique(data["status"]) if k != 0},
        "backtracks": int(sum(data["backtracks"])),
        "max_accepted_kcl_a": float(max(data["kcl"][data["status"] == 0], default=0)),
        "min_pivot": float(min(data["pivot"])), "max_growth": float(max(data["growth"])),
        "max_linear_backward_error": float(max(data["linear_error"])),
    }


def phasor(data, time_s, hz):
    return 2*np.mean(data*np.exp(-2j*np.pi*hz*time_s))


def two_port(g, u, p, time_s, hz):
    measured = phasor(p, time_s, hz)
    return measured/phasor(g, time_s, hz), measured/phasor(u, time_s, hz)


def polar(value):
    return [float(20*np.log10(abs(value))), float(np.angle(value, deg=True))]


def spectrum(data, rate, hz, start, stop):
    t = data["t"][start:stop]
    values = data["p"][start:stop]
    g = data["g"][start:stop]
    u = data["u"][start:stop]
    pg, pu = two_port(g, u, values, t, hz)
    orders = range(2, min(10, (rate - 1)//(2*hz)) + 1)
    harmonics = [abs(phasor(values, t, hz*n))/abs(phasor(values, t, hz)) for n in orders]
    return {"pg_db_deg": polar(pg), "pu_db_deg": polar(pu),
            "pg_complex": [float(pg.real), float(pg.imag)],
            "h2_onward_dbc": [float(20*np.log10(max(1e-300, n))) for n in harmonics],
            "thd_bandlimited_percent": float(100*np.linalg.norm(harmonics))}


def burst_summary(t, g, p, rate):
    points = int(rate/1000)
    pre, down, end = [round(rate*s) for s in (0.05, 0.151, 0.15)]
    up = round(rate*0.051)
    angle = t*2*np.pi*1000
    transfer = p*np.exp(-1j*angle)
    source = g*np.exp(-1j*angle)
    baseline = np.mean(transfer[pre - 10*points:pre])
    high = np.mean(transfer[end - 10*points:end])
    compression = abs(high/np.mean(source[end - 10*points:end])) / abs(
        baseline/np.mean(source[pre - 10*points:pre]))
    cycles = np.arange(len(t)//points)
    phase_gain = np.mean(transfer[:len(cycles)*points].reshape(-1, points), axis=1)
    cycle_source = np.mean(source[:len(cycles)*points].reshape(-1, points), axis=1)
    gains_db = 20*np.log10(np.abs(phase_gain/cycle_source))
    phase_deg = np.angle(phase_gain/cycle_source, deg=True)
    relative = 20*np.log10(np.abs(phase_gain/baseline))
    recovered = [int(i) - down//points for i in cycles if i >= down//points and
                 i + 5 <= len(cycles) and np.all(np.abs(relative[i:i + 5]) <= 0.1)]
    return {"compression_db": float(20*np.log10(compression)),
            "peak_neg_pos_v": [float(min(p[up:end])), float(max(p[up:end]))],
            "last_cycle_delta_db": float(relative[-1]),
            "recovery_ms": recovered[0] if recovered else None}, np.column_stack(
                [cycles, gains_db, phase_deg, relative])


def summarize_ac(executable, out):
    computed, _ = raw_probe(executable, out, "ac", ["ac"])
    with (nv.SOURCE / "linear-representative.csv").open() as stream:
        references = {(GAINS.index(row["gain"]), float(row["frequency_hz"]), row["metric"]):
                      complex(float(row["real"]), float(row["imag"]))
                      for row in csv.DictReader(stream)
                      if row["revision"] == "through-d" and row["metric"] in ("p_g", "p_u")}
    errors = []
    for row in computed:
        for port in ("pg", "pu"):
            measured = complex(row[f"{port}_real"], row[f"{port}_imag"])
            expected = references[row["gain"], row["hz"], f"p_{port[-1]}"]
            errors.append(np.abs(polar(measured/expected)))
    assert np.max(errors) < 0.001
    return np.max(errors, axis=0).tolist()


def spice_burst(out, model):
    config = json.loads((nv.SOURCE / "fixture.json").read_text())
    fixed = config["solver_cases"]["refined"]
    config["solver_cases"]["step-only"] = fixed | {"max_step_s": 0.625e-6}
    config["solver_cases"]["tol-only"] = fixed | {"reltol": 1e-6, "vntol": 1e-9, "abstol": 1e-15}
    directory = out / "spice"
    cmd, env = nv.prepare_run(directory, model, config)
    board, external = nv.audit_board()
    comparisons = {}
    cycles = {}
    for variant in ("refined", "step-only", "tol-only"):
        case = ("120ohm", "through-d", variant, "overload")
        result, _ = nv.simulate(directory, cmd, config, board, external, case, env)
        raw = np.genfromtxt(directory / "-".join(case) / "transient.dat", names=True)[:-1]
        summary, cycles[variant] = burst_summary(raw["time"], raw["g_v"], raw["p_v"], 200000)
        record = {"t": raw["time"], "g": raw["g_v"], "u": raw["u_v"], "p": raw["p_v"]}
        summary["plateau_spectrum"] = spectrum(record, 200000, 1000, 28000, 30000)
        summary["accepted_rejected"] = [int(result["solver"]["tran"][key])
                                        for key in ("Accepted timepoints", "Rejected timepoints")]
        comparisons[variant] = summary
    return comparisons, cycles["refined"]


def measure(executable, out):
    results = {"ac_max_db_deg": summarize_ac(executable, out), "transient": {}, "polarity": {}}
    profiles = results["transient"]

    def case(name, kind, rate, gain, method, level, tolerance=1, backtracks=10, variant="intact"):
        data, elapsed = raw_probe(executable, out, name,
                                  [kind, rate, gain, method, level, tolerance, backtracks, variant])
        entry = types(data)
        entry["setup"] = [kind, rate, GAINS[gain], method, level, tolerance, backtracks, variant]
        profiles[name] = entry
        timing[name] = elapsed
        if kind in ("tone", "parity", "alias") and level:
            entry |= spectrum(data, rate, 7000 if kind == "alias" else 1000,
                              len(data) - rate//100, len(data))
        elif kind == "tone":
            entry["zero_peak_v"] = float(max(abs(data["p"])))
        elif kind == "edge":
            entry["min_max_final_v"] = [float(min(data["p"])), float(max(data["p"])),
                                       float(data["p"][-1])]
        return data

    timing = {}
    for method in ("be", "trap"):
        for rate in (44100, 48000, 88200, 96000):
            for gain in range(3):
                for level in ((50e-6, 100e-6) if method == "trap" else (50e-6,)):
                    case(f"parity-{method}-{rate}-{gain}-{level}", "parity", rate, gain, method, level)
    for gain in range(3):
        for level in (50e-6, 1e-6, 1e-7, 1e-8, 1e-9, 0.005, 0.05, 0.5):
            minus, plus = [case(f"tone-{gain}-{sign*level}", "tone", 96000, gain,
                                "trap", sign*level)[-960:] for sign in (-1, 1)]
            t = plus["t"]
            positive = phasor(plus["p"], t, 1000)
            negative = phasor(minus["p"], t, 1000)
            paired_h2 = phasor((plus["p"] + minus["p"])/2, t, 2000)
            results["polarity"][f"{gain}-{level}"] = {
                "pg_plus_minus_difference_v_per_v": float(abs(positive/phasor(plus["g"], t, 1000) -
                                                              negative/phasor(minus["g"], t, 1000))),
                "paired_h2_dbc": float(20*np.log10(abs(paired_h2/positive))),
            }
        case(f"zero-{gain}", "tone", 96000, gain, "trap", 0)
        for method in ("be", "trap"):
            case(f"edge-{gain}-{method}", "edge", 96000, gain, method, 0.02)
    for rate, tolerance in ((96000, 0.1), (192000, 1)):
        for sign in (-1, 1):
            case(f"tiny-{rate}-{tolerance}-{sign}", "tone", rate, 2, "trap", sign*1e-9,
                 tolerance=tolerance)

    cycles = {}
    for rate, method, tolerance, backtracks, variant in (
            (96000, "be", 1, 10, "intact"), (96000, "trap", 1, 10, "intact"),
            (384000, "be", 1, 10, "intact"), (384000, "trap", 1, 10, "intact"),
            (96000, "trap", 0.1, 10, "intact"), (96000, "trap", 1, 0, "intact"),
            (384000, "trap", 1, 10, "C13"), (384000, "trap", 1, 10, "C17"),
            (384000, "trap", 1, 10, "junction"), (384000, "trap", 1, 10, "qbc5"),
            (96000, "be", 1, 10, "long")):
        name = f"burst-{rate}-{method}-{tolerance}-{backtracks}-{variant}"
        data = case(name, "burst", rate, 2, method, 0.5, tolerance, backtracks, variant)
        summary, cycles[name] = burst_summary(data["t"], data["g"], data["p"], rate)
        i0, i1 = round(0.051*rate), round(0.15*rate)
        plateau = data[i0:i1]
        summary["vbe_min"] = [float(min(plateau[f"vbe{i}"])) for i in (4, 5, 6)]
        summary["vbc_max"] = [float(max(plateau[f"vbc{i}"])) for i in (4, 5, 6)]
        summary["simultaneous_forward_samples"] = [int(np.count_nonzero(
            (plateau[f"vbe{i}"] > 0) & (plateau[f"vbc{i}"] > 0))) for i in (4, 5, 6)]
        summary["charge_peak_delta_c"] = {field: float(max(abs(data[field]))) for field in
                                          data.dtype.names if field.startswith("q")}
        last = data[-rate//1000:]
        summary["last_cycle_mean_u_and_p_v"] = [float(np.mean(last[k])) for k in ("u", "p")]
        summary["last_cycle_peak_node_delta_v"] = float(max(last["max_node_delta"]))
        summary["plateau_spectrum"] = spectrum(data, rate, 1000, round(0.14*rate), i1)
        profiles[name] |= summary
    for level in (0.15, 0.3):
        for rate in (48000, 384000):
            name = f"alias-{rate}-{level}"
            data = case(name, "alias", rate, 2, "trap", level)
            tail = data[-rate//100:]
            p, t = tail["p"], tail["t"]
            fundamental = phasor(p, t, 7000)
            profiles[name]["fold_bins_dbc"] = {f: float(20*np.log10(abs(phasor(p, t, f)/fundamental)))
                                              for f in (1000, 13000)}
    nv.write_json(out / "timing.json", timing)
    return results, cycles


def plot(out, cycles):
    import matplotlib.pyplot as plt
    with plt.rc_context({"svg.hashsalt": "amber-signal-as15-recovery", "svg.fonttype": "none",
                         "font.family": "DejaVu Sans", "font.size": 9}):
        figure, axes = plt.subplots(2, 1, figsize=(7.5, 5.2), layout="constrained")
        names = {
            "ngspice": ("ngspice 36 refined", "#222222", "-"),
            "burst-96000-be-1-10-intact": ("BE at 96 kHz", "#006e92", "--"),
            "burst-96000-trap-1-10-intact": ("Trapezoidal at 96 kHz", "#b44119", ":"),
            "burst-384000-trap-1-10-intact": ("Trapezoidal at 384 kHz", "#6449a0", "-."),
        }
        for key, (label, color, line) in names.items():
            data = cycles[key]
            axes[0].plot(data[:, 0], data[:, 1], label=label, color=color, linestyle=line)
            recovery = cycles["burst-96000-be-1-10-long"] if key == "burst-96000-be-1-10-intact" else data
            after = recovery[151:]
            axes[1].plot(after[:, 0] - 151, after[:, 3], color=color, linestyle=line)
        axes[0].set(xlabel="Cycle time (ms)", ylabel="P/G gain (dB)", xlim=(0, 399))
        axes[1].axhspan(-0.1, 0.1, color="#e1eadc", zorder=0)
        axes[1].set(xlabel="Time after burst (ms)", ylabel="P level vs. pre-burst (dB)",
                    title="Recovery detail near baseline", xlim=(0, 600), ylim=(-6, 2))
        for axis in axes:
            axis.grid(color="#dce4ec", linewidth=0.6)
            axis.spines[["top", "right"]].set_visible(False)
        axes[0].legend(loc="best", fontsize="small")
        path = out / "as-15-burst.svg"
        figure.savefig(path, metadata={"Date": None, "Title": "Corrected NV burst and recovery"})
        path.write_text("\n".join(line.rstrip() for line in path.read_text().splitlines()) + "\n")
        plt.close(figure)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--probe", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--model", type=Path, required=True)
    args = parser.parse_args()
    output = args.out.resolve()
    if output.is_relative_to(nv.SOURCE.parents[2]):
        raise ValueError("--out must be outside the repository")
    output.mkdir()
    results, cycles = measure(args.probe.resolve(), output)
    results["spice"], cycles["ngspice"] = spice_burst(output, args.model)
    for key, data in cycles.items():
        np.savetxt(output / (key + "-cycles.csv"), data, delimiter=",",
                   header="cycle_ms,pg_db,pg_deg,relative_p_db", comments="")
    nv.write_json(output / "summary.json", results)
    plot(output, cycles)


if __name__ == "__main__":
    main()
