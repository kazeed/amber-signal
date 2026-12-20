#!/usr/bin/env python3
"""Run the Phase B2 complete-render timing and convergence matrix."""

import argparse
import itertools
import json
import subprocess
from pathlib import Path


def cases():
    axes = itertools.product(
        (44100, 48000, 88200, 96000), ("be", "trap"), ("open", "330", "120"),
        ("sine", "moderate", "saturation", "burst", "recovery", "edge", "automation", "tiny"),
    )
    for rate, method, gain, signal in axes:
        yield ("--rate", rate, "--method", method, "--gain", gain, "--signal", signal)
    for tolerance in (0.5, 0.1, 0.05):
        yield ("--signal", "burst", "--tolerance-scale", tolerance)
    for signal in ("sine", "saturation", "burst", "stress", "subnormal"):
        for rate in (48000, 96000):
            yield ("--rate", rate, "--channels", 2, "--signal", signal)
    for signal in ("burst", "stress", "sustained_failure"):
        yield ("--rate", 48000, "--block", 1, "--signal", signal)
    yield ("--rate", 48000, "--channels", 2, "--signal", "sustained_failure")


def run(benchmark, repeat):
    environment = None
    for case in cases():
        for search in ("weighted", "energy", "balanced"):
            args = [str(benchmark), "--repeats", str(repeat), "--search", search, *map(str, case)]
            run_environment, result = map(json.loads, subprocess.check_output(args, text=True).splitlines())
            run_environment.pop("empty_bracket_p50_ns")
            if environment is None:
                environment = run_environment
                print(json.dumps(environment, separators=(",", ":")), flush=True)
            elif environment != run_environment:
                raise RuntimeError("benchmark environment changed within the matrix")
            print(json.dumps(result, separators=(",", ":")), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("benchmark", type=Path)
    parser.add_argument("--repeats", type=int, default=3)
    args = parser.parse_args()
    run(args.benchmark.resolve(strict=True), args.repeats)


if __name__ == "__main__":
    main()
