#!/usr/bin/env python3
"""Interleaved same-machine B4 comparison; preserves full benchmark records."""
import argparse
import json
from pathlib import Path
import subprocess


def cases():
    for rate in (44100, 48000):
        for channels in (1, 2):
            for signal in ('sine', 'saturation', 'stress', 'burst', 'recovery', 'automation'):
                yield ['--rate', rate, '--channels', channels, '--signal', signal]
        for block in (32, 256, 1024):
            yield ['--rate', rate, '--channels', 2, '--signal', 'stress', '--block', block]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('benchmark', type=Path)
    parser.add_argument('--repeats', type=int, default=3)
    args = parser.parse_args()
    environment = None
    for index, case in enumerate(cases()):
        for extra in ([], ['--oversampled']):
            pair = []
            order = ('dense', 'exact-zero') if index % 2 == 0 else ('exact-zero', 'dense')
            for method in order:
                command = [args.benchmark.resolve(), '--repeats', args.repeats,
                           '--linear', method, *case, *extra]
                env, *rows = map(json.loads, subprocess.check_output(list(map(str, command)), text=True).splitlines())
                env.pop('empty_bracket_p50_ns')
                if environment is None:
                    environment = env
                    print(json.dumps(env), flush=True)
                if environment != env:
                    raise RuntimeError('environment changed')
                for row in rows:
                    print(json.dumps(row), flush=True)
                pair.append(rows)
            for a, b in zip(*pair):
                if a['output_digest'] != b['output_digest'] or a.get('numerics') != b.get('numerics'):
                    raise RuntimeError('numerical parity changed')


if __name__ == '__main__':
    main()
