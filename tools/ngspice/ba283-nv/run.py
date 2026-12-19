#!/usr/bin/env python3
"""Run the isolated BA283/AV NV exploratory reference with ngspice."""

import argparse
import cmath
import csv
import hashlib
import json
import math
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time

SOURCE = Path(__file__).resolve().parent
PORTS = ("u", "p", "s", "t", "n", "v")
INTERNAL = ("b4", "c4_b5", "e4", "c5_b6", "e5", "e6", "bias", "nfilt")
NODES = (*PORTS, *INTERNAL, "g")
Q = ("qtr4", "qtr5", "qtr6")
TERMINALS = ("c", "b", "e")


def write_json(path, data):
    path.write_text(json.dumps(data, indent=2, allow_nan=False) + "\n", encoding="utf-8")


def audit_board():
    rows = list(csv.DictReader((SOURCE / "traceability.csv").read_text().splitlines()))
    board, external = rows[:25], rows[25:]
    lines = [line.lower().split() for line in (SOURCE / "nv.cir").read_text().splitlines()
             if line and not line.startswith("*")]
    defaults = dict(token.split("=") for token in lines[0][9:])
    elements = {tokens[0]: tokens[1:] for tokens in lines[1:-1]}
    if (len(lines) != 27 or len(elements) != 25 or
            lines[0][:9] != [".subckt", "nv", *PORTS, "params:"] or lines[-1] != [".ends", "nv"]):
        raise ValueError("unexpected NV board inventory or port order")
    seen_nodes = set()
    for row in board:
        element = row["element"].lower()
        nodes = [row[f"node_{index}"].lower() for index in range(1, 4)
                 if row[f"node_{index}"]]
        seen_nodes.update(nodes)
        *actual_nodes, value = elements.pop(element)
        expected = "2n3904" if element in Q else row["baseline_spice_value"]
        if actual_nodes != nodes or defaults.get(value.strip("{}"), value) != expected:
            raise ValueError(f"{element}: netlist differs from the schematic map")
    if seen_nodes != set((*PORTS, *INTERNAL)):
        raise ValueError("unexpected NV node inventory")
    return board, external


def spice_number(token):
    suffix = {"k": 1e3, "u": 1e-6, "p": 1e-12}
    return float(token[:-1]) * suffix[token[-1]] if token[-1] in suffix else float(token)


def model_card(path, digest):
    lines = path.read_text(encoding="ascii").strip().splitlines()
    if (not lines or not re.match(r"\.model\s+2n3904\s+npn\(", lines[0], re.I)
            or any(not line.lstrip().startswith("+") for line in lines[1:])):
        raise ValueError("stage only the 2N3904 .model declaration and its continuation lines")
    actual = hashlib.sha256(" ".join(" ".join(lines).split()).encode("ascii")).hexdigest()
    if actual != digest:
        raise ValueError(f"2N3904 model digest {actual} differs from pinned {digest}")
    return "\n".join(lines) + "\n"


def bench_lines(config, external, gain, revision):
    bench = config["bench"]
    overrides = " ".join(f"{key}={value}" for key, value in config["capacitor_cases"][revision].items())
    lines = [
        f"XNV U P S T N 0 NV {overrides}".rstrip(),
        f"Vrail N 0 {bench['supply_v']}",
        f"Rsource G U {bench['source_ohm']}",
        f"Rload P 0 {bench['load_ohm']}",
    ]
    shunt = config["gain_cases"][gain]
    selected = [config["external_feedback_ohm"]]
    if shunt is not None:
        selected.append(shunt)
    for value in selected:
        row, = (row for row in external if spice_number(row["baseline_spice_value"]) == value)
        node_a, node_b = (row[f"node_{index}"] for index in (1, 2))
        lines.append(f"{row['element']} {node_a} {0 if node_b == 'V' else node_b} {value}")
    return lines


