#!/usr/bin/env python3
"""AS-13 DC and small-signal proof. Uses the existing optional AS-10 NumPy."""

import argparse
import cmath
import csv
import json
from pathlib import Path

import numpy as np

import nonlinear_probes as device
import run as nv


BOARD = (*nv.PORTS[:4], *nv.INTERNAL)
NODES = (*BOARD, *(f"{q}_{pad}" for q in nv.Q for pad in ("c", "b")))
SIZE = len(NODES)
INDEX = {name: index for index, name in enumerate(NODES)}
U, P = INDEX["u"], INDEX["p"]


def difference(function, x, step, *, fourth_order=False):
    """Columns of a centered numerical Jacobian."""
    offsets = step * np.eye(len(x))
    return np.column_stack([
        ((8 * (function(x + d) - function(x - d))
          - (function(x + 2*d) - function(x - 2*d))) / (12*step)
         if fourth_order else (function(x + d) - function(x - d)) / (2*step))
        for d in offsets
    ])


class Bench:
    def __init__(self, config, model, shunt):
        board, _ = nv.audit_board()
        self.model = model
        fixture = config["bench"]
        self.temp = fixture["temperature_c"] + 273.15
        self.nominal = fixture["nominal_temperature_c"] + 273.15
        self.rail = fixture["supply_v"]
        self.source = fixture["source_ohm"]
        self.resistors = [("u", "g", self.source), ("p", "v", fixture["load_ohm"]),
                          ("u", "s", config["external_feedback_ohm"])]
        if shunt is not None:
            self.resistors.append(("t", "v", shunt))
        self.capacitors = []
        self.devices = []
        self.pads = []
        for row in board:
            name = row["element"].lower()
            a, b = (row[f"node_{k}"].lower() for k in (1, 2))
            if name in nv.Q:
                c, d = f"{name}_c", f"{name}_b"
                e = row["node_3"].lower()
                self.resistors.extend([(a, c, model["rc"]), (b, d, model["rb"]),
                                       (c, "v", 1e12)])
                self.devices.append((c, d, e))
                self.pads.append((a, b))
            else:
                value = nv.spice_number(row["baseline_spice_value"])
                (self.resistors if name.startswith("r") else self.capacitors).append((a, b, value))

        self.g, self.c = np.zeros((SIZE, SIZE)), np.zeros((SIZE, SIZE))
        for branches, matrix, resistive in ((self.resistors, self.g, True),
                                             (self.capacitors, self.c, False)):
            for a, b, value in branches:
                edge = self.edge(a, b)
                matrix += np.outer(edge, edge) * (1/value if resistive else value)

    @staticmethod
    def edge(a, b):
        result = np.zeros(SIZE)
        for node, sign in ((a, 1), (b, -1)):
            if node in INDEX:
                result[INDEX[node]] += sign
        return result

    def current(self, voltage):
        return np.array(device.transistor_dc(self.model, device.K_OVER_Q * self.temp,
                                             self.temp / self.nominal, *voltage))

    def charge(self, voltage):
        return np.array(device.junction_charge(self.model, self.temp, self.nominal, *voltage))

    def residual(self, x, *, charge=False):
        voltage = dict(zip(NODES, x, strict=True)) | {"v": 0, "g": 0, "n": self.rail}
        terms = []
        for a, b, value in self.capacitors if charge else self.resistors:
            amount = (voltage[a] - voltage[b]) * (value if charge else 1/value)
            terms.append(self.edge(a, b) * amount)
        for c, b, e in self.devices:
            junctions = np.array([voltage[b] - voltage[e], voltage[b] - voltage[c]])
            if charge:
                be, bc = self.charge(junctions)
                terms.extend([self.edge(b, e) * be, self.edge(b, c) * bc])
            else:
                ic, ib = self.current(junctions)
                terms.extend([self.edge(c, e) * ic, self.edge(b, e) * ib])
        return np.sum(terms, axis=0), np.sum(np.abs(terms), axis=0)

    def jacobian(self, x, *, charge=False):
        jac = (self.c if charge else self.g).copy()
        for c, b, e in self.devices:
            inputs = np.array([self.edge(b, e), self.edge(b, c)])
            outputs = np.array([self.edge(b, e), self.edge(b, c)]) if charge else np.array([
                self.edge(c, e), self.edge(b, e)])
            local = difference(self.charge if charge else self.current, inputs @ x, 1e-6)
            jac += outputs.T @ local @ inputs
        return jac

    def bias(self, seed, tolerance, damping):
        x = seed.copy()
        for iteration in range(1, 41):
            current, term_sum = self.residual(x)
            update = np.linalg.solve(self.jacobian(x), -current)
            residual = np.max(np.abs(current) / (tolerance * (1e-10 + 1e-7*term_sum)))
            correction = np.max(np.abs(update) / (tolerance * (1e-8 + 1e-7*np.abs(x))))
            if not np.all(np.isfinite([residual, correction])):
                raise ValueError("nonfinite DC iterate")
            if max(residual, correction) <= 1:
                return x, iteration, float(residual)
            x += damping * update
        raise ValueError("DC iteration cap reached")


