#!/usr/bin/env python3
"""Measure BA283/AV NV transfer and terminated port impedances with ngspice."""

import argparse
from bisect import bisect_left
import cmath
from copy import deepcopy
import csv
import json
import math
from pathlib import Path
import subprocess
import sys

import run as nv

FREQUENCIES = (20, 100, 1000, 10000, 20000)
METRICS = ("p_g", "p_u", "z_in", "z_out")
BANDS = {"subsonic": (1, 20), "audible": (20, 20000), "ultrasonic": (20000, 1000000)}
REFERENCE_HZ = 1000


def measure_probe(output, command, env, config, external, gain, revision, solver, probe):
    if probe == "input":
        drive, omit = "Vprobe U 0 DC 0 AC 1", ("Rsource",)
        expressions = {"v_v": "v(u)", "i_a": "-i(vprobe)"}
    else:
        drive = "Vgen G 0 DC 0 AC 0\nIprobe 0 P DC 0 AC 1"
        omit = ("Rload",) if probe == "output" else ()
        expressions = {"v_v": "v(p)"}
    lines = nv.deck_start(config, external, gain, revision, solver, drive, omit=omit)
    dc_nodes = (*nv.INTERNAL, *nv.PORTS)
    lines += ["op", *(f"let dc_{node} = {nv.voltage(node)}" for node in dc_nodes),
              "wrdata dc_port.dat " + " ".join(f"dc_{node}" for node in dc_nodes),
              nv.ac_command(config["ac"]), *nv.complex_export("probe.dat", expressions)]
    directory = output / f"{gain}-{revision}-{solver}-{probe}"
    nv.execute_deck(directory, nv.finish_deck(lines), command, env)
    dc, = nv.read_table(directory / "dc_port.dat", [f"dc_{node}" for node in dc_nodes])
    rows = nv.read_table(directory / "probe.dat", nv.complex_columns(expressions),
                         nv.ac_grid(config["ac"]))
    values = []
    for frequency, v_real, v_imag, *current in rows:
        i = complex(*current) if current else 1 + 0j
        if abs(i) < 1e-12:
            raise ValueError(f"{directory}: probe current below 1 pA at {frequency:g} Hz")
        values.append(complex(v_real, v_imag) / i)
    return values, dict(zip(dc_nodes, dc[1:]))


def complex_ratio_error(value, expected):
    return abs(value - expected) / abs(expected)


def measure(output, command, env, config, board, external, gain, revision, solver):
    summary, ac = nv.simulate(output, command, config, board, external,
                              (gain, revision, solver, "ac"), env)
    probes = {port: measure_probe(output, command, env, config, external, gain, revision, solver, port)
              for port in ("input", "output", "output-loaded")}
    hg = [complex(*row[1:3]) for row in ac]
    hu = [complex(*row[3:5]) for row in ac]
    zi, zo, zol = (probes[port][0] for port in probes)
    source, load = (config["bench"][key] for key in ("source_ohm", "load_ohm"))
    # Reconstruct U/G from the transfer fixture and compare with the input divider.
    input_error = max(complex_ratio_error(g / u, z / (source + z))
                      for g, u, z in zip(hg, hu, zi))
    # Verify that reconnecting the load produces the expected parallel combination.
    output_error = max(complex_ratio_error(loaded, z * load / (z + load))
                       for loaded, z in zip(zol, zo))
    dc_shift = max(abs(summary["dc"]["node_v"][node] - value)
                   for _, dc in probes.values() for node, value in dc.items())
    if max(input_error, output_error) > 1e-8 or dc_shift > 1e-8:
        raise ValueError(f"{gain}/{revision}/{solver}: loading check failed "
                         f"(input {input_error:.3g}, output {output_error:.3g}, DC {dc_shift:.3g} V)")
    return {"hz": [row[0] for row in ac], "p_g": hg, "p_u": hu, "z_in": zi, "z_out": zo,
            "checks": {"input_divider_max_relative": input_error,
                       "output_parallel_max_relative": output_error, "probe_dc_max_v": dc_shift}}


def wrap_deg(angle):
    return (angle + 180) % 360 - 180


def unwrap(values):
    phases = []
    for value in values:
        principal = math.degrees(cmath.phase(value))
        phases.append(phases[-1] + wrap_deg(principal - phases[-1]) if phases else principal)
    return phases


def interpolate(hz, values, frequency):
    index = bisect_left(hz, frequency)
    if index == 0 or index == len(hz):
        endpoint = 0 if index == 0 else -1
        if math.isclose(frequency, hz[endpoint], rel_tol=1e-10):
            return values[endpoint]
        raise ValueError(f"{frequency:g} Hz outside simulation grid")
    lo, hi = hz[index - 1:index + 1]
    weight = math.log(frequency / lo) / math.log(hi / lo)
    return values[index - 1] + weight * (values[index] - values[index - 1])