def voltage(node):
    if node == "v":
        return "0*v(n)"
    return f"v(xnv.{node})" if node in INTERNAL else f"v({node})"


def deck_start(config, external, gain, revision, solver_name, generator, *, omit=()):
    solver = config["solver_cases"][solver_name]
    bench = config["bench"]
    return [
        "BA283/AV NV exploratory fixture",
        ".include ../model.lib",
        ".include ../nv.cir",
        *(line for line in bench_lines(config, external, gain, revision)
          if line.split()[0] not in omit),
        generator,
        f".temp {bench['temperature_c']}",
        f".options tnom={bench['nominal_temperature_c']} method=trap maxord=2 gmin=1e-12 itl1=100 itl4=50",
        ".options " + " ".join(f"{key}={solver[key]}" for key in ("reltol", "vntol", "abstol")),
        ".control",
        "set wr_singlescale",
        "set wr_vecnames",
        "set numdgt=16",
    ]


def ac_command(ac):
    return f"ac dec {ac['points_per_decade']} {ac['start_hz']} {ac['stop_hz']}"


def complex_columns(names):
    return [f"{name}_{part}" for name in names for part in ("real", "imag")]


def complex_export(path, expressions):
    lines = []
    for name, expr in expressions.items():
        lines += [f"let vec_{name} = {expr}", f"let {name}_real = real(vec_{name})",
                  f"let {name}_imag = imag(vec_{name})"]
    return [*lines, f"wrdata {path} " + " ".join(complex_columns(expressions))]


def finish_deck(lines):
    return "\n".join([*lines, "quit", ".endc", ".end", ""])


def deck(config, external, case):
    gain, revision, solver_name, stimulus = case
    solver = config["solver_cases"][solver_name]
    bench, sine, ac = (config[key] for key in ("bench", "sine", "ac"))
    freq = sine["frequency_hz"]
    amplitude = sine["amplitude_v_peak"] * (0.5 if stimulus == "half" else 1)
    duration = sine["duration_s"]
    generator = f"Vgen G 0 DC 0 AC 1 SIN(0 {amplitude} {freq})"
    if stimulus == "overload":
        burst = config["overload"]
        duration = burst["duration_s"]
        high = burst["amplitude_v_peak"]
        generator = (f"Bgen G 0 V=sin(2*pi*{freq}*time)*pwl(time, 0, {amplitude}, "
                     f"{burst['ramp_up_start_s']}, {amplitude}, {burst['ramp_up_end_s']}, {high}, "
                     f"{burst['ramp_down_start_s']}, {high}, {burst['ramp_down_end_s']}, {amplitude}, "
                     f"{duration}, {amplitude})")
    dc_currents = {f"{q}_{t}_a": f"@q.xnv.{q}[i{t}]" for q in Q for t in TERMINALS}
    lines = deck_start(config, external, gain, revision, solver_name, generator)
    voltages = {f"{node}_v": voltage(node) for node in NODES}
    if stimulus in ("sine", "ac"):
        values = voltages | {"supply_a": "-i(vrail)", "generator_a": "-i(vgen)"} | dc_currents
        lines += [
            "save all " + " ".join(dc_currents.values()),
            "op",
            "showmod q.xnv.qtr4",
            "echo DC_STATS",
            "rusage everything",
            *(f"let {name} = {expr}" for name, expr in values.items()),
            "wrdata dc.dat " + " ".join(values),
            ac_command(ac),
            "echo AC_STATS",
            "rusage everything",
        ]
        expressions = {
            "p_g": "v(p)/v(g)",
            "p_u": "v(p)/v(u)",
            "t_e4": "v(t)/v(xnv.e4)",
            "u_in_a": (f"(v(g)-v(u))/{bench['source_ohm']}"
                       f"+(v(s)-v(u))/{config['external_feedback_ohm']}"),
        }
        lines.extend(complex_export("ac.dat", expressions))
    if stimulus != "ac":
        lines += [
            f"tran {sine['export_step_s']} {duration} 0 {solver['max_step_s']}",
            "echo TRAN_STATS",
            "rusage everything",
            "linearize " + " ".join(expr for node, expr in voltages.items() if node != "v_v"),
            *(f"let {name} = {expr}" for name, expr in voltages.items()),
            "wrdata transient.dat " + " ".join(voltages),
        ]
    return finish_deck(lines)