def ac(g, c, drive, frequency):
    return np.linalg.solve(g + 2j*np.pi*frequency*c, drive)


def error(actual, reference):
    ratio = actual / reference
    return [float(20*np.log10(abs(ratio))), float(np.degrees(cmath.phase(ratio)))]


def transient(g, c, drive, rate, method, sine):
    h = 1/rate
    history = c/h if method == "be" else 2*c/h - g
    matrix = g + c/h if method == "be" else g + 2*c/h
    phi = np.linalg.solve(matrix, history)
    forcing = np.linalg.solve(matrix, drive)
    x = np.zeros(SIZE)
    previous = 0.0
    frequency = sine["frequency_hz"]
    amplitude = sine["amplitude_v_peak"]
    steps = round(sine["duration_s"] * rate)
    start = steps - round(sine["analysis_cycles"] * rate / frequency)
    actual = expected = 0j
    max_residual = 0.0
    for sample in range(1, steps + 1):
        angle = 2*np.pi*frequency*sample/rate
        source = amplitude*np.sin(angle)
        stimulus = source if method == "be" else source + previous
        rhs = history @ x
        rhs += drive*stimulus
        x = phi @ x + forcing*stimulus
        max_residual = max(max_residual, float(np.max(np.abs(matrix @ x - rhs))))
        previous = source
        if start < sample <= steps:
            rotate = cmath.exp(-1j*angle)
            actual += x[P]*rotate
            expected += source*rotate
    row_scaled = matrix / np.max(np.abs(matrix), axis=1)[:, None]
    equilibrated = row_scaled / np.max(np.abs(row_scaled), axis=0)
    condition = [float(np.linalg.cond(a, np.inf)) for a in (matrix, equilibrated)]
    return actual/expected, max_residual, condition


def fixed_grid_error(g, c, drive, rate, method):
    """Compare exact sampled steady-state response to the continuous tangent."""
    errors = []
    for frequency in np.geomspace(40, 18000, 134):
        delay = cmath.exp(-2j*np.pi*frequency/rate)
        derivative = rate*(1 - delay)
        if method == "trap":
            derivative *= 2/(1 + delay)
        sampled = np.linalg.solve(g + derivative*c, drive)
        analog = ac(g, c, drive, frequency)
        errors.append([error(sampled[P], analog[P]), error(sampled[P]/sampled[U], analog[P]/analog[U])])
    return np.max(np.abs(errors), axis=0).tolist()


def impedance(g, c, source, frequency):
    # Clamp U at 1 V AC and remove the source resistance stamp. Keep Rload.
    matrix = g.astype(complex) + 2j*np.pi*frequency*c
    matrix[U, U] -= 1/source
    others = [index for index in range(SIZE) if index != U]
    solution = np.linalg.solve(matrix[np.ix_(others, others)], -matrix[others, U])
    return 1/(matrix[U, U] + matrix[U, others] @ solution)


def termination_probe(g, c, source):
    frequencies = np.geomspace(1, 1e6, 601)
    z = np.array([impedance(g, c, source, freq) for freq in frequencies])
    first = np.flatnonzero(z.real < 0)[0]
    poles = {}
    h = 1/192000
    for resistance in (150, source, 10000, 100000):
        terminated = g.copy()
        terminated[U, U] += 1/resistance - 1/source
        roots = np.linalg.eigvals(np.linalg.solve(terminated + c/h, c/h))
        # Zero eigenvalues of the BE map correspond to algebraic directions.
        finite = (1 - 1/roots[np.abs(roots) > 1e-10])/h
        if len(finite) != 16:
            raise ValueError("unexpected finite mode count")
        poles[str(resistance)] = float(max(finite.real))
    if first == 0 or max(poles.values()) >= 0:
        raise ValueError("unexpected termination behaviour; inspect the fixture")
    return {"first_crossing_bracket_hz": list(frequencies[[first - 1, first]]),
            "min_real_ohm": float(min(z.real)), "max_pole_real_per_s": poles}


