# AS-09 — Isolated BA283/AV NV reference simulation

The harness reproduces DC bias, small-signal response and transient behaviour for a named exploratory NV fixture. It supplies AS-05 L1 evidence for this circuit and device model. Independent electrical and hardware agreement remain unassessed. [Issue #9](https://github.com/kazeed/amber-signal/issues/9) · [Evidence levels](05-scope-and-acceptance.md#three-levels-of-evidence)

## Electrical boundary and audit

I traced TR4–TR6, R9–R20 and C8–C17 on EX/10 283 p. 2 through change D and reconciled every endpoint, C/B/E assignment and polarized capacitor orientation with the AS-04 inventory. The deck contains the same 25 board components and 14 electrical nodes, including U, P, S, T, N and V. C8 runs positive at B4 relative to U. C14 and C15 are positive at E5 and E6, respectively. E4, BIAS and the filtered feed NFILT remain separate. The CSV records each element's source designator, endpoints, baseline value and drawn rating where applicable. The harness checks the board deck against it. [EX/10 283 p. 2](research/sources.md#neve-ba283) — source PDF p. 2 · [AS-04 inventory](04-component-model.md#nodes-and-board-connectivity) · [Netlist](../tools/ngspice/ba283-nv/nv.cir) · [Traceability CSV](../tools/ngspice/ba283-nv/traceability.csv)

EH10067 R31 is 18 kΩ between S and U. S1c adds 330 Ω (EH R16), 120 Ω (EH R11), or an open connection on the visible unwired rows, with return to board V. The open case omits the external branch entirely. The internal 1.8 kΩ R19 from T to V remains present in every case. The three experiments hold the drive impedance fixed and represent local branch choices. The rest of the switch schedule and upstream transformer and amplifier are outside this fixture. [EH10067 pp. 1, 3 and 5](research/sources.md#neve-31102) — source PDF p. 1 · [AS-02 sensitivity network](02-signal-path.md#microphone-and-sensitivity-network)

| Assumed bench condition | Definition |
| --- | --- |
| Supply and ground | Ideal +15 V at N relative to V, which is SPICE node 0. No simulated EH R74/C2 rail feed, shared BA284 load, ripple or chassis path. |
| Source and load | Generator G relative to V with 0 V DC and 1 kΩ from G to U. P is terminated by 100 kΩ to V in parallel with board R20. |
| Passives and temperature | Ideal resistors and capacitances. Circuit temperature 25 °C and nominal model temperature 27 °C. Device heating, capacitor leakage and parasitics are outside the fixture. |
| Initial conditions | Solve DC with ideal coupling capacitors open at steady state. Transient starts from the simulator's quiescent solution with zero initial generator signal. |

C12/C13/C17 are 22/125/400 µF in the through-D case. The AV p. 3 C12 of 80 µF is a separate case. The NV p. 5 C13 of 100 µF and C17 of 330 µF are run separately and together. AV p. 3 labels the alternative C12 at 64 V, while the baseline is 25 V. The service table's gain labels and resistor sequence use different conditions from the EH fixture. [EX/10 283 pp. 2, 3 and 5](research/sources.md#neve-ba283) · [Fixture definitions](../tools/ngspice/ba283-nv/fixture.json)

## Simulator and model provenance

- Executed `/usr/bin/ngspice` 36, build dated 2024-03-11 UTC, Ubuntu package `36+ds-1ubuntu0.1` amd64 from `jammy-updates/universe`. The installed package notice identifies BSD-3-Clause as the general license with file-specific exceptions, including LGPL-covered material. Amber Signal invokes it as an external program. The harness also uses Python 3.10.12 and its standard library. No port of the SPICE model, build-time download, or ngspice linkage is involved. [Ubuntu package](https://launchpad.net/ubuntu/+source/ngspice/36+ds-1ubuntu0.1) · [ngspice licensing](https://ngspice.sourceforge.io/devel.html)
- EX/10 283 and the service lists identify BC184C at TR4–TR6. Fairchild and CDIL publish characteristics at specific test biases. An authentic manufacturer-issued BC184C SPICE card and its terms remain unverified. Fitted manufacturer, lot, parameter spread and junction behaviour are unknown. [Fairchild BC184C data](https://mm.digikey.com/Volume0/opasdata/d220001/medias/docus/860/BC184C.pdf) · [CDIL BC184/B/C data](https://www.silicon-ark.co.uk/datasheets/BC184-datasheet-cdil.pdf) · [AS-04 model review](04-component-model.md#bc184c-model-provenance)
- The runs use the 2N3904 card attributed to Fairchild, PID 23, TO-92, in Eric Hellen's UNC Greensboro teaching example. Its normalized SHA-256 is `876a0c7b3bb96d862cf3e78f02a7e38dcf12a69ad56889e5f7c60f42a4379f8e`. No redistribution terms for that card were verified. Stage a local copy for the run and keep it out of repository commits and exported evidence bundles. The selected digest comes from collapsing whitespace to single spaces and stripping outer whitespace. [Source and attribution](https://home.uncg.edu/~ehhellen/spice_stuff.html)
- ngspice applies its default level-1 modified Gummel–Poon model with the card's explicit transport, gain, charge and resistance terms. The per-case `showmod` listing records effective parameters, including defaults such as NF = 1, VAR = 0 and RE = 0. Using the same substitute for all three positions makes bias, gain, bandwidth and overload behaviour conditional on that card. The runs do not establish silicon limits, production spread or representative BC184C distortion. [ngspice 36 manual](https://mirrors.aliyun.com/macports/distfiles/ngspice/ngspice-36-manual.pdf) · [AS-04 model parameters](04-component-model.md#bc184c-model-provenance)

## Reproduction and data

Stage just the four-line `.model 2N3904 NPN(...)` declaration and its `+` continuation lines from the linked teaching example. Keep the line breaks and save it outside the checkout. The harness verifies the card digest before creating any run directory. From the repository root, adjust `model_path` to the staged file.

```bash
model_path=/tmp/2n3904.lib
runs="$(mktemp -d /tmp/amber-signal-as09.XXXXXX)"
python3 tools/ngspice/ba283-nv/run.py --model "$model_path" --out "$runs/first"
python3 tools/ngspice/ba283-nv/run.py --model "$model_path" --out "$runs/repeat" \
  --compare "$runs/first"
```

The runner invokes `/usr/bin/ngspice -n -b -o ngspice.log run.cir` in each new case directory, with stdin closed, C locale, one OpenMP thread, and the simulator script path pointed at the new run root. Each run keeps its manifest, exact staged netlist, source map, generated decks and both simulator logs. Output directories must be new and outside the checkout. Keep those directories to retain failed cases. The script returns nonzero for device digest mismatch, simulator or convergence diagnostics, missing or malformed exports, non-finite data, inconsistent stimuli or grids, failed fixture invariants and out-of-tolerance repeat data. The compact [reference snapshot](../tools/ngspice/ba283-nv/reference.json) records selected outcomes observed with this environment. It was generated after running the harness.

| Export | Grid and units |
| --- | --- |
| `dc.dat` | One native ngspice row. Node voltages in V. Supply and generator currents in A, positive delivered to the circuit. BJT currents in A, positive into C/B/E. First column is ngspice's single-point scale. `summary.json` includes oriented resistor currents, junction voltages and node KCL residuals. |
| `ac.dat` and `ac.csv` | 301 logarithmic points, 1 Hz to 1 MHz, 50 points per decade. G is a 1 V AC phasor with zero phase. Complex P/G, P/U and T/E4 are dimensionless. Complex U terminal current in A is the sum of currents from G through the source resistor and S through EH R31 into U. CSV adds magnitude in dB and principal phase in degrees for P/G and P/U. |
| `transient.dat` | ngspice's `linearize` export from the adaptive solve. Uniform 5 µs grid from zero, 50,001 samples through 250 ms for the 1 kHz sine, and 80,001 through 400 ms for the overload burst. Columns include G, all board nodes and the V datum in volts. |
| `summary.json` and `comparisons.json` | Derived metrics and `rusage everything` counters. Sine fundamentals use a complex projection across ten complete final cycles, excluding the repeated endpoint. The previous ten cycles give a steady-window comparison. Overload recovery requires five consecutive cycle fundamentals within 0.1 dB of the pre-burst level. |

Both solver profiles use trapezoidal integration, maximum order 2, `gmin=1e-12`, `itl1=100` and `itl4=50`. Nominal `reltol/vntol/abstol` are `1e-3/1e-6 V/1e-12 A` with 5 µs maximum internal step. Refined values are `1e-5/1e-8 V/1e-14 A` with 1.25 µs maximum internal step. The export grid is the same in both runs. The runner verifies the low-level result and generator waveform before accepting comparisons and checks the burst waveform independently against its specified envelope.

## Executed experiments

### DC bias and connectivity

All three gain cases converged to identical terminal voltages at each tolerance profile, consistent with isolation through C17 at DC. U, S, T and P were 0 V relative to V in the zero-offset fixture. Refined supply current was **4.379919 mA**. Its breakdown at N was 0.147547 mA through R11, 1.290996 mA through R13 and 2.941376 mA into TR6 collector. The maximum absolute node KCL residual dropped from 99.82 nA to 38.49 pA on refinement. The runner checks a 200 nA residual ceiling and a 1 nV ceiling at the zero-bias ports. Every polarized capacitor had positive quiescent voltage below its drawn rating. The currents and junction biases are plausible for forward-active operation in the substitute.

| Device | C / B / E (V) | VBE / VBC / VCE (V) | IC / IB / IE (mA) |
| --- | --- | --- | --- |
| TR4 | 3.196256 / 1.826593 / 1.208929 | 0.617664 / −1.369663 / 1.987327 | 0.138698 / 0.001376 / −0.140074 |
| TR5 | 8.415921 / 3.196256 / 2.522447 | 0.673809 / −5.219665 / 5.893474 | 1.272628 / 0.008849 / −1.281477 |
| TR6 | 15.000000 / 8.415921 / 7.720364 | 0.695557 / −6.584079 / 7.279636 | 2.941376 / 0.018368 / −2.959743 |

### Small-signal AC and sine

| External T–V | Refined AC P/G at 1 kHz (dB, °) | Refined AC P/U at 1 kHz (dB, °) | Refined 100 µV P peak (mV) |
| --- | --- | --- | --- |
| Open | 16.855541, −0.138849 | 17.804342, −0.083818 | 0.6965 |
| 330 Ω | 21.904633, −0.141304 | 23.100087, −0.069846 | 1.2454 |
| 120 Ω | 26.549038, −0.120644 | 28.155270, −0.018203 | 2.1256 |

The complex T/E4 ratio agreed with the analytical C17 and parallel R19/shunt branch over the full AC sweep. The maximum absolute error was below 6 × 10⁻¹⁶, within the runner's 10⁻⁸ check. This verifies that local branch relationship. The stage gain values depend on the fixture and model. [AS-04 gain-branch equation](04-circuit-mathematics.md#small-signal-linearization-and-symbolic-gain-branch)

Reducing G from 100 µV to 50 µV peak in the refined run changed 1 kHz P/G by at most 0.00000037 dB and 0.00000065°. The 50 µV transient agreed with AC within 0.0000048 dB and 0.0000030° across the three cases. The runner requires agreement within 0.01 dB and 0.02° before starting the burst. The refined 100 µV results changed by at most 0.00000061 V/V between the two final analysis windows, and all transistor BC junctions stayed reverse biased in the sampled output.

At fixed 120 Ω and refined solver settings, the largest absolute P/G magnitude changes for the capacitor alternatives in the sampled 20 Hz–20 kHz band were 0.000018 dB for p. 3 C12, 0.00421 dB for p. 5 C13, 0.04556 dB for p. 5 C17, and 0.05058 dB when both p. 5 values were used. The combined p. 5 case changed P/G by −1.125 dB around 1.82 Hz. These are parameter sensitivities of the stated fixture.

### Overload and recovery

The exploratory 120 Ω burst starts from 100 µV peak. It ramps to 0.5 V peak from 50 to 51 ms, holds through 150 ms, then ramps back by 151 ms. Both ramps preserve the phase of the 1 kHz source.

The final burst reduced the output fundamental gain by 4.042 dB relative to the pre-burst gain. Plateau P excursions were −5.258 V to +6.400 V. TR4 and TR5 reached positive VBC of +0.613 V and +0.605 V, respectively, consistent with entering saturation during the burst. TR6 stayed reverse-biased at BC on the sampled plateau. The last cycle was still 1.074 dB below the pre-burst fundamental, and the five-cycle recovery criterion was unmet within the 249 ms observation window. ngspice accepted 328,252 points and rejected 6,132 trial points without a terminal convergence failure. The burst cost about 1.05 s in the simulator. The clipping shape and eventual recovery remain unqualified by further overload refinement or hardware data.

A development run exposed an invalid stimulus. ngspice extrapolated the final falling slope of the behavioural PWL after 151 ms, reaching more than 124 V peak in the final cycle. Its apparent non-recovery was therefore discarded. The final deck holds the source envelope explicitly through the end time, and the harness now checks G against the analytical sine and envelope at every export sample. The initial DC verification also exposed a missing return-source term in the KCL calculation and a 10 nA ceiling below the nominal solver residual. The final code includes both source returns and reports the measured residual at both profiles.

### Numerical sensitivity and repeatability

Tightening tolerance and reducing the maximum internal step changed the largest DC node difference by 58.9 µV, the largest full-grid complex P/G difference by 0.01678 V/V, and the 1 kHz transient P/G by at most 0.00103 dB and 0.000110°. The two profiles vary both settings, so this comparison does not isolate integration error from nonlinear convergence tolerance.

Two independent full runs reproduced all **8,507,520 numeric cells across 30 native export tables**, with zero observed difference. The comparison allows an absolute floor of 10⁻¹¹ and a relative tolerance of 10⁻⁹ in the native column units. It checks row count and column alignment and excludes timings. The two generated reference summaries also matched byte for byte.

Local failure probes rejected missing, truncated, malformed and non-finite exports, a modified model card and an attempt to reuse an output directory. The pre-existing manifest was unchanged.

## Solver characterization and AS-10

ngspice reported **23 circuit equations**, **88 structural nonzeros** and **16 fill-ins** for the through-D fixture. This is the simulator's matrix count, which includes internal device and source equations. The schematic has 14 board nodes counting V and the fixture adds G. The DC counter reported eight iterations nominal and nine refined, without logged continuation or convergence warnings. Each 250 ms low-level nominal test accepted 50,008 solver timepoints and rejected zero. Refined tests accepted 200,006 and rejected zero. Transient iterations rose from about 100,000 to about 400,000. Timings on an Intel Core i5-13600K under Ubuntu 22.04.1 WSL2 were approximately 0.16–0.18 s inside ngspice for the nominal 100 µV sine and 0.65–0.70 s for the refined sine. These are offline run measurements with adaptive stepping. They establish no real-time cost or worst-case bound.

For AS-10, use the through-D fixture with the three shunts to compare circuit formulations against the refined operating point, complex AC response and sine outputs. Measure matrix order after state reduction, conditioning, residuals, iteration tails and failure handling. Separate tolerance and time-step effects before choosing an integration or oversampling policy. The overload case needs a refined comparison across methods, amplitudes and a longer recovery window. Fit or bound a traceable BC184C model and validate with independently measured devices, identified fitted capacitors, rail, source impedance and load before using distortion or recovery as hardware claims. The TF10015 and complete EK20149 map remain prerequisites for extending the model to A/B-to-D. [AS-04 evidence priorities](04-component-model.md#remaining-evidence-by-impact) · [Acceptance gates](05-scope-and-acceptance.md#acceptance-and-release-gates)

The standalone GCC 11.4 Debug and Release CMake builds each passed CTest 1/1 from empty directories in an unprivileged network namespace. System-call traces showed no IPv4 or IPv6 traffic and no ngspice execution during configure, build or test. The harness remains independently invoked. [AS-07 offline procedure](07-dependencies.md#executed-verification)
