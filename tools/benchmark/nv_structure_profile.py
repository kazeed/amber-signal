#!/usr/bin/env python3
"""Collect actual Newton Jacobian timing, fill, and pivot aggregates offline."""
import argparse
import json
import os
from pathlib import Path
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('benchmark', type=Path)
    parser.add_argument('--timing-only', action='store_true')
    args = parser.parse_args()
    cases = []
    for gain in ('open', '330', '120'):
        for method in ('be', 'trap'):
            for signal in ('saturation', 'stress', 'burst', 'recovery'):
                for solver in ('dense', 'exact-zero'):
                    cases.append(['--rate', '96000', '--gain', gain, '--method', method,
                                  '--signal', signal, '--linear', solver, '--repeats', '1'])
    if not args.timing_only:
        for rate in ('44100', '48000', '96000'):
            for solver in ('dense', 'exact-zero'):
                extra = ['--tolerance-scale', '0.1'] if rate == '96000' else []
                cases.append(['--rate', rate, '--signal', 'burst', '--linear', solver,
                              '--repeats', '1', *extra])
    for command in cases:
        env = {**os.environ, 'AMBER_NV_PROFILE': '1'}
        if not args.timing_only:
            env['AMBER_NV_STRUCTURE'] = '1'
        result = subprocess.run([args.benchmark.resolve(), *command], env=env,
                                capture_output=True, text=True, check=True)
        print(json.dumps({'command': command, 'diagnostics': result.stderr.splitlines()}),
              flush=True)


if __name__ == '__main__':
    main()
