#!/usr/bin/env python3
"""Check AS-11 device equations and probe the existing ngspice circuit."""

import argparse
import cmath
import json
import math
from pathlib import Path
import re
import subprocess
import sys

import run as nv

# Constants used by ngspice 36 (src/include/ngspice/const.h).
K_OVER_Q = 1.38064852e-23 / 1.6021766208e-19
BIAS_PARAMETERS = ("vbe", "vbc", "ic", "ib", "gm", "go", "gpi", "gmu")


def read_model(path):
    card = path.read_text().lower()
    extras = {"f": 1e-15, "m": 1e-3, "n": 1e-9}
    return {k: float(v[:-1]) * extras[v[-1]] if v[-1] in extras else nv.spice_number(v)
            for k, v in re.findall(r"([a-z]+)=([\d.]+[a-z]?)", card)}


def transistor_dc(model, vt, temperature_ratio, vbe, vbc):
    """Pinned card's intrinsic isothermal DC projection at supplied voltages."""
    factlog = (temperature_ratio - 1) * model["eg"] / vt + model["xti"] * math.log(temperature_ratio)
    saturation = model["is"] * math.exp(factlog)
    beta_scale = temperature_ratio ** model["xtb"]
    leakage = model["ise"] * math.exp(factlog / model["ne"]) / beta_scale

    def diode(v, scale, n=1):
        u = v / (n * vt)
        return scale * math.expm1(u) if u >= -3 else -scale * (1 + (3 / (math.e * u)) ** 3)

    forward, reverse = diode(vbe, saturation), diode(vbc, saturation)
    base_charge = (1 + math.sqrt(1 + 4 * forward / model["ikf"])) / (2 * (1 - vbc / model["vaf"]))
    be = forward / (model["bf"] * beta_scale) + diode(vbe, leakage, model["ne"]) + 1e-12 * vbe
    bc = reverse / (model["br"] * beta_scale) + 1e-12 * vbc
    return (forward - reverse) / base_charge - bc, be + bc


def bias_check(output, command, env, config, external):
    lines = nv.deck_start(config, external, "open", "through-d", "refined", "Vgen G 0 DC 0")
    props = {f"{q}_{key}": f"@q.xnv.{q}[{key}]" for q in nv.Q for key in BIAS_PARAMETERS}
    directory = output / "intrinsic-bias"
    lines += ["save all " + " ".join(props.values()), "op", "showmod q.xnv.qtr4",
              *(f"let {name} = {expr}" for name, expr in props.items()),
              "wrdata bias.dat " + " ".join(props)]
    nv.execute_deck(directory, nv.finish_deck(lines), command, env)
    row, = nv.read_table(directory / "bias.dat", list(props))
    measured = dict(zip(props, row[1:]))
    model = read_model(output / "model.lib")
    temp = config["bench"]["temperature_c"] + 273.15
    vt = K_OVER_Q * temp
    r = temp / (config["bench"]["nominal_temperature_c"] + 273.15)
    result = {}
    for q in nv.Q:
        metrics = {key: measured[f"{q}_{key}"] for key in BIAS_PARAMETERS}
        be, bc = metrics["vbe"], metrics["vbc"]
        ic, ib = transistor_dc(model, vt, r, be, bc)
        h = 1e-6
        be_lo, be_hi = [transistor_dc(model, vt, r, be + dv, bc) for dv in (-h, h)]
        bc_lo, bc_hi = [transistor_dc(model, vt, r, be, bc + dv) for dv in (-h, h)]
        d_be = [(b - a) / (2 * h) for a, b in zip(be_lo, be_hi)]
        d_bc = [(b - a) / (2 * h) for a, b in zip(bc_lo, bc_hi)]
        expected = (metrics["gm"] + metrics["go"], metrics["gpi"],
                    -metrics["go"] - metrics["gmu"], metrics["gmu"])
        errors = [abs(a - b) for a, b in zip((*d_be, *d_bc), expected)]
        current_error = max(abs(ic - metrics["ic"]), abs(ib - metrics["ib"]))
        if current_error > 1e-10 or max(errors) > 1e-9:
            raise ValueError(f"{q}: intrinsic current or derivative mismatch at bias")
        result[q] = {"spice": metrics, "max_current_error_a": current_error,
                     "max_derivative_error_s": max(errors)}
    return result, vt


