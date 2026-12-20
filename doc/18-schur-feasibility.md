# AS-18 Phase B5 — exact passive-subblock elimination

## Scope and gate decision

This research milestone starts from merged PR #45, `62e47ea268c1dd74834cbe49b40d951149eaee07e5979dd37b7f55b6b465b331`. It evaluates exact block elimination of the original 18-component Newton correction. Dense remains the default; B4 exact-zero remains available. [Issue #18](https://github.com/kazeed/amber-signal/issues/18) remains open.

The initial mathematical gate supports a **bounded experimental implementation**, not default replacement. The nine-node passive partition has a positive-definite, state-independent block and an optimistic cached CPU opportunity. The four-node alternative loses to B4. The initial gate examined 88,952 systems from complete reference trajectories: no reduced pivot failures; nine-node maximum full-system backward error 3.44e-16 and correction difference 4.33 pV. Its cached kernel including a full residual was about 11% faster than exact-zero. That preliminary measurement omitted the subsequently added full-system condition bound and callback preparation; it is not the final candidate speedup. [Initial gate evidence](../tools/benchmark/as18-b5-gate.csv).

The implemented selector is `NvLinearSolve::passive_schur` / benchmark `--linear schur`. It remains explicitly research-only. The provisional recommendation follows the guarded kernel, complete-chain and electrical evidence below. No physical-model simplification or default change is implied.

## Bounded handoff after owner stop instruction

Investigation stopped at the owner's request. All complete timing tables below describe the guarded prototype **before the final independent-column growth-accounting change**. The final change reuses B1's maximum-accounting optimization without changing matrix updates, pivot decisions or safeguards. All five final local configurations passed 9/9 CTests. The 217-trajectory electrical study predates that counter change; its matrix arithmetic is unchanged, and completed post-change full-chain comparisons retained the same waveform digests. A post-change focused timing matrix was interrupted and is retained explicitly as partial evidence. **No complete final-revision speedup is claimed.** No further experiment is required or authorized by this handoff.

The branch is suitable for research review, with final performance validation left open. The measured earlier prototype did not beat B4 exact-zero; neither the incomplete later matrix nor the counter change justifies adoption. Dense remains the default.

## Circuit partition and stamp map

