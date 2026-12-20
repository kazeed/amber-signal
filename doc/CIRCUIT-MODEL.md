# Neve 31102 electrical specification

## Source baseline

| Original evidence | What it establishes |
| --- | --- |
| [Neve31102scan.pdf, EH10067](diagrams/Neve31102scan.pdf) | Module wiring attributed to the 31102. Five overlapping scans, with issues 1–5 visible on p. 4 and issue 5 dated 1 February 1978. The perimeter and title block are incomplete. |
| [0283-allvers.pdf, EX/10 283](diagrams/0283-allvers.pdf#page=2) | BA283 AM and AV circuits on p. 2, dated 15 November 1971, with changes through D (23 November 1972). The AV/AVA, AM/AMA and NV service sheets on pp. 3–5 include alternate parts. |
| [0284_preamp_2x_EQ_amp_EX10284+doc.pdf, EX/10,284](diagrams/0284_preamp_2x_EQ_amp_EX10284+doc.pdf#page=2) | BA284 topology on p. 2, dated 15 November 1971, with changes through C (15 November 1972). The service sheet and parts list are on p. 1. |

Use the original schematics as primary evidence. The [AS-01 source inventory](01-source-inventory.md) records provenance and page contents. The [AS-01 source gaps](01-source-gaps.md) record limits and discrepancies. **Documented** refers to what a source actually shows. **Conflicting** marks incompatible source entries. **Assumed** marks a hypothetical modelling choice. **Unknown** marks missing or inconclusive evidence. A drawing issue alone does not establish a fitted assembly revision.

## Documented topology and boundaries

- **Mic.** Module A/B feed TF10015 pins 7/8. EH shows secondary windings 1–3 and 2–4, with dots at 7, 1 and 2. Straps join 1 + 2 as hot and 3 + 4 as return. Pin 6 is marked earth. EH C1 (1 nF) in series with R87 (2.2 kΩ) shunts the parallel secondary. EK20149 routes the upper sensitivity group through the BA284 mic amplifier ahead of BA283/AV NV. Lower rows bypass the BA284 mic section. BA283/AV P goes to module D, MIC PRE EQ O/P. [EH10067 pp. 1, 3 and 5, TF10015, S1 and D](diagrams/Neve31102scan.pdf#page=1)
- **Line and EQ.** Module M enters a cropped line block. Its visible K branch feeds the EQ network and the alternate S3 contact. EH documents external connections to BA205, BA211/A, BA182/A and BA194/A. The card internals, full switch schedules, R72 crossing, and any D-to-M console connection remain **unknown**. [EH10067 pp. 1–5, M, S3–S8 and filter cards](diagrams/Neve31102scan.pdf)
- **Output.** BA283/AV AM takes signal at board L and drives T3 LO1166 through B/M. S9 reverses secondary polarity. The S3-to-L join, F lead destination, and final output and shield termination remain **unknown** at the right crop. Neve published nominal LO1166-family winding configurations. Fitted winding parameters, actual loads and bias conditions are **unknown**. [EH10067 p. 2, BA283/AV, T3 and S9](diagrams/Neve31102scan.pdf#page=2)
- **Supply and return.** The documented branches are EH R74/C2 to the shared preamp N rail, R75/C11 to BA284 EQ D/L, and R78/C14/C15 to BA283/AV M and the LO1166 primary supply. The B− bonds shown on EH establish local references. Actual supply voltage, ripple, impedance and complete chassis/console bonding are **unknown**. [EH10067 pp. 1–2 and 4, B+/B− and supply branches](diagrams/Neve31102scan.pdf#page=2)

See the [AS-02 signal trace and evidence matrix](02-signal-path.md) and its [block diagrams](diagrams/31102-signal-path.md).

## Five amplifier sections

| Section | Devices and signal ports | EH10067 role and model status |
| --- | --- | --- |
| BA284 mic | T1–T3, U → P, S/T feedback and gain, N/V supply | Upper sensitivity group before NV. Schematic topology available. Fitted parts and drive/load conditions unknown. |
| BA283/AV NV | TR4–TR6, U → P, S/T feedback and gain, N/V supply | Mic preamp output to module D. Revision-qualified exploratory ngspice fixture covers isolated NV using a pinned 2N3904 substitute. |
| BA284 first EQ | T4–T6, C → E, D/A supply | Active section around BA205, with E also wired to BA211/A B. Core schematic available. Integrated EQ response unknown. |
| BA284 second EQ | T7–T9, K → M, L/H supply | Active section around BA211/A. M reaches the S7 high-pass interface through R72. Core schematic available. Integrated response unknown. |
| BA283/AV AM | TR1–TR3, L → B/F, K gain, M/J supply, A bias option | Drives LO1166 at B/M. Transistor schematic available. The fitted transformer load and operating point are unknown. |

[EH10067 pp. 1–2 and 4–5, board pins](diagrams/Neve31102scan.pdf) · [EX/10 283 p. 2, TR1–TR6](diagrams/0283-allvers.pdf#page=2) · [EX/10,284 p. 2, T1–T9](diagrams/0284_preamp_2x_EQ_amp_EX10284+doc.pdf#page=2) · [AS-03 terminal map and component matrix](03-amplifier-board-analysis.md)

## Current milestone and next dependency

**AS-04 specifies the isolated BA283/AV NV stage.** Its documentary baseline is EX/10 283 through D, with all 25 components and 14 nodes mapped. EH10067 documents the 18 kΩ S–U feedback resistor and shows open, 330 Ω and 120 Ω external T–V cases. The board R19 remains wired in all cases. The matching BA284 mic topology does not establish matching installed gain or bias. [AS-04 component model](04-component-model.md) · [AS-04 circuit mathematics](04-circuit-mathematics.md)

**Conflicting.** NV C12/C13/C17 values, AV/AM output capacitor values and TR3 type, BA284 capacitor values and gain-table differences remain tied to their sources. The AS-04 specification uses one documentary baseline, and fitted values remain unknown. [AS-03 conflicts](03-amplifier-board-analysis.md#values-and-revisions-in-conflict) · [AS-04 NV alternatives](04-component-model.md#revision-conflicts)

**Assumed.** The exploratory rail, source impedance, load, temperature, ideal passives and any substitute NPN device model are fixture choices. The [AS-04 fixture and validation plan](04-component-model.md#exploratory-fixture-and-simulation-records) defines the consistency checks and measurement comparisons.

**AS-09 observations.** The exploratory +15 V, 1 kΩ source, 100 kΩ load fixture with the 2N3904 substitute gave 4.380 mA simulated quiescent rail current and identical DC voltages for the open, 330 Ω and 120 Ω local T shunts. At 1 kHz, the respective simulated P/U gains were 17.80, 23.10 and 28.16 dB. All three low-level transients agreed with their linearizations on refinement. These results apply to the stated topology, model and fixture. Fitted BC184C parameters and physical module agreement remain unknown. [AS-09 ngspice reference](09-ngspice-reference.md#executed-experiments)

**AS-10 observations.** In that fixture the through-D P/G and P/U responses stay within 0.101 dB of their 1 kHz levels across 20 Hz–20 kHz. The 120 Ω shunt gives the largest phase variation. Direct probes give 1 kHz input impedance magnitudes of 8.66, 6.78 and 4.92 kΩ, and output magnitudes of 7.36, 7.68 and 8.47 Ω for open, 330 Ω and 120 Ω, respectively, with different port terminations as documented. C13/C17 alternatives primarily affect the low end. The simulated gain, phase and impedance evidence is specific to the isolated NV stage and the substitute. [AS-10 linear characterization](10-linear-characterization.md)

**AS-11 observations.** A charge-based nodal formulation keeps both feedback paths inside the coupled solve. Local current, derivative and charge checks agree with ngspice for the pinned 2N3904 substitute at the probed points. The corrected AS-09 burst reaches saturation and weak forward injection at TR4 and TR5 at different times. The 1 nV transfer remains numerically unassessed. [AS-11 equations and diagnostics](11-nonlinear-model-and-solver.md)

**AS-12 observations.** EH10067 confirms the input winding orientation and as-drawn loading network. No traceable TF10015 ratio, impedance curves or magnetic limits were found. Neve EDO 71/13 gives nominal impedance and connection options for the gapped 1166 type. EH’s LO1166 endpoints are compatible with series-aiding windings, with actual links and DC excitation left to establish. LO1166 remains outside V1. [AS-12 transformer evidence, model limits and measurement plan](12-transformer-modelling.md)

**AS-13 decision proposed.** Use fixed-topology, charge-based MNA for the isolated NV reference, with both feedback loops and all board and junction charges in the solve. The independent assembled DC solution and linearized AC agree with the AS-09/AS-10 fixture. Matched fixed-step tests show that 1 kHz agreement alone does not establish accuracy across the audio band. Trapezoidal at 96 kHz is a candidate from the linearized proof. Nonlinear parity, oversampling, bounded convergence and loaded stability remain open. [AS-13 decision and proof](13-dsp-architecture.md)

**AS-14 implementation.** The C++20 library runs the 18-node NV small-signal tangent with both feedback loops and board and junction charge. The isolated fixture exposes G, U and loaded P relative to V. It supports the three local T shunts at 44.1, 48, 88.2 and 96 kHz. The 44.1 and 48 kHz trapezoidal trials exceed the provisional phase limit at 18 kHz. Higher rates match the sampled in-band reference points within provisional bounds. Rate, oversampling and nonlinear failure policies remain open. [AS-14 circuit processing and results](14-linear-dsp.md)

**AS-15 observations.** The isolated NV C++20 nonlinear solver preserves the 18-node coupled circuit, including board and junction charge. It matches the exploratory AS-09/AS-10 bias and small-signal reference and reproduces the corrected burst's compression, asymmetric peaks and incomplete recovery in its original window. The 1 nV SPICE polarity discrepancy remains unresolved. Fixed-rate and damping choices affect convergence and need more validation before production. These observations apply to the pinned 2N3904 substitute and declared fixture. [AS-15 solver and validation](15-nonlinear-amplifier.md)

**AS-18 Phase A observations.** Timing and failure replays of the existing isolated solver show CPU deadline overruns for high-rate stereo and strong-drive cases, and convergence failures on some lower-rate overload trials. These are native-rate WSL2 measurements with the AS-09 substitute circuit. Production rate conversion, failure recovery and Windows/Cubase acceptance remain open. [AS-18 Phase A performance baseline](18-performance-baseline.md)

**AS-18 Phase B1 observations.** The faster isolated solver preserved the benchmark output and numerical histories under same-build comparison. Trial residuals and corrections identified merit-driven damping during overloaded native-rate bursts and a floating-point-sensitive search plateau in tightened 96 kHz recovery. An offline search retry converged at selected rejected steps with the original charge history and acceptance criteria. The real-time deadline and production convergence gates remain open. [AS-18 Phase B1 solver optimization](18-solver-optimization.md)

**AS-18 Phase B2 observations.** Two bounded research searches cleared the nominal isolated-stage matrix while preserving the original KCL and voltage-correction tests. Tightened 96 kHz runs retain precision-sensitive failures. Extended refined ngspice supports the 422 ms gain-recovery point and persistent output DC displacement in the specified substitute fixture. The weighted search remains the default. Production recovery, fixed-grid waveform error, resampling and real-time acceptance remain open. [AS-18 Phase B2 Newton convergence](18-newton-convergence.md)

**AS-18 Phase B3 observations.** A streaming 2× isolated NV research fixture pairs 44.1/48 kHz hosts with 88.2/96 kHz internal solve grids. It reduces selected folds and adds a measured 31-host-frame filter delay. The tested stereo stress still overruns every block, and some overload trajectories fail with the weighted search at the 44.1 kHz host rate. Production rate selection, recovery, loaded stability and Windows/Cubase acceptance remain open. [AS-18 Phase B3 feasibility](18-oversampling-feasibility.md)

**AS-18 Phase B4 observations.** An opt-in exact-zero elimination path retains adaptive pivoting, scaling and the original acceptance checks. Differential replay preserves committed electrical histories and failure reports. Sparse input matrices acquire fill and varying pivots; fixed pivot schedules are not justified. The dense default remains unchanged, and real-time/production gates remain open. [AS-18 Phase B4 structured solver](18-structured-solver.md)

**AS-18 Phase B5 research.** An opt-in nine-passive/nine-active Schur solve reconstructs all eighteen corrections, retains physical histories and adds full-system residual and condition safeguards. Passive factors are cached only for matching integration coefficient/shunt/sensitivity within a processing call. Dense and exact-zero remain available; the dense default and physical-model boundaries are unchanged. [AS-18 Phase B5 feasibility and decision](18-schur-feasibility.md)

**Next dependency.** Use the AS-14 tangent and AS-15 nonlinear reference to compare production integration, aliasing and bounded recovery choices before host performance acceptance. Hardware calibration needs the fitted board revision, C12/C13/C17, BC184C device evidence, and measured N–V, bias and NV source/load. Before extending the comparison to A/B-to-D, characterize TF10015 and the EK20149 settings and their actual secondary loading. [AS-04 evidence priorities](04-component-model.md#remaining-evidence-by-impact) · [TF10015 measurements, Issue #37](https://github.com/kazeed/amber-signal/issues/37)

## V1 scope and acceptance

**Scope approved.** V1 models the Neve 31102 mic path from A/B through TF10015 and EK20149 to pre-EQ terminal D. The line path, EQ/filters, BA283/AV AM output amplifier and LO1166 are outside this boundary. The owner approved D01–D04 and D07–D10. D05 retains a provisional ≤ 1 ms latency objective. D06 uses the owner's Windows x64 production PC and a Cubase 15 Pro stress test with the UA Volt 2 under provisional benchmark criteria. Release budgets for latency and CPU require owner approval after measurement. Full-path claims require additional evidence for TF10015, EK20149, board revisions and source/load conditions. AS-05 tracks SPICE, independent electrical data and verified 31102 measurements separately. [AS-05 owner decisions and release gates](05-scope-and-acceptance.md)
