#!/usr/bin/env bash
# Produce the same deterministic CSV traces on the two Release builds.
set -euo pipefail

if [[ $# != 2 ]]; then
    echo "usage: $0 BUILD_DIR OUTPUT_DIR" >&2
    exit 2
fi
probe=$1/amber_signal_nv_solver_probe
out=$2
mkdir -p "$out"
"$1/amber_signal_nv_solver_checks" equations > "$out/equations.csv"
"$probe" ac > "$out/ac.csv"
for rate in 44100 48000 88200 96000; do
    "$probe" burst "$rate" 2 trap 0.5 1 10 intact > "$out/burst-$rate.csv"
    for gain in 0 1 2; do
        "$probe" parity "$rate" "$gain" trap 0.00005 1 10 intact > "$out/parity-$rate-$gain.csv"
    done
done
"$probe" burst 96000 2 trap 0.5 0.1 10 intact > "$out/tight.csv"
"$probe" burst 96000 2 be 0.5 1 10 long > "$out/recovery.csv"
