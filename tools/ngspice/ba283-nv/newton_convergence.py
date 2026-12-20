#!/usr/bin/env python3
"""Compare complete B2 trajectories and optionally run the extended SPICE burst."""

import argparse
import hashlib
import itertools
import json
from pathlib import Path
import subprocess

import numpy as np

import run as nv
from solver_evidence import spectrum


def load(path, delimiter):
    with path.open() as stream:
        names = stream.readline().strip().split(delimiter)
        data = np.loadtxt(stream, delimiter=delimiter, ndmin=2)
    if not np.all(np.isfinite(data)):
        raise ValueError(f"{path}: nonfinite trace")
    return dict(zip(names, data.T, strict=True))


def peak(data, keys):
    return {key: float(np.max(np.abs(data[key]))) for key in keys}


def burst(data, rate):
    def window(start, stop):
        return slice(round(rate * start), round(rate * stop))

    def transfer(span):
        t = data["t"][span]
        phase = 2 * np.pi * 1000 * t
        basis = np.column_stack((np.cos(phase), np.sin(phase), np.ones(len(t))))
        fitted = np.linalg.lstsq(basis, np.column_stack((data["p"][span], data["g"][span])),
                                 rcond=None)[0]
        return float(np.linalg.norm(fitted[:2, 0]) / np.linalg.norm(fitted[:2, 1]))

    base = transfer(window(0.04, 0.05))
    plateau = data["p"][window(0.051, 0.15)]
    end = round(len(data["t"]) / rate * 1000)
    gains = [20 * np.log10(transfer(window(i / 1000, (i + 1) / 1000)) / base)
             for i in range(151, end)]
    recovered = next((i for i in range(len(gains) - 4)
                      if all(abs(gain) <= 0.1 for gain in gains[i:i + 5])), None)
    return {
        "compression_db": float(20 * np.log10(transfer(window(0.14, 0.15)) / base)),
        "plateau_min_max_v": [float(np.min(plateau)), float(np.max(plateau))],
        "plateau_spectrum": spectrum(data, rate, 1000, round(0.14 * rate), round(0.15 * rate)),
        "recovery_ms_after_ramp": recovered,
        "final_gain_delta_db": float(gains[-1]),
        "final_p_dc_v": float(np.mean(data["p"][window((end - 1) / 1000, end / 1000)])),
    }


def digest(path):
    hashed = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            hashed.update(chunk)
    return hashed.hexdigest()


def render(probe, out, case, search, tolerance, tag):
    kind, rate, gain, method, level, variant = case
    name = f"{kind}-{rate}-{gain}-{method}-{level}-{variant}-{tag}"
    path = out / (name + ".csv")
    command = [probe, kind, rate, gain, method, level, tolerance, 10, variant, search]
    with path.open("w") as stream:
        subprocess.run(list(map(str, command)), stdout=stream, check=True)
    data = load(path, ",")
    failed = np.flatnonzero(data["status"])
    result = {
        "trace": path.name, "sha256": digest(path),
        "frames": len(data["t"]), "failures": len(failed),
        "first_last_failure": [int(failed[0]), int(failed[-1])] if len(failed) else None,
        "max_audit_scaled_kcl": float(np.max(data["scaled_kcl_audit"])),
        "max_audit_scaled_correction": float(np.max(data["scaled_correction_audit"])),
        "history_mismatches": int(np.count_nonzero(data["history_ok"] != 1)),
    }
    if (result["history_mismatches"] or result["max_audit_scaled_kcl"] > 1 or
            result["max_audit_scaled_correction"] > 1):
        raise ValueError(f"{name}: accepted-step/rollback audit failed")
    if len(failed) == 0:
        result["p_extrema_final_v"] = [float(np.min(data["p"])), float(np.max(data["p"])),
                                      float(data["p"][-1])]
        if kind == "burst":
            result["burst"] = burst(data, rate)
            result["peak_charge_c"] = peak(data, [f"charge{i}" for i in range(16)])
        elif kind in ("tone", "parity"):
            result["spectrum"] = spectrum(data, rate, 1000, len(data["t"]) - round(rate / 100),
                                          len(data["t"]))
    return result, data


def distance(data, reference):
    if len(data["t"]) != len(reference["t"]) or not np.array_equal(data["gain"], reference["gain"]):
        raise ValueError("unmatched frame or gain index")
    drive_error = float(np.max(np.abs(data["g"] - reference["g"])))
    if drive_error > 2e-12:
        raise ValueError("unmatched input")
    def delta(keys):
        return max(float(np.max(np.abs(data[key] - reference[key]))) for key in keys)

    return {
        "source_difference_v": drive_error, "max_u_v": delta(["u"]), "max_p_v": delta(["p"]),
        "max_node_v": delta(f"x{i}" for i in range(18)),
        "max_board_charge_c": delta(f"charge{i}" for i in range(10)),
        "max_junction_charge_c": delta(f"charge{i}" for i in range(10, 16)),
        "max_board_charge_current_a": delta(f"current{i}" for i in range(10)),
        "max_junction_charge_current_a": delta(f"current{i}" for i in range(10, 16)),
    }