The circuit is still the isolated AS-09 substitute fixture, EX/10 283 through D NV, TR4–TR6, with the EH feedback/shunt wiring. This does not establish fitted BC184C or transformer parameters. Sources: [EX/10 283 p. 2, NV](diagrams/0283-allvers.pdf#page=2), [EH10067 p. 1, R31/U/S/T](diagrams/Neve31102scan.pdf#page=1), and the [component-to-node traceability map](../tools/ngspice/ba283-nv/traceability.csv). [AS-13 formulation](13-dsp-architecture.md), [AS-15 equations](15-nonlinear-amplifier.md), [B1](18-solver-optimization.md), [B2](18-newton-convergence.md), [B3](18-oversampling-feasibility.md) and [B4](18-structured-solver.md) remain the numerical baseline.

| Original index | Node | Partition | Stamped connections |
| ---: | --- | --- | --- |
| 0 | U | Passive | R9 to V, EH R31 to S, C8 to B4, fixture 1 kΩ to fixed G |
| 1 | P | Passive | R20 and fixture 100 kΩ load to V, C15 to E6 |
| 2 | S | Passive | R16 to V, EH R31 to U, C14 to E5 |
| 3 | T | Passive | R19 and selected external shunt to V, C17 to E4 |
| 4 | B4 | Passive | R10 to BIAS, C8 to U, C9 to C4_B5, C10 to E4, substitute RB4 to B4′ |
| 5 | C4_B5 | Passive | R12 to NFILT, C9 to B4, C11 to V, RC4 to C4′, RB5 to B5′ |
| 6 | E4 | Active | TR4 conduction/junction charge, R17 to E6, R18 to V, C10 to B4, C17 to T |
| 7 | C5_B6 | Passive | R13 to fixed N, RC5 to C5′, RB6 to B6′ |
| 8 | E5 | Active | TR5 conduction/junction charge, R14 to BIAS, C14 to S |
| 9 | E6 | Active | TR6 conduction/junction charge, R17 to E4, C15 to P, C16 to V |
| 10 | BIAS | Passive | R10 to B4, R14 to E5, R15/C13 to V |
| 11 | NFILT | Passive | R11 to fixed N, R12 to C4_B5, C12 to V |
| 12 | C4′ | Active | RC4 to C4_B5, substitute gmin, TR4 conduction and BC charge |
| 13 | B4′ | Active | RB4 to B4, TR4 conduction and BE/BC charge |
| 14 | C5′ | Active | RC5 to C5_B6, substitute gmin, TR5 conduction and BC charge |
| 15 | B5′ | Active | RB5 to C4_B5, TR5 conduction and BE/BC charge |
| 16 | C6′ | Active | RC6 to fixed N, substitute gmin, TR6 conduction and BC charge |
| 17 | B6′ | Active | RB6 to C5_B6, TR6 conduction and BE/BC charge |

N, V and generator G are fixed boundaries, not extra unknowns. RB, RC and gmin belong to the declared substitute model, not newly inferred board parts. The component values and their documentary conflicts remain in AS-04/AS-15; no value is invented here.

For every resistor, the stamp is its conductance times the two-node incidence outer product. For every board capacitor it is `alpha*C` times that product, with fixed-end contributions in the residual/RHS. All transistor current and BE/BC charge derivatives are confined to each device's intrinsic collector, base and emitter triple. Therefore every state-dependent derivative lies in the active-active block. In particular **E4/E5/E6 cannot join a state-independent passive cache**. Eliminating the twelve external board nodes would incorrectly assume their emitter derivatives constant.

The passive set is `[U,P,S,T,B4,C4_B5,C5_B6,BIAS,NFILT]`; the active set retains original index order `[E4,E5,E6,C4′,B4′,C5′,B5′,C6′,B6′]`. The more conservative four-node trial uses `[S,C5_B6,BIAS,NFILT]`, retaining fourteen unknowns and avoiding elimination of U/P/T and their large companion terms. Both are algebraic partitions of the same matrix, not changes to circuit connectivity.

## Derivation, history and cache validity

Permute the original Newton system `J delta = -F` into

```
[A  B] [delta_p] = [b_p]
[C  D] [delta_a]   [b_a]
```

Using solves rather than explicitly forming an inverse, prepare `K = solve(A,B)` and `H = C*K`. Each Newton RHS then gives

```
z       = solve(A,b_p)
S       = D - H
g       = b_a - C*z
delta_a = solve(S,g)
delta_p = z - K*delta_a
```

Scatter both parts back into the original eighteen node positions before applying the existing full voltage-correction test or updating a Newton trial. In exact arithmetic, nonsingular A and S imply nonsingular J and this is the same correction as the unreduced solve.

The original residual remains `f(x) + alpha*(q(x)-q_previous) - i_previous` for trapezoidal, with the previous-current term omitted for BE. Here `alpha=2*rate` for an ordinary trapezoidal step, `rate` for BE, a gain-event step or post-failure BE restart, and zero in DC. The six junction and ten board charge histories stay inside the original residual. `b_p` is recomputed every Newton iteration; it is never cached. The reduction does not replace the physical charge state, introduce a delayed feedback loop or approximate a derivative.

For fixed `alpha`, shunt and charge-sensitivity vector, A/B/C contain only passive linear stamps. They do not depend on device bias, trial voltage, input, previous voltage, branch charge/current, Newton search policy or channel. D alone carries variable device derivatives. The offline corpus asserts **entrywise equality of all A/B/C entries** before reusing a cache, across all sampled states, including clipping and failed reference steps.

The cached factorization uses **A’s own** row/column scaling. It does not cache the passive slice of the dense solver’s globally equilibrated matrix: full-system column scales depend on active-row/device values and can change with state. Full-system verification recomputes those scales.

The process-call workspace lazily holds at most six caches: three shunts × effective BE/TR. Rate and the complete sixteen-entry sensitivity vector invalidate all six. The workspace occupies **14,152 bytes** on the measured Linux build (2,328 bytes per reduction), plus bounded solve stack temporaries. It allocates no heap storage. Windows stack usage remains a host-validation item. Its lifetime ends with the processing call; it does not persist in electrical state or cross reset/prepare. The standalone `advance` interface uses a local per-step cache; `advance_with_workspace` permits the callback and replay tool to share the same bounded context. A gain event selects its new shunt's BE key. Failure holds the original voltage, charge and current; the next step selects the BE key. A subsequent successful TR step selects the TR key. Sharing immutable prepared coefficients between stereo channels is valid even when their device states or failure histories differ.

Callback partitioning changes cache-preparation frequency but not coefficients or arithmetic within a solve. The actual B3 wrapper processes at most 128 host frames per streaming chunk, hence at most 256 internal frames per circuit call; one-frame host partitions amortize preparation much less effectively. This cost is measured rather than assumed away.

## Invertibility, scaling and finite precision

For nonnegative companion coefficients, the passive block is symmetric positive definite: its energy is a sum of positive resistor and capacitor branch energies with the active and fixed endpoints held at zero. Every passive component has a resistive path to a fixed/held endpoint. U/S are grounded through the source/R9/R16; P through R20/load; T through R19 even with open external shunt; B4/BIAS through RB4/R15/R14; C4_B5/NFILT through RC4/RB5/R11/R12; C5_B6 through R13/RC5/RB6. No ideal-capacitor DC singularity or hidden floating passive island is inverted. Adding nonnegative `alpha*C` cannot destroy positive definiteness. Unsupported arbitrary negative sensitivity changes are not a physical-model claim.

Both block factors independently use row-infinity and column-max equilibration, full remaining-row partial pivot searches, finite checks and the **18*epsilon** pivot threshold, even though each block has fewer rows. Pivot order remains adaptive. These scaled block pivots are not the same diagnostic quantity as dense full-system pivots. A full-system rank safeguard is therefore added rather than inferring safety from larger reduced pivots.

For the original equilibrated matrix `J_tilde = R^-1 J Q^-1`, consider a RHS with infinity norm at most one. Bound `|A^-1 R_p b_p|` by positive triangular substitution through the cached LU; call that vector u. Then

```
v = R_a*1 + |C|*u
w = bound_solve(S,v)
|delta_a| <= w
|delta_p| <= u + |K|*w
```

Multiplying the reconstructed bounds by Q bounds the rows of the inverse of `J_tilde`. Since every entry of `J_tilde` has magnitude at most one, `||J_tilde||inf <= 18`. The implementation forms a conservative factor-based infinity-condition estimate, inflates positive-sum rounding by `1+512*epsilon`, rejects nonfinite bounds and requires the bound to be below `1/(18*epsilon)`. This is a conservative numerical estimate based on computed factors, not an interval-certified condition number of exact real-valued component equations. The report retains independently computed inverse-norm estimates at sampled matrices to check its conservatism and margin. The original GEPP pivot test likewise is not a formal exact-arithmetic condition certificate.

After reconstruction, compute the residual against **all eighteen original rows**, using the same full-matrix row/column equilibration and normwise backward-error definition as dense. Reject nonfinite results and backward error above `18*epsilon`. The baseline records backward error without such an explicit threshold; this candidate adds a stricter rejection, not a tolerance relaxation. No fallback, iterative refinement, regularization or additional Newton retry is hidden in the implementation. A rejected linear certificate reports the existing singular failure and the same rollback.

Schur subtraction can lose significant digits: `D-H` contains cancellation from the C17/T and C15/P paths and source/feedback network. The gate records the largest `(abs(D)+abs(H))/abs(D-H)` over nonzero reduced entries. Exact zeros are retained; no numerical sparsity threshold is used. Small full-system backward error does not alone imply small forward error when the full Jacobian is ill-conditioned. Both the condition bound and original nonlinear acceptance/audits remain necessary. None of these safeguards promises identical borderline floating-point search decisions.

## Costs and rejected alternatives

Dense 18-node elimination has 1,785 trailing updates, plus 153 divisions/RHS updates and 153 reverse-substitution products. B4's measured zero-aware structure uses about 454–461 updates on its probe matrices. A dense 9-node factorization has 204 trailing updates, 36 multipliers/RHS updates and 36 reverse products. The cached Schur path additionally forms 81 subtractions, transforms the nine-component passive RHS, reconstructs all eighteen corrections, performs full 18×18 verification/scaling, and propagates two triangular condition bounds. Cache construction factors A and solves its nine RHS columns, then forms C*K. These operations and their storage access can outweigh the arithmetic saved, especially on one-frame partitions.

| Alternative | Decision |
| --- | --- |
| Nine passive / nine active | Implemented as guarded, opt-in research experiment after the initial gate. Final adoption depends on complete-chain measurements. |
| Four passive / fourteen active | Offline comparator only: the larger dense reduced factor and verification cost lose to exact-zero. |
| Twelve board / six intrinsic | Rejected as a constant passive cache: the three emitters contain variable conduction and charge derivatives. |
| Fixed/no-pivot Schur LU | Rejected: nonsymmetric active derivatives and operating-state variation still require numerical pivoting. |
| Explicit dense inverse | Rejected: cached K is obtained by solves; no inverse is multiplied into every Newton RHS. |
| Unchecked fast Schur result | Timing lower bound only, not a processing solver: omits the required full residual and condition safeguards. |
| Cross-call/global cache or retry on certificate failure | Not implemented: the bounded call-local cache makes ownership/invalidation explicit and adds no fallback policy. |

## Electrical evidence

The differential test executes **217 complete trajectories and 8,598,780 ticks per compiler**: four native rates × three shunts × BE/TR × three searches × corrected 1.5 s burst/recovery, 7 kHz stress and sustained clipping, plus the 10× tightened 96 kHz case. Gain changes occur during the long render. Each tick advances independent dense, exact-zero and Schur histories, and separately solves from the dense prior state with Schur. Every accepted Schur state is reassembled and audited with the original dense full-correction and per-node normalized KCL criteria. Every rejection checks held voltages, branch charge/current and restart. Dense and exact-zero remain equal. All 18 original row residual maxima are retained per trajectory.

| Comparison | Result |
| --- | ---: |
| Nominal full-history max voltage difference, all nodes | 8.856e-11 V |
| Nominal branch charge difference | 4.108e-18 C |
| Nominal branch current difference | 1.083e-14 A |
| Nominal same-prior, agreeing-status max voltage difference | 8.855e-11 V |
| Max accepted normalized KCL | 0.999999646 |
| Max accepted normalized dense full correction | 0.999927500 |
| Max original-system linear backward error | 4.778e-16 |
| Nominal changed failure statuses / pivot or certificate failures | 0 / 0 |
| Total dense / Schur failures, including tightened case | 1,215 / 1,214 |
| Ticks with different solve/backtrack effort | 265 |

Both GCC 11 and Clang 14 produce identical electrical summary CSVs in this run. This is measured agreement, not a promise about other compiler versions or instruction sets. Output digests generally differ between dense and Schur because valid elimination orders round differently; bitwise equality is not claimed. All original acceptance thresholds and bounded search ceilings remain unchanged.

**Tightened recovery is explicitly not an equivalent failure trajectory.** Dense fails with no descent at frames 23,430 and 32,518 (244.0625 and 338.72917 ms). Independently evolved Schur fails once, earlier, at frame 23,421 (243.96875 ms). Same-prior Schur replay fails at frames 23,423 and 32,518. There are three independently evolved status differences and two same-prior differences. Before the first divergent status, max voltage difference is 6.46 pV; when both same-prior attempts have matching status, the tightened max is 6.04 pV. After different holds/restarts the all-history difference reaches **2.125 mV**, **8.932e-10 C** and **3.233e-4 A**. Those values describe diverged histories, not a failed linear-equation equivalence test or a reference-parity score. Failure events, reasons, effort and frames are retained individually. The known femtoamp search plateau remains a limit on claims of identical borderline convergence.

Existing candidate stereo isolation, reset, invalid-input and partition/failure tests run for all three searches. The actual 2× benchmark also requires bitwise replay across one-frame and block partitions for each solver, an independently reconstructed high-rate stream, matching internal failure counts and zero ordinary allocations. Cross-solver waveform comparisons retain left host/high-grid maximum differences and SHA-256 digests; first/last failure details and stereo output digests remain in the full benchmark records. A changed failure history is marked explicitly rather than treating later waveforms as matched electrical states.

B2’s independent matched-step/reference study remains the accuracy context, not a newly executed ngspice validation. Nominal Schur/dense differences here are much smaller than its 26 nV accepted-state comparison scale. The full original-equation audits provide direct same-model evidence; they do not independently establish physical-device accuracy. Tightened diverged histories are excluded from any inherited reference-parity claim.


## Kernel and streaming-chain performance

GCC 11.4.0 C++20 Release (`-O3 -DNDEBUG`, strict warnings, no fast-math), Intel i5-13600K, Ubuntu 22.04.1 WSL2 6.18.58.1 x86-64, logical CPU **8**. Thread CPU uses `CLOCK_THREAD_CPUTIME_ID`; wall time uses steady clock. FTZ/DAZ remain false. The broad matrix overlaps other-core verification and is retained without interpreting scheduling-sensitive tails as speedup. The rotated retest and final kernel run follow that work on the same affinity. Raw metadata includes compiler, CPU, OS, clocks and floating-point mode.

The completed pre-counter-change kernel corpus has **88,952 matrices**. Dense/zero kernel calls use the retained B5 implementations; the pinned B4 process and circuit sources are additionally measured in the full-chain comparisons. The original B3 kernel is compiled in an isolated translation unit with renamed exported project symbols and unchanged numerical code. Original B3, B4 dense and B4 exact-zero corrections and all linear diagnostics match on every matrix. The following table compares nine rotated rounds; each value is ns per solve averaged over a complete corpus pass. Its p95/p99 describe **nine batch means**, not individual-solve tails. No preparation or cache lookup is included; full-chain measurements include them.

| Partition / variant | CPU p50/p95/p99/max ns | Wall p50/p95/p99/max ns |
| --- | --- | --- |
| passive9 / original B3 | 1429.9/1464.1/1464.1/1464.1 | 1430.0/1464.1/1464.1/1464.1 |
| passive9 / dense | 1443.5/1485.4/1485.4/1485.4 | 1443.6/1485.4/1485.4/1485.4 |
| passive9 / exact-zero | 1163.9/1183.4/1183.4/1183.4 | 1163.9/1183.5/1183.5/1183.5 |
| passive9 / unchecked lower bound | 680.8/719.6/719.6/719.6 | 680.9/719.6/719.6/719.6 |
| passive9 / full guarded Schur | 1335.3/1347.0/1347.0/1347.0 | 1335.3/1347.1/1347.1/1347.1 |
| passive4 / original B3 | 1425.8/1444.9/1444.9/1444.9 | 1426.0/1445.0/1445.0/1445.0 |
| passive4 / dense | 1457.6/1478.4/1478.4/1478.4 | 1457.6/1478.5/1478.5/1478.5 |
| passive4 / exact-zero | 1166.0/1172.9/1172.9/1172.9 | 1166.1/1173.0/1173.0/1173.0 |
| passive4 / unchecked lower bound | 1455.1/1479.8/1479.8/1479.8 | 1455.2/1479.8/1479.8/1479.8 |
| passive4 / full guarded Schur | 2103.5/2125.2/2125.2/2125.2 | 2103.5/2125.3/2125.3/2125.3 |

For the nine-node partition the fully guarded kernel speedup is **1.071× versus original B3**, **1.081× versus dense**, but **0.872× versus exact-zero**: **14.7% more CPU** than B4 zero. The unchecked lower bound is not eligible for processing. About half the checked cost is full verification/condition work rather than the reduced solve.

Numerical kernel and condition evidence (infinity-norm condition estimates sampled every 1,024 corpus systems; a separate conservative factor bound is checked on every system):

| Partition | Correction max V / relative | Full backward error | Min block pivot | Max growth | Max subtraction ratio | Max full condition bound |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| passive9 | 4.325e-12 / 7.426e-12 | 3.436e-16 | 8.045e-04 | 1 | 20498.5 | 8.518e+06 |
| passive4 | 3.960e-11 / 1.881e-11 | 3.575e-16 | 6.593e-06 | 1 | 3700.0 | 5.395e+11 |

| Partition | κ(A) raw / scaled range | κ(S) raw / scaled range | κ(full J) raw / scaled range |
| --- | --- | --- | --- |
| passive9 | 387–1.55e+03 / 21.3–79.7 | 1.42e+04–4.93e+04 / 1.89e+03–6.4e+03 | 1.16e+06–1.31e+07 / 2.26e+04–7.67e+05 |
| passive4 | 5.68–21.8 / 1–1 | 7.73e+05–1.27e+07 / 1.48e+04–1.26e+06 | 1.16e+06–1.31e+07 / 2.26e+04–7.67e+05 |

No sampled passive/reduced factorization or full certificate failed. The conservative condition bound exceeded the independently solved full scaled inverse-norm estimate at every sampled comparison. The nine-node worst bound 8.52e6 is far below the rejection limit 2.50e14; the four-node bound is much more conservative. Cancellation reaches about 20,499 (roughly 14.3 binary digits), explaining why a reduced matrix alone is insufficient evidence of accuracy.

Complete real 2× chain, 128-frame stereo, weighted search, three repeats in the broad matrix. Every time cell is **p50/p95/p99/max ms**. Z = original merged B4 exact-zero; S = guarded Schur. Raw records additionally retain B3, B4 dense, current dense, mono, solve/backtrack distributions and every measured deadline/failure statistic.

| Host / signal | Solver | CPU block ms | Wall block ms | Misses CPU/wall | Failed internal channel samples |
| --- | --- | --- | --- | ---: | ---: |
| 44100 / sine | Z | 2.20/3.70/3.75/3.75 | 2.20/3.70/3.75/3.75 | 12/12 of 105 | 0 |
| 44100 / sine | S | 2.47/3.71/3.74/3.79 | 2.47/3.71/3.74/3.79 | 23/23 of 105 | 0 |
| 44100 / saturation | Z | 4.28/6.54/7.07/7.12 | 4.28/6.53/7.07/7.12 | 105/105 of 105 | 6 |
| 44100 / saturation | S | 4.80/6.68/7.08/7.16 | 4.80/6.68/7.08/7.16 | 105/105 of 105 | 6 |
| 44100 / stress | Z | 5.55/8.87/9.29/9.48 | 5.55/8.87/9.29/9.48 | 261/261 of 261 | 0 |
| 44100 / stress | S | 6.19/7.74/9.35/9.43 | 6.19/7.74/9.35/9.43 | 261/261 of 261 | 0 |
| 44100 / burst | Z | 2.32/4.59/7.27/7.82 | 2.32/4.59/7.27/7.82 | 151/152 of 414 | 2 |
| 44100 / burst | S | 2.61/5.00/6.06/8.24 | 2.60/5.00/6.06/8.24 | 129/128 of 414 | 2 |
| 44100 / recovery | Z | 2.33/4.15/5.51/7.45 | 2.33/4.15/5.51/7.45 | 373/373 of 1551 | 2 |
| 44100 / recovery | S | 2.60/4.55/5.37/7.40 | 2.60/4.55/5.37/7.40 | 261/262 of 1551 | 2 |
| 44100 / automation | Z | 2.34/2.59/2.78/2.90 | 2.34/2.59/2.78/2.90 | 1/0 of 105 | 0 |
| 44100 / automation | S | 2.65/4.00/4.05/4.06 | 2.65/4.00/4.05/4.06 | 34/34 of 105 | 0 |
| 48000 / sine | Z | 2.18/2.30/2.37/2.45 | 2.18/2.30/2.37/2.45 | 0/0 of 114 | 0 |
| 48000 / sine | S | 2.45/2.66/2.87/2.88 | 2.45/2.65/2.87/2.88 | 5/5 of 114 | 0 |
| 48000 / saturation | Z | 4.05/4.46/4.71/5.34 | 4.05/4.48/4.70/5.33 | 114/114 of 114 | 0 |
| 48000 / saturation | S | 4.50/4.99/5.12/5.16 | 4.50/4.99/5.12/5.16 | 114/114 of 114 | 0 |
| 48000 / stress | Z | 4.99/5.37/5.61/6.14 | 4.99/5.37/5.61/6.14 | 282/282 of 282 | 0 |
| 48000 / stress | S | 5.62/5.97/6.12/6.25 | 5.62/5.97/6.14/6.35 | 282/282 of 282 | 0 |
| 48000 / burst | Z | 3.12/4.23/4.46/4.63 | 3.12/4.23/4.46/4.63 | 393/393 of 450 | 0 |
| 48000 / burst | S | 3.52/4.73/5.13/5.69 | 3.52/4.73/5.13/5.69 | 397/397 of 450 | 0 |
| 48000 / recovery | Z | 3.05/3.89/4.28/4.85 | 3.05/3.89/4.28/4.84 | 913/912 of 1689 | 0 |
| 48000 / recovery | S | 3.43/4.25/4.80/5.02 | 3.43/4.25/4.80/5.01 | 1114/1110 of 1689 | 0 |
| 48000 / automation | Z | 2.35/2.63/2.91/3.67 | 2.35/2.63/2.91/3.67 | 6/6 of 114 | 0 |
| 48000 / automation | S | 2.64/2.92/3.06/3.07 | 2.64/2.92/3.06/3.07 | 42/42 of 114 | 0 |

Solver-only pass on the identical FIR-reconstructed source and delayed gain events, 128-frame stereo:

| Host / signal | Solver | CPU block ms | Wall block ms |
| --- | --- | --- | --- |
| 44100 / sine | b4-zero | 2.19/3.71/3.74/3.75 | 2.19/3.71/3.74/3.74 |
| 44100 / sine | schur | 2.48/3.72/3.77/3.78 | 2.48/3.72/3.77/3.78 |
| 44100 / stress | b4-zero | 5.53/7.98/9.29/9.46 | 5.53/7.98/9.29/9.46 |
| 44100 / stress | schur | 6.19/9.19/9.39/9.50 | 6.19/9.19/9.39/9.50 |
| 48000 / sine | b4-zero | 2.21/2.43/2.50/2.52 | 2.21/2.43/2.50/2.52 |
| 48000 / sine | schur | 2.46/2.80/2.99/3.13 | 2.46/2.85/3.13/3.14 |
| 48000 / stress | b4-zero | 5.01/5.46/5.71/6.42 | 5.01/5.46/5.71/6.41 |
| 48000 / stress | schur | 5.67/6.05/6.24/7.02 | 5.67/6.04/6.24/7.02 |

Broad-matrix mono guarded Schur (times p50/p95/p99/max ms):

| Host / signal | CPU cost | CPU block ms | Wall block ms | Misses CPU/wall |
| --- | ---: | --- | --- | ---: |
| 44100 / sine | 0.444 | 1.23/1.84/1.90/2.03 | 1.23/1.84/1.90/2.03 | 0/0 of 105 |
| 44100 / stress | 1.153 | 3.11/4.62/4.72/4.78 | 3.11/4.62/4.72/4.78 | 260/260 of 261 |
| 48000 / sine | 0.463 | 1.22/1.31/1.40/1.45 | 1.22/1.31/1.40/1.45 | 0/0 of 114 |
| 48000 / stress | 1.097 | 2.81/3.90/4.24/4.32 | 2.81/3.90/4.24/4.32 | 282/282 of 282 |

Rotated quiet retest: three rounds, three repeats per round, 128-frame stereo. Cost is the median CPU seconds/audio second across rounds. p99 ranges are the range of round percentiles, not a pooled percentile.

| Host / signal | Variant | CPU cost | CPU p99 range ms | Wall p99 range ms | Max CPU/wall block ms |
| --- | --- | ---: | --- | --- | --- |
| 44100 / sine | b3 | 0.903 | 2.90–3.16 | 2.90–3.16 | 3.93/3.93 |
| 44100 / sine | b4-dense | 0.911 | 2.96–3.04 | 2.95–3.04 | 3.69/3.69 |
| 44100 / sine | b4-zero | 0.778 | 2.47–2.73 | 2.47–2.73 | 2.90/2.89 |
| 44100 / sine | b5-dense | 0.912 | 2.93–4.25 | 2.92–4.25 | 5.56/5.55 |
| 44100 / sine | schur | 0.873 | 2.75–2.99 | 2.75–3.06 | 3.57/3.57 |
| 44100 / stress | b3 | 2.233 | 7.28–7.72 | 7.28–7.72 | 9.39/9.39 |
| 44100 / stress | b4-dense | 2.251 | 7.16–7.44 | 7.16–7.44 | 7.65/7.65 |
| 44100 / stress | b4-zero | 1.940 | 6.19–6.30 | 6.19–6.30 | 8.26/8.25 |
| 44100 / stress | b5-dense | 2.263 | 7.21–7.47 | 7.21–7.47 | 9.29/9.29 |
| 44100 / stress | schur | 2.166 | 6.75–7.49 | 6.86–7.49 | 8.22/8.22 |
| 48000 / sine | b3 | 0.977 | 2.85–3.12 | 2.85–3.12 | 3.44/3.44 |
| 48000 / sine | b4-dense | 0.974 | 2.90–3.04 | 2.90–3.04 | 3.83/3.83 |
| 48000 / sine | b4-zero | 0.836 | 2.49–3.08 | 2.48–3.08 | 3.48/3.48 |
| 48000 / sine | b5-dense | 0.981 | 2.87–3.00 | 2.87–3.00 | 3.13/3.13 |
| 48000 / sine | schur | 0.939 | 2.76–3.03 | 2.75–3.03 | 3.15/3.14 |
| 48000 / stress | b3 | 2.210 | 6.48–7.02 | 6.48–7.02 | 7.17/7.17 |
| 48000 / stress | b4-dense | 2.241 | 6.75–7.15 | 6.75–7.15 | 9.33/9.32 |
| 48000 / stress | b4-zero | 1.913 | 5.63–5.74 | 5.63–5.74 | 6.66/6.66 |
| 48000 / stress | b5-dense | 2.241 | 6.64–7.13 | 6.67–7.12 | 7.83/7.83 |
| 48000 / stress | schur | 2.146 | 6.43–6.60 | 6.42–6.60 | 7.66/7.66 |

| Host / signal | Schur speedup vs B3 | vs B4 dense | vs B4 zero |
| --- | ---: | ---: | ---: |
| 44100 / sine | 1.034× | 1.044× | 0.891× |
| 44100 / stress | 1.031× | 1.039× | 0.896× |
| 48000 / sine | 1.041× | 1.037× | 0.891× |
| 48000 / stress | 1.030× | 1.044× | 0.892× |

The current dense comparator has less than 0.8% median-throughput difference versus merged B4 dense in these retests; its numerics remain unchanged. Individual p99/max values vary substantially and sometimes regress. No tail improvement is claimed merely from a small mean saving.

Varied host blocks, stereo 7 kHz stress, CPU seconds/audio second in the broad matrix:

| Host | Block | B4 zero | Schur | Schur CPU / B4 zero |
| --- | ---: | ---: | ---: | ---: |
| 44100 | 1 | 2.031 | 2.249 | 1.107× |
| 44100 | 32 | 2.102 | 2.227 | 1.059× |
| 44100 | 128 | 2.029 | 2.198 | 1.083× |
| 44100 | 256 | 1.988 | 2.294 | 1.154× |
| 44100 | 1024 | 1.937 | 2.179 | 1.125× |
| 48000 | 1 | 1.927 | 2.232 | 1.158× |
| 48000 | 32 | 1.968 | 2.154 | 1.095× |
| 48000 | 128 | 1.892 | 2.121 | 1.121× |
| 48000 | 256 | 1.909 | 2.141 | 1.121× |
| 48000 | 1024 | 1.926 | 2.145 | 1.114× |

Every stressed stereo full-chain block at sizes 32–1,024 missed the raw deadline for every variant. At one-frame blocks, a few startup calls fit (3–27 CPU calls per render set, depending on variant/rate); the remaining tens of thousands miss. One-frame partitioning makes the Schur preparation disadvantage larger; beyond 128 frames the B3 internal chunk limit prevents indefinitely increasing cache amortization. All paired input grids match. Host/high-grid waveform differences are at floating-point scales in this nominal matrix; identical failure frame/type histories do not imply bitwise equality of the floating-point residual fields in first-failure reports. The raw `failure_histories_equal` field tests complete first-failure objects including those floats.

Maximum cross-solver left host-output difference is **2.558e-13 V**; all nominal full-chain failure counts match. Raw waveforms are reproducible with `--dump`; retained SHA-256 digests and maximum differences cover the entire render, not only a selected FFT window. There are zero ordinary processing allocations and zero partition/stereo replay mismatches.

At 44.1 kHz, median retest stress CPU p99 is **7.196 ms**. Against **2.902 ms** raw and **0.726 ms** provisional plugin share this still needs **2.48×** / **9.92×** further reduction (about **59.7%** / **89.9%** CPU savings). p99.9 and actual Windows/Cubase headroom remain unmeasured.

At 48 kHz, median retest stress CPU p99 is **6.580 ms**. Against **2.667 ms** raw and **0.667 ms** provisional plugin share this still needs **2.47×** / **9.87×** further reduction (about **59.5%** / **89.9%** CPU savings). p99.9 and actual Windows/Cubase headroom remain unmeasured.

Amdahl’s law, `S_total = 1/((1-f)+f/S_kernel)`, with an illustrative `f=0.75` and checked kernel speedup **0.872×** versus B4 zero predicts only **0.901×** overall. This share is illustrative, not a new unbiased profile. Actual repeated end-to-end comparisons show the regression directly, including cache preparation, source reconstruction and all safeguards. The unchanged 31-host-frame filter delay and filters’ small CPU cost cannot repair this deficit.


## Reproduction and verification

Use standalone offline C++20 with no external numerical dependency. The original B3 kernel comparison is explicitly staged from the pinned repository commit; default builds do not require Git history or this source. The optional feasibility timing executable is Linux-only because it uses the thread CPU clock; the DSP and circuit tests remain portable.

```bash
cmake --preset release -B /tmp/as18-b5-release
cmake --build /tmp/as18-b5-release
ctest --test-dir /tmp/as18-b5-release --output-on-failure --no-tests=error
taskset -c 16 /tmp/as18-b5-release/amber_signal_nv_schur_tests --extended
# Add an explicitly staged original B3 kernel to the offline evidence executable:
bash tools/benchmark/stage_nv_b3_kernel.sh /tmp/as18-b5-b3-kernel.cpp
cmake --preset release -B /tmp/as18-b5-release \
 -DAMBER_NV_B3_KERNEL_SOURCE=/tmp/as18-b5-b3-kernel.cpp
cmake --build /tmp/as18-b5-release --target amber_signal_nv_schur_feasibility
# Offline partition comparison with actual original Newton systems:
taskset -c 8 /tmp/as18-b5-release/amber_signal_nv_schur_feasibility
bash tools/benchmark/build_nv_original.sh /tmp/as18-b5-release /tmp/as18-b5-b3 b3
bash tools/benchmark/build_nv_original.sh /tmp/as18-b5-release /tmp/as18-b5-b4 b4
taskset -c 8 python3 tools/benchmark/nv_schur_matrix.py \
 /tmp/as18-b5-release/amber_signal_nv_benchmark \
 /tmp/as18-b5-b3/original-benchmark /tmp/as18-b5-b4/original-benchmark
taskset -c 8 python3 tools/benchmark/nv_schur_matrix.py \
 /tmp/as18-b5-release/amber_signal_nv_benchmark \
 /tmp/as18-b5-b3/original-benchmark /tmp/as18-b5-b4/original-benchmark --retest
```

`build_nv_original.sh` compiles the pinned original circuit **and nonlinear processor** with the same appended options layout and B5 benchmark object; unchanged other objects are shared. This preserves the original process/advance implementation rather than accidentally benchmarking the new cache wrapper against old elimination. Original B3/B4 sources ignore the appended Schur selector; the driver selects only their supported modes.

The read-only private `linear_system` helper assembles the actual original Jacobian and RHS from an explicit prior state and trial, without advancing or altering history. The kernel corpus samples initial and final iterates every 193 frames and every failed step from complete reference renders, including DC, low drive, clipping, burst/recovery and 7 kHz stress. It does not claim to record every rejected line-search trial. The extended electrical comparison audits every accepted step separately.

All local checks were executed. GCC 11 Debug/Release, Clang 14 Debug/Release and Clang 14 Debug ASan/UBSan with leak detection passed **9/9 CTests** each. After the optional historical-kernel interface change the corresponding feasibility CTest was rebuilt and rerun in all four non-GCC-Release configurations (1/1 each); GCC Release reran all 9 with the staged B3 kernel enabled. LLVM 14 formatting and configured clang-tidy passed for source/tests and the changed C++ tools. Python driver compilation and shell syntax checks passed. There are no remaining local build/test/analysis failures. [Executed check summaries](../tools/benchmark/as18-b5-verification.txt).

Build configurations use `cmake -S . -B /tmp/as18-b5-<config> -G Ninja -DCMAKE_CXX_COMPILER=/usr/bin/{g++-11,clang++-14} -DCMAKE_BUILD_TYPE={Debug,Release} -DCMAKE_EXPORT_COMPILE_COMMANDS=ON`, then `cmake --build` and `ctest --output-on-failure`. Sanitizers add `-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -fno-pie` and linker flags `-fsanitize=address,undefined -no-pie`, with `ASAN_OPTIONS=detect_leaks=1`. Static analysis uses `run-clang-tidy-14 -quiet -clang-tidy-binary clang-tidy-14 -p <clang-debug-build> "$PWD/(src|tests)/"` and direct `clang-tidy-14` for the two changed C++ tools; formatting uses `clang-format-14 --style=file --dry-run --Werror`.

The 134-case native dense replay matches every archived B4/B1 numerical object and output digest; prior regression evidence files are unchanged. Complete electrical histories also compare dense/exact-zero at every tick. Use `--suite --repeats 3` followed by `compare_nv_baseline.py --numerics-only --exact-numerics` for the same regression check.

Retained evidence: [initial gate](../tools/benchmark/as18-b5-gate.csv), [initial reference trajectory counts](../tools/benchmark/as18-b5-gate-trajectories.csv), [final kernel/conditioning](../tools/benchmark/as18-b5-before-growth-kernel.csv), [final corpus trajectory counts](../tools/benchmark/as18-b5-before-growth-kernel-trajectories.csv), [GCC electrical summaries](../tools/benchmark/as18-b5-electrical.csv), [GCC failure events](../tools/benchmark/as18-b5-electrical-failures.csv), [Clang electrical summaries](../tools/benchmark/as18-b5-clang-electrical.csv), [Clang failure events](../tools/benchmark/as18-b5-clang-electrical-failures.csv), [full chain matrix](../tools/benchmark/as18-b5-before-growth-chain.jsonl), [quiet retest](../tools/benchmark/as18-b5-before-growth-retest.jsonl), [native regression](../tools/benchmark/as18-b5-native-dense.jsonl).

Kernel CSV records use `conditioning,partition,key,corpus_index,kappa_A,scaled_A,kappa_S,scaled_S,kappa_J,scaled_J`; `summary` gives count/rejections/changed corrections, max absolute/relative correction difference, backward error, min block pivot, max growth/cancellation/condition bound. Timing variants 0/1/2/3/4 mean retained dense, exact-zero, unchecked reduction, full guarded reduction, original B3, respectively; the initial gate predates variant 4 and the condition-bound check. Electrical CSV `tolerance` is the current-relative bound (1e-8 nominal, 1e-9 tightened); all four original tolerances are scaled together. A first/last frame equal to the render length means no such event. Signal indices 0/1/2 mean long corrected burst, stress and sustained clipping. Method/gain/search indices follow the public enums. Failure CSV records identify rate, gain, method, search, signal, tolerance, solver, frame, status, solves and backtracks. The matrix’s comparison digests and maximum differences cover the left host and both internal substeps; stereo output digests and independent partition replay cover both channels.


## Engineering decision and remaining gates

**Mathematically feasible; retain only as an opt-in research comparator. The measured pre-counter-change prototype is not a runtime upgrade over B4 exact-zero. Final-revision performance remains unvalidated.** The nine-node reduction preserves the circuit and nominal accepted electrical histories to sub-nanovolt scales with the original acceptance audits, but the measured earlier guarded kernel is about 15% more expensive than exact-zero and its actual chain costs about 12% more in the quiet repeated cases. Its 3–4% saving against original dense does not justify replacing the comparators, especially with larger small-block preparation cost and changed tightened failure timing. Dense remains the default. Any future default decision requires separate owner approval.

This is not evidence that every Schur formulation must lose. The next bounded investigation would precompute the **complete linear active-port Schur contribution**, assemble only the variable device block into it, and fuse sparse full-system scaling/residual/condition calculations using the verified stamp envelope. Stable companion expressions could avoid repeated subtraction of large C17/P-path terms. Such work must keep every original derivative and history term and revalidate the full recovered correction and failures. Merely making the cache persistent would help one-frame preparation but would not remove the measured verification bottleneck at ordinary blocks. No new approximation, weakened certificate or tolerance change is recommended.


Production failure recovery, full-path AS-17, physical TF10015 evidence, residual aliasing, FTZ/DAZ ownership, Windows/Cubase p99.9/worst-call headroom, final latency/fidelity acceptance and AS-18 closure remain separate open gates. No default switch, merge or issue closure follows from this report.

The interrupted later matrix is retained as [partial post-counter-change evidence](../tools/benchmark/as18-b5-partial-post-growth-chain.jsonl). It is not a completed matched timing study and must not replace the completed pre-change tables. Further numerical investigation and optimization were stopped by owner instruction.