def read_table(path, columns, grid=None):
    with path.open(encoding="ascii") as stream:
        header = stream.readline().split()
        if header[1:] != columns or (grid is not None and header[0] != grid[0]):
            raise ValueError(f"{path}: unexpected columns {header}")
        values = []
        for number, line in enumerate(stream, 2):
            row = tuple(map(float, line.split()))
            if len(row) != len(header) or not all(map(math.isfinite, row)):
                raise ValueError(f"{path}:{number}: malformed or non-finite row")
            values.append(row)
    if grid is None:
        if len(values) != 1:
            raise ValueError(f"{path}: expected one DC row")
    else:
        _, expected = grid
        if len(values) != len(expected) or not all(
                math.isclose(row[0], x, rel_tol=1e-10, abs_tol=1e-12)
                for row, x in zip(values, expected)):
            raise ValueError(f"{path}: missing or unexpected scale points")
    return values


def dc_summary(values, config, board, gain):
    bench = config["bench"]
    voltages = {node: values[f"{node}_v"] for node in NODES}
    residual = dict.fromkeys(NODES, 0.0)
    resistor_currents = {}

    def resistor(name, node_a, node_b, ohms):
        current = (voltages[node_a] - voltages[node_b]) / ohms
        resistor_currents[name] = current
        residual[node_a] += current
        residual[node_b] -= current

    devices, capacitors = {}, {}
    residual["n"] -= values["supply_a"]
    residual["g"] -= values["generator_a"]
    residual["v"] += values["supply_a"] + values["generator_a"]
    resistor("rsource", "g", "u", bench["source_ohm"])
    resistor("rload", "p", "v", bench["load_ohm"])
    resistor("reh31", "s", "u", config["external_feedback_ohm"])
    shunt = config["gain_cases"][gain]
    if shunt is not None:
        resistor("r_t_external", "t", "v", shunt)

    for row in board:
        element = row["element"].lower()
        a, b = (row[f"node_{i}"].lower() for i in (1, 2))
        if element.startswith("r"):
            resistor(element, a, b, spice_number(row["baseline_spice_value"]))
        elif element in Q:
            c, base, e = a, b, row["node_3"].lower()
            currents = {t: values[f"{element}_{t}_a"] for t in TERMINALS}
            for node, current in zip((c, base, e), currents.values()):
                residual[node] += current
            vbe, vbc, vce = (voltages[base] - voltages[e], voltages[base] - voltages[c],
                             voltages[c] - voltages[e])
            if not (vbe > 0 and vbc < 0 and currents["c"] > 0 and currents["b"] > 0):
                raise ValueError(f"{element}: unexpected quiescent transistor region")
            devices[element] = {"vbe_v": vbe, "vbc_v": vbc, "vce_v": vce, "terminal_a": currents}
        elif row["rating_v"]:
            bias = voltages[a] - voltages[b]
            if not 0 <= bias <= float(row["rating_v"]):
                raise ValueError(f"{element}: unexpected quiescent capacitor stress")
            capacitors[element] = bias
    max_kcl = max(abs(value) for value in residual.values())
    if max_kcl > 2e-7 or any(abs(voltages[node]) > 1e-9 for node in ("u", "s", "p", "t", "v")):
        raise ValueError(f"DC consistency failure: max KCL {max_kcl:.4g} A")
    return {"node_v": voltages, "supply_a": values["supply_a"], "devices": devices,
            "resistor_a": resistor_currents,
            "polarized_capacitor_v": capacitors, "kcl_a": residual, "max_kcl_a": max_kcl}


