# AS-10 — BA283/AV NV linear characterization

The isolated NV fixture has a nearly flat audible-band magnitude response with gain-dependent phase. At 1 kHz, the open, 330 Ω and 120 Ω local T shunts give loaded P/U gains of **17.804, 23.100 and 28.155 dB**. The calculated input impedance magnitudes at that frequency are **8.66, 6.78 and 4.92 kΩ** with the stated output load. The fixture uses the AS-09 exploratory transistor substitute. These are simulated electrical results for the isolated stage. [Issue #10](https://github.com/kazeed/amber-signal/issues/10) · [AS-09 model and assumptions](09-ngspice-reference.md)

## Circuit and test definitions

The through-D deck is the EX/10 283 p. 2 TR4–TR6 NV section. Board R19 is present in all cases. The fixture retains EH10067 R31 (18 kΩ from S to U) and evaluates the open, 330 Ω and 120 Ω local T–V branches. It uses an ideal +15 V supply at N relative to V, 25 °C circuit temperature, and the same locally staged Fairchild-attributed 2N3904 card, with normalized SHA-256 `876a0c7b3bb96d862cf3e78f02a7e38dcf12a69ad56889e5f7c60f42a4379f8e`. BC184C remains the documented part. The transformer, BA284 and other surrounding circuitry are outside the experiment. [EX/10 283 p. 2](research/sources.md#neve-ba283) — source PDF p. 2 · [EH10067 pp. 1, 3 and 5](research/sources.md#neve-31102) — source PDF p. 1 · [AS-09 model provenance](09-ngspice-reference.md#simulator-and-model-provenance)

| Measurement | Drive, termination and definition |
| --- | --- |
| Transfer P/G and P/U | G is a 1∠0° V AC phasor with zero DC and 1 kΩ series resistance to U. The external 100 kΩ load remains at P alongside board R20. Divide complex P voltage by complex G or U voltage, all referenced to V. |
| Input impedance Z_in | Replace the generator and its 1 kΩ resistor with a zero-DC, 1∠0° V test source across U–V. Retain the output load. Divide U voltage by current delivered from the test source into the fixture, including the EH R31 path. In ngspice this current is `-i(Vprobe)`. |
| Output impedance Z_out | Suppress G to 0 V DC and AC, leaving the 1 kΩ input termination and EH R31 in circuit. Remove the external 100 kΩ load at P, retaining R20. Inject 1∠0° A AC from V into P, with zero DC. Divide P voltage by injected current. Reconnect the 100 kΩ load in a companion run to check the parallel-load relation. |

The AC source amplitudes normalize the linearized solution. In the transfer fixture, P/G divided by P/U yields U/G. It matches the divider `Z_in / (1 kΩ + Z_in)`. Reconnecting the external output load gives Z_out in parallel with 100 kΩ. Across all 15 dense gain and capacitor combinations, the maximum complex relative mismatch was 1.58 × 10⁻¹¹ for the divider and 1.64 × 10⁻¹² for the parallel-load check. The maximum probe DC shift was below 1 pV. These are checks on the fixture and current sign conventions.

## Gain and phase

The frequency response uses `20 log10(|H|)`. The 1 kHz value defines passband gain and the zero of the relative magnitude plot. Absolute phase is the complex argument of H unwrapped from the principal phase at 1 Hz. Relative phase subtracts that curve's unwrapped 1 kHz phase and is available in the CSV. All table phases are absolute. At frequencies between solver samples, the table interpolates magnitude in dB and unwrapped phase against log frequency, then reconstructs the complex value.

| External T–V | Frequency (Hz) | P/G (dB, phase) | P/U (dB, phase) |
| --- | ---: | ---: | ---: |
| Open | 20 | 16.8593, +1.552° | 17.8117, +1.442° |
| Open | 100 | 16.8556, +0.294° | 17.8046, +0.277° |
| Open | 1,000 | 16.8555, −0.139° | 17.8043, −0.084° |
| Open | 10,000 | 16.8611, −1.697° | 17.8054, −1.124° |
| Open | 20,000 | 16.8781, −3.404° | 17.8085, −2.252° |
| 330 Ω | 20 | 21.8944, +3.694° | 23.0978, +3.570° |
| 330 Ω | 100 | 21.9042, +0.718° | 23.1000, +0.699° |
| 330 Ω | 1,000 | 21.9046, −0.141° | 23.1001, −0.070° |
| 330 Ω | 10,000 | 21.9121, −2.147° | 23.1002, −1.405° |
| 330 Ω | 20,000 | 21.9347, −4.317° | 23.1006, −2.821° |
| 120 Ω | 20 | 26.4483, +8.499° | 28.0596, +8.786° |
| 120 Ω | 100 | 26.5449, +1.686° | 28.1515, +1.751° |
| 120 Ω | 1,000 | 26.5490, −0.121° | 28.1553, −0.018° |
| 120 Ω | 10,000 | 26.5583, −2.909° | 28.1533, −1.935° |
| 120 Ω | 20,000 | 26.5863, −5.865° | 28.1473, −3.895° |

![Audible voltage transfer magnitude relative to 1 kHz and absolute phase for P/G and P/U](diagrams/as-10-transfer.svg)

All six responses stay within 0.101 dB of their own 1 kHz gain over 20 Hz–20 kHz. The 120 Ω shunt shows the largest low-frequency phase lead and high-frequency phase lag. At 1 kHz the 1 kΩ source leaves P/G lower than P/U by 0.949, 1.195 and 1.606 dB in order of increasing gain. The changing input load makes those offsets frequency dependent.

The following crossings use a threshold exactly 3 dB below each curve's 1 kHz value. Between samples straddling the threshold, the estimate is linear in dB versus log frequency. The full report preserves the brackets.

| External T–V | P/G lower (Hz) | P/G upper (kHz) | P/U lower (Hz) | P/U upper (kHz) |
| --- | ---: | ---: | ---: | ---: |
| Open | No crossing | 480.0 | No crossing | No crossing |
| 330 Ω | 1.068 | 368.8 | 1.092 | 806.6 |
| 120 Ω | 2.964 | 278.3 | 2.989 | 443.6 |

The open curves are 0.501 dB (P/G) and 0.695 dB (P/U) above their 1 kHz levels at 1 Hz. Open P/U is only 1.853 dB below its reference at 1 MHz. The reported absence of a crossing applies within the sweep. These crossing estimates characterize the whole fixture response and establish no individual pole frequencies.

## Port impedances

Entries are complex quantities in ohms with magnitudes in parentheses. The representative CSV includes all five table frequencies and phase at each point.

| External T–V | Frequency (Hz) | Z_in (Ω) | Z_out (Ω) |
| --- | ---: | ---: | ---: |
| Open | 20 | 8625.92 +159.22j (8627.39) | 4.24 −361.83j (361.85) |
| Open | 1,000 | 8662.99 −80.41j (8663.36) | 1.70 −7.16j (7.36) |
| Open | 20,000 | 8526.11 −1691.34j (8692.25) | 1.65 +1.12j (2.00) |
| 330 Ω | 20 | 6727.44 +112.42j (6728.38) | 5.36 −361.82j (361.86) |
| 330 Ω | 1,000 | 6776.64 −65.73j (6776.96) | 2.83 −7.14j (7.68) |
| 330 Ω | 20,000 | 6689.70 −1394.26j (6833.45) | 2.78 +1.66j (3.24) |
| 120 Ω | 20 | 4902.03 −145.22j (4904.18) | 7.11 −361.54j (361.61) |
| 120 Ω | 1,000 | 4922.51 −52.13j (4922.79) | 4.64 −7.09j (8.47) |
| 120 Ω | 20,000 | 4882.72 −1024.18j (4988.98) | 4.64 +2.43j (5.24) |

![Audible input impedance at U with P terminated and output impedance at P with U terminated](diagrams/as-10-impedance.svg)

Lower T shunt resistance lowers the audible-band input impedance magnitude. At P, the impedance is mostly capacitive at low frequency, consistent with series C15. Its imaginary part becomes positive toward the upper audible band, where the closed-loop stage affects the port response. The simulated active input impedance also has a negative real part in an ultrasonic interval for each case. Its first sign changes are near 134, 119 and 113 kHz respectively, and the sampled minima are about −1.21 kΩ, −936 Ω and −568 Ω. The independently driven input probe and the transfer loading check agree in this region. This is a result for the specified model and termination. It does not establish stability with an arbitrary source or the impedance of the complete transformer-coupled module.

## Capacitor alternatives

Every alternative was run independently with each of the three T branches. The through-D values are 22 µF C12, 125 µF C13 and 400 µF C17. The changes below are the conflicting service-source values used as sensitivity cases. Their applicability to a fitted unit is unknown. [EX/10 283 pp. 2, 3 and 5](research/sources.md#neve-ba283) · [AS-04 revision conflicts](04-component-model.md#revision-conflicts)

Numbers are maximum absolute deviations from through-D over the indicated band and gain cases. Transfer columns take the larger deviation across P/G and P/U at each frequency. Impedance deltas show `20 log10(|Z_variant/Z_baseline|)` and the principal phase difference. Magnitude and phase maxima can occur at different frequencies.

| Source variant | Gain Δ below 20 Hz (dB / °) | Gain Δ at 20 Hz–20 kHz (dB / °) | Audible Z_in Δ (dB / °) | Audible Z_out Δ (dB / °) |
| --- | ---: | ---: | ---: | ---: |
| AV p. 3 C12 = 80 µF | 0.00482 / 0.136 | 0.000044 / 0.0043 | 0.000029 / 0.0020 | 0.000055 / 0.00019 |
| NV p. 5 C13 = 100 µF | 0.420 / 2.501 | 0.00658 / 0.257 | 0.0628 / 1.303 | 0.00359 / 0.0121 |
| NV p. 5 C17 = 330 µF | 1.027 / 4.199 | 0.05655 / 1.506 | 0.0368 / 0.933 | 0.00258 / 0.00868 |
| NV p. 5 C13 and C17 | 1.136 / 3.771 | 0.05505 / 1.605 | 0.0373 / 0.795 | 0.00181 / 0.00613 |

C17 drives the larger audible transfer change, concentrated around 20 Hz. C13 has the largest audible input impedance effect. Their combined effect on magnitude and phase differs from summing the peak changes, which occur at different frequencies and in different gain cases.

| Variant | 330 Ω P/G lower (Hz) | 330 Ω P/U lower (Hz) | 120 Ω P/G lower (Hz) | 120 Ω P/U lower (Hz) |
| --- | ---: | ---: | ---: | ---: |
| Through D | 1.068 | 1.092 | 2.964 | 2.989 |
| p. 3 C12 | 1.069 | 1.093 | 2.964 | 2.989 |
| p. 5 C13 | 1.142 | 1.157 | 3.054 | 2.985 |
| p. 5 C17 | 1.216 | 1.225 | 3.612 | 3.693 |
| p. 5 C13 and C17 | 1.295 | 1.288 | 3.696 | 3.669 |

None of the alternatives introduces an open-case lower crossing in the sweep. The ultrasonic upper crossings change by about 1 Hz or less, below the measured grid sensitivity, and above 20 kHz the gain differences are below 0.00003 dB and 0.0017°. The dominant capacitor effects are at or below the low end of the audible band.

## Numerical confidence

- **AC tolerance.** Hold the 50 points/decade grid fixed and change only `reltol/vntol/abstol` from `1e-3/1e-6 V/1e-12 A` to `1e-5/1e-8 V/1e-14 A`. Maximum audible changes across the three through-D cases were 0.000108 dB and 0.00186° for the transfer, 0.000294 dB and 0.000360° for Z_in, and 0.00116 dB and 0.00754° for Z_out. The transfer difference reached about 0.00647 dB and 0.0524° above 20 kHz. Refined values are used in the figures and tables.
- **AC grid.** At fixed refined tolerance, increase from 50 to 200 points/decade over the same 1 Hz–1 MHz sweep. This changes neither the circuit nor the AC stimulus. The largest lower crossing shift was 0.00058 Hz and the largest upper shift was about 284 Hz, or 0.036%. The broad brackets and those changes limit the significant digits of corner claims.
- **Transient tolerance versus timestep.** For each shunt, cross the two tolerance settings with 5 µs and 1.25 µs maximum internal timesteps. In all four combinations the export grid is 5 µs, the integration method and initialization are the AS-09 defaults, and the stimulus is a 100 µV peak, 1 kHz sine at G. At fixed timestep the largest transfer change across P/G and P/U was 0.001107 dB and 0.000134°. At fixed tolerance the largest step-only change was 0.00000015 dB and 0.000036°. Tolerance accounts for most of the gain change seen when AS-09 changed both settings together.
- **Small-signal agreement.** The refined 50 µV peak check agreed with AC within 0.0000053 dB and 0.0000030° across P/G and P/U. The refactored AS-09 runner also reproduced all 8,507,520 numeric cells in its existing 30 exports, including the corrected and validated burst stimulus. AS-10 adds no nonlinear experiment.
- **Repeatability.** Two complete AS-10 runs produced byte-identical sweep, audible, representative and characterization exports. The two sets of figures matched byte for byte with the pinned plot environment. The network-isolated GCC 11.4 Debug and Release C++ builds each passed CTest 1/1 from empty directories. System-call traces showed no IPv4 or IPv6 use or ngspice execution during configure, compile or test.

## Future C++ DSP comparison

1. **Name the fixture.** Compare against through-D and the same staged device equations, 15 V ideal rail, 25 °C, terminations, feedback and external shunt. Record sample rate, solver settings, initialization, volts-to-digital calibration and analogue-equivalent ports. Repeat all applicable cases at each supported rate. Report any reduction or substitution as part of the candidate model.
2. **Check DC first.** Apply zero input, settle and compare quiescent U, P, available internal nodes, supply and transistor currents against the refined AS-09 DC fixture. The AS-05 proposed L1 bounds are 50 mV on corresponding node voltages and 5% for transistor and supply currents at least ten times the declared current-resolution floor. Establish the floor from repeatability before scoring. Report absolute errors and device-region evidence for smaller currents. For a reduced model, state which internals are unobservable and require port-level evidence for the claimed behaviour.
3. **Compare complex transfer.** Prefer linearized complex evaluation on an identical grid. If using audio renders, start from settled DC, drive G with coherent low-level tones at 100 µV peak, halve to 50 µV peak and confirm both are in the small-signal regime. Extend settling and fit complex fundamentals of G, U and P over whole cycles. A 1 V AC phasor defines the model tangent and is not the amplitude for transient rendering. If evaluating different grids, interpolate reference log magnitude and unwrapped phase against log frequency within the simulated domain. Check coarse-grid sensitivity, particularly near corners, and generate denser samples when interpolation uncertainty affects a decision.
4. **Score gain and phase.** With candidate `H_c` and matching reference `H_r`, use `20 log10(|H_c/H_r|)` for signed magnitude error and `arg(H_c/H_r)` in degrees wrapped to [−180°, 180°) for signed phase error. Unwrap individual curves for plots. Remove only declared delay and apply only the stated polarity convention. Retain circuit phase. No gain or phase alignment at 1 kHz is allowed for scored comparisons. The proposed AS-05 L1 targets are at most 0.25 dB and 3° at all valid points from 40 Hz–18 kHz. Report 20 Hz–20 kHz separately.
5. **Compare impedances where ports are exposed.** Copy the voltage/current probe, sign and load conditions above. Report both real and imaginary component error, complex relative error, magnitude in ohms and wrapped phase difference. Hold gain and loading fixed and report where a reduced model does not expose a physically defined port. AS-05 sets no L1 impedance budget. Record impedance as a diagnostic until a tolerance is reviewed.
6. **Classify results.** Compare only finite, well-conditioned quantities above the declared numerical or measurement floor. If a reference phasor or probe current is too small for a stable division, phase is unresolved, frequency exceeds the candidate range, or precision refinement can change the verdict, mark the point unassessed and record why. For proposed L1 metrics, a valid applicable point exceeding a limit fails that criterion. A pass requires coverage of the proposed band and all required states, with exclusions explicitly reviewed. Independent data and physical-module fidelity are separate L2/L3 evaluations. [AS-05 fidelity criteria and evidence levels](05-scope-and-acceptance.md#fidelity-criteria-and-procedures)

## Reproduction and artifacts

Runs used Ubuntu 22.04.1 x64 under WSL2, installed ngspice 36 (Jammy `36+ds-1ubuntu0.1`), and Python 3.10.12. The script reuses the AS-09 board audit, SHA-256 model validation, deck runner, export validation and low-level transient analysis. Neither ngspice nor Python nor plotting tools participate in the C++ build. Stage the same four-line model card locally as described in AS-09. [Staging instructions](09-ngspice-reference.md#reproduction-and-data) · [ngspice AC analysis](https://nmg.gitlab.io/ngspice-manual/analysesandoutputcontrol_batchmode/analyses/ac_small-signalacanalysis.html)

```bash
model_path=/tmp/2n3904.lib
runs="$(mktemp -d /tmp/amber-signal-as10.XXXXXX)"
tools=tools/ngspice/ba283-nv
python3 -B "$tools/test_linear.py" -v
python3 -B "$tools/linear.py" --model "$model_path" --out "$runs/linear"
python3 -B "$tools/linear.py" --model "$model_path" --out "$runs/repeat"
for artifact in sweep.csv audible.csv representative.csv characterization.json; do
    cmp "$runs/linear/$artifact" "$runs/repeat/$artifact" || exit 1
done
cmp "$runs/linear/representative.csv" "$tools/linear-representative.csv"
python3 -B "$tools/run.py" --model "$model_path" --out "$runs/as09"
cmp "$runs/as09/reference.json" "$tools/reference.json"
```

`sweep.csv` contains all 1,201 dense frequencies for all 15 electrical configurations, with complex values and absolute and 1 kHz-relative magnitude/phase. Voltage ratios are in V/V with magnitude in dB, impedances are in Ω with magnitude in dB relative to 1 Ω, and phase is in degrees. `audible.csv` is the 20 Hz–20 kHz subset with exact band edges and representative frequencies inserted by log-frequency interpolation. `representative.csv` provides the traces at 20, 100, 1,000, 10,000 and 20,000 Hz. The linked snapshot includes all variants. `characterization.json` supplies the crossings, extrema by band and both controlled numerical studies used in the tables. The raw `.dat` files, run decks and logs remain in their corresponding run directories outside the checkout. [Representative CSV](../tools/ngspice/ba283-nv/linear-representative.csv) · [Measurement script](../tools/ngspice/ba283-nv/linear.py)

Figures were rendered with Matplotlib 3.10.8. The optional [wheel lock](../tools/ngspice/ba283-nv/plot-requirements.txt) records verified wheel digests for CPython 3.10 on Ubuntu 22.04 x64. These packages are installed into a temporary virtual environment only for plot regeneration.

```bash
python3 -m venv "$runs/plot-env"
"$runs/plot-env/bin/pip" install --only-binary=:all: --require-hashes \
    -r "$tools/plot-requirements.txt"
MPLCONFIGDIR="$runs/mpl-cache" "$runs/plot-env/bin/python" -B "$tools/plot_linear.py" \
    --data "$runs/linear/audible.csv" --out "$runs/figures"
cmp "$runs/figures/as-10-transfer.svg" doc/diagrams/as-10-transfer.svg
cmp "$runs/figures/as-10-impedance.svg" doc/diagrams/as-10-impedance.svg
```
