#!/usr/bin/env python3
"""Rotated original/dense/candidate same-machine 2x retest."""
import argparse
import json
from pathlib import Path
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('benchmark', type=Path)
    parser.add_argument('original', type=Path)
    args = parser.parse_args()
    variants = [(args.original.resolve(), 'dense', 'original'),
                (args.benchmark.resolve(), 'dense', 'dense'),
                (args.benchmark.resolve(), 'exact-zero', 'exact-zero')]
    for round_index in range(3):
        for rate in (44100, 48000):
            for signal in ('sine', 'stress'):
                reference = None
                for executable, solver, label in variants[round_index:] + variants[:round_index]:
                    command = [executable, '--oversampled', '--channels', '2', '--rate', str(rate),
                               '--signal', signal, '--repeats', '3', '--linear', solver]
                    env, *rows = map(json.loads, subprocess.check_output(command, text=True).splitlines())
                    if reference is None:
                        reference = rows
                    for a, b in zip(reference, rows):
                        if a['output_digest'] != b['output_digest'] or a.get('numerics') != b.get('numerics'):
                            raise RuntimeError('original replay changed')
                    print(json.dumps(dict(round=round_index, variant=label, environment=env, cases=rows)), flush=True)


if __name__ == '__main__':
    main()