def junction_charge(model, temp, nominal, be, bc):
    """Local charge projection for the pinned card. No time integration."""
    ref = 300.15
    vt = K_OVER_Q * temp

    def potential_shift(t):
        gap = 1.16 - 7.02e-4 * t*t / (t + 1108)
        return gap - t * 1.1150877 / ref - 3 * K_OVER_Q * t * math.log(t / ref)

    def depletion(v, cap, potential, grading):
        p0 = (potential - potential_shift(nominal)) * ref / nominal
        phi = p0 * temp / ref + potential_shift(temp)
        old = 1 + grading * (4e-4 * (nominal - ref) - (potential - p0) / p0)
        new = 1 + grading * (4e-4 * (temp - ref) - (phi - p0) / p0)
        cap *= new / old
        fc = model["fc"]
        limited = min(v, fc * phi)
        q = cap * phi * (1 - (1 - limited / phi) ** (1 - grading)) / (1 - grading)
        delta = v - limited
        return q + cap * (1 - fc) ** -grading * (
            delta + grading * delta * delta / (2 * phi * (1 - fc)))

    sf = model["is"] * math.exp((temp / nominal - 1) * model["eg"] / vt
                                 + model["xti"] * math.log(temp / nominal))

    def diode(v):
        u = v / vt
        return sf * math.expm1(u) if u >= -3 else -sf * (1 + (3 / (math.e * u)) ** 3)

    forward, reverse = diode(be), diode(bc)
    if be > 0:
        qb = (1 + math.sqrt(1 + 4 * forward / model["ikf"])) / (2 * (1 - bc / model["vaf"]))
        forward *= (1 + model["xtf"] * math.exp(bc / (1.44 * model["vtf"]))
                    * (forward / (forward + model["itf"])) ** 2) / qb
    return (depletion(be, model["cje"], model["vje"], model["mje"]) + model["tf"] * forward,
            depletion(bc, model["cjc"], model["vjc"], model["mjc"]) + model["tr"] * reverse)


def waveform(output, command, env, config, external, gain, name, drive, duration,
             max_step, export_step, options=""):
    directory = output / f"{gain}-{name}"
    lines = nv.deck_start(config, external, gain, "through-d", "refined", drive)
    if options:
        lines.insert(lines.index(".control"), options)
    lines += [f"tran {export_step} {duration} 0 {max_step}", "echo TRAN_STATS",
              "rusage everything", "linearize v(g) v(p)", "wrdata wave.dat v(g) v(p)"]
    stats = nv.execute_deck(directory, nv.finish_deck(lines), command, env)
    grid = [i * export_step for i in range(round(duration / export_step) + 1)]
    return nv.read_table(directory / "wave.dat", ["v(g)", "v(p)"], ("time", grid)), stats["solver"]["tran"]


def tiny_signs(output, command, env, config, external, gain, name, options):
    summary, transfers = {}, []
    step = config["sine"]["export_step_s"]
    for sign, polarity in ((1, "positive"), (-1, "negative")):
        case = f"tiny-{name}-{sign:+d}"
        try:
            rows, _ = waveform(output, command, env, config, external, gain, case,
                               f"Vgen G 0 DC 0 SIN(0 {sign * 1e-9} 1k)",
                               0.05, 1.25e-6, step, options)
        except ValueError:
            log = output / f"{gain}-{case}" / "ngspice.log"
            failure = re.search(r"Timestep too small; initial timepoint[^\n]*",
                                log.read_text()) if log.is_file() else None
            if name == "refined" or failure is None:
                raise
            summary[polarity] = {"initialization_failure": failure[0]}
            continue
        if max(abs(g - sign * 1e-9 * math.sin(2 * math.pi * 1000 * t)) for t, g, _ in rows) > 1e-12:
            raise ValueError(f"{gain}: tiny sine source error")
        tail = rows[-2001:-1]
        g, p = [sum(row[col] * cmath.exp(-2j * math.pi * 1000 * row[0]) for row in tail)
                for col in (1, 2)]
        transfers.append(p / g)
        summary[polarity] = {"p_g": nv.transfer(transfers[-1])}
    if len(transfers) == 2:
        summary["polarity_complex_delta_v_per_v"] = abs(transfers[0] - transfers[1])
    return summary


def abrupt(output, command, env, config, external, gain):
    cases = {"trap": (1.25e-6, ""), "trap-fine": (0.3125e-6, ""),
             "be": (1.25e-6, ".options method=gear maxord=1")}
    drive = "Vgen G 0 DC 0 PWL(0 0 2m 0 2.001m 20m 5m 20m 5.001m -20m 8m -20m 8.001m 0 20m 0)"
    series = {}
    result = {}
    for name, (step, options) in cases.items():
        rows, counts = waveform(output, command, env, config, external, gain, f"edge-{name}",
                                drive, 0.02, step, 0.5e-6, options)
        # Compare actual source levels on both plateaus and after the return.
        if any(abs(rows[round(t / 0.5e-6)][1] - v) > 1e-9
               for t, v in ((0.003, .02), (0.006, -.02), (0.01, 0))):
            raise ValueError(f"{gain}: step source differs from the declared plateaus")
        series[name] = [row[2] for row in rows]
        result[name] = {"p_min_v": min(series[name]), "p_max_v": max(series[name]),
                        "accepted": counts["Accepted timepoints"], "rejected": counts["Rejected timepoints"]}
    for name in ("trap", "be"):
        difference = [abs(a - b) for a, b in zip(series[name], series["trap-fine"], strict=True)]
        result[name]["max_delta_from_fine_trap_v"] = max(difference)
        result[name]["max_delta_time_s"] = difference.index(max(difference)) * 0.5e-6
    return result