def transfer(value):
    return {"real": value.real, "imag": value.imag,
            "db": 20 * math.log10(abs(value)), "deg": math.degrees(cmath.phase(value))}


def ac_grid(ac):
    start, stop, density = (ac[key] for key in ("start_hz", "stop_hz", "points_per_decade"))
    count = round(density * math.log10(stop / start)) + 1
    return ("frequency", [start * 10 ** (i / density) for i in range(count)])


def ac_summary(directory, config, gain, revision):
    columns = complex_columns(("p_g", "p_u", "t_e4", "u_in_a"))
    rows = read_table(directory / "ac.dat", columns, ac_grid(config["ac"]))
    shunt = config["gain_cases"][gain]
    resistance = 1 / (1 / 1800 + (0 if shunt is None else 1 / shunt))
    cap = spice_number(config["capacitor_cases"][revision].get("cap17", "400u"))
    shunt_error = 0.0
    with (directory / "ac.csv").open("w", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["frequency_hz", *columns, "p_g_db", "p_g_deg", "p_u_db", "p_u_deg"])
        for hz, gr, gi, ur, ui, tr, ti, ir, ii in rows:
            hg, hu = transfer(complex(gr, gi)), transfer(complex(ur, ui))
            z = 2j * math.pi * hz * cap * resistance
            shunt_error = max(shunt_error, abs(complex(tr, ti) - z / (1 + z)))
            writer.writerow((hz, gr, gi, ur, ui, tr, ti, ir, ii,
                             hg["db"], hg["deg"], hu["db"], hu["deg"]))
    if shunt_error > 1e-8:
        raise ValueError(f"T branch differs from C17/R19/external-shunt equation: {shunt_error}")
    f1 = config["sine"]["frequency_hz"]
    row = min(rows, key=lambda row: abs(row[0] - f1))
    return {"points": len(rows), "frequency_hz": row[0],
            "p_g": transfer(complex(*row[1:3])), "p_u": transfer(complex(*row[3:5])),
            "max_t_e4_complex_error": shunt_error}, rows


