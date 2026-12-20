# AS-04 — BA283/AV NV electrical model specification

[Issue #4](https://github.com/kazeed/amber-signal/issues/4) · [Living specification](CIRCUIT-MODEL.md) · [Circuit mathematics](04-circuit-mathematics.md) · [AS-03 amplifier boards](03-amplifier-board-analysis.md)

## Documentary baseline and boundary

The baseline is the NV section of [0283-allvers.pdf, p. 2, EX/10 283](research/sources.md#neve-ba283) — source PDF p. 2, dated 15 November 1971, with changes through D (23 November 1972). The inventory ends at the NV connector pins and separately identifies the applicable external wiring in [Neve31102scan.pdf, EH10067](research/sources.md#neve-31102). Board values and documented module wiring support an exploratory electrical model. A serial-identified fitted assembly and measured boundary conditions are still needed to claim hardware fidelity. PDF pages are counted from 1. Board references are unprefixed. **EH** marks module components.

| Evidence class | Meaning in this specification |
| --- | --- |
| Documented | Value, label or connectivity visible in the cited source. |
| Conflicting | Sources list incompatible values or configurations. The baseline uses only the p. 2 values. Alternatives retain their original attribution. |
| Assumed | Explicit choice to make an exploratory fixture reproducible. |
| Unknown | Evidence needed to establish a fitted value, parameter or boundary is missing. |

## Nodes and board connectivity

Node names for internal junctions are editorial. Each table row identifies all of a component's drawn terminals. Capacitor polarity follows the drawing. Working-voltage ratings are part markings and establish no circuit voltage. Both printed ends of N denote one rail, and both printed ends of V denote one return.

| Node | Definition |
| --- | --- |
| `U` | Board input ahead of C8. |
| `P` | Board output after C15. |
| `S` | Feedback takeoff after C14, sourced from TR5 emitter. |
| `T` | Gain-control contact on the negative side of C17. |
| `N` | Positive supply rail. |
| `V` | Board return. The exploratory fixture uses it as the voltage datum. |
| `B4` | TR4 base and C8 positive terminal. |
| `C4_B5` | TR4 collector and TR5 base. |
| `E4` | TR4 emitter. |
| `C5_B6` | TR5 collector and TR6 base. |
| `E5` | TR5 emitter. |
| `E6` | TR6 emitter. |
| `BIAS` | Junction of R10, R14, R15 and C13 positive. |
| `NFILT` | Junction of R11, R12 and C12 positive. |

| Component | Nodes or C / B / E | EX/10 283 through D | Evidence and state |
| --- | --- | --- | --- |
| TR4 | `C4_B5` / `B4` / `E4` | BC184C NPN | AV p. 2 TR4, documented type. Model and fitted device parameters unknown. |
| TR5 | `C5_B6` / `C4_B5` / `E5` | BC184C NPN | AV p. 2 TR5, documented type. Model and fitted device parameters unknown. |
| TR6 | `N` / `C5_B6` / `E6` | BC184C NPN | AV p. 2 TR6, documented type. Model and fitted device parameters unknown. |
| R9 | `U` ↔ `V` | 120 kΩ | AV p. 2 R9, documented. |
| R10 | `B4` ↔ `BIAS` | 68 kΩ | AV p. 2 R10, documented. |
| R11 | `N` ↔ `NFILT` | 33 kΩ | AV p. 2 R11, documented. |
| R12 | `NFILT` ↔ `C4_B5` | 47 kΩ | AV p. 2 R12, documented. |
| R13 | `N` ↔ `C5_B6` | 5.1 kΩ | AV p. 2 R13, documented. |
| R14 | `E5` ↔ `BIAS` | 470 Ω | AV p. 2 R14, documented. |
| R15 | `BIAS` ↔ `V` | 1.5 kΩ | AV p. 2 R15, documented. |
| R16 | `S` ↔ `V` | 10 kΩ | AV p. 2 R16, documented. |
| R17 | `E6` ↔ `E4` | 2.2 kΩ | AV p. 2 R17, documented. |
| R18 | `E4` ↔ `V` | 390 Ω | AV p. 2 R18, documented. |
| R19 | `T` ↔ `V` | 1.8 kΩ | AV p. 2 R19, documented. |
| R20 | `P` ↔ `V` | 51 kΩ | AV p. 2 R20, documented. |
| C8 | `U` (−) ↔ `B4` (+) | 10 µF / 25 V | AV p. 2 C8, documented. |
| C9 | `B4` ↔ `C4_B5` | 100 pF | AV p. 2 C9, documented. |
| C10 | `B4` ↔ `E4` | 1500 pF | AV p. 2 C10, documented. |
| C11 | `C4_B5` ↔ `V` | 680 pF | AV p. 2 C11, documented. |
| C12 | `NFILT` (+) ↔ `V` (−) | 22 µF / 25 V | AV p. 2 C12, documented baseline. Conflicting value below. |
| C13 | `BIAS` (+) ↔ `V` (−) | 125 µF / 4 V | AV p. 2 C13, documented baseline. Conflicting value below. |
| C14 | `E5` (+) ↔ `S` (−) | 22 µF / 16 V | AV p. 2 C14, documented. |
| C15 | `E6` (+) ↔ `P` (−) | 22 µF / 16 V | AV p. 2 C15, documented. |
| C16 | `E6` ↔ `V` | 1000 pF | AV p. 2 C16, documented. |
| C17 | `E4` (+) ↔ `T` (−) | 400 µF / 4 V | AV p. 2 C17, documented baseline. Conflicting value below. |

AV is [0283-allvers.pdf](research/sources.md#neve-ba283). The NV p. 5 list specifies nominal 2% for R9–R20. Its applicability to fitted AV resistors remains unknown. Capacitor tolerance, ESR, leakage, dielectric/ageing behaviour where unspecified, parasitic wiring values, and actual transistor parameters are unknown. Treat the resistors and capacitors as ideal at nominal values for the first exploratory run. That idealization is assumed. The voltage markings remain available when reviewing simulated capacitor stress and polarity. [AV p. 2, NV drawing](research/sources.md#neve-ba283) — source PDF p. 2 · [AV p. 5, NV parts list](research/sources.md#neve-ba283) — source PDF p. 5

## EH10067 external networks

| Item | Electrical connection | Evidence and state |
| --- | --- | --- |
| EH R31, 18 kΩ | `S` ↔ `U` | Documented external feedback. The loop leaves E5 through C14 and rejoins B4 via C8. R16, R9 and the impedance driving U load the loop. EH p. 1, BA283/AV S/U and R31. |
| S1c common | `T` to selected fixed contact | Documented on cable 6. The common end of EH R11 and R16 returns by the shown shield connection to V. EH pp. 1, 3, 5, EK20149. |
| EH R11, 120 Ω | `T` ↔ `V` when selected | Documented at the top row and the row marked 50. EH pp. 1, 3, 5, S1c/R11. |
| EH R16, 330 Ω | `T` ↔ `V` when selected | Documented at the next row in each group. EH pp. 1, 3, 5, S1c/R16. |
| Open external T branch | No additional T–V conductance on visible unwired rows | Documented as drawn. Board R19 is still present. Full detents, transient contact states and actual contact resistance are unknown. EH pp. 1, 3, 5, S1c. |
| EH R74, 270 Ω and EH C2, 470 µF / 25 V | B+ via R74 to `N`. C2 from `N` (+) to `V` (−). `V` is bonded to B− on the drawing. | Documented shared rail with BA284 N. B+ voltage, impedance and the shared load are unknown. EH pp. 1–2, R74/C2 and B+/B−. |
| Input boundary | S1b common feeds `U`. Incoming source is TF10015 through the sensitivity network, with the BA284 mic stage in the upper group. | Documented wiring. The effective U source impedance and available signal depend on the setting. TF10015 ratio, windings and core behaviour are unknown. EH pp. 1, 3, 5, TF10015 and EK20149. |
| Output boundary | `P` wires to module D, MIC PRE EQ O/P. | Documented wire. D termination, cable capacitance and console routing to module M are unknown. EH p. 1, BA283/AV P and module D. |

The full sensitivity ladder belongs to the upstream assembly, outside the local U-to-P fixture. The AM section and LO1166 are downstream of separate module wiring and do not load P by any connection documented on EX/10 283. [EH pp. 1–3 and 5, D, EK20149 and T3](research/sources.md#neve-31102) · [AV p. 2, NV and AM sections](research/sources.md#neve-ba283) — source PDF p. 2 · [AS-02 sensitivity network](02-signal-path.md#microphone-and-sensitivity-network)

The board boundary and the first fixture are shown below. The ideal supply, generator and load are assumptions. The S–U and selectable T–V branches come from EH10067.

```mermaid
flowchart LR
    G["Generator G"] -->|Series source resistance| U["U"]
    U --> NV["NV · TR4–TR6"]
    NV --> P["P"]
    P ---|Fixture load| V["V · voltage datum"]
    NV --> S["S · via C14"]
    S ---|EH R31 · 18 kΩ| U
    T["T · via C17"] --- NV
    T ---|External branch open / 330 Ω / 120 Ω| V
    N["N · ideal fixture rail"] --- NV
    N ---|Voltage source| V
    NV ---|Board return| V
```

[EX/10 283 p. 2, U/P/S/T/N/V](research/sources.md#neve-ba283) — source PDF p. 2 · [EH10067 pp. 1, 3 and 5, R31 and S1c](research/sources.md#neve-31102)

## Revision conflicts

| NV component or configuration | EX/10 283 p. 2 | AV/AVA p. 3 | NV p. 5 | Interpretation |
| --- | --- | --- | --- | --- |
| C12 | 22 µF / 25 V | 80 µF / 64 V | 22 µF / 25 V | Conflicting capacitance and rating. Preserve the AV value as a separate case. |
| C13 | 125 µF / 4 V | 125 µF / 4 V | 100 µF / 4 V | Conflicting bypass capacitance. |
| C17 | 400 µF / 4 V | 400 µF / 4 V | 330 µF / 4 V | Conflicting gain-branch capacitance. |
| External gain evidence | T–V is an external connection. | Gain-boost sketch uses connector E, F and N. The p. 2 internal diagram shows no E node. | T–V table has 18, 23, 28, 33, 43 and 48 dB, with open, 330, 56, 27, 15 and 8.2 Ω, respectively. | The p. 3 sketch cannot determine the EH gain wiring. The p. 5 sequence skips 38 dB despite the 5 dB wording and lacks the EH 120 Ω branch. Use EH to wire R31 and S1c. Actual gain requires the chosen boundary conditions. |

Keep the schematic baseline and service-source alternatives as separate identified cases. To test sensitivity, change C12 alone to study the p. 3 difference, and C13/C17 separately and together to study the p. 5 differences. These experiments establish the effects of parameter changes under the fixture conditions. Fitted revision, actual capacitances and gain remain unknown. AM/BA284 conflicts are outside the NV component inventory and remain recorded in AS-03. [AV pp. 2–3 and 5](research/sources.md#neve-ba283) · [EH pp. 1, 3, 5, R31 and S1c](research/sources.md#neve-31102) · [AS-03 conflicts](03-amplifier-board-analysis.md#values-and-revisions-in-conflict)

## BC184C model provenance

TR4, TR5 and TR6 are all marked BC184C on EX/10 283 and on the AV/AVA and NV service lists. Manufacturer, production lot, matching, device spread and physical lead orientation on a fitted card remain unknown. The electrical C/B/E map above is the schematic assignment. Check the actual package and footprint before any hardware measurement. [AV p. 2, TR4–TR6](research/sources.md#neve-ba283) — source PDF p. 2 · [AV p. 3, AV/AVA parts list](research/sources.md#neve-ba283) — source PDF p. 3 · [AV p. 5, NV parts list](research/sources.md#neve-ba283) — source PDF p. 5

| Source class | Evidence and intended use |
| --- | --- |
| Manufacturer data | Fairchild's BC184C Rev. A1 data give gain, on-voltage, saturation, leakage, capacitance and transition-frequency bounds at stated biases and temperatures. CDIL also documents BC184C and has different limits, for example 100 mA continuous collector current versus Fairchild's 500 mA rating. Use the manufacturer-specific conditions when checking a candidate model against a data sheet. These limits do not establish the NV bias or the original device population. [Fairchild BC184C Rev. A1, electrical characteristics](https://mm.digikey.com/Volume0/opasdata/d220001/medias/docus/860/BC184C.pdf#page=1) · [CDIL BC184/B/C data, p. 1](https://www.silicon-ark.co.uk/datasheets/BC184-datasheet-cdil.pdf#page=1) |
| Manufacturer SPICE model | The Fairchild and CDIL data reviewed supply characteristic data. An exact BC184C manufacturer-issued parameter card was not verified. Any future manufacturer card needs its issuing vendor, part variant, model revision, parameter scope and usage terms checked. |
| Third-party model | The community KiCad-Spice-Library BJT file checked contains a 2N3904 card. The file checked yields no BC184C model card. The 2N3904 entry is a possible second proxy for a model-sensitivity comparison. Use the same circuit and record its effective parameters separately. [Community BJT library](https://github.com/kicad-spice-library/KiCad-Spice-Library/blob/master/Models/Transistor/BJT/BJT.lib) |
| Generic exploratory substitute | The UNC Greensboro teaching example publishes a Fairchild-attributed 2N3904 card in an amplifier example. It provides reproducible NPN behaviour for a first topology and solver check. Using that exact card at all three locations is an assumption. Its derivatives, gain and harmonics are results of the substitute. The card identity is recorded below. [UNC Greensboro SPICE teaching example](https://home.uncg.edu/~ehhellen/spice_stuff.html) |
| Measured device parameters | No serial-linked measurements are available. Measure or obtain curves for fitted devices or documented same-lot samples over the relevant current, voltage and temperature range. Preserve individual device identities and fit residuals, and reserve independent device and circuit measurements for comparison. |

For reproduction, the UNC Greensboro 2N3904 card has normalized SHA-256 `876a0c7b3bb96d862cf3e78f02a7e38dcf12a69ad56889e5f7c60f42a4379f8e`. The library's distinct 2N3904 card has normalized SHA-256 `00568df7df4598b417a0ca8705224f0d0317d176bd8d3186403cbc89c2a3982b`. Both were computed from the model declaration and any continuation lines, normalizing runs of whitespace to one space and stripping outer whitespace. Record the effective model level and default parameters when the fixture is implemented. [UNC Greensboro teaching example](https://home.uncg.edu/~ehhellen/spice_stuff.html) · [Community BJT library file](https://raw.githubusercontent.com/kicad-spice-library/KiCad-Spice-Library/master/Models/Transistor/BJT/BJT.lib)

The modified Gummel–Poon BJT model is a suitable framework for exploratory comparisons. Record the following groups for each candidate and note whether each parameter is explicit, a simulator default, or fitted from data. Check model support for the selected ngspice version. [ngspice 46 manual, §7.3.3](https://ngspice.sourceforge.io/docs/ngspice-46-manual.pdf#page=143)

| Parameter group | Electrical effect in NV | Evidence needed for calibration |
| --- | --- | --- |
| `IS`, `NF`, `BF`, `ISE`, `NE`, `IKF`; reverse `BR`, `NR`, `ISC`, `NC`, `IKR` | Set junction current, base loading, gain variation with current and large-signal curvature. Reverse transport affects saturation and recovery. Current gain printed at a test point does not directly set `BF`. | Forward Gummel curves (base and collector current versus base-emitter voltage at controlled collector bias), gain versus current, and reverse/saturation data if clipping matters. |
| `VAF`, `VAR`, `RB`, `RC`, `RE` | Set output conductance and voltage drops. They affect collector voltage swing at `C4_B5` and `C5_B6`, local gain and distortion. Base spreading resistance can also affect bandwidth and noise. | Output curves across collector voltage and base drive, and resistance or impedance data at relevant bias. |
| `CJE`, `VJE`, `MJE`, `CJC`, `VJC`, `MJC`, `TF`, `TR` and any bias-dependent charge parameters | Junction and stored charge affect phase, bandwidth and transient settling alongside the drawn C9–C11 and C16. Charge storage also affects recovery after saturation. | Capacitance versus bias, transition frequency versus current, and switching or recovery data. One capacitance or transition-frequency point cannot determine the full group. |
| `TNOM`, `EG`, `XTI`, `XTB` and any supported temperature terms | Describe parameter variation with temperature. Actual self-heating is a separate thermal model with dissipation, thermal impedance and ambient boundary. A fixed-temperature run is an assumed isothermal case. | Bias and dynamic data across temperature, plus thermal impedance and board environment if self-heating materially affects the intended result. |

## Exploratory fixture and simulation records

Use the EX/10 283 through-D values, ideal passive parts, and retain EH R31. Change one fixture variable at a time first, then test combinations that show large sensitivity. The values in this table are exploratory choices wherever tagged **Assumed**.

| Boundary | First fixture | Sensitivity and historical limit |
| --- | --- | --- |
| `N`–`V` | **Assumed** ideal 15 V directly across the board pins, with V as datum. Neither shared feed dynamics nor BA284 rail current is represented. | Test 12 V and 18 V separately as exploratory values. Inspect capacitor polarity and stress for each case. In a separate fixture use EH R74/C2 and specify B+, source impedance and shared load explicitly. Historical N–V and ripple are unknown. |
| Input | **Assumed** generator node `G` relative to V, zero DC offset and 1 kΩ series resistance from G to U. Use a 1 V AC phasor at G as transfer normalization for the linearized solve. Start a transient at 1 kHz and 100 µV peak at G and reduce amplitude to find the small-signal regime. | Test 150 Ω and 10 kΩ series resistance and log both G and U. Loading changes the effect of R31. These values do not characterize TF10015 or the switch network. |
| Output | **Assumed** 100 kΩ resistive load from P to V with no added fixture capacitance. Board R20 remains connected. | Repeat at 10 kΩ and 1 MΩ. If cable capacitance is investigated, record it as an additional independent assumption. D termination is unknown. |
| Feedback and gain | **Documented** R31, 18 kΩ S–U. Use open external T as the comparison case, then the documented 330 Ω and 120 Ω T–V branches, one at a time. | Treat these as local network configurations. S1a/S1b also vary drive, so holding source impedance fixed isolates the S1c effect. |
| Temperature and devices | **Assumed** 25 °C circuit temperature, with the model's nominal extraction temperature recorded separately. Use the named 2N3904 substitute for the first topology check or a separately pinned candidate identified by vendor and revision. | Use 15 °C and 40 °C as exploratory temperature cases and record the enabled temperature mechanisms. Repeat with a separately identified alternate model. Fitted junction temperatures and spread are unknown. |
| Initial state | **Assumed** solve the DC operating point at the fixture bias first and initialize each ideal capacitor to its solved terminal difference. Start the AC or sine test from that state. | Treat power-on as a separate run with recorded rail waveform, precharge and input timing. The historical start-up conditions are unknown. |

Preserve the schematic/value case, exact model source and digest, simulator version, solver/integration options, units, actual voltage/current observations, time-step limits, analysis parameters and failures with the results. A generic model run verifies a chosen fixture and solver workflow. It cannot certify hardware gain or distortion.

## Future validation plan

### Internal consistency with the chosen SPICE model

| Check | Procedure and expected invariant |
| --- | --- |
| Connectivity audit | Compare the future deck against the 14 nodes and 25 board components above. Assert each transistor's C/B/E ordering and every capacitor endpoint, recorded polarity, and unit. Verify S–U R31 and exactly one external T case. Confirm N/V supply and return, and preserve the separate BIAS and E4 junctions. |
| DC operating point | With ideal capacitors, zero input DC and a resistive P-to-V load, verify U, S and P have zero DC relative to V, and T is at V through R19. Check KCL residuals at every non-reference node and confirm N supply current equals the board currents into R11, R13 and TR6 collector in the board-pin fixture. Record all terminal voltages, capacitor bias, collector/base/emitter currents and power. |
| Bias regions | At each transistor record VBE, VBC, VCE and current against the selected device model and its operating limits. Confirm a candidate quiescent solution has the expected forward conduction and reverse-biased base–collector junctions before using it as a linear amplifier reference. Flag cutoff, saturation, reversed polarized-capacitor bias or out-of-model stress. This is a plausibility check, not a measured operating point. |
| AC sweep | From the same DC solution, sweep logarithmically over the coupling roll-off, passband and high-frequency roll-off. An initial assumed sweep is 1 Hz to 1 MHz with 50 points per decade, extended or densified when needed. Record magnitude and phase of P/G and P/U, and current into U with a stated sign. For the stated fixture the zero-frequency input-to-output response vanishes with ideal coupling caps. |
| Sine and harmonics | Run the fixture sine to periodic steady state, then compare its fundamental with the AC prediction for the same G and U reference nodes. Reduce amplitude and check convergence to the small-signal gain and phase. For harmonic distortion, record the fundamental and harmonic RMS values over whole settled cycles on a uniform grid or use a consistent sine fit. Start with harmonics 2–10, record that bandwidth, and compute THD as root-sum-square of the higher harmonics divided by the fundamental. Increase the harmonic order or check residual energy when the reported value depends on that cutoff. Verify stability under a finer sample grid, longer window and smaller solver time step. Track clipping separately as drive increases. |
| Gain settings | Compare open, 330 Ω and 120 Ω at identical source, load, model, temperature and rail. DC internal nodes must be unchanged in the ideal-capacitor limit because C17 isolates T. The local AC T shunt must follow the symbolic impedance in the mathematics report. Record full stage gain for each case without imposing service-table gains or assuming the same ordering over every frequency. |
| Sensitivities | Repeat DC/AC and selected sine tests for the specified supply, temperature, transistor-model, source, load and capacitor cases. Inspect changes in bias, gain, corner frequencies, phase and harmonics. Record the inputs and outcomes for every failed or clipped case. |
| Numerical reproducibility | Rerun with smaller transient steps and tighter current/voltage tolerances and compare spectra and operating points. Check AC versus vanishing-amplitude transient. Record the observed numerical floor and convergence history. If an initialization aid or continuation strategy is needed, record it and check the final solution with the intended circuit and conditions. |

These tests derive their invariants from the [board node table](#nodes-and-board-connectivity) and [circuit mathematics](04-circuit-mathematics.md). Choose numerical convergence criteria from repeatability and the intended error budget when implementing the tests. No electrical acceptance thresholds have been measured.

### Validation against hardware

1. Identify the module serial, board marks and fitted values, confirm U/P/S/T/N/V continuity and gain-contact wiring, and capture N–V voltage, quiescent current and the transistor terminal voltages relative to V. Compare the same nodes in the model before adjusting dynamic parameters.
2. Record the driving source impedance and D load, temperature, switch setting and gain reference. With those fixtures duplicated, measure U-to-P magnitude and phase and compare across the documented T states. Measure A/B-to-D separately when the transformer and full switch network are included.
3. At recorded input amplitude and frequency, compare low-level gain, harmonic amplitudes and clipping or recovery. Establish tolerances from instrument uncertainty, component spread and repeated module measurements. Keep independent traces for validation after calibration.

## Remaining evidence by impact

| Priority | Missing evidence | Why it matters |
| --- | --- | --- |
| 1 | Fitted board issue, C12/C13/C17 markings, transistor identities, N–V rail and DC voltages/currents | Establishes the modeled population and whether the quiescent solution represents the hardware. |
| 2 | Effective U source impedance, D load and complete EK20149, with independently recorded U/P AC and sine traces | These boundaries set the action of R31, input/output coupling and observable gain. Needed to compare stage-level results and interpret sensitivity positions. |
| 3 | BC184C device curves over bias and temperature, capacitor impedance/leakage and spread | Needed to distinguish transistor curvature, charge storage, bias drift and passive effects in distortion and bandwidth. |
| 4 | TF10015 data, complete EH/console wiring, rail-sharing behaviour and remaining EQ/output evidence | Needed before extending a verified local stage into an A/B-to-D or full-channel reference. |

## Verification

On WSL2 Linux 6.18.58.1 the 25 components and 14 nodes were compared with an independent transcription of AV p. 2. The disputed values were rechecked against AV pp. 3 and 5 and the feedback, gain and supply branches against EH10067. The TR4 divider elimination and residual derivative, and the C17/T shunt admittance and limits, were checked with SymPy. Relative links and PDF page fragments, table widths, Mermaid syntax and the documentation diff were checked. No electrical simulations, builds or hardware measurements were performed.
