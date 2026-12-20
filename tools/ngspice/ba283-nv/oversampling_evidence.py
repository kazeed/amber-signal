#!/usr/bin/env python3
"""Measure B3 host renders against a bandwidth-matched continuous NV reference."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import importlib.util
import json
from pathlib import Path
import subprocess

import numpy as np

import run as nv
from newton_convergence import burst

BENCH_TOOLS = nv.SOURCE.parent.parent / "benchmark"
DESIGN_SPEC = importlib.util.spec_from_file_location("design", BENCH_TOOLS / "design_nv_halfband.py")
DESIGN = importlib.util.module_from_spec(DESIGN_SPEC)
DESIGN_SPEC.loader.exec_module(DESIGN)

TONES = {
    "sine": ((1000, 0.0001),), "high_sine": ((18000, 0.0001),),
    "moderate": ((1000, 0.05),), "saturation": ((1000, 0.5),),
    "stress": ((7000, 0.3),), "multitone": tuple((f, 0.2 / 3) for f in (3000, 9000, 17000)),
}
REFERENCE_RATE = 1_000_000
STOP = 0.4
WINDOW_START, WINDOW_END = 0.25, 0.35
LATENCY = 31


def response(frequency, host_rate):
    taps = np.asarray(DESIGN.even_taps())
    distance = np.arange(31, 0, -2)
    return 0.5 + 2 * np.cos(np.multiply.outer(
        np.atleast_1d(frequency) * np.pi / host_rate, distance
    )) @ taps


def filter_summary(rate):
    hz = np.linspace(0, rate, 262145)
    h = np.abs(response(hz, rate))
    mag_db = 20 * np.log10(np.maximum(h, 1e-300))
    passing = mag_db[hz <= 18000]
    return {"delay_host_frames": LATENCY, "delay_ms": 1000 * LATENCY / rate,
            "passband_db": [float(np.min(passing)), float(np.max(passing))],
            "stopband_peak_db_from_host_minus_18k": float(np.max(mag_db[hz >= rate - 18000])),
            "single_stage_nyquist_db": float(mag_db[len(hz) // 2])}


def spectrum(signal, rate):
    start, stop = (round(t * rate) for t in (WINDOW_START, WINDOW_END))
    return np.fft.rfft(signal[start:stop]) * (2 / (stop - start))


def db(x):
    return float(20 * np.log10(max(abs(x), 1e-300)))


def phase(x):
    return float(np.angle(x, deg=True))


def load_columns(path, names, delimiter):
    with path.open() as stream:
        keys = stream.readline().strip().split(delimiter)
        data = np.loadtxt(stream, delimiter=delimiter, usecols=tuple(keys.index(k) for k in names))
    if not np.all(np.isfinite(data)):
        raise ValueError(f"{path}: nonfinite waveform")
    return dict(zip(names, data.T, strict=True))


def benchmark_render(benchmark, out, rate, signal, path):
    options = ["--rate", str(rate), "--repeats", "1", "--search", "balanced", "--signal", signal]
    if signal in TONES:
        # Use a common coherent window after 250 ms of startup.
        options += ["--seconds", str(STOP)]
    if path == "2x":
        options += ["--oversampled"]
    waveform = out / f"{rate}-{signal}-{path}.csv"
    reports = subprocess.check_output([benchmark, *options, "--dump", waveform], text=True)
    (out / f"{rate}-{signal}-{path}.jsonl").write_text(reports)
    _, trace, *_ = map(json.loads, reports.splitlines())
    data = load_columns(waveform, ("g", "p"), ",")
    latency = LATENCY if path == "2x" else 0
    g, p = data["g"], data["p"][latency:]
    result = {"failed_samples": trace["numerics"]["failed_samples"], "valid": trace["render_status"] == "converged"}
    return g[:len(p)], p, result


def continuous_reference(out, command, env, config, external, rate, signal, solver):
    # The reference reconstructs the measured host tones with the same baseband
    # amplitude and interpolation delay. FIR images are below the measured stopband.
    delay = LATENCY / (2 * rate)
    source = "+".join(f"{voltage * response(frequency, rate)[0]:.17g}"
                      f"*sin(2*pi*{frequency}*uramp(time-{delay:.17g}))"
                      for frequency, voltage in TONES[signal])
    lines = nv.deck_start(config, external, "120ohm", "through-d", solver, "Bgen G 0 V=" + source)
    max_step = config["solver_cases"][solver]["max_step_s"]
    lines += [f"tran {1/REFERENCE_RATE} {STOP} 0 {max_step}", "echo TRAN_STATS",
              "rusage everything", "linearize v(g) v(p)", "wrdata trace.dat v(g) v(p)"]
    directory = out / f"{rate}-{signal}-{solver}"
    summary = nv.execute_deck(directory, nv.finish_deck(lines), command, env)
    data = load_columns(directory / "trace.dat", ("time", "v(g)", "v(p)"), None)
    if len(data["time"]) != round(REFERENCE_RATE * STOP) + 1:
        raise ValueError(f"{directory}: unexpected export grid")
    hz = np.fft.rfftfreq(round(REFERENCE_RATE * (WINDOW_END - WINDOW_START)), 1 / REFERENCE_RATE)
    correction = np.exp(2j * np.pi * hz * delay)
    p = spectrum(data["v(p)"], REFERENCE_RATE) * correction
    g = spectrum(data["v(g)"], REFERENCE_RATE) * correction
    # ngspice linearize interpolates the adaptive solution. For a smooth
    # source interval of width h, linear interpolation errs by at most
    # h² max|G''|/8. The 2/N Fourier normalization at most doubles that bound.
    source_export_limit = max_step**2 / 4 * sum(
        voltage * abs(response(frequency, rate)[0]) * (2 * np.pi * frequency)**2
        for frequency, voltage in TONES[signal]
    )
    errors, transfer = {}, {}
    for frequency, voltage in TONES[signal]:
        index = round(frequency * (WINDOW_END - WINDOW_START))
        expected = voltage * response(frequency, rate)[0]
        error = abs(abs(g[index]) - expected)
        if error > source_export_limit:
            raise ValueError(f"{directory}: reconstructed drive mismatch at {frequency} Hz: {error:g} V")
        errors[str(frequency)] = float(error)
        transfer[str(frequency)] = [db(p[index] / g[index]), phase(p[index] / g[index])]
    return p, summary["solver"]["tran"] | {"tone_pg_db_deg": transfer, "source_export_error_v": errors,
                                          "source_export_bound_v": float(source_export_limit)}


def spectral_scores(g, p, rate, signal, path, reference):
    hz = np.fft.rfftfreq(round(WINDOW_END * rate) - round(WINDOW_START * rate), 1 / rate)
    frequency_bins = np.rint(hz).astype(int)
    audible = (frequency_bins >= 20) & (frequency_bins <= 18000)
    p_spectrum = spectrum(p, rate)
    g_spectrum = spectrum(g, rate)
    matched_reference = reference[:len(hz)].copy()
    if path == "2x":
        matched_reference[audible] *= response(hz[audible], rate)
    drives = [round(frequency * (WINDOW_END - WINDOW_START)) for frequency, _ in TONES[signal]]
    fundamental = max(abs(p_spectrum[index]) for index in drives)
    residual = p_spectrum[audible] - matched_reference[audible]
    grid = signal in ("stress", "saturation", "moderate", "multitone")
    result = {
        "tone_pg_db_deg": [[db(p_spectrum[i] / g_spectrum[i]), phase(p_spectrum[i] / g_spectrum[i])]
                           for i in drives],
        "band_residual_dbc_vs_spice": db(np.linalg.norm(residual) /
                                       max(abs(matched_reference[i]) for i in drives)),
    }
    if grid:
        fundamental_grid = {"stress": 7000, "multitone": 1000}.get(signal, 1000)
        non_harmonic = audible & (frequency_bins % fundamental_grid != 0)
        result["off_grid_dbc"] = db(np.linalg.norm(p_spectrum[non_harmonic]) / fundamental)
        legal = (hz >= 2 * fundamental_grid) & (hz <= 18000) & ~non_harmonic
        if signal != "multitone":
            result["in_band_harmonic_dbc"] = {str(round(hz[i])): db(p_spectrum[i] / fundamental)
                                              for i in np.flatnonzero(legal)}
    if signal == "stress":
        bins = (4900, 9100, 2800, 11200) if rate == 44100 else (1000, 13000, 2000, 12000)
        result["fold_bins_dbc"] = {}
        for frequency in bins:
            i = round(frequency * (WINDOW_END - WINDOW_START))
            result["fold_bins_dbc"][str(frequency)] = {
                "render": db(p_spectrum[i] / fundamental),
                "spice": db(matched_reference[i] / abs(matched_reference[drives[0]])),
            }
    return result


def case_result(benchmark, out, spice_dir, command, env, config, external, rate, signal):
    result = {"host_rate_hz": rate, "signal": signal}
    reference = None
    if signal in TONES:
        reference, result["spice_solver"] = continuous_reference(
            spice_dir, command, env, config, external, rate, signal, "b3-fine")
        if rate == 48000 and signal in ("stress", "multitone"):
            finer, result["spice_refined_solver"] = continuous_reference(
                spice_dir, command, env, config, external, rate, signal, "b3-half-step")
            limit = round(18000 * (WINDOW_END - WINDOW_START)) + 1
            base = max(abs(finer[round(freq * (WINDOW_END - WINDOW_START))]) for freq, _ in TONES[signal])
            result["spice_refinement_band_difference_dbc"] = db(
                np.linalg.norm((reference - finer)[2:limit]) / base)
            reference = finer
    output = {}
    for path in ("native", "2x"):
        g, p, summary = benchmark_render(benchmark, out, rate, signal, path)
        result[path] = summary
        if summary["valid"]:
            t = np.arange(len(p)) / rate
            summary["peak_p_v"] = [float(np.min(p)), float(np.max(p))]
            if reference is not None:
                summary.update(spectral_scores(g, p, rate, signal, path, reference))
            if signal in ("burst", "recovery"):
                summary["burst"] = burst({"t": t, "g": g, "u": g, "p": p}, rate)
                # The shared burst metric expects U. This run measures only G and P.
                summary["burst"]["plateau_spectrum"].pop("pu_db_deg")
            output[path] = p
    if len(output) == 2:
        n = len(output["2x"])
        error = output["2x"] - output["native"][:n]
        result["aligned_native_to_2x_p_delta_peak_rms_v"] = [
            float(np.max(abs(error))), float(np.linalg.norm(error) / np.sqrt(n))]
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--benchmark", type=Path, required=True)
    parser.add_argument("--model", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--jobs", type=int, default=1)
    args = parser.parse_args()
    out = args.out.resolve()
    if out.is_relative_to(nv.SOURCE.parents[2]):
        parser.error("--out must be outside the repository")
    out.mkdir()
    config = json.loads((nv.SOURCE / "fixture.json").read_text())
    fine = config["solver_cases"]["refined"] | {"max_step_s": 0.3125e-6}
    config["solver_cases"].update({"b3-fine": fine, "b3-half-step": fine | {"max_step_s": 0.15625e-6}})
    spice_dir = out / "spice"
    command, env = nv.prepare_run(spice_dir, args.model, config)
    _, external = nv.audit_board()
    benchmark = args.benchmark.resolve(strict=True)
    rates = (44100, 48000)
    with ThreadPoolExecutor(max_workers=args.jobs) as executor:
        futures = [executor.submit(case_result, benchmark, out, spice_dir, command, env, config,
                                   external, rate, signal) for rate in rates
                   for signal in (*TONES, "automation", "burst", "recovery")]
        cases = [future.result() for future in futures]
    nv.write_json(out / "spectra.json", {"filter": {r: filter_summary(r) for r in rates}, "cases": cases})


if __name__ == "__main__":
    main()