def overload_regions(output, command, env, config, external, vt):
    gain = config["overload"]["gain_case"]
    case = (gain, "through-d", "refined", "overload")
    lines = nv.deck(config, external, case).splitlines()
    fields = {f"{q}_{term}": f"@q.xnv.{q}[{term}]" for q in nv.Q for term in ("vbe", "vbc", "qbe", "qbc")}
    lines.insert(lines.index("set numdgt=16") + 1, "save all " + " ".join(fields.values()))
    where = next(i for i, line in enumerate(lines) if line.startswith("linearize "))
    lines[where:where] = [*(f"let {name} = {expr}" for name, expr in fields.items()),
                          "wrdata regions.dat " + " ".join(fields)]
    directory = output / "as09-burst"
    solver = nv.execute_deck(directory, "\n".join(lines) + "\n", command, env)["solver"]["tran"]
    # Reuse the AS-09 uniform waveform, stimulus validation and recovery analysis.
    reference = nv.transient_summary(directory, config, "overload")
    regions = {q: {"peak_vbc_v": -math.inf, "min_vbe_v": math.inf, "peak_qbc_c": -math.inf,
                   "peak_qbe_c": -math.inf} for q in nv.Q}
    pre_burst = None
    at_peak_vbc = {}
    with (directory / "regions.dat").open() as stream:
        if stream.readline().split() != ["time", *fields]:
            raise ValueError("unexpected burst diagnostic columns")
        previous = -1
        count = 0
        for line in stream:
            t, *data = map(float, line.split())
            if t <= previous or len(data) != len(fields) or not all(map(math.isfinite, (t, *data))):
                raise ValueError("invalid native burst grid or data")
            previous = t
            count += 1
            if count == 1:
                if t != 0:
                    raise ValueError("burst native grid does not start at zero")
                bias_vbe = dict(zip(fields, data))
            if pre_burst is None and t >= 0.04:
                # The initial transient row can report zero charge before integration.
                pre_burst = dict(zip(fields, data))
            if config["overload"]["ramp_up_end_s"] <= t <= config["overload"]["ramp_down_start_s"]:
                for i, q in enumerate(nv.Q):
                    be, bc, qbe, qbc = data[4*i:4*i+4]
                    r = regions[q]
                    if bc > r["peak_vbc_v"]:
                        r["peak_vbc_v"] = bc
                        r["vbe_at_peak_vbc_v"] = be
                        at_peak_vbc[q] = (be, bc, qbe, qbc)
                    r["min_vbe_v"] = min(r["min_vbe_v"], be)
                    r["peak_qbe_c"] = max(r["peak_qbe_c"], qbe)
                    r["peak_qbc_c"] = max(r["peak_qbc_c"], qbc)
    if not math.isclose(previous, config["overload"]["duration_s"], abs_tol=1e-10):
        raise ValueError("incomplete native burst grid")
    model = read_model(output / "model.lib")
    temp = config["bench"]["temperature_c"] + 273.15
    nominal = config["bench"]["nominal_temperature_c"] + 273.15
    for q, region in regions.items():
        # This is the forward diode drive ratio, not the terminal current ratio.
        region["min_forward_junction_drive_fraction"] = (
            max(0, math.expm1(region["min_vbe_v"] / vt)) / math.expm1(bias_vbe[f"{q}_vbe"] / vt))
        region["pre_burst_qbe_c"] = pre_burst[f"{q}_qbe"]
        region["pre_burst_qbc_c"] = pre_burst[f"{q}_qbc"]
        pre = [pre_burst[f"{q}_{key}"] for key in ("vbe", "vbc", "qbe", "qbc")]
        region["charge_equation_max_error_c"] = max(
            abs(a - b) for be, bc, qbe, qbc in (pre, at_peak_vbc[q])
            for a, b in zip(junction_charge(model, temp, nominal, be, bc), (qbe, qbc)))
        if region["charge_equation_max_error_c"] > 1e-18:
            raise ValueError(f"{q}: intrinsic charge projection differs from ngspice")
    return {"as09_summary": reference, "native_points": count, "regions": regions,
            "accepted": solver["Accepted timepoints"], "rejected": solver["Rejected timepoints"]}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--model", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    args = parser.parse_args()
    output = args.out.resolve()
    try:
        config = json.loads((nv.SOURCE / "fixture.json").read_text())
        _, external = nv.audit_board()
        command, env = nv.prepare_run(output, args.model, config)
        bias, vt = bias_check(output, command, env, config, external)
        cases = config["gain_cases"]
        tiny_profiles = {"refined": "", "tight": ".options reltol=1e-8 vntol=1e-12 abstol=1e-17",
                         "bypass-off": ".options bypass=0"}
        summary = {
            "bias": bias,
            "tiny_sines": {g: {name: tiny_signs(output, command, env, config, external, g, name, options)
                               for name, options in tiny_profiles.items()} for g in cases},
            "abrupt": {g: abrupt(output, command, env, config, external, g) for g in cases},
            "overload": overload_regions(output, command, env, config, external, vt),
        }
        nv.write_json(output / "nonlinear-probes.json", summary)
    except (OSError, ValueError, KeyError, ArithmeticError, subprocess.SubprocessError) as error:
        print(f"Nonlinear diagnostic failed: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