def waveform_cases():
    rates = (44100, 48000, 88200, 96000)
    for rate, method, gain in itertools.product(rates, ("be", "trap"), range(3)):
        yield ("burst", rate, gain, method, 0.5, "intact")
    for rate, method in itertools.product(rates, ("be", "trap")):
        yield ("burst", rate, 2, method, 0.5, "long")
        yield ("edge", rate, 2, method, 0.02, "intact")
        yield ("automation", rate, 2, method, 0.02, "intact")
    for level in (1e-4, 0.05, 0.5, 1e-9, -1e-9):
        yield ("tone", 96000, 2, "trap", level, "intact")


def waveforms(probe, reference, out):
    with (out / "waveforms.jsonl").open("w") as stream:
        for case in waveform_cases():
            ref, ref_data = render(reference, out, case, "energy", 0.25, "reference")
            record = {"case": case, "reference": ref}
            for search in ("weighted", "energy", "balanced"):
                result, data = render(probe, out, case, search, 1, search)
                if ref["failures"] == result["failures"] == 0:
                    result["matched_step_distance"] = distance(data, ref_data)
                record[search] = result
            stream.write(json.dumps(record, allow_nan=False, separators=(",", ":")) + "\n")
            stream.flush()


def spice(out, model):
    config = json.loads((nv.SOURCE / "fixture.json").read_text())
    config["overload"]["duration_s"] = 1.5
    refined = config["solver_cases"]["refined"]
    config["solver_cases"]["half-step"] = refined | {"max_step_s": 0.625e-6}
    config["solver_cases"]["tight"] = refined | {"reltol": 1e-6, "vntol": 1e-9, "abstol": 1e-15}
    directory = out / "spice"
    command, env = nv.prepare_run(directory, model, config)
    board, external = nv.audit_board()
    results = {}
    for solver in ("refined", "half-step", "tight"):
        case = ("120ohm", "through-d", solver, "overload")
        result, _ = nv.simulate(directory, command, config, board, external, case, env)
        raw = load(directory / "-".join(case) / "transient.dat", None)
        rate = round(1 / config["sine"]["export_step_s"])
        count = round(rate * config["overload"]["duration_s"])
        data = {key: raw[column][:count] for key, column in (
            ("t", "time"), ("p", "p_v"), ("u", "u_v"), ("g", "g_v"))}
        charges = {}
        for label, voltage, cap in (("C13", raw["bias_v"], 125e-6),
                                    ("C17", raw["e4_v"] - raw["t_v"], 400e-6)):
            q = cap * (voltage - voltage[0])
            charges[label] = {"peak_c": float(np.max(np.abs(q))), "final_c": float(q[-1])}
        results[solver] = {"burst": burst(data, rate), "board_charge": charges,
                           "solver": result["solver"],
                           "source_error_v": result["transient"]["max_stimulus_error_v"]}
    nv.write_json(out / "spice.json", results)


def compare_spice(native_out, spice_out):
    """Sample the half-step SPICE export at the fixed-rate probe timestamps."""
    spice_file = spice_out / "spice/120ohm-through-d-half-step-overload/transient.dat"
    raw = load(spice_file, None)
    bias, c17 = raw["bias_v"], raw["e4_v"] - raw["t_v"]
    reference = {"p": raw["p_v"], "charge5": 125e-6 * (bias - bias[0]),
                 "charge9": 400e-6 * (c17 - c17[0])}
    records = [json.loads(row) for row in (native_out / "waveforms.jsonl").read_text().splitlines()]
    result = {}
    for method in ("be", "trap"):
        record = next(row for row in records if row["case"] == ["burst", 96000, 2, method, 0.5, "long"])
        data = load(native_out / record["balanced"]["trace"], ",")
        errors = {key: data[key] - np.interp(data["t"], raw["time"], value)
                  for key, value in reference.items()}
        worst = int(np.argmax(np.abs(errors["p"])))
        result[method] = {"max_p_v": float(abs(errors["p"][worst])),
                          "max_p_at_s": float(data["t"][worst]),
                          "max_p_after_200ms_v": float(np.max(np.abs(errors["p"][data["t"] >= 0.2]))),
                          "max_c13_error_c": float(np.max(np.abs(errors["charge5"]))),
                          "max_c17_error_c": float(np.max(np.abs(errors["charge9"])))}
    nv.write_json(native_out / "spice-grid-distance.json", result)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--probe", type=Path)
    parser.add_argument("--reference", type=Path, help="separately built x87 matched-step probe")
    parser.add_argument("--model", type=Path, help="locally staged pinned ngspice card")
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    out = args.out.resolve()
    if out.is_relative_to(nv.SOURCE.parents[2]):
        parser.error("--out must be outside the repository")
    if bool(args.probe) != bool(args.reference) or not (args.model or args.probe):
        parser.error("supply --probe and --reference together, and/or --model")
    out.mkdir()
    if args.model:
        spice(out, args.model)
    if args.probe:
        waveforms(args.probe.resolve(strict=True), args.reference.resolve(strict=True), out)
    if args.model and args.probe:
        compare_spice(out, out)


if __name__ == "__main__":
    main()
