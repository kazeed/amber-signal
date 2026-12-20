# AS-03 — BA283/AV and BA284 in the Neve 31102

[Issue #3](https://github.com/kazeed/amber-signal/issues/3) · [AS-01 inventory](01-source-inventory.md) · [AS-01 source gaps](01-source-gaps.md) · [AS-02 signal path](02-signal-path.md)

EH10067 names both amplifier cards and shows wiring to both BA283/AV sections and all three BA284 sections. One mic path uses BA284 T1–T3 ahead of BA283/AV TR4–TR6. Other sensitivity rows feed TR4–TR6 via the switch network. BA283/AV P goes to module D, the mic pre-EQ output. In the EQ area, BA284 T4–T6 and T7–T9 have separate signal ports. BA283/AV TR1–TR3 takes its input at board L and drives LO1166 from board B. The fitted board revisions and the full module interconnect remain open. [EH10067 pp. 1–2 and 4–5](research/sources.md#neve-31102) · [EX/10 283 p. 2](research/sources.md#neve-ba283) — source PDF p. 2 · [EX/10,284 p. 2](research/sources.md#neve-ba284) — source PDF p. 2

## Evidence and scope

| Key | Original source | Revision and use |
| --- | --- | --- |
| EH | [Neve31102scan.pdf](research/sources.md#neve-31102) | EH10067. P. 1 shows mic card pins and S1. P. 2 shows the AM output wiring and rail distribution. Pp. 3 and 5 corroborate the sensitivity contacts and pp. 4–5 show the BA284 EQ connections. The cropped issue strip on p. 4 goes through issue 5, 1 February 1978. |
| AV | [0283-allvers.pdf](research/sources.md#neve-ba283) | EX/10 283, BA283 AM & AV, p. 2, dated 15 November 1971, CN 10,361, changes through D (23 November 1972). The AV/AVA sheet is p. 3, AM/AMA p. 4, and NV p. 5. Their references to EX10283 establish a drawing family. The pages do not establish which assembly issue was fitted to the EH module. |
| 284 | [0284_preamp_2x_EQ_amp_EX10284+doc.pdf](research/sources.md#neve-ba284) | EX/10,284, BA284, p. 2, dated 15 November 1971, CN 10,362, changes through C (15 November 1972). P. 1 contains the B284 layout, BA284 parts list and input-gain table. Its external-feedback text is clipped. |

Page references use one-based PDF order. All component references in the terminal and component matrices are board-local unless prefixed **EH**. In particular, module D is a signal output, BA283/AV D is the TR3 emitter node, and BA284 D is an EQ supply pin. BA283/AV M and BA284 M also refer to different nodes from module line input M.

## Five amplifier sections

| Board and section | Transistors | Signal, control and rail pins | Function in EH10067 | Primary evidence |
| --- | --- | --- | --- | --- |
| BA284 mic | T1–T3 | U input, P output, S feedback, T gain, N/V rails | First mic amplifier on the upper S1 contact group. P feeds S1b through the direct contacts and R4–R7 ladder. | 284 p. 2, T1–T3/C1/C7–C9. EH pp. 1, 3, 5, R30/R51 and EK20149. |
| BA283/AV NV | TR4–TR6 | U input, P output, S feedback, T gain, N/V rails | Takes the S1b feed and drives mic pre-EQ terminal D. S1c adjusts local gain on the wired rows. | AV pp. 2–3, TR4–TR6/C8/C14/C15/C17. EH pp. 1, 3, 5, D/R31/S1b/S1c. |
| BA284 first EQ amp | T4–T6 | C input, E output, D/A rails | Amplifier within the BA205 EQ network. The E node also reaches BA211/A B and one RV3 end. | 284 p. 2, T4–T6/C10/C17. EH pp. 2, 4–5, BA205 M/H, C9/R52 and BA211/A B. |
| BA284 second EQ amp | T7–T9 | K input, M output, L/H rails | Amplifier within the BA211/A network. Its M output feeds the S7 high-pass interface through R72. | 284 p. 2, T7–T9/C18/C25. EH pp. 2, 4, BA211/A E/C and C10/R65/R72. |
| BA283/AV AM | TR1–TR3 | L input, B collector output, F AC output, K gain, M/J rails, A bias option, C/D intermediate nodes | Drives LO1166 primary from B/M. The continuations of the L input and F output are cropped. | AV pp. 2–4, TR1–TR3/C4/C7, AM/AMA service. EH p. 2, R77/C13, R78 and T3. |

## Relationship checks

**Confirmed** means the cited source shows the relationship. **Contradicted** means the cited source shows a conflicting connection or population. **Unknown** means the cited material cannot determine it. These classifications concern the documented configuration.

| Claim tested | Finding | Source |
| --- | --- | --- |
| EH uses the NV and AM sections of BA283/AV. | **Confirmed.** EH shows N/V and U/P/S/T on the preamp side, and A/B/F/J/K/L/M on the output side. The AV service sheet identifies NV as TR4–TR6 and AM as TR1–TR3. | EH pp. 1–2, BA283/AV. AV pp. 2–3, EX/10 283 and AV/AVA description. |
| EH uses only the mic section of BA284. | **Contradicted.** EH also wires BA284 C/E/D/A and K/M/L/H into the EQ area. EX/10,284 gives both additional amplifier circuits. | EH pp. 1, 2, 4–5, BA284. 284 pp. 1–2, T1–T9. |
| Every mic sensitivity setting routes through BA284 U–P. | **Contradicted.** Lower S1a/S1b contact rows bypass the BA284 mic section. The upper group uses it and the OFF row has its own shunt. | EH pp. 1, 3, 5, EK20149 S1a–c. |
| The BA283/AV connector links P directly to L internally. | **Contradicted.** P is the AC-coupled NV output, L is a separate AM input, and the two sections have separate drawn rails. EH sends P to module D and L to the cropped right edge. | AV p. 2, P, L and rails N/V and M/J. EH pp. 1–2, D and L. |
| LO1166 is the specified load connection for the drawn AM stage. | **Confirmed.** EH wires B and M to the primary and draws the secondary snubber and phase switch. EX/10 283 corroborates B/M and the series secondary RC. | EH p. 2, T3, S9, R79/C16. AV p. 2, LO1166. |
| The AV/AVA p. 3 gain-boost sketch describes the EH AM gain wiring. | **Contradicted as a transcription of EH.** The service sketch shows E–F via R(F–E), and E to N via 80 µF/25 V and an unspecified R. EH instead shows AM K–J via R77/C13. E has no internal circuit drawn on EX/10 283. What the p. 3 sketch applied to remains **unknown**. | AV p. 3, gain-boost sketch. AV p. 2, terminal labels. EH p. 2, K, J and R77/C13. |
| S3 common reaches BA283/AV L, or module D reaches module M via the console. | **Unknown.** S3 and L leave the cropped edge on separate leads. EH gives D and M as distinct module ports. | EH pp. 1–2, D/M, S3, R80 and L. |
| One fitted BOM, TR3 mounting and a shared 1073/31102 implementation are established. | **Unknown.** EH supports the 31102 associations above. The available drawings do not identify a serial-numbered fitted population or compare it against a 1073 assembly. The AV/AVA sheet explains the remote-heatsink suffix without identifying the fitted TR3. | EH pp. 1–4, card labels and issue strip. AV pp. 2–4, drawing and service sheets. 284 pp. 1–2, parts list and drawing. |

### BA284 mic versus BA283/AV NV

| Claim tested | Finding | Source |
| --- | --- | --- |
| Identical on-board circuit topology | **Confirmed for the two drawings.** The U/P/S/T/N/V terminals and the transistor, resistor and capacitor nodes correspond, including AV C16 to BA284 C26. | AV p. 2, TR4–TR6/R9–R20/C8–C17. 284 p. 2, T1–T3/R1–R12/C1–C9/C26. |
| Identical component values | **Confirmed for nominal values and part types printed on the two schematic pages. Contradicted across the service lists.** For example, BA283NV C17 is listed at 330 µF/4 V, while its corresponding BA284 C9 is listed at 400 µF/4 V. Fitted equality is **unknown**. | AV pp. 2–3, 5, C12/C13/C17 and TR4–TR6. 284 pp. 1–2, C5–C9 and T1–T3. |
| Identical operating conditions in the 31102 | **Contradicted for the wired conditions.** N/V are shared, but EH gives the sections different S–U and T–V networks and different sources and output loads. The two DC operating points and measured gains are **unknown**. | EH pp. 1–3, TF10015, R30/R31/R51/R74, EK20149 and D. AV p. 2, N/V and U/P/S/T. 284 p. 2, corresponding pins. |

## Terminal map

### BA283/AV

The map covers every letter in the AV p. 3 connector sketch. Board connections are from EX/10 283, AV p. 2, except the E/H/R sketch-only entries. EH observations describe the visible module wiring.

| Pin | Board node or component | EH connection or limit |
| --- | --- | --- |
| A | AM. Free end of R7, 47 Ω, from TR3 emitter D. | Linked to J at B− (p. 2). |
| B | AM. Common collectors of TR2/TR3, positive ends of C4 and C7. | T3 LO1166 primary 1 (p. 2). |
| C | AM. TR2 emitter and TR3 base, with R6 to J. | No separate external connection shown (p. 2). |
| D | AM. TR3 emitter, upper end of RV1, R7 and C6 negative. | No separate external connection shown. Module D is wired to BA283/AV P (pp. 1–2). |
| E | Connector position. AV p. 3 gain-boost sketch shows E–F and E–N networks. | Internal node unknown on EX/10 283. No EH connection visible (pp. 1–2). |
| F | AM. AC output from B through C7, with R8 to J. | Violet lead leaves the crop (p. 2). Destination unknown. |
| H | Connector position on AV p. 3. | Internal node and external use unknown on the surviving drawings. |
| J | AM return for R4, R6, R8 and RV1. | B−, linked to A. Return for EH R77/C13 and supply capacitors C14/C15 (p. 2). |
| K | AM. TR1 emitter, R4 to J, C3 to base, and feedback from C4 via R5 in parallel with C5. | Series EH R77 (620 Ω) and C13 (100 µF/25 V) to J/B− (p. 2). |
| L | AM signal input through C1 and R1 into TR1 base. | Cable 10 lead leaves the crop. S3-to-L join unknown (p. 2). |
| M | AM positive supply. R3 feeds TR1 collector and TR2 base. C6 connects M to D. | LO1166 primary 3 and test point, fed by EH R78 (12 Ω) with C14/C15 to B− (p. 2). |
| N | NV positive supply. Feeds R11/R12 to TR4 collector, R13 to TR5 collector, and TR6 collector. | Shared with BA284 N after EH R74 (270 Ω). EH C2 to B− (pp. 1–2). |
| P | NV output through C15 from TR6 emitter, with R20 to V. | Direct to module terminal D (p. 1). |
| R | Connector position on AV p. 3. | Internal node and external use unknown on the surviving drawings. |
| S | NV feedback takeoff through C14 from TR5 emitter, with R16 to V. | EH R31 (18 kΩ) from S to U (p. 1). |
| T | NV gain contact through C17 to TR4 emitter. R19 returns T to V. | S1c selects EH R11 (120 Ω) on the top and 50-marked rows and R16 (330 Ω) on the next row in each group. The shared resistor return is on the cable 6 shield bonded to V (pp. 1, 3, 5). |
| U | NV input through C8 to TR4 base, with R9 to V before C8. | S1b common and the U end of EH R31 (p. 1). |
| V | NV return for R9/R15/R16/R18/R19/R20 and C11/C12/C13/C16. | B−, shared with BA284 V and the mic secondary return. Gains and cable shields return as shown (pp. 1–2). |

### BA284

The map covers all lettered electrical terminals on EX/10,284, 284 p. 2. Repeated labels at the ends of the same rail represent the same drawn node. The p. 1 layout does not supply a complete independent connector assignment for positions absent from the schematic.

| Pin | Board node or component | EH connection or limit |
| --- | --- | --- |
| A | T4–T6 return for R13/R16/R19/R21/R22 and C13/C15/C16. | B−, joined to H. Returns EH R52 and R65 (pp. 2, 4). |
| C | T4–T6 input. C10 to T4 base, R13 to A before C10. | BA205 M and EH C9 (470 pF) to BA284 E (pp. 4–5). |
| D | T4–T6 positive rail. R15 and R18 feeds, T5/T6 collectors. | Joined to L at EH R75 (120 Ω) feed, bypassed by EH C11 (470 µF/25 V) (pp. 2, 4). |
| E | T4–T6 output. C17 from T6 emitter. | BA205 H, BA211/A B and one RV3 end. EH C9 to C, EH R52 (10 kΩ) to return (pp. 4–5). |
| H | T7–T9 return for R23/R26/R29/R31/R32 and C21/C23/C24. | B−, joined to A (pp. 2, 4). |
| K | T7–T9 input. C18 to T7 base, R23 to H before C18. | BA211/A E, EH C10 (180 pF) to M and the S10 HI Q/R81 branch to BA211/A P (p. 4). |
| L | T7–T9 positive rail. R25 and R28 feeds, T8/T9 collectors. | Joined to D at EH R75/C11 (pp. 2, 4). |
| M | T7–T9 output. C25 from T9 emitter. | BA211/A C and the other RV3 end. EH C10 to K, EH R65 (10 kΩ) to return, EH R72 (1.8 kΩ) toward S7a common (pp. 2, 4). The crossing with the S7b common run remains unknown. |
| N | T1–T3 positive rail. Feeds R3/R4 to T1 collector, R5 to T2 collector and T3 collector directly. | Shared with BA283/AV N after EH R74, with EH C2 (470 µF/25 V) to B− (pp. 1–2). |
| P | T1–T3 output through C8 from T3 emitter, with R12 to V. | S1b upper contacts and EH R4–R7 ladder (pp. 1, 3, 5). |
| S | T1–T3 feedback takeoff through C7 from T2 emitter, with R8 to V. | EH R30 (15 kΩ) from S to U (p. 1). |
| T | T1–T3 gain contact through C9 to T1 emitter. R11 returns T to V. | Fixed EH R51 (91 Ω) to V/B− (p. 1). |
| U | T1–T3 input through C1 to T1 base, with R1 to V before C1. | S1a upper bus and U end of EH R30 (p. 1). |
| V | T1–T3 return for R1/R7/R8/R10/R11/R12 and C4/C5/C6/C26. | Common mic return and line-feed shield bond. Joined to B− (pp. 1–2). |

## Stage traces and component-reference matrix

The values in the matrices are those on the indicated schematic. Service-sheet differences follow in a separate table. Resistor values use Ω or kΩ. Electrolytic values include the printed voltage rating where present. The board drawings are the source for each component's node assignment.

### BA283/AV AM output, TR1–TR3

L enters TR1 through C1/R1. TR1 collector is loaded from M by R3 and drives TR2 base. TR2 emitter drives TR3 base, and the two collectors share B. In EH, the LO1166 primary supplies DC to B from M and provides the AC output path. F takes an unbalanced, C7-coupled signal from B. The fixed AC feedback path is B through C4 and the parallel combination of R5/C5 to TR1 emitter at K. R4 is the standing emitter return. The EH R77/C13 branch changes the AC emitter impedance without directly shorting it for DC. RV1 spans TR3 emitter to J and its wiper supplies TR1 base bias through R2. The A–J link puts R7 in parallel with RV1's end-to-end resistance, a loading provision described in the AM/AMA service sheet. [AV p. 2, EX/10 283](research/sources.md#neve-ba283) — source PDF p. 2 · [AV p. 4, AM/AMA service](research/sources.md#neve-ba283) — source PDF p. 4 · [EH p. 2, R77/C13 and T3](research/sources.md#neve-31102) — source PDF p. 2

| References | Schematic values | Nodes or function | Evidence |
| --- | --- | --- | --- |
| TR1, TR2, TR3 | BC184C, BC184C, 2N3055 | Input voltage stage, driver, output transistor. TR2 emitter/TR3 base at C and TR3 emitter at D. | AV p. 2, TR1–TR3 |
| C1, R1 | 10 µF/25 V, 2.2 kΩ | L-to-TR1-base coupling and series input resistance. | AV p. 2, L and TR1 |
| R2, RV1 | 56 kΩ, 4.7 kΩ preset | Bias feedback to TR1 base from the wiper on the D–J preset. The setting is unspecified. | AV p. 2, R2/RV1. AV p. 4, bias description |
| R3, R6 | 68 kΩ, 18 kΩ | M to TR1 collector/TR2 base. C to J at the TR2 emitter/TR3 base node. | AV p. 2, R3/R6 |
| R4, R5, C4, C5 | 1.2 kΩ, 3.3 kΩ, 80 µF/25 V, 330 pF | K to J through R4. B feeds K through C4 and parallel R5/C5. | AV p. 2, feedback path. AV p. 4, C4 feedback |
| C2, C3 | 220 pF, 4700 pF | TR1 base–collector and base–emitter respectively. | AV p. 2, C2/C3 |
| R7, C6 | 47 Ω, 80 µF/25 V | R7 joins D to A. C6 connects M to D with positive at M. | AV p. 2, D/A/M. AV p. 4, A–J link |
| C7, R8 | 80 µF/25 V, 33 kΩ | C7 couples B to F. R8 returns F to J. | AV p. 2, F. AV p. 4, unbalanced output |
| LO1166 and secondary RC | LO1166, 1.5 kΩ in series with 10 nF | Primary between M and B. Secondary RC appears in the application sketch and as EH R79/C16. | AV p. 2, LO1166 and 1K5/.01. EH p. 2, T3/R79/C16 |

### BA283/AV NV preamp and BA284 mic amplifier

Both schematic sections show two common-emitter stages feeding an emitter follower. In AV, U couples to TR4 base, TR4 collector drives TR5 base, TR5 collector drives TR6 base, and TR6 emitter couples to P. The corresponding 284 chain is T1, T2 and T3. The second transistor's emitter provides the S takeoff, which EH returns to U through the external feedback resistor. Its emitter divider also supplies a DC path back to the first base. The R17/R9 connection gives feedback from the last emitter to the first emitter in AV/284 respectively. The external S–U loop runs from the second emitter through AV C14 or 284 C7, the EH feedback resistor and the U input capacitor to the first base. In both sections T shunts part of the first-emitter impedance for AC. In AV, C17 connects the emitter to the T node, where R19 is in parallel with any selected EH S1c resistor. R18 provides the direct emitter return. In 284 the equivalent parts are C9, R11 and R10, with fixed EH R51 across T–V. The T capacitors block DC in these gain branches. N is distributed to the collector loads with a filtered branch for the first stage. [AV pp. 2 and 5, EX/10 283 and NV feedback notes](research/sources.md#neve-ba283) — source PDF p. 2 · [284 pp. 1–2, EX/10,284 and input-gain notes](research/sources.md#neve-ba284) — source PDF p. 2 · [EH p. 1, R30/R31/R51 and S1c](research/sources.md#neve-31102) — source PDF p. 1

| AV EX/10 283 p. 2 | 284 EX/10,284 p. 2 | Drawn values in both | Corresponding nodes or function |
| --- | --- | --- | --- |
| TR4, TR5, TR6 | T1, T2, T3 | BC184C each | Two common-emitter stages followed by an emitter follower. |
| R9, C8 | R1, C1 | 120 kΩ, 10 µF/25 V | U shunt to V, then series coupling to TR4/T1 base. |
| R10, R14, R15, C13 | R2, R6, R7, C6 | 68 kΩ, 470 Ω, 1.5 kΩ, 125 µF/4 V | Second emitter goes through 470 Ω to the 1.5 kΩ/C shunt node. The 68 kΩ returns from that node to the first base. |
| R11, R12, C12 | R3, R4, C5 | 33 kΩ, 47 kΩ, 22 µF/25 V | Series N feed to first collector with a capacitor to V from the resistor junction. |
| R13 | R5 | 5.1 kΩ | N to second collector and final base. |
| C9, C10, C11 | C2, C3, C4 | 100 pF, 1500 pF, 680 pF | First base–collector, first base–emitter, and first collector to V. |
| C14, R16 | C7, R8 | 22 µF/16 V, 10 kΩ | Second emitter to S through the capacitor, with S shunted to V. |
| R17, R18 | R9, R10 | 2.2 kΩ, 390 Ω | Final emitter to first emitter, then first emitter to V. |
| C17, R19 | C9, R11 | 400 µF/4 V, 1.8 kΩ | First emitter to T through the capacitor, with T shunted to V. |
| C15, R20, C16 | C8, R12, C26 | 22 µF/16 V, 51 kΩ, 1000 pF | Final emitter couples to P. P has the resistor to V and the final emitter has the 1000 pF shunt to V. |

In EH the BA284 T–V shunt is fixed at 91 Ω and BA283/AV T–V is selected through EK20149. The output ladder between BA284 P and BA283/AV U is outside both boards. BA283/AV P sees the wiring to D, whose external termination remains unknown. Nominal correspondence between the drawn sections does not resolve service values, gain calibration or their different closed-loop connections in the module. [EH pp. 1, 3, 5, EK20149](research/sources.md#neve-31102) — source PDF p. 1 · [AS-02 sensitivity network](02-signal-path.md#microphone-and-sensitivity-network)

### BA284 EQ amplifiers, T4–T6 and T7–T9

The EQ circuits have matching drawn structures. In the first, D supplies the T4 collector via R15 and feeds T5 base through R18. T4 collector reaches that base through R17 in parallel with C14. T5 and T6 collectors go to D, and T5 emitter directly drives T6 base. T6 emitter returns current through R22 and through the R20/R21 divider. R14 feeds the divider junction back to T4 base. C17 couples T6 emitter to E. A is the local return. The second circuit repeats the topology from K to M with L/H as its rails. The external EQ networks exchange signals at C/E and K/M, and EH shows a separate capacitor across each port pair. [284 p. 2, EX/10,284](research/sources.md#neve-ba284) — source PDF p. 2 · [EH pp. 2, 4–5, BA284/BA205/BA211/A, C9/C10 and supply pins](research/sources.md#neve-31102) — source PDF p. 4

| T4–T6 references | T7–T9 references | Drawn values in both | Nodes or function, 284 p. 2 |
| --- | --- | --- | --- |
| T4, T5, T6 | T7, T8, T9 | BC184C each | Common-emitter input followed by two emitter followers. The first follower drives the second directly. |
| C10, R13 | C18, R23 | 10 µF/25 V, 100 kΩ | Input coupling to T4/T7 base, input pin shunt to A/H before the capacitor. |
| C11, C12, C13 | C19, C20, C21 | 47 pF, 470 pF, 680 pF | First transistor base–collector, base–emitter, and collector-to-return compensation. The p. 1 list supplies pF units for the bare 470 and 680 markings. |
| R16, C15 | R26, C23 | 3.3 kΩ, 64 µF/4 V | First emitter resistor and its parallel bypass to return. |
| R15, R18 | R25, R28 | 27 kΩ, 180 kΩ | Positive-rail feeds to first collector and second base, respectively. |
| R17, C14 | R27, C22 | 120 kΩ, 22 µF/25 V | Parallel connection from first collector to second base. Capacitor positive at the second base. |
| R19 | R29 | 180 kΩ | Second emitter to return, with emitter tied to final base. |
| R20, R21, R14 | R30, R31, R24 | 3.6 kΩ, 820 Ω, 39 kΩ | Final emitter divider to return, with feedback from its junction to first base. |
| R22, C16, C17 | R32, C24, C25 | 3.9 kΩ, 1000 pF, 22 µF/16 V | Final emitter shunts to return and series coupling to E/M. |

### EH parts that set the amplifier boundaries

These are module parts rather than same-numbered components on either board.

| EH references | Drawn value or connection | Board-level consequence | Evidence |
| --- | --- | --- | --- |
| R30, R31 | 15 kΩ, 18 kΩ | BA284 and BA283/AV S–U external feedback respectively. | EH p. 1, S/U |
| R51, R11, R16 | 91 Ω fixed, 120 Ω and 330 Ω switched | BA284 T–V shunt and AV S1c gain resistors. Signal attenuation is a separate S1a/S1b function. | EH pp. 1, 3, 5, EK20149 |
| R74, C2 | 270 Ω, 470 µF/25 V | B+ branch to both N pins, capacitor to B−. | EH pp. 1–2, N rail |
| R75, C11 | 120 Ω, 470 µF/25 V | B+ branch to BA284 D/L, capacitor to B− and A/H bonded to B−. | EH pp. 2, 4, D/L and A/H |
| C9, C10, R52, R65 | 470 pF, 180 pF, 10 kΩ, 10 kΩ | Caps across C–E and K–M and resistive loads from E/M to A/H. | EH pp. 4–5, BA284 EQ |
| R81, RV3, R72 | 7.5 kΩ, 10 kΩ, 1.8 kΩ | HI Q branch to BA211/A P, pot across BA284 E/M, and M feed to S7a. | EH p. 4, S7/S8/S10 |
| R77, C13 | 620 Ω, 100 µF/25 V | AM K-to-J gain network. | EH p. 2, K/J |
| R78, C14, C15 | 12 Ω, 470 µF/25 V each | B+ branch to BA283/AV M and LO1166 primary 3, with bypass to J/B−. | EH p. 2, M and T3 |
| R79, C16, R80 | 1.5 kΩ, 10 nF, 5.1 kΩ | R79/C16 shunt the LO1166 secondary in series. R80 shunts S3 common, whose connection to L remains unknown. | EH p. 2, S3 and T3 |

## Values and revisions in conflict

A dash means the cited parts list has no applicable entry in the supplied page. Differences are between documentary sources. No fitted value is selected from them.

| Board and reference | Board schematic | AV/AVA p. 3 | AM/AMA p. 4 | NV p. 5 | BA284 list p. 1 |
| --- | --- | --- | --- | --- | --- |
| BA283 TR3 (T3 in AV list) | AV p. 2, 2N3055 | BDY61 | 2N3055 | — | — |
| BA283 C4, C6, C7 | AV p. 2, 80 µF/25 V each | — | 100 µF/25 V each | — | — |
| BA283 C12 | AV p. 2, 22 µF/25 V | 80 µF/64 V | — | 22 µF/25 V | — |
| BA283 C13 | AV p. 2, 125 µF/4 V | 125 µF/4 V | — | 100 µF/4 V | — |
| BA283 C17 | AV p. 2, 400 µF/4 V | 400 µF/4 V | — | 330 µF/4 V | — |
| BA284 C6 | 284 p. 2, 125 µF/4 V | — | — | — | 100 µF/4 V |
| BA284 C7, C8 | 284 p. 2, 22 µF/16 V each | — | — | — | 25 µF/16 V each |
| BA284 C15, C23 | 284 p. 2, 64 µF/4 V each | — | — | — | 100 µF/4 V each |

AV p. 3 is a partial list starting at C10. The AM/AMA and NV lists apply to their separately described board populations. AV p. 4 also identifies EV10283 as a printed circuit board assembly and distinguishes the AMA provision for remote TR3. Both board schematics print dated change strips. None of the surviving assembly text cross-references the EH issue strip to a serial-numbered fitted board and parts revision. A different value may reflect a changed part, a variant or a documentation error. [AV pp. 2–5](research/sources.md#neve-ba283) — source PDF p. 2 · [284 pp. 1–2](research/sources.md#neve-ba284) · [EH p. 4, issue strip](research/sources.md#neve-31102) — source PDF p. 4

### Gain tables and module application

| Source | Printed gain and external components | EH interpretation |
| --- | --- | --- |
| AV p. 5, NV T–V | Gain 18, 23, 28, 33, 43, 48 dB. Rₓ open, 330, 56, 27, 15, 8.2 Ω, respectively. The text describes 5 dB steps but the printed table omits 38 dB. | EH S1c includes 120 Ω, absent from the printed NV table, and 330 Ω. The table cannot assign numeric gain to every EH state. |
| 284 p. 1, BA284 T–V | Gain 18, 23, 28, 33, 38, 43, 48 dB. R open, 330, 120, 56, 27, 15, 8.2 Ω, respectively. | EH R51 is 91 Ω, a value absent from the table. The different EH S–U feedback and stage loading also matter to the achieved gain. |
| AV p. 4, AM/AMA K–J | Balanced gain 15, 20, 25, 30, 35 dB. Unbalanced gain 11, 16, 21, 26, 31 dB. R open, 1.2 kΩ, 470 Ω, 220 Ω, 110 Ω. Each resistor option uses a series 80 µF capacitor in the table. | EH R77/C13 are 620 Ω and 100 µF/25 V. No printed row assigns a gain to this combination. The transformer and termination conditions are also needed. |

The differing 28 and 33 dB resistor entries are retained as printed. The board tables give service gain figures and supply no conversion from EH input sensitivity markings in dBm to a complete module voltage-gain schedule. [AV p. 4, AM gain table](research/sources.md#neve-ba283) — source PDF p. 4 · [AV p. 5, NV gain table](research/sources.md#neve-ba283) — source PDF p. 5 · [284 p. 1, input gain table](research/sources.md#neve-ba284) — source PDF p. 1 · [EH pp. 1–3, EK20149 and R77/C13](research/sources.md#neve-31102)

## Bias, supply and loading limits

- **Mic stages.** N/V share the EH R74/C2 rail feed. BA284 U sees the TF10015 secondary through the upper S1a bus. Its P load varies with the S1b ladder and BA283/AV input. BA283/AV U sees S1b and its associated source impedance, and its P load includes the path to module D. AV C8/C15 and 284 C1/C8 AC-couple those ports. Internal emitter and collector networks establish the drawn DC paths. No N–V voltage, device operating point or measured source/load impedance is given for either stage. [EH pp. 1–3, TF10015, EK20149, D and R74/C2](research/sources.md#neve-31102) · [AV p. 2, C8/C15 and TR4–TR6](research/sources.md#neve-ba283) — source PDF p. 2 · [284 p. 2, C1/C8 and T1–T3](research/sources.md#neve-ba284) — source PDF p. 2
- **EQ stages.** D/L receive the EH R75/C11 feed and A/H join B−. C10/C17 and C18/C25 on the board couple their respective inputs and outputs. The external load includes EH R52/R65 and the connected card, switch and control networks. The fixed resistors and EH C9/C10 are visible. Frequency-dependent impedances at the ports remain incomplete without the card internals and switch states. [EH pp. 2, 4–5, R75/C11, C9/C10, R52/R65 and R72](research/sources.md#neve-31102) — source PDF p. 4 · [284 p. 2, C10/C17/C18/C25 and rails](research/sources.md#neve-ba284) — source PDF p. 2
- **Output stage.** AM C1 couples L, C7 couples F, and B has a DC path through the primary to M. The EH A–J link, AM RV1 and R7 define the visible bias configuration. No preset setting, primary quiescent current, rail voltage or measured transistor voltage is specified. EH identifies the LO1166 and its secondary RC shunt. Turns ratio, winding resistances, core behaviour and external loading remain unknown. [EH p. 2, R77–R80, T.P. and T3](research/sources.md#neve-31102) — source PDF p. 2 · [AV pp. 2 and 4, C1/C7, RV1 and A–J link](research/sources.md#neve-ba283) — source PDF p. 2

## Simulation readiness

**Ready** refers to a preliminary model pinned to the named schematic revision and explicitly stated bench boundaries. **Partially specified** means an exploratory circuit is possible but a material boundary is missing. **Blocked** means the requested circuit cannot be reconstructed at its stated scope from the supplied evidence. No hardware-accurate result has been established.

| Amplifier and scope | Readiness | Why and evidence needed next |
| --- | --- | --- |
| **BA283/AV NV TR4–TR6** | **Ready, first candidate.** EX/10 283 with changes through D. | Full board circuit, EH 18 kΩ feedback and documented T–V options. P has a directly traceable endpoint at D. Keep the fixture local to U/P. Confirm fitted C12/C13/C17, BC184C characteristics, N–V voltage, U source impedance and D load for hardware validation. AV p. 2, TR4–TR6/C12–C17. EH p. 1, D/R31/S1c. |
| BA284 mic T1–T3 | **Ready.** EX/10,284 with changes through C. | Complete local topology plus EH 15 kΩ feedback and 91 Ω gain connection. Confirm C6/C7/C8, N–V voltage, device characteristics and transformer/switch impedances before representing installed gain. 284 pp. 1–2, T1–T3/C6–C8. EH p. 1, TF10015/R30/R51. |
| BA284 first EQ amp T4–T6 | **Ready as a standalone core.** EX/10,284 with changes through C. | Define bench source/load at C/E and record the C15 source. Installed EQ response needs D–A voltage, fitted C15, BA205 and the BA211/A B/RV3 load. 284 pp. 1–2, T4–T6/C15. EH pp. 2, 4–5, D/A, C/E, C9/R52. |
| BA284 second EQ amp T7–T9 | **Ready as a standalone core.** EX/10,284 with changes through C. | Define bench source/load at K/M and record the C23 source. Installed response needs L–H voltage, BA211/A internals, S8/S10 states and the S7/R72 load boundary. 284 pp. 1–2, T7–T9/C23. EH pp. 2, 4, L/H, K/M, C10/R65/R72 and S8/S10. |
| BA283/AV AM TR1–TR3 | **Partially specified.** EX/10 283 with changes through D gives the transistor circuit. | A surrogate collector load can support exploration if its DC and AC behaviour are explicit. LO1166 is in the DC supply path and defines the AC load. Fitted TR3 type/mounting, C4/C6/C7, RV1 setting, M–J rail, primary current, winding data under DC bias, external load and F/L wiring are needed. AV pp. 2–4, TR3/C4/C6/C7 and LO1166. EH p. 2, R77/R78/T3. |
| Integrated A/B-to-D or full channel | **Blocked as a fitted-module reference.** | The stage traces support limited exploratory fixtures. A fitted reference needs EH10067 perimeter wiring, EK20149 and EQ/filter schedules, board population, TF10015 and LO1166 characterization and actual source/load conditions. EH pp. 1–5, D/M, EK20149, S3 and T3. |

Before treating a schematic-reference result as a hardware reference, record the serial number and card revision, supply and quiescent currents, and DC voltages relative to the correct board return. For NV and the BA284 mic stage, measure the transfer at U/P with the selected S–U feedback and T–V network, then repeat at module A/B and D with documented source and load. For the AM stage, measure bias at C/D and primary DC current, then measure gain and response at B or F and at the loaded secondary. Record generator level, frequency, switch positions, transformer bias, and load for clipping or distortion measurements. Compare DC bias and small-signal gain first so a mismatch can be localized before using large-signal results.

The next research task should obtain a fitted-revision assembly record or inspect a serial-identified module, then measure BA283/AV NV operating points and U-to-P transfer for known source, load and gain-control conditions. Recover an uncropped EH10067 and EK20149 or verify their missing connections on hardware before using the stage results to establish the complete microphone path.

## Verification

Reviewed the 12 PDF pages, including enlarged original-image crops of the five transistor sections, the connector sketch, and the service tables, on WSL2 Linux. Cross-checked the 32 terminal-map rows and 111 board designators against EX/10 283 and EX/10,284, then checked the visible module wires against EH10067 and AS-02. Relative Markdown links and PDF page fragments were validated and the documentation diff was checked for whitespace errors. No simulation, software build or electrical measurements were performed.