def characterize(sweep):
    hz = sweep["hz"]
    curves = {}
    for metric in METRICS:
        values = sweep[metric]
        magnitude_db = [20 * math.log10(abs(value)) for value in values]
        phase = unwrap(values)
        reference_db = interpolate(hz, magnitude_db, REFERENCE_HZ)
        reference_deg = interpolate(hz, phase, REFERENCE_HZ)
        curves[metric] = {"db": magnitude_db, "phase_deg": phase,
                          "relative_db": [x - reference_db for x in magnitude_db],
                          "relative_phase_deg": [x - reference_deg for x in phase]}
    return curves


def crossings(hz, relative_db):
    """Report each bracketed crossing, including its direction, at exactly -3 dB."""
    result = []
    samples = [(i, f, y) for i, (f, y) in enumerate(zip(hz, relative_db, strict=True)) if y != -3]
    for (i0, f0, y0), (i1, f1, y1) in zip(samples, samples[1:]):
        if (y0 < -3) == (y1 < -3):
            continue
        if i1 == i0 + 1:
            fraction = (-3 - y0) / (y1 - y0)
            estimate = f0 * (f1 / f0) ** fraction
        else:
            f0, f1 = hz[i0 + 1], hz[i1 - 1]
            estimate = f0 if f0 == f1 else None
        result.append({"hz": estimate, "direction": "rising" if y1 > y0 else "falling",
                       "bracket_hz": [f0, f1]})
    return result


def real_axis_features(hz, values):
    real = [value.real for value in values]
    minimum = min(range(len(real)), key=real.__getitem__)
    zeros = []
    for f0, f1, r0, r1 in zip(hz, hz[1:], real, real[1:]):
        if (r0 < 0) != (r1 < 0):
            zeros.append(f0 * (f1 / f0) ** (-r0 / (r1 - r0)))
    return {"minimum_real_ohm": real[minimum], "minimum_hz": hz[minimum],
            "real_zero_crossings_hz": zeros}


def error_stats(hz, candidate, reference, band):
    lower, upper = BANDS[band]
    ratios = [a / b for a, b in zip(candidate, reference, strict=True)]
    magnitude = [20 * math.log10(abs(ratio)) for ratio in ratios]
    phase = unwrap(ratios)
    sample_hz = (lower, *(f for f in hz if lower < f < upper), upper)
    peak_mag = max(((interpolate(hz, magnitude, f), f) for f in sample_hz),
                   key=lambda row: abs(row[0]))
    peak_phase = max(((wrap_deg(interpolate(hz, phase, f)), f) for f in sample_hz),
                     key=lambda row: abs(row[0]))
    return {"magnitude_db": peak_mag[0], "magnitude_hz": peak_mag[1],
            "phase_deg": peak_phase[0], "phase_hz": peak_phase[1]}


def metric_rows(sweep, curves, frequencies):
    hz = sweep["hz"]
    for frequency in frequencies:
        for metric, curve in curves.items():
            db, phase, relative_db, relative_phase = (
                interpolate(hz, curve[key], frequency)
                for key in ("db", "phase_deg", "relative_db", "relative_phase_deg"))
            magnitude = 10 ** (db / 20)
            value = cmath.rect(magnitude, math.radians(phase))
            yield (frequency, metric, value.real, value.imag, magnitude, db, phase,
                   relative_db, relative_phase)


def make_report(output, sweeps, coarse, nominal, convergence):
    columns = ("frequency_hz", "metric", "real", "imag", "magnitude", "magnitude_db",
               "absolute_phase_deg", "relative_magnitude_db", "relative_phase_deg")
    curves = {case: characterize(sweep) for case, sweep in sweeps.items()}
    numerics = {}
    for gain, refined in coarse.items():
        coarse_curves = characterize(refined)
        dense = sweeps[gain, "through-d"]
        numerics[gain] = {
            "tolerance_only": {metric: {band: error_stats(
                refined["hz"], nominal[gain][metric], refined[metric], band) for band in BANDS}
                for metric in METRICS},
            "grid_only": {metric: {
                "coarse": crossings(refined["hz"], coarse_curves[metric]["relative_db"]),
                "dense": crossings(dense["hz"], curves[gain, "through-d"][metric]["relative_db"]),
            } for metric in ("p_g", "p_u")},
        }
    cases = {}
    with ((output / "sweep.csv").open("w", newline="") as full,
          (output / "audible.csv").open("w", newline="") as audible,
          (output / "representative.csv").open("w", newline="") as representative):
        writers = [csv.writer(file, lineterminator="\n") for file in (full, audible, representative)]
        for writer in writers:
            writer.writerow(("gain", "revision", *columns))
        for (gain, revision), sweep in sweeps.items():
            hz = sweep["hz"]
            selected = (*FREQUENCIES, *(f for f in hz if 20 < f < 20000))
            audible_hz = sorted(set(round(f, 9) for f in selected))
            for writer, grid in zip(writers, (hz, audible_hz, FREQUENCIES)):
                writer.writerows((gain, revision, *row)
                                 for row in metric_rows(sweep, curves[gain, revision], grid))
            base = sweeps[gain, "through-d"]
            cases[f"{gain}/{revision}"] = {
                "loading_checks": sweep["checks"],
                "corners": {metric: crossings(hz, curves[gain, revision][metric]["relative_db"])
                            for metric in ("p_g", "p_u")},
                "corner_reference_db": {metric: interpolate(hz, curves[gain, revision][metric]["db"],
                                                             REFERENCE_HZ)
                                        for metric in ("p_g", "p_u")},
                "impedance_real_axis": {metric: real_axis_features(hz, sweep[metric])
                                        for metric in ("z_in", "z_out")},
                "difference_from_through_d": {metric: {
                    band: error_stats(hz, sweep[metric], base[metric], band) for band in BANDS}
                    for metric in METRICS},
            }

    nv.write_json(output / "characterization.json", {
        "cases": cases, "ac_numerics": numerics, "transient_numerics": convergence})


