# AS-02 — Neve 31102 signal path

[Issue #2](https://github.com/kazeed/amber-signal/issues/2) · [Block diagram](diagrams/31102-signal-path.md) · [AS-01 source inventory](01-source-inventory.md) · [AS-01 source gaps](01-source-gaps.md)

EH10067 shows a microphone preamplifier ending at module terminal **D** and a separate line input at module terminal **M**. M enters a cropped line block whose visible K lead feeds the EQ and an alternate path to S3. The cropped right edge interrupts the trace from the S3 common to the BA283/AV output amplifier input. The output amplifier itself can be traced through LO1166 and the phase switch as far as the surviving conductors.

## Sources and scan reconstruction

Page numbers refer to PDF order, starting at 1. Identifiers in the report refer to EH10067 unless explicitly attributed to a board schematic.

| Key | Source | Drawing or service material |
| --- | --- | --- |
| EH | [Neve31102scan.pdf](research/sources.md#neve-31102) | EH10067, all five scans. P. 4 shows issues 1–5, with issue 5 dated 1 February 1978 and first use on A3797-8. |
| AV | [0283-allvers.pdf](research/sources.md#neve-ba283) | EX/10 283 schematic on p. 2, with changes through D. AV/AVA, AM/AMA and NV service sheets on pp. 3–5. |
| 284 | [0284_preamp_2x_EQ_amp_EX10284+doc.pdf](research/sources.md#neve-ba284) | B284/BA284 service sheet on p. 1 and EX/10,284 schematic on p. 2, with changes through C. |

The five upright tiles form an upper pair (pp. 1 and 2), a lower pair (pp. 3 and 4), and a central overlap (p. 5). To align them, render EH at 216 dpi, rotate each raster 90° counterclockwise, and match shared features. The following pixel offsets are approximate positions of the tile top-left corners relative to p. 1. Small rotations and distortions remain. The named anchors let a reader reproduce the joins by comparing the original pages.

| Tile | Offset x, y | Overlap anchors and recovered areas |
| --- | --- | --- |
| EH p. 1 | 0, 0 | Upper left. Drawing number, TF10015, S1, mic amplifier pin groups, D and M. |
| EH p. 2 | 2047, 123 | Upper right. M and the line feed continue across the overlap with p. 1. C2, R82 and the BA194/A runs are shared landmarks. S3, BA182/A, BA283/AV output, T3 and S9 are visible. |
| EH p. 3 | −11, 1373 | Lower left. Continues S1 from p. 1 at the lower contact rows and R8/R9. Adds the bottom of EK20149, the switch table fragment and left side of BA205. |
| EH p. 4 | 1970, 1449 | Lower right. BA182/A, S7 and BA284 D/L and A/H match p. 2. BA205 crosses from p. 3. BA211/A, S8, S10 and the issue strip fix the lower-right alignment. |
| EH p. 5 | 737, 1021 | Central overlap. EK20149 and BA194/A S4 overlap pp. 1–3. S5/RV1 and BA205 overlap p. 3, while the BA284 C/E/K/M and BA205 runs tie into p. 4. |

The mosaic is an alignment aid. The trace uses original tiles to resolve overlaps and distinguish junction dots, crossings and cable shields. **Confirmed** indicates a drawn connection or board function, including connections recovered across overlapping tiles. **Inferred** indicates a functional interpretation or plausible relationship beyond the visible wiring. **Unresolved** identifies a conductor, junction or assembly detail with insufficient evidence.

## Microphone and sensitivity network

A and B go to TF10015 primary pins 7 and 8. The two secondary windings span pins 1–3 and 2–4. The straps join 1 + 2 at secondary hot and 3 + 4 at return. EH dots pins 7, 1 and 2, so the secondary hot relative to return is in phase with A relative to B. C1 (1 nF) in series with R87 (2.2 kΩ) shunts that secondary. Transformer terminal 6 has an earth symbol. Secondary return joins the B− network, which runs through BA284 V and BA283/AV V. [EH p. 1, TF10015, C1/R87 and V](research/sources.md#neve-31102) — source PDF p. 1 · [EH p. 2, B−](research/sources.md#neve-31102) — source PDF p. 2

EK20149 gangs S1a, S1b and S1c. S1a receives the secondary hot conductor, S1b feeds BA283/AV U, and S1c carries its gain contact T. The traced contact rows give these paths:

- **Upper contact group.** S1a selects the common bus to BA284 U. BA284 T has a fixed 91 Ω return through R51. BA284 P feeds the upper S1b contacts directly or through taps on R4 (3.9 kΩ), R5 (3.3 kΩ) and R6 (2.7 kΩ). R7 (2.7 kΩ) connects the ladder end to return. S1b sends the selected tap to BA283/AV U.
- **OFF row.** The S1a OFF contact still shares the BA284 U bus. The corresponding S1b contact goes to return through R2 (1.5 kΩ), with no drawn feed from BA284 P to that contact.
- **Lower contact group.** S1a reaches S1b through the lower-row network, bypassing the BA284 input amplifier. The first three rows have direct series links. The remaining six introduce series attenuation. The shunt connections are listed below.
- **BA283/AV gain.** S1c selects the R11 (120 Ω) or R16 (330 Ω) branch on the wired rows. The R11 branch is drawn at the top row and the row marked 50, and R16 at the next row in each group. Their common return is shown on the cable shield at 6, bonded to V at the board end. Other visible S1c contacts lack a resistor connection.

[EH p. 1, S1a–c and R2/R4–R16](research/sources.md#neve-31102) — source PDF p. 1 · [EH p. 3, EK20149 and lower contact rows](research/sources.md#neve-31102) — source PDF p. 3 · [EH p. 5, overlap](research/sources.md#neve-31102) — source PDF p. 5

| Lower row, top to bottom | Series from S1a | Shunt to B− at S1b |
| --- | --- | --- |
| 50 | Wire | None drawn |
| Between 50 and 40 | Wire | R8, 18 kΩ |
| 40 | Wire | R9, 12 kΩ |
| Between 40 and 30 | R12, 2.2 kΩ | R10, 3.9 kΩ |
| 30 | R14, 3.3 kΩ | R13, 1.8 kΩ |
| Between 30 and −20 | R17, 3.9 kΩ | R15, 1 kΩ |
| −20 | R19, 4.3 kΩ | R18, 510 Ω |
| Between −20 and −10 | R85, 4.7 kΩ | R28, 300 Ω |
| −10 | R86, 4.7 kΩ | R20, 160 Ω |

The printed scale is sparse and headed dBm. The contact geometry and component values alone do not establish measured module gain, a full mechanical detent schedule or switching transients. [EH pp. 1, 3 and 5, EK20149](research/sources.md#neve-31102) — source PDF p. 3

The BA284 input section is T1–T3, with input U through board C1, output P through board C8, and a feedback takeoff at S. The BA283/AV NV section is TR4–TR6, with input U through board C8, output P through board C15 and feedback takeoff at S. EH shows external feedback S–U via R30 (15 kΩ) for BA284 and R31 (18 kΩ) for BA283/AV. Board T–V networks control local gain. BA283/AV P is wired directly to module **D**, labelled MIC PRE EQ O/P. [284 pp. 1–2, EX/10,284](research/sources.md#neve-ba284) — source PDF p. 2 · [AV pp. 2, 3 and 5, EX/10 283](research/sources.md#neve-ba283) — source PDF p. 2 · [EH p. 1, D/R30/R31/R51](research/sources.md#neve-31102) — source PDF p. 1

## Line input and equalization

Module **M** (LINE I/P) continues to pin B of the top-edge block. A and J on that block go to B+ and B− respectively. K feeds R84 (180 Ω) and a shielded line feed. The block label and internal circuit are incomplete in the scan. The line feed splits before C18: one leg goes through C18 and R73 to the upper S3 contact, with R82 to B− between the two components. The other reaches BA205 F and R32 at S5a. The cable shield is shown bonded to BA284 V. A D-to-M patch or selector could be external to the module, but no such connection is visible in EH10067. [EH pp. 1–2, D, M, top-edge block A/B/J/K, R84, C18, R82/R73 and S3](research/sources.md#neve-31102) — source PDF p. 2 · [EH pp. 3–5, R32 and BA205 F](research/sources.md#neve-31102) — source PDF p. 5

- **S5 and BA205.** S5a/b select C3–C5 and C6–C8 respectively, across the two ends of RV1. The line feed reaches S5a through R32. S5b common goes to BA205 H through R40. BA205 J joins the RV1 wiper and the R33/R34 branches at the S5 OFF contacts. BA205 F and K are shunted separately to B− by R49 and R50. The low-frequency S6a/b sections select BA205 E/D/C/B and R/S/T/U taps, with R41–R48 and BA205 A/V at the ends. RV2 ends join the A/V networks and its wiper joins BA205 L and the S6 position-1 network. The surviving S6 switch table lists OFF, 35, 60, 110 and 220 and cites EK20065. [EH pp. 3–5, S5/S6, RV1/RV2 and BA205](research/sources.md#neve-31102) — source PDF p. 5
- **BA284 EQ amplifiers.** EX/10,284 identifies T4–T6 as C input to E output and T7–T9 as K input to M output. EH wires BA205 M/H to BA284 C/E, with C9 across C–E and R52 loading E to return. BA284 E also goes to BA211/A B. BA284 K/M connect to BA211/A E/C, with C10 across K–M and R65 loading M to return. BA284 E and M are the ends of RV3. These connections describe the external network around the amplifiers. The BA205 and BA211/A internals are needed to follow each active EQ setting. [EH pp. 4–5, BA284/BA205/BA211/A, C9/C10, R52/R65 and RV3](research/sources.md#neve-31102) — source PDF p. 4 · [284 p. 2, EX/10,284, T4–T9](research/sources.md#neve-ba284) — source PDF p. 2
- **BA211/A.** The RV3 wiper feeds S8 common. S8 selects among BA211/A T/V/S/H/M/J and the position-1 OFF branch, with R66–R71 across the taps. The BA211/A E and BA284 K node also reaches S10 through cable 14. S10 HI Q shows a switched path through R81 (7.5 kΩ) to BA211/A P, with the cable shield drawn to earth. Centre-frequency values and the change in Q require further evidence. [EH p. 4, BA211/A, S8, S10 and cable 14](research/sources.md#neve-31102) — source PDF p. 4
- **High-pass interface.** BA284 M reaches S7a common through R72. S7a/b select BA182/A S/A/C/B and V/U/D/T, with R56–R63 across the tap networks and BA182/A R on B−. C19 spans the S7 position-1 OFF contacts. The S7b position-1 net also goes to a partially cropped B− resistor. S7b common continues to S4a and S4b commons. The crossing of the R72 run with that common net on p. 4 lacks a distinct junction dot. The trace keeps the two drawn routes visible and leaves a tie at the crossing unresolved. [EH pp. 2 and 4, BA182/A, R72, S7a/b and C19](research/sources.md#neve-31102) — source PDF p. 4
- **Low-pass interface and S3.** S4a selects BA194/A N/M/J/H/K/L. Its common is shared with S4b common and the S7b common run. S4b selects the A/B/C/D network with R35–R38. S4c selects the V/U/T/S network with R53–R55 and R64. BA194/A R goes to B−. S4c common goes to the lower S3 contact and to BA194/A L, the S4a position-6 OFF contact. Thus position 6 provides a visible contact path around the low-pass card. The switch-table fragment gives 6, 8, 10, 14 and 18 kHz, then OFF, and cites EK20107. The inferred active EQ route runs through the BA205/BA284/BA211/A networks, then the BA182/A and BA194/A interfaces to S3. Dedicated card schematics are needed to establish active tap paths. [EH pp. 1–5, BA194/A, S4a–c and S3](research/sources.md#neve-31102) — source PDF p. 2 · [EH p. 3, S4 switch table](research/sources.md#neve-31102) — source PDF p. 3

## Output amplifier, transformer and power

S3 common leaves the right edge on the R80 (5.1 kΩ) shunt net. BA283/AV **L** appears on a separate cropped lead above it. L is the AM output amplifier input through board C1/R1 to TR1. The two cropped leads suggest an output feed from S3 to L, but EH gives no visible join or intervening wiring. F is the C7-coupled unbalanced output on EX/10 283 and its EH lead also runs out of the scan. [EH p. 2, S3/R80 and BA283/AV F/L](research/sources.md#neve-31102) — source PDF p. 2 · [AV pp. 2–4, EX/10 283 and AM/AMA service description](research/sources.md#neve-ba283) — source PDF p. 4

The BA283/AV output stage is the TR1–TR3 AM section. EH links A and J to B− and connects K to return through series R77 (620 Ω) and C13. The service sheet describes K–J gain adjustment and the A–J link's effect on bias current under load. Internal AC feedback uses board C4. B is the common collector output and connects to T3 LO1166 primary 1. Primary 3 shares the BA283/AV M supply node and test point. It is fed from B+ through R78 (12 Ω), with C14 and C15 to B−. Secondary 5/8 has a series R79 (1.5 kΩ)–C16 (10 nF) shunt and feeds cross-wired S9a/b for polarity reversal. The switched pair and shield details continue beyond the right edge around cable callout 12. The visible wiring does not identify a complete external connector pinout or load. [EH p. 2, BA283/AV, R77–R79, T3, T.P., C13–C16 and S9](research/sources.md#neve-31102) — source PDF p. 2 · [AV pp. 2–4, EX/10 283, TR1–TR3 and LO1166](research/sources.md#neve-ba283) — source PDF p. 2

The preamp B+ feed runs through R74 to BA284 N and BA283/AV N, bypassed by C2 to B−. A separate B+ branch runs through R75 to BA284 EQ supply pins D/L, bypassed by C11, with A/H on B−. B− also serves as the signal reference at the documented return and shield bonds. T3 supply is the R78 branch described above. The scan shows B+ and B− labels, earth symbols, and shield bonds at specific points. Their complete module and console bonding, supply voltage and external loading require further documentation. [EH pp. 1–2 and 4, R74/R75/R78, C2/C11/C14/C15, B+/B− and BA284 pin groups](research/sources.md#neve-31102) — source PDF p. 2 · [284 p. 2, power pin groups](research/sources.md#neve-ba284) — source PDF p. 2

## Traceability matrix

Source keys above resolve to the PDF filenames. A dash in the last column means no additional evidence is needed for the connection as stated. Board-family functions remain subject to fitted revision.

| Source node or terminal | Destination node or terminal | Intervening component or functional block | Source evidence | Confidence | Missing evidence |
| --- | --- | --- | --- | --- | --- |
| Module A/B | TF10015 7/8 | Mic primary wiring, pin 7 dotted | EH p. 1, A/B and TF10015 | Confirmed | — |
| TF10015 pins 1 and 2 | TF10015 pins 3 and 4, respectively | Separate secondary windings 1–3 and 2–4, dotted at 1 and 2 | EH p. 1, TF10015 coil symbols and dots | Confirmed | Turns ratio and winding parameters |
| TF10015 1 + 2 | S1a common | Parallel hot strap and conductor | EH p. 1, TF10015 and cable 1 | Confirmed | — |
| TF10015 1 + 2 | TF10015 3 + 4 | Series C1/R87 across the secondary | EH p. 1, C1/R87 | Confirmed | — |
| TF10015 3 + 4 | B− | Parallel return strap and V nodes | EH pp. 1–2, TF10015, BA284/BA283 V and B− | Confirmed | — |
| TF10015 6 | Earth symbol | Transformer earth connection | EH p. 1, TF10015 pin 6 | Confirmed | Full chassis and console bonding |
| S1a common, upper group | BA284 U | High-sensitivity contact bus | EH p. 1, S1a and cable 3 | Confirmed | Complete EK20149 detent schedule |
| BA284 U | BA284 P | T1–T3, board C1/C8, T–V via EH R51, S–U via EH R30 | 284 pp. 1–2, EX/10,284. EH p. 1, R30/R51 | Confirmed | Fitted board revision and gain under module loading |
| BA284 P | S1b common | Direct upper contacts and R4–R7 ladder taps | EH p. 1, S1b and cables 4/5 | Confirmed | EK20149 contact schedule |
| S1a common, lower group | S1b common | Direct and attenuated EK20149 rows | EH pp. 1, 3, 5, R8–R10, R12–R15, R17–R20, R28/R85/R86 | Confirmed | Complete scale and measured sensitivity per detent |
| S1b OFF contact | B− | R2 shunt | EH p. 1, S1b/R2 | Confirmed | Switching behaviour during transition |
| S1b common | BA283/AV U | Switched microphone feed | EH p. 1, cable 5 and U | Confirmed | — |
| BA283/AV T | BA283/AV V | S1c, R11/R16, cable 6 return | EH pp. 1, 3, 5, S1c and cable 6. AV p. 5, NV gain control | Confirmed | Complete detent schedule and contact timing |
| BA283/AV U | BA283/AV P | NV, TR4–TR6, board C8/C15, S–U via EH R31 | AV pp. 2, 3, 5, EX/10 283. EH p. 1, R31 | Confirmed | Fitted board revision |
| BA283/AV P | Module D | MIC PRE EQ O/P | EH p. 1, P and D | Confirmed | External load |
| Module D | Module M | Possible console routing | EH pp. 1–2, separate terminal traces | Unresolved | Console harness or connector drawing |
| Module M | Cropped block B | LINE I/P conductor | EH pp. 1–2, M and block B | Confirmed | Full block identifier, internals and option history |
| Cropped block B | Cropped block K | Functional line block | EH p. 2, upper-edge crop | Inferred | Full block drawing and internal circuit |
| Cropped block A/J | B+/B− | Labelled supply and return | EH p. 2, block A/J | Confirmed | Block data and rail specification |
| Cropped block K | Line feed before C18 | R84 and shielded conductor, shield to BA284 V | EH pp. 1–2, block K, R84 and C18 | Confirmed | Internal connection from block B to K |
| Line feed before C18 | S3 upper contact | C18 then R73, with R82 to B− after C18 | EH pp. 1–2, C18/R82/R73 and S3 | Confirmed | Panel marking and installed routing beyond S3 |
| Line feed before C18 | BA205 F and S5a common | F directly and S5a through R32 | EH pp. 1, 3–5, C18, BA205 F and R32 | Confirmed | — |
| S5a/b commons | BA205 H/J | C3–C8/RV1, R40 from S5b common, and the R33/R34 OFF branches to J | EH pp. 3–5, S5 and RV1 | Confirmed | S5 frequency/contact schedule and BA205 internals |
| BA205 F/K | B− | R49/R50, with common return between them | EH pp. 1, 3–5, F/K, R49/R50 and BE wire | Confirmed | — |
| BA205 LF pins | S6a/b and RV2 | R41–R48, S6 contacts and RV2 | EH pp. 3–5, S6/EK20065 and BA205 | Confirmed | Full EK20065 and BA205 internals |
| BA205 M/H | BA284 C/E | Direct wires, C9 across C–E and R52 from E to B− | EH pp. 4–5, BA205/BA284, C9/R52 | Confirmed | — |
| BA284 C | BA284 E | EQ amplifier T4–T6 | 284 p. 2, EX/10,284 | Confirmed | Fitted board revision |
| BA284 E/K/M | BA211/A B/E/C | Three wires, RV3 across E/M, C10 across K–M and R65 from M to B− | EH p. 4, RV3, BA211/A and BA284 | Confirmed | BA211/A internals and transfer through selected taps |
| BA284 K | BA284 M | EQ amplifier T7–T9 | 284 p. 2, EX/10,284 | Confirmed | Fitted board revision |
| RV3 wiper | BA211/A T/V/S/H/M/J network | S8 and R66–R71, position 1 OFF | EH p. 4, V/W wire, S8 and BA211/A | Confirmed | S8 centre-frequency schedule and BA211/A internals |
| BA284 K and BA211/A E | BA211/A P | S10 and R81 through cable 14, shield to earth | EH p. 4, S10 HI Q/R81 | Confirmed | Q change and full switch documentation |
| BA284 M | S7a common | R72 | EH pp. 2, 4, BA284 M, R72 and S7a | Confirmed | Whether R72's lower lead also ties to the crossing S7b net |
| S7a/b | BA182/A S/A/C/B and V/U/D/T | R56–R63, C19 across OFF contacts, BA182/A R on B− | EH pp. 2, 4, S7a/b and BA182/A | Confirmed | S7 schedule, card internals and clipped resistor on S7b position-1 return |
| S7b common | S4a/b commons | GY/GN conductor | EH pp. 2, 4–5, S7b, S4a/b | Confirmed | — |
| R72 lower lead | S7b common | Crossing without a distinct junction dot | EH p. 4, R72 and GY/GN | Unresolved | Clearer print or continuity measurement |
| S7b position 1 | B− | Partially cropped resistor | EH pp. 2, 4, S7b, C19 and B− | Confirmed | Resistor identifier and value |
| S4a/b/c | BA194/A taps | R35–R38, R53–R55/R64, BA194/A R on B− | EH pp. 1–3, 5, S4 and BA194/A | Confirmed | Full EK20107 and BA194/A internals |
| S4c common and BA194/A L | S3 lower contact | O conductor. L also connects to S4a position 6 | EH pp. 2, 5, S4a/c and S3 | Confirmed | — |
| Line-feed EQ branch | S3 lower contact | Functional route through EQ and engaged filter cards | EH pp. 1–5, S3–S8 and the EQ/filter pin groups. 284 p. 2, T4–T9 | Inferred | Card internals, switch schedules and R72 crossing |
| S3 common | B− and right crop | R80 shunt and continuing shielded conductor | EH p. 2, S3, cable 9 and R80 | Confirmed | Far end of conductor and complete shield termination |
| S3 common | BA283/AV L | Candidate interconnect at cropped right edge | EH p. 2, S3/R80 and L/cable 10 | Inferred | Both continuations, intermediate wiring and loading |
| BA283/AV L | BA283/AV B and F | AM, TR1–TR3. F is the board C7-coupled output | AV pp. 2–4, EX/10 283. EH p. 2, F/B/L | Confirmed | F destination and fitted output-stage revision |
| BA283/AV K/A/J | B− | K via R77/C13. A and J linked | EH p. 2, K/A/J, R77/C13. AV p. 4, AM gain and A/J link | Confirmed | Fitted bias and gain under load |
| BA283/AV B | LO1166 primary 1 | Common collector output | EH p. 2, T3/B. AV p. 2, EX/10 283 | Confirmed | Winding data and operating conditions |
| B+ | LO1166 primary 3, BA283/AV M and T.P. | R78, C14/C15 to B− | EH p. 2, T3, M, T.P. and R78 | Confirmed | Rail voltage and winding DC conditions |
| LO1166 secondary 5/8 | S9a/b | R79–C16 secondary shunt and crossed phase contacts | EH p. 2, T3, R79/C16 and S9 | Confirmed | Transformer ratio and external load |
| S9a/b outgoing pair and cable shields | Off-page destinations | Cable runs near 11 and 12 | EH p. 2, right crop. EH p. 4, cropped issue 2 change entry | Unresolved | Output terminal identifiers, screen bonds and full change entry |
| B+ | BA284 N and BA283/AV N | R74, C2 to B− | EH pp. 1–2, N, R74/C2. 284 p. 2 and AV p. 2, N/V | Confirmed | Rail voltage, supply impedance and external return routing |
| B+ | BA284 D/L | R75, C11 to B−, A/H on B− | EH pp. 2, 4, D/L, A/H and R75/C11. 284 p. 2, D/A and L/H | Confirmed | Rail voltage and external return routing |

## Evidence still needed

1. **EH10067 perimeter and change notes.** Recover the top-edge line block identity, right-edge continuations at BA283/AV F/L, S3, S9, both supply rails and the S7b position-1 resistor. The clipped note beside the filters mentions bleed resistors, and the issue 2 strip mentions 11, 12 and 14. The surviving text leaves their full instructions open. Resolve the R72/GY-GN crossing from a clearer print or continuity evidence. [EH pp. 2 and 4](research/sources.md#neve-31102) — source PDF p. 4
2. **Switch and card references.** Obtain EK20149, EK20107, EK20065 and the remaining switch schedules. The S4/S6 table fragment and visible OFF contacts establish some settings. Complete frequency selection, wiper behaviour and internal routes need those schedules and the BA194/A, BA182/A, BA205 and BA211/A board drawings. [EH pp. 1–5](research/sources.md#neve-31102)
3. **Fitted assemblies.** EX/10 283 and EX/10,284 establish board terminals and stage functions. EH does not date the installed board builds or resolve the AV/AVA output transistor and capacitor differences, BA283 input capacitors or BA284 capacitor discrepancies listed in AS-01. BA284 board C7/C8 also read 22 µF/16 V on the schematic and 25 µF/16 V in the parts list. Preserve the alternatives until a revision-matched assembly list or serial-identified hardware resolves them. [AV pp. 2–5](research/sources.md#neve-ba283) — source PDF p. 2 · [284 pp. 1–2](research/sources.md#neve-ba284) · [AS-01 discrepancies](01-source-gaps.md#discrepancies)
4. **Console wiring and transformer data.** Recover the connector and harness drawings to establish any D-to-M path, the line block options, output termination and local versus console bonding. Fitted TF10015 and LO1166 winding, loading and core data remain open. AS-12 records the later source investigation and the measurement plan. [EH pp. 1–2](research/sources.md#neve-31102) · [AS-01 modelling gaps](01-source-gaps.md#missing-references-for-modelling) · [AS-12 transformer evidence](12-transformer-modelling.md)

The next Kanban task should obtain a revision-matched uncropped EH10067 and EK20149, or record continuity and fitted parts from a serial-identified module if the drawings remain unavailable. Prioritize a verified A/B-to-D wiring and gain schedule with documented TF10015 loading before selecting a first circuit simulation stage. Measure or recover the D–M and S3–L interconnects before modelling a complete channel.

## Verification

The five EH10067 pages were rendered with PyMuPDF on WSL2 Linux 6.18.58.1 and registered in memory with OpenCV feature matching and approximate similarity transforms. Overlap anchors and disputed crossings were inspected against the original tiles. The BA284 and BA283/AV stage assignments were checked against both board schematics and the applicable service sheets. This is a documentary trace. No electrical measurement, circuit simulation or software build was performed.
