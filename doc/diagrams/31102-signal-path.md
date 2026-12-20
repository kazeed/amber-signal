# Neve 31102 signal path

[Signal-path report and traceability matrix](../02-signal-path.md)

Solid arrows show documented signal or switch paths. A solid line without an arrow shows a documented connection in an external network. Dashed arrows mark a functional inference or a gap in the surviving evidence. The graphs show available routes, with the selected path determined by the switch positions.

## Microphone preamplifier

```mermaid
flowchart LR
    AB["Module A / B"] --> TF["TF10015<br/>Primary 7 (dot)–8<br/>Secondary windings 1 (dot)–3 and 2 (dot)–4<br/>Straps 1 + 2 hot, 3 + 4 return"]
    TF --> S1a["EK20149<br/>S1a common"]
    S1a -->|Upper group| B284["BA284 input amp<br/>U to P · T1–T3"]
    B284 -->|Direct contacts or R4–R7 taps| S1b["S1b common"]
    S1a -->|Lower group| Att["Direct and attenuated rows"]
    Att --> S1b
    Ref["B−"] ---|R2 at OFF contact| S1b
    S1b --> NV["BA283/AV preamp<br/>U to P · TR4–TR6"]
    S1c["S1c · R11 or R16 to V"] ---|Gain contact T| NV
    NV --> D["Module D<br/>MIC PRE EQ O/P"]
    D -.->|Console routing unresolved| M["Module M<br/>LINE I/P"]
```

[EH10067 pp. 1, 3 and 5, TF10015, EK20149 and D](../research/sources.md#neve-31102) — source PDF p. 1 · [EX/10,284 p. 2, T1–T3](../research/sources.md#neve-ba284) — source PDF p. 2 · [EX/10 283 p. 2, TR4–TR6](../research/sources.md#neve-ba283) — source PDF p. 2

## Line feed, EQ and filters

```mermaid
flowchart TB
    M["Module M · LINE I/P"] --> B["Cropped line block · B"]
    B -.->|Internal circuit unavailable| K["Cropped line block · K"]
    K -->|R84| Feed["Line feed before C18"]
    Feed -->|C18 and R73| Upper["S3 upper contact"]
    Feed -->|F and R32| Low["S5 / RV1 and BA205 / S6 / RV2"]
    Low ---|BA205 M and H to C and E| Eq1["BA284 EQ amp<br/>C to E · T4–T6"]
    Eq1 ---|BA284 E to B| Mid["BA211/A · RV3 / S8 / S10"]
    Mid ---|E and C to BA284 K and M| Eq2["BA284 EQ amp<br/>K to M · T7–T9"]
    Eq2 -->|M via R72| HPin["S7a common"]
    HPin -.->|Selected taps · internal route unresolved| HPout["S7b common"]
    HPin -->|Both at OFF via C19| HPout
    HPout -->|GY/GN| LPin["S4a / S4b commons"]
    LPin -.->|Selected BA194/A taps · internal route unresolved| LPout["S4c common"]
    LPin -->|S4a at OFF via BA194/A L wire| LPout
    LPout --> Lower["S3 lower contact"]
    Upper --> Select["S3 EQ common"]
    Lower --> Select
```

BA182/A is the high-pass card at S7, and BA194/A is the low-pass card at S4. The matrix records the unresolved R72 crossing at the S7b common run and the external component connections around each board. [EH10067 pp. 1–5, line feed, EQ and filters](../research/sources.md#neve-31102) · [EX/10,284 p. 2, T4–T9](../research/sources.md#neve-ba284) — source PDF p. 2

## Output amplifier and phase

```mermaid
flowchart LR
    S3["S3 common<br/>R80 to B−"] -.->|Right-edge continuations cropped| AM["BA283/AV output amp<br/>L input · TR1–TR3"]
    AM -->|B to primary 1| T3["T3 · LO1166"]
    Supply["B+ via R78<br/>BA283/AV M and T.P."] ---|Primary 3| T3
    AM -->|F · unbalanced| F["Lead at crop"]
    T3 -->|Secondary 5 / 8<br/>R79–C16 shunt| S9["S9a / S9b<br/>PHASE"]
    S9 --> Pair["Switched pair<br/>at right edge"]
    Pair -.->|Connector and load unresolved| Out["External output"]
```

[EH10067 p. 2, BA283/AV, T3 and S9](../research/sources.md#neve-31102) — source PDF p. 2 · [EX/10 283 pp. 2–4, AM stage and LO1166](../research/sources.md#neve-ba283) — source PDF p. 2