def transient_summary(directory, config, stimulus):
    sine, burst = config["sine"], config["overload"]
    step, freq = sine["export_step_s"], sine["frequency_hz"]
    period_points = round(1 / (step * freq))
    window = sine["analysis_cycles"] * period_points
    stop = burst["duration_s"] if stimulus == "overload" else sine["duration_s"]
    grid = [i * step for i in range(round(stop / step) + 1)]
    columns = [f"{node}_v" for node in NODES]
    rows = read_table(directory / "transient.dat", columns, ("time", grid))
    idx = {node: i + 1 for i, node in enumerate(NODES)}
    phase = [cmath.exp(-2j * math.pi * i / period_points) for i in range(period_points)]

    def fundamental(samples, node):
        return 2 * sum(row[idx[node]] * phase[i % period_points]
                       for i, row in enumerate(samples)) / len(samples)

    def max_vbc(samples):
        return {q: max(row[idx[b]] - row[idx[c]] for row in samples)
                for q, b, c in zip(Q, ("b4", "c4_b5", "c5_b6"), ("c4_b5", "c5_b6", "n"))}

    def expected_amplitude(t):
        low = sine["amplitude_v_peak"] * (0.5 if stimulus == "half" else 1)
        if stimulus != "overload" or t <= burst["ramp_up_start_s"] or t >= burst["ramp_down_end_s"]:
            return low
        high = burst["amplitude_v_peak"]
        if t < burst["ramp_up_end_s"]:
            fraction = ((t - burst["ramp_up_start_s"])
                        / (burst["ramp_up_end_s"] - burst["ramp_up_start_s"]))
            return low + fraction * (high - low)
        if t <= burst["ramp_down_start_s"]:
            return high
        fraction = ((burst["ramp_down_end_s"] - t)
                    / (burst["ramp_down_end_s"] - burst["ramp_down_start_s"]))
        return low + fraction * (high - low)

    max_stimulus_error = 0.0
    corners = [burst[key] for key in ("ramp_up_start_s", "ramp_up_end_s",
                                      "ramp_down_start_s", "ramp_down_end_s")]
    for row in rows:
        t = row[0]
        amplitude = expected_amplitude(t)
        expected = amplitude * math.sin(2 * math.pi * freq * t)
        error = abs(row[idx["g"]] - expected)
        # Linearized samples can bridge the derivative changes at a ramp boundary.
        near_corner = stimulus == "overload" and any(abs(t - corner) <= step for corner in corners)
        floor = 5e-6 if near_corner else 1e-7
        if error > floor + 0.001 * amplitude:
            raise ValueError(f"{directory}: generator differs from specified stimulus at {t:.9g} s")
        max_stimulus_error = max(max_stimulus_error, error)

    if stimulus != "overload":
        last = rows[-window-1:-1]
        previous = rows[-2*window-1:-window-1]
        hg = fundamental(last, "p") / fundamental(last, "g")
        hu = fundamental(last, "p") / fundamental(last, "u")
        prior_hg = fundamental(previous, "p") / fundamental(previous, "g")
        return {"points": len(rows), "p_g": transfer(hg), "p_u": transfer(hu),
                "p_peak_v": max(abs(row[idx["p"]]) for row in last),
                "max_vbc_v": max_vbc(rows), "max_stimulus_error_v": max_stimulus_error,
                "p_g_window_change_v_per_v": abs(hg - prior_hg)}

    lo = round(burst["ramp_up_start_s"] / step)
    hi_start = round(burst["ramp_up_end_s"] / step)
    hi_end = round(burst["ramp_down_start_s"] / step)
    down = round(burst["ramp_down_end_s"] / step)
    pre = rows[lo-window:lo]
    high = rows[hi_end-window:hi_end]
    baseline = abs(fundamental(pre, "p"))
    ratio = (abs(fundamental(high, "p")) / abs(fundamental(high, "g"))) / (
        baseline / abs(fundamental(pre, "g")))
    recovery = None
    consecutive = 0
    for start in range(down, len(rows) - period_points, period_points):
        amplitude = abs(fundamental(rows[start:start + period_points], "p"))
        consecutive = consecutive + 1 if abs(20 * math.log10(amplitude / baseline)) <= 0.1 else 0
        if consecutive == 5:
            recovery = (start - 4 * period_points - down) * step
            break
    plateau = rows[hi_start:hi_end]
    return {"points": len(rows), "relative_gain_db": 20 * math.log10(ratio),
            "plateau_min_p_v": min(row[idx["p"]] for row in plateau),
            "plateau_max_p_v": max(row[idx["p"]] for row in plateau),
            "plateau_max_vbc_v": max_vbc(plateau),
            "max_stimulus_error_v": max_stimulus_error,
            "last_cycle_gain_delta_db": 20 * math.log10(
                abs(fundamental(rows[-period_points-1:-1], "p")) / baseline),
            "recovery_s": recovery}


def solver_stats(log):
    fields = ("Total iterations", "Circuit Equations", "Circuit original non-zeroes",
              "Circuit fill-in non-zeroes", "Transient iterations", "Accepted timepoints",
              "Rejected timepoints", "Total analysis time (seconds)", "Transient analysis time")
    records = {}
    chunks = re.split(r"^(DC|AC|TRAN)_STATS\s*$", log, flags=re.MULTILINE)
    for label, block in zip(chunks[1::2], chunks[2::2]):
        records[label.lower()] = {
            field: float(match[1]) for field in fields
            if (match := re.search(rf"^{re.escape(field)}\s*=\s*([0-9.]+)", block, re.MULTILINE))
        }
    return records


