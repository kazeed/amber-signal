#!/usr/bin/env python3
"""Render AS-10 audible-band figures from the generated audible.csv."""

import argparse
from collections import defaultdict
import csv
import io
import math
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.ticker import FixedLocator, NullFormatter

GAINS = {
    "open": ("Open", "#236493", "-"),
    "330ohm": ("330 Ω", "#af4924", "--"),
    "120ohm": ("120 Ω", "#267954", "-."),
}
METRICS = ("p_g", "p_u", "z_in", "z_out")
COLUMNS = ["frequency_hz", "real", "imag", "magnitude", "magnitude_db",
           "absolute_phase_deg", "relative_magnitude_db", "relative_phase_deg"]
TICKS = [20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000]
TICK_LABELS = ["20", "50", "100", "200", "500", "1k", "2k", "5k", "10k", "20k"]


def read_audible(path):
    curves = defaultdict(list)
    with path.open(newline="") as stream:
        reader = csv.DictReader(stream)
        if set(reader.fieldnames or []) != {"gain", "revision", "metric", *COLUMNS}:
            raise ValueError(f"{path}: unexpected columns")
        for row in reader:
            values = {name: float(row[name]) for name in COLUMNS}
            if not all(map(math.isfinite, values.values())):
                raise ValueError(f"{path}: non-finite row")
            if row["revision"] == "through-d":
                curves[row["gain"], row["metric"]].append(values)
    if set(curves) != {(gain, metric) for gain in GAINS for metric in METRICS}:
        raise ValueError(f"{path}: incomplete or unexpected through-D data")
    for rows in curves.values():
        hz = [row["frequency_hz"] for row in rows]
        if hz[0] != 20 or hz[-1] != 20000 or any(a >= b for a, b in zip(hz, hz[1:])):
            raise ValueError(f"{path}: invalid audible grid")
    return curves


def figure(curves, destination, title, columns, panels):
    fig, grid = plt.subplots(2, 2, figsize=(10, 5.9), sharex=True)
    fig.subplots_adjust(left=.085, right=.985, top=.79, bottom=.12, hspace=.23, wspace=.28)
    fig.text(.085, .94, title, fontsize=18, fontweight="bold", color="#1e2935")
    fig.text(.085, .89, "BA283/AV NV  •  Through D  •  2N3904 substitute  •  ngspice 36",
             fontsize=10, color="#536477")
    for col, (metric, heading) in enumerate(columns):
        grid[0, col].set_title(heading, loc="left", fontsize=11, fontweight="bold")
        for row, (value, units, scale) in enumerate(panels):
            ax = grid[row, col]
            for gain, (label, color, line) in GAINS.items():
                points = curves[gain, metric]
                ax.plot([point["frequency_hz"] for point in points],
                        [point[value] for point in points],
                        label=label, color=color, linestyle=line, linewidth=1.8)
            ax.set(xscale="log", yscale=scale, xlim=(20, 20000), ylabel=units)
            ax.xaxis.set_major_locator(FixedLocator(TICKS))
            ax.set_xticklabels(TICK_LABELS)
            ax.xaxis.set_minor_formatter(NullFormatter())
            ax.grid(color="#dce4ec", linewidth=.7)
            ax.spines[["top", "right"]].set_visible(False)
            if row == 1:
                ax.set_xlabel("Frequency (Hz)")
    handles, labels = grid[0, 0].get_legend_handles_labels()
    fig.legend(handles, labels, frameon=False, loc="upper right", ncol=3, bbox_to_anchor=(.985, .882))
    svg = io.StringIO()
    fig.savefig(svg, format="svg", metadata={"Date": None, "Title": title})
    destination.write_text("\n".join(line.rstrip() for line in svg.getvalue().splitlines()) + "\n",
                           encoding="utf-8")
    plt.close(fig)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--data", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True, help="new directory for the two SVGs")
    args = parser.parse_args()
    curves = read_audible(args.data)
    args.out.mkdir()
    with plt.rc_context({"svg.hashsalt": "amber-signal-as10", "svg.fonttype": "none",
                         "font.family": "DejaVu Sans", "font.size": 9}):
        figure(curves, args.out / "as-10-transfer.svg", "Audible-band voltage transfer",
               (("p_g", "P/G · generator to output"), ("p_u", "P/U · board input to output")),
               (("relative_magnitude_db", "Magnitude relative to 1 kHz (dB)", "linear"),
                ("absolute_phase_deg", "Absolute phase (°)", "linear")))
        figure(curves, args.out / "as-10-impedance.svg", "Audible-band port impedance",
               (("z_in", "Zin · U with P terminated"), ("z_out", "Zout · P with U terminated")),
               (("magnitude", "Magnitude (Ω)", "log"),
                ("absolute_phase_deg", "Absolute phase (°)", "linear")))


if __name__ == "__main__":
    main()
