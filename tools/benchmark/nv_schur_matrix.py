#!/usr/bin/env python3
"""Matched interleaved B3/B4/B5 real 2x chain comparison with waveform bounds."""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile


def cases():
    for rate in (44100, 48000):
        for channels in (1, 2):
            for signal in ('sine', 'saturation', 'stress', 'burst', 'recovery', 'automation'):
                yield ['--rate', rate, '--channels', channels, '--signal', signal]
        for block in (1, 32, 256, 1024):
            yield ['--rate', rate, '--channels', 2, '--signal', 'stress', '--block', block]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('benchmark', type=Path)
    parser.add_argument('b3', type=Path)
    parser.add_argument('b4', type=Path)
    parser.add_argument('--repeats', type=int, default=3)
    parser.add_argument('--retest', action='store_true')
    parser.add_argument('--focused', action='store_true', help='pair B4 exact-zero with Schur')
    args = parser.parse_args()
    variants = [(args.b3, 'dense', 'b3'), (args.b4, 'dense', 'b4-dense'),
                (args.b4, 'exact-zero', 'b4-zero'), (args.benchmark, 'dense', 'b5-dense'),
                (args.benchmark, 'schur', 'schur')]
    if args.focused:
        variants = [variants[2], variants[4]]
    configs = list(cases())
    if args.retest:
        configs = [['--rate', rate, '--channels', 2, '--signal', signal]
                   for rate in (44100, 48000) for signal in ('sine', 'stress')]
    for round_index in range(3 if args.retest else 1):
        for case_index, config in enumerate(configs):
            shift = (round_index + case_index) % len(variants)
            outputs = {}
            with tempfile.TemporaryDirectory(prefix='as18-b5-') as tmp:
                for executable, solver, label in variants[shift:] + variants[:shift]:
                    dump = Path(tmp) / (label + '.csv')
                    command = [executable.resolve(), '--oversampled', '--linear', solver,
                               '--repeats', args.repeats, '--dump', dump, *config]
                    env, *rows = map(json.loads, subprocess.check_output(list(map(str, command)), text=True).splitlines())
                    if rows[0]['linear'] != solver:
                        raise RuntimeError('linear selector mismatch')
                    print(json.dumps(dict(type='measurement', round=round_index, variant=label,
                                          environment=env, cases=rows)), flush=True)
                    outputs[label] = (dump.read_bytes(), rows)
                reference_variant = 'b4-zero' if args.focused else 'b4-dense'
                reference, reference_rows = outputs[reference_variant]
                for label in ('b3', 'b4-zero', 'b5-dense'):
                    if label not in outputs:
                        continue
                    data, records = outputs[label]
                    if data != reference or records[0]['numerics'] != reference_rows[0]['numerics']:
                        raise RuntimeError('baseline numerical regression: ' + label)
                candidate, candidate_rows = outputs['schur']
                a = list(csv.DictReader(reference.decode().splitlines()))
                b = list(csv.DictReader(candidate.decode().splitlines()))
                if len(a) != len(b):
                    raise RuntimeError('waveform length changed')
                maximum = {key: max(abs(float(x[key])-float(y[key])) for x,y in zip(a,b)) for key in a[0]}
                print(json.dumps(dict(type='comparison', config=config, round=round_index,
                                      reference_variant=reference_variant,
                                      reference_sha256=hashlib.sha256(reference).hexdigest(),
                                      candidate_sha256=hashlib.sha256(candidate).hexdigest(),
                                      frames=len(a), max_difference=maximum,
                                      reference_failed=reference_rows[0]['numerics']['failed_samples'],
                                      candidate_failed=candidate_rows[0]['numerics']['failed_samples'],
                                      failure_histories_equal=reference_rows[0]['numerics']['first_failures']==candidate_rows[0]['numerics']['first_failures'])), flush=True)


if __name__ == '__main__':
    main()
