#!/usr/bin/env python3
"""Study raw versus equilibrated pivot orders at DC and overloaded probe points."""
import argparse
import json
from pathlib import Path
import subprocess


def eliminate(matrix, scale):
    a = [row[:] for row in matrix]
    if scale:
        a = [[x / max(map(abs, row)) for x in row] for row in a]
        columns = [max(abs(row[c]) for row in a) for c in range(18)]
        a = [[x / columns[c] for c, x in enumerate(row)] for row in a]
    initial = sum(x != 0 for row in a for x in row)
    near = sum(0 < abs(x) < 1e-12 for row in a for x in row)
    order, minimum = [], float('inf')
    zero_rows = updates = 0
    for k in range(18):
        pivot = max(range(k, 18), key=lambda r: abs(a[r][k]))
        order.append(pivot)
        a[k], a[pivot] = a[pivot], a[k]
        diagonal = a[k][k]
        minimum = min(minimum, abs(diagonal))
        if diagonal == 0:
            raise RuntimeError('singular probe')
        for r in range(k + 1, 18):
            factor = a[r][k] / diagonal
            zero_rows += a[r][k] == 0
            updates += (18 - k - 1) if a[r][k] != 0 else 0
            for c in range(k + 1, 18):
                a[r][c] -= factor * a[k][c]
    return dict(pivots=order, min_pivot=minimum, input_nnz=initial,
                input_small_nonzero=near, workspace_nnz=sum(x != 0 for row in a for x in row),
                zero_rows=zero_rows, candidate_updates=updates, dense_updates=1785)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('checks', type=Path)
    args = parser.parse_args()
    rows = subprocess.check_output([args.checks.resolve(), 'equations'], text=True).splitlines()
    conductance = [[float(x) for x in r.split(',')[1:]] for r in rows if r.startswith('G,')]
    capacitance = [[float(x) for x in r.split(',')[1:]] for r in rows if r.startswith('C,')]
    result = []
    for case in range(6):
        g, c = conductance[18*case:18*(case+1)], capacitance[18*case:18*(case+1)]
        for rate in (44100, 48000, 88200, 96000):
            for method, multiplier in (('be', 1), ('trap', 2)):
                matrix = [[g[r][k] + multiplier*rate*c[r][k] for k in range(18)] for r in range(18)]
                result.append(dict(gain=case//2, point=('bias', 'overload')[case%2],
                                   rate=rate, method=method, raw=eliminate(matrix, False),
                                   scaled=eliminate(matrix, True)))
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