def execute_deck(directory, netlist, command, env):
    directory.mkdir()
    (directory / "run.cir").write_text(netlist, encoding="ascii")
    started = time.monotonic()
    with (directory / "process.log").open("w") as stream:
        result = subprocess.run(command, cwd=directory, env=env, stdin=subprocess.DEVNULL,
                                stdout=stream, stderr=subprocess.STDOUT, timeout=90)
    log = (directory / "ngspice.log").read_text()
    if result.returncode or re.search(
            r"error:|warning:|singular matrix|failed|timestep too small|aborted|no convergence",
            log + (directory / "process.log").read_text(), re.IGNORECASE):
        raise ValueError(f"{directory}: ngspice exit {result.returncode} or failure diagnostic; see logs")
    return {"wall_s": time.monotonic() - started, "solver": solver_stats(log)}


def simulate(output, command, config, board, external, case, env):
    directory = output / "-".join(case)
    summary = execute_deck(directory, deck(config, external, case), command, env)
    gain, revision, _, stimulus = case
    ac_rows = None
    if stimulus in ("ac", "sine"):
        columns = [f"{node}_v" for node in NODES] + ["supply_a", "generator_a"] + [
            f"{q}_{t}_a" for q in Q for t in TERMINALS]
        row, = read_table(directory / "dc.dat", columns)
        summary["dc"] = dc_summary(dict(zip(columns, row[1:])), config, board, gain)
        summary["ac"], ac_rows = ac_summary(directory, config, gain, revision)
    if stimulus != "ac":
        summary["transient"] = transient_summary(directory, config, stimulus)
    write_json(directory / "summary.json", summary)
    print(f"{directory.name}: complete", flush=True)
    return summary, ac_rows


def comparisons(results, config):
    result = {}
    reference_dc = results["open", "through-d", "nominal", "sine"][0]["dc"]["node_v"]
    for gain in config["gain_cases"]:
        base, ac = results[gain, "through-d", "nominal", "sine"]
        refined, refined_ac = results[gain, "through-d", "refined", "sine"]
        half, _ = results[gain, "through-d", "refined", "half"]
        dc_diff = max(abs(v - reference_dc[node]) for node, v in base["dc"]["node_v"].items())
        if dc_diff > 1e-8:
            raise ValueError(f"{gain}: DC changed with an isolated T shunt")
        comparison = {
            "dc_shunt_max_v": dc_diff,
            "refinement_dc_max_v": max(abs(v - refined["dc"]["node_v"][node])
                                       for node, v in base["dc"]["node_v"].items()),
            "refinement_ac_max_p_g_complex_v_per_v": max(
                abs(complex(*a[1:3]) - complex(*b[1:3])) for a, b in zip(ac, refined_ac)),
            "refinement_transient_gain_delta_db": refined["transient"]["p_g"]["db"] - base["transient"]["p_g"]["db"],
            "refinement_transient_phase_delta_deg": refined["transient"]["p_g"]["deg"] - base["transient"]["p_g"]["deg"],
            "refined_half_minus_full_db": half["transient"]["p_g"]["db"] - refined["transient"]["p_g"]["db"],
            "refined_half_minus_full_deg": half["transient"]["p_g"]["deg"] - refined["transient"]["p_g"]["deg"],
            "refined_half_minus_ac_db": half["transient"]["p_g"]["db"] - refined["ac"]["p_g"]["db"],
            "refined_half_minus_ac_deg": half["transient"]["p_g"]["deg"] - refined["ac"]["p_g"]["deg"],
        }
        # Qualify the low-level result before exposing the overload experiment.
        for sample in (base, refined, half):
            if max(sample["transient"]["max_vbc_v"].values()) >= 0:
                raise ValueError(f"{gain}: forward BC bias during the low-level transient")
        if (abs(comparison["refined_half_minus_ac_db"]) > 0.01
                or abs(comparison["refined_half_minus_ac_deg"]) > 0.02):
            raise ValueError(f"{gain}: low-level transient disagrees with AC: {comparison}")
        result[gain] = comparison
    return result


