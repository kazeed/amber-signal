#!/usr/bin/env python3
"""Generate the first 16 even-phase coefficients of the research FIR."""

from math import fsum, pi, sin, sqrt


def i0(x):
    term = 1.0
    terms = [term]
    for k in range(1, 41):
        term *= (x / (2 * k)) ** 2
        terms.append(term)
    return fsum(terms)


def even_taps():
    radius = 31
    beta = 8.6
    half = [
        sin(pi * d / 2) / (pi * d) * i0(beta * sqrt(1 - (d / radius) ** 2)) / i0(beta)
        for d in range(-radius, 0, 2)
    ]
    return [t * (0.25 / fsum(half)) for t in half]


if __name__ == "__main__":
    for tap in even_taps():
        print(f"    {tap:.17g},")