def transients(output, command, env, config, board, external):
    results = {}
    for gain in config["gain_cases"]:
        measurements = {}
        for profile in config["solver_cases"]:
            case = (gain, "through-d", profile, "sine")
            summary, _ = nv.simulate(output, command, config, board, external, case, env)
            measurements[profile] = summary
        half, _ = nv.simulate(output, command, config, board, external,
                              (gain, "through-d", "refined", "half"), env)
        refined = measurements["refined"]
        details = {}
        pairings = {
            "tolerance_at_large_step": ("refined-large-step", "nominal"),
            "tolerance_at_small_step": ("refined", "nominal-small-step"),
            "step_at_nominal_tolerance": ("nominal-small-step", "nominal"),
            "step_at_refined_tolerance": ("refined", "refined-large-step"),
        }
        low_level = (*measurements.values(), half)
        if any(max(case["transient"]["max_vbc_v"].values()) >= 0 for case in low_level):
            raise ValueError(f"{gain}: forward BC bias during the low-level check")
        for metric in ("p_g", "p_u"):
            def delta(a, b):
                return {"db": a["db"] - b["db"], "deg": wrap_deg(a["deg"] - b["deg"])}
            pairs = {name: delta(measurements[a]["transient"][metric], measurements[b]["transient"][metric])
                     for name, (a, b) in pairings.items()}
            pairs["half_minus_full"] = delta(half["transient"][metric], refined["transient"][metric])
            agreement = delta(half["transient"][metric], refined["ac"][metric])
            pairs["half_minus_ac"] = agreement
            if abs(agreement["db"]) > 0.01 or abs(agreement["deg"]) > 0.02:
                raise ValueError(f"{gain}/{metric}: half-amplitude sine disagrees with AC: {agreement}")
            details[metric] = pairs
        results[gain] = details
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--model", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    args = parser.parse_args()
    output = args.out.resolve()
    try:
        config = json.loads((nv.SOURCE / "fixture.json").read_text())
        board, external = nv.audit_board()
        command, env = nv.prepare_run(output, args.model, config)
        dense = deepcopy(config)
        dense["ac"]["points_per_decade"] *= 4
        transient_config = deepcopy(config)
        profiles = transient_config["solver_cases"]
        profiles["nominal-small-step"] = profiles["nominal"] | {
            "max_step_s": profiles["refined"]["max_step_s"]}
        profiles["refined-large-step"] = profiles["refined"] | {
            "max_step_s": profiles["nominal"]["max_step_s"]}
        gains = config["gain_cases"]
        revisions = config["capacitor_cases"]
        nv.write_json(output / "linear-plan.json", {
            "dense_ac": dense["ac"], "representative_hz": FREQUENCIES, "bands_hz": BANDS,
            "corner_drop_db": 3, "reference_hz": REFERENCE_HZ,
            "transient_profiles": profiles,
        })
        sweeps = {(gain, revision): measure(output, command, env, dense, board, external,
                                             gain, revision, "refined")
                  for gain in gains for revision in revisions}
        # Separate directories let the coarse and dense refined decks share names.
        coarse_root = output / "coarse"
        coarse_root.mkdir()
        # The decks use ../ includes from their case directories.
        for source in ("model.lib", "nv.cir"):
            (coarse_root / source).symlink_to(Path("..") / source)
        coarse = {gain: measure(coarse_root, command, env, config, board, external,
                                gain, "through-d", "refined") for gain in gains}
        nominal = {gain: measure(coarse_root, command, env, config, board, external,
                                  gain, "through-d", "nominal") for gain in gains}
        # Preserve terminology and raw exports from AS-09, with independent profile changes.
        convergence = transients(output, command, env, transient_config, board, external)
        make_report(output, sweeps, coarse, nominal, convergence)
    except (OSError, ValueError, KeyError, ArithmeticError, subprocess.SubprocessError) as error:
        print(f"Linear characterization failed: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