def experiment(config, model):
    baseline = json.loads((nv.SOURCE / "reference.json").read_text())
    reference = baseline["refined_dc"]
    rows = list(csv.DictReader((nv.SOURCE / "linear-representative.csv").read_text().splitlines()))
    result = {}
    for gain, shunt in config["gain_cases"].items():
        bench = Bench(config, model, shunt)
        boards = reference["node_v"]
        guess = [boards[n] for n in BOARD]
        for collector, base in bench.pads:
            # Initial intrinsic voltages equal external pads before perturbation.
            guess.extend((boards[collector], boards[base]))
        seed = np.array(guess) + 0.001*np.cos(np.arange(SIZE))
        x, iterations, residual = bench.bias(seed, 1, 1)
        x_tight, tight_iterations, _ = bench.bias(seed, 0.01, 1)
        _, damped_iterations, _ = bench.bias(seed, 1, 0.5)
        dc_error = max(abs(x[i] - boards[n]) for i, n in enumerate(BOARD))
        supply = sum((bench.rail - x[INDEX[b if a == "n" else a]])/r
                     for a, b, r in bench.resistors if "n" in (a, b))
        supply_error = abs(supply - reference["supply_a"])
        g, c = bench.jacobian(x), bench.jacobian(x, charge=True)
        checks = [float(np.max(np.abs(stamped - difference(
            lambda state: bench.residual(state, charge=charge)[0], x, 1e-5,
            fourth_order=True)))) for stamped, charge in ((g, False), (c, True))]
        if dc_error > 1e-4 or supply_error > 1e-7 or checks[0] > 1e-8 or checks[1] > 1e-12:
            raise ValueError(f"{gain}: DC or assembled Jacobian regression")
        drive = np.eye(SIZE)[U]/bench.source
        ac_errors = []
        for row in rows:
            if (row["gain"] != gain or row["revision"] != "through-d"
                    or row["metric"] not in ("p_g", "p_u", "z_in")):
                continue
            frequency = float(row["frequency_hz"])
            v = ac(g, c, drive, frequency)
            if row["metric"] == "z_in":
                actual = impedance(g, c, bench.source, frequency)
            else:
                actual = v[P] if row["metric"] == "p_g" else v[P]/v[U]
            ac_errors.append(abs(actual/complex(float(row["real"]), float(row["imag"])) - 1))
        if len(ac_errors) != 15 or max(ac_errors) > 1e-4:
            raise ValueError(f"{gain}: continuous AC regression")
        sine = config["sine"]
        section = {"iterations": [iterations, tight_iterations, damped_iterations],
                   "scaled_dc_kcl": residual, "dc_error_v": dc_error, "supply_error_a": supply_error,
                   "tight_dc_delta_v": float(np.max(np.abs(x - x_tight))),
                   "jacobian_max_error_s_and_f": checks, "max_ac_relative_error": max(ac_errors),
                   "termination": termination_probe(g, c, bench.source), "sine": {}}
        spice_error = baseline["comparisons"][gain]
        spice_ac = baseline["refined_ac_1khz"][gain]["p_g"]
        spice_sine = 10**((spice_ac["db"] + spice_error["refined_half_minus_ac_db"])/20)
        spice_sine *= cmath.exp(1j*np.deg2rad(spice_ac["deg"] + spice_error["refined_half_minus_ac_deg"]))
        sine = sine | {"amplitude_v_peak": sine["amplitude_v_peak"]/2}
        for rate in (48000, 96000):
            for method in ("be", "trap"):
                transfer, kcl, condition = transient(g, c, drive, rate, method, sine)
                err = error(transfer, spice_sine)
                if kcl > 1e-12 or abs(err[0]) > 0.1 or abs(err[1]) > 1:
                    raise ValueError(f"{gain}: fixed-step sine regression at {rate} Hz ({method})")
                section["sine"][f"{rate}_{method}"] = {
                    "vs_spice_sine_db_deg": err, "max_kcl_a": kcl,
                    "condition_inf_raw_and_equilibrated": condition,
                    "grid_max_p_g_and_p_u_db_deg": fixed_grid_error(g, c, drive, rate, method)}
        result[gain] = section
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--model", type=Path, required=True, help="staged AS-09 model card")
    args = parser.parse_args()
    config = json.loads((nv.SOURCE / "fixture.json").read_text())
    nv.model_card(args.model, config["model_normalized_sha256"])
    print(json.dumps(experiment(config, device.read_model(args.model)), indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