def compare_exports(output, previous):
    current_paths = sorted(path.relative_to(output) for path in output.glob("*/*.dat"))
    if current_paths != sorted(path.relative_to(previous) for path in previous.glob("*/*.dat")):
        raise ValueError("repeat runs have different export sets")
    worst, count = 0.0, 0
    for path in current_paths:
        with (output / path).open() as left, (previous / path).open() as right:
            if left.readline().split() != right.readline().split():
                raise ValueError(f"{path}: repeat runs have different columns")
            for line, (a, b) in enumerate(zip(left, right, strict=True), 2):
                for x, y in zip(map(float, a.split()), map(float, b.split()), strict=True):
                    if not math.isclose(x, y, rel_tol=1e-9, abs_tol=1e-11):
                        raise ValueError(f"{path}:{line}: repeat differs: {x} vs {y}")
                    worst = max(worst, abs(x - y))
                    count += 1
    write_json(output / "repeatability.json", {"tables": len(current_paths), "cells": count,
                                               "max_absolute_difference": worst})


def prepare_run(output, model_path, config):
    if output.is_relative_to(SOURCE.parents[2]):
        raise ValueError("--out must be outside the repository")
    model = model_card(model_path, config["model_normalized_sha256"])
    executable = shutil.which("ngspice")
    if executable is None:
        raise ValueError("ngspice executable not found on PATH")
    env = os.environ | {"LC_ALL": "C", "SPICE_SCRIPTS": str(output), "OMP_NUM_THREADS": "1"}
    version = subprocess.check_output([executable, "--version"], env=env, text=True)
    output.mkdir()
    (output / "model.lib").write_text(model, encoding="ascii")
    shutil.copyfile(SOURCE / "nv.cir", output / "nv.cir")
    shutil.copyfile(SOURCE / "traceability.csv", output / "traceability.csv")
    command = [executable, "-n", "-b", "-o", "ngspice.log", "run.cir"]
    write_json(output / "manifest.json", {"command": command, "version": version,
                                          "fixture": config})
    return command, env


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--model", required=True, type=Path, help="locally staged pinned .model card")
    parser.add_argument("--out", required=True, type=Path, help="new directory outside the source tree")
    parser.add_argument("--compare", type=Path, help="previous run directory for numeric comparison")
    args = parser.parse_args()
    output = args.out.resolve()
    try:
        config = json.loads((SOURCE / "fixture.json").read_text())
        board, external = audit_board()
        command, env = prepare_run(output, args.model, config)
        cases = [(gain, "through-d", solver, "sine")
                 for gain in config["gain_cases"] for solver in config["solver_cases"]]
        cases += [(gain, "through-d", "refined", "half") for gain in config["gain_cases"]]
        cases += [("120ohm", revision, "refined", "ac")
                  for revision in config["capacitor_cases"] if revision != "through-d"]
        results = {case: simulate(output, command, config, board, external, case, env) for case in cases}
        low_level = comparisons(results, config)
        write_json(output / "comparisons.json", low_level)
        burst = (config["overload"]["gain_case"], "through-d", "refined", "overload")
        overload, _ = simulate(output, command, config, board, external, burst, env)
        write_json(output / "reference.json", {
            "refined_dc": results["open", "through-d", "refined", "sine"][0]["dc"],
            "refined_ac_1khz": {gain: results[gain, "through-d", "refined", "sine"][0]["ac"]
                                for gain in config["gain_cases"]},
            "comparisons": low_level,
            "overload": overload["transient"],
        })
        if args.compare:
            compare_exports(output, args.compare.resolve())
    except (OSError, ValueError, KeyError, ArithmeticError, subprocess.SubprocessError) as error:
        print(f"NV reference failed: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
