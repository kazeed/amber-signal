#!/usr/bin/env python3
"""Measure B3 direct and oversampled render paths with matching host stimuli."""

import argparse
import json
from pathlib import Path
import subprocess


def cases():
    signals = ("sine", "high_sine", "moderate", "saturation", "stress",
               "multitone", "automation", "burst", "recovery", "silence")
    for rate in (44100, 48000):
        for channels, search in ((1, "weighted"), (2, "weighted"),
                                 (2, "energy"), (2, "balanced")):
            for signal in signals:
                yield ("--rate", rate, "--channels", channels, "--search", search, "--signal", signal)
        for block in (32, 256, 1024):
            for signal in ("sine", "stress"):
                yield ("--rate", rate, "--channels", 2, "--block", block, "--signal", signal)
    yield ("--rate", 48000, "--channels", 2, "--signal", "burst", "--backtracks", 0)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("benchmark", type=Path)
    parser.add_argument("--repeats", type=int, default=3)
    args = parser.parse_args()
    benchmark = args.benchmark.resolve(strict=True)
    env = None
    for case in cases():
        for extra in ((), ("--oversampled",)):
            command = (benchmark, "--repeats", args.repeats, *case, *extra)
            current, *rows = map(json.loads, subprocess.check_output(list(map(str, command)),
                                                                      text=True).splitlines())
            current.pop("empty_bracket_p50_ns")
            if env is None:
                env = current
                print(json.dumps(env, separators=(",", ":")), flush=True)
            elif env != current:
                raise RuntimeError("benchmark environment changed within the matrix")
            for row in rows:
                print(json.dumps(row, separators=(",", ":")), flush=True)


if __name__ == "__main__":
    main()
