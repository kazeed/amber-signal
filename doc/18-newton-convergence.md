# AS-18 Phase B2 — Nonlinear Newton convergence

**Recommendation. Keep balanced Armijo and absolute KCL energy as opt-in research policies.** Both eliminated the nominal failures across the tested four rates, two integration rules, three shunts and eight workloads. They also agreed closely with separately converged matched-step trajectories. At tightened tolerance both retain floating-point-sensitive failures. Timing and effort tails depend on signal and rate, and the isolated processor still exceeds stressed stereo block budgets. The default remains the merged B1 weighted search. [Issue #18](https://github.com/kazeed/amber-signal/issues/18) · [Phase B1](18-solver-optimization.md)

## Search equations and circuit accuracy

Each step solves the original incremental nodal KCL residual $F(x)=i_{\mathrm{cond}}(x,G)+B i_q(x)$ with previous accepted branch charge and charge current. In a trapezoidal step $i_q=2r(q-q_{old})-i_{q,old}$, where $r$ is sample rate. BE uses $r(q-q_{old})$ including at a gain change or after failure. The Jacobian remains $\partial i_{\mathrm{cond}}/\partial x+\alpha B\partial q/\partial x$, including transistor junction and board capacitance derivatives. The board resistor/capacitor inventory and device models come from the through-D isolated fixture. The shunt changes the local T–V conductance while the previous charge enters the new step. [EX/10 283 p. 2, NV TR4–TR6](research/sources.md#neve-ba283) — source PDF p. 2 · [EH10067 p. 1, S–U and T–V](research/sources.md#neve-31102) — source PDF p. 1 · [AS-15 discrete equations](15-nonlinear-amplifier.md#implicit-solve-and-lifecycle)

All three policies use $J\Delta=-F$, the same last-accepted-voltage seed, the same pivot checks and the same bounded halving sequence $\lambda=1,1/2,\ldots$. To commit a nonzero-residual trial, every KCL row must satisfy its original absolute-plus-relative branch-current tolerance, and every component of the **full proposed** Newton correction must satisfy its original absolute-plus-relative voltage bound. Iterates selected by the search are provisional. A small damped motion alone cannot accept a sample. Exact-zero residual retains the existing direct acceptance path. Failures still hold accepted voltages, branch charges and charge currents until the next attempted step. Nominal caps are 24 solves and ten halvings per solve, with hard configurable caps of 32 and 12. The diagnostic auditor is outside processing.

| Option | Fixed ranking within one search |
| --- | --- |
| `weighted` | Existing maximum $\max_i |F_i|/(I_a+I_r S_i)$ with $S_i$ the sum of absolute branch currents on the starting row. Strict descent. |
| `energy` | Strict descent of $\sum_i(F_i/R)^2$ with $R=\|F_{start}\|_\infty$. The common starting scale makes the squared norm dimensionless and avoids squaring tiny currents directly. |
| `balanced` | $\Phi=\sum_i(w_i F_i/R)^2$ with $w_i=1/\max(1/8,S_i/\max_j S_j)$. Use unit weights when all branch sums vanish. Freeze the weights until the next Newton iterate. Require $\Phi(x+\lambda\Delta)<(1-2\cdot10^{-4}\lambda)\Phi(x)$. |

A candidate can lower the residual on several rows yet raise the weighted maximum. For example, at 48 kHz frame 2,502 the last full B1 candidate reduced maximum absolute KCL from 59.13 to 18.53 µA, while weighted merit rose from 6.36 million to 75.16 million. A row carrying little current receives a small denominator. As TR4 and TR5 move between weak injection and saturation, the feedback and branch-charge history can make the residual rotate among nodes during a trial. A rank based on the single worst normalized row can therefore spend many halvings protecting one row while the overall KCL imbalance improves. A full Newton step can also overshoot into an exponential junction-current excursion, so taking every full step is unsafe. [B1 frame traces](18-solver-optimization.md#native-rate-convergence-investigation)

Absolute energy allows progress across rows but can be dominated by a few large terms. Balanced energy preserves up to an eightfold difference in residual weights while preventing a nearly inactive row from getting an arbitrarily large ranking weight. The cap is an experimental search parameter. At a smooth finite iterate with an exact Newton direction and fixed weight matrix, $\Phi'(0)=-2\Phi(0)$, so the Armijo bound asks for a small fraction of predicted reduction. A nonfinite trial loses the search. The final norm still uses uncapped tolerances evaluated at the proposed committed state. This experiment evaluates the scaling and sufficient-decrease test together. Reusing the previous accepted seed let us isolate the effect of ranking and damping. Given the nominal convergence gains from that change alone, we deferred extrapolation and its state and switching sensitivities.

## Whole-trajectory results and bounds

The baseline is merged B1 at `7fafc5c`. GCC 11.4.0 Release reproduced its 134 benchmark digests and complete legacy numerical objects as well as all 20 frozen probe hashes. The B2 matrix uses the same timing harness and 128-frame mono by default. It crosses all four rates, BE/TR, open/330/120 Ω and eight signals covering 100 µV, 50 mV, 0.5 V, corrected burst and 1.5 s recovery, 20 mV bipolar edges, automation and 1 nV. Supplemental cases add three tightened bursts, stereo timing and subnormals, one-frame timing and a 20 ms sustained finite fault. Each strategy renders each case from reset and gets its own history. Every case uses three timing repeats and a single-frame replay. Failed traces are marked and are excluded from waveform parity scores. [B1 frozen probe hashes](../tools/benchmark/as18-b1-gcc11-probe.sha256) · [B2 matrix runner](../tools/benchmark/nv_convergence_matrix.py)

| Rate | Weighted BE failures, saturation / burst / recovery | Weighted TR failures, saturation / burst / recovery | Energy and balanced, both methods |
| --- | ---: | ---: | ---: |
| 44.1 kHz | 55 / 54 / 54 | 63 / 59 / 59 | 0 |
| 48 kHz | 59 / 57 / 57 | 432 / 429 / 429 | 0 |
| 88.2 kHz | 0 / 1 / 1 | 3 / 1 / 1 | 0 |
| 96 kHz | 0 / 0 / 0 | 0 / 0 / 0 | 0 |

All nominal failures occurred at 120 Ω during saturation, burst or recovery. Weighted failed 1,814 samples across 17 of 192 renders, with 1,337 iteration-limit and 477 no-descent reports. Each energy strategy completed all 4,061,610 nominal mono steps. For the 48 kHz TR burst in isolation, weighted returned 284 iteration-limit and 145 no-descent failures, with first/last failure frames 2,502/7,159. Its 69,097 backtracks fell to 2,375 with energy and 2,073 with balanced. At 96 kHz and 0.5× tolerance all completed the burst. At 0.1× the failure counts were 2/1/1 and at 0.05× they were 1/1/1, in weighted/energy/balanced order. [All 627 executable runs](../tools/benchmark/as18-b2-wsl2-gcc11-matrix.jsonl)

Clang 14 Release independently reran all 627 cases with one timing repeat. All corresponding output digests, replay diagnostics, backtrack quantiles and maximum accepted normalized KCL matched the GCC 11 Release results exactly. The tightened failure frames matched too. The recorded SHA-256 hashes the ordered JSON array of case identities, replay digest and diagnostics with sorted keys and compact separators. [Cross-compiler verification](../tools/benchmark/as18-b2-cross-compiler.json)

Every failed step in the public benchmark reproduced held P and U. Every measured render reproduced across block partitions with zero observed ordinary C++ allocations, zero replay mismatches and zero nonfinite port outputs. The unit test rechecks the complete 48 kHz corrected burst with both research policies against the committed-state auditor. It also checks in-place partition replay, independent stereo state during switching, forced failure during a switch, 32 consecutive failed steps preserving all branch history, and BE restart from the last accepted state. The original CTest regressions remain active.

Across the nominal cases, the largest solve/backtrack counts on a sample were 24/225 weighted, 13/23 energy and 13/15 balanced. The 48 kHz TR burst solve distributions (p50/p95/p99/max) were 3/7/24/24, 4/7/8/12 and 4/7/8/11, and backtrack distributions were 0/1/148/225, 0/0/4/20 and 0/0/4/11. Across the complete matrix the smallest scaled pivot was at least $2.09\times10^{-6}$ and the largest normalized linear backward error was below $4.39\times10^{-16}$. The largest accepted KCL was about 60.43 pA and the largest accepted normalized KCL was below 1 for each policy. The sustained finite fault caused 960 consecutive failed frames per channel for all policies, all typed singular, with the first post-fault sample resuming from held charge. This injected fault probes rollback and accounting under sustained failure. It has no electrical overload interpretation.

## Tight recovery and floating-point limits

The tight 96 kHz baseline reproduced frames 23,430 and 32,518 (244.0625 and 338.7292 ms). At tolerance scale 0.1, absolute energy failed at frame 32,364 and balanced at frame 23,436. In both, the final normalized KCL was below one while the full voltage correction failed its bound.

| Search / frame | Last absolute KCL (fA) | Normalized KCL | Largest correction (pV) | Largest correction / local bound |
| --- | ---: | ---: | ---: | ---: |
| Weighted / 23,430 | 1.895 | .0355 | 8.606 | 1.565 |
| Weighted / 32,518 | .978 | .0272 | .912 | 1.059 |
| Energy / 32,364 | .153 | .0167 | .471 | 1.107 |
| Balanced / 23,436 | 2.321 | .1514 | 9.162 | 1.527 |

Balanced’s last full candidate lowered the maximum from 2.321 to 0.926 fA, while its weighted energy rose from 5.138 to 10.386 because other rows grew. Absolute energy’s final eleven trials all raised its ranking too. At this scale, charge differences and cancellation against previous charge current and conduction can move the largest residual between rows when a candidate crosses a rounding boundary. The last minimum scaled pivots were about $7.7\times10^{-6}$ and the recorded linear backward errors at most $1.42\times10^{-16}$. Rebuilding the probe with x87 intermediates shifted the tight failure in each policy to frame 23,412 (weighted), 32,530 (energy) and 32,395 (balanced). These render-dependent failure locations support a precision-sensitive plateau. A higher-precision ground truth for those histories is still missing, and strict descent at this scale remains unreliable. Tolerances, iteration limits and commit conditions were held fixed within each comparison.

## Electrical comparison

The matched-step reference independently converges each trajectory using a separately built x87 probe, absolute energy ranking and 0.25× all four numerical tolerances. It shares the constitutive equations and discretization with the SSE build. This separates root and trajectory comparisons from differences caused by integration method, timestep or simulator. For every sampled comparison, the auditor reevaluates original KCL with the pre-step history, computes the full Newton correction again and checks the committed charge and charge-current arrays. It records exact state histories and tests rollback on failures. The optional CSVs contain the entire voltage, charge and charge-current vectors for every sample. Digests and aggregate discrepancies are stored with the experiment. [Waveform evidence driver](../tools/ngspice/ba283-nv/newton_convergence.py)

The 53 audited trajectories per search include every nominal burst rate/method/shunt, 120 Ω long recovery, bipolar edges and gain automation across the four rates and both methods, and 96 kHz tone and signed 1 nV probes. Audits checked 1,598,910 samples per policy, with zero history discrepancies and both recomputed acceptance ratios at or below 1 on committed states. The separately converged reference completed all 53 trajectories, while 12 weighted renders were ineligible for waveform scoring due to failure.

| Maximum over complete matched trajectories | Weighted, 41 | Energy, 53 | Balanced, 53 |
| --- | ---: | ---: | ---: |
| Loaded P (nV) | 22.97 | 25.28 | 25.66 |
| Any node (nV) | 23.12 | 38.68 | 38.55 |
| Board branch charge (fC) | 1.05 | 1.68 | 2.12 |
| Junction branch charge (aC) | 0.440 | 0.446 | 0.446 |
| Board branch charge current (pA) | 41.12 | 41.00 | 41.00 |
| Junction branch charge current (pA) | 7.77 | 7.84 | 7.45 |

The separately compiled stimulus differed by at most 0.114 pV. With balanced Armijo, the gain-automation cases differed by at most 0.182 nV at any node, and the bipolar edge traces by at most 0.281 nV at P. Across its bursts, compression differed by less than $3.7\times10^{-10}$ dB and the five-cycle recovery criterion matched the reference in every render. At 96 kHz, the 100 µV tone's final P/G was 26.549 dB / −0.121°, and the signed 1 nV runs differed from reference by less than 6.4 fV at P. The signed phasor and harmonic measurements remain a numerical-floor study, consistent with the precision caveats in AS-15. [Per-trajectory hashes, spectra and state distances](../tools/benchmark/as18-b2-gcc11-waveforms.jsonl)

### Independent extended ngspice reference

ngspice 36 independently simulated the corrected 1.5 s 120 Ω burst with the pinned AS-09 2N3904 card and the same bench and source envelope. Extend duration alone and repeat with half the maximum internal step and, separately, 10× tighter device solver tolerances. The cases used a 5 µs export grid. The tighter and half-step compression results differed by 0.000052 dB and their final-cycle mean P values by 0.32 µV. The refined, half-step and tight runs all reached five cycles within 0.1 dB of pre-burst gain **422 ms** after the ramp. Their final gain was approximately **+0.08734 dB** relative to baseline and P retained **+41.034 mV** mean displacement. Fundamental gain recovery and return to DC bias occur on different time scales. [AS-09 model provenance](09-ngspice-reference.md#simulator-and-model-provenance) · [Source card](https://home.uncg.edu/~ehhellen/spice_stuff.html)

| Extended 120 Ω burst | Compression (dB) | Plateau min/max P (V) | H2/H3 (dBc) | THD H2–H10 (%) | Final mean P (mV) | Peak C13/C17 (µC) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| ngspice half-step | −4.04210 | −5.25830 / +6.39968 | −12.7322 / −17.1032 | 28.1858 | 41.0343 | 18.4496 / 31.8044 |
| 96 kHz BE balanced | −4.03706 | −5.25812 / +6.39937 | −12.7423 / −17.0832 | 28.1881 | 40.9397 | 18.4116 / 31.7349 |
| 96 kHz TR balanced | −4.04245 | −5.27523 / +6.40992 | −12.7316 / −17.1041 | 28.1937 | 41.0014 | 18.4473 / 31.7833 |

The 96 kHz BE and TR runs both reached the same 422 ms recovery point. TR5 BC peak incremental charge was 36.02 pC for BE and 36.51 pC for TR. Sampling the half-step SPICE export at the 96 kHz timestamps found maximum P differences of 0.399 V (BE, 114.375 ms) and 0.546 V (TR, 113.375 ms) on the strong-drive plateau. After 200 ms these fell to 1.350 mV and 0.117 mV. C13/C17 full-trace differences were 38.2/70.0 nC for BE and 2.47/31.5 nC for TR. Close agreement of plateau peaks and spectra can coexist with sizable pointwise differences around fast clipped transitions. The nanovolt matched-step agreement locates those larger differences outside the line-search change. [Extended SPICE case metrics](../tools/benchmark/as18-b2-ngspice-recovery.json) · [SPICE grid comparison](../tools/benchmark/as18-b2-ngspice-grid-distance.json)

The fixed-step and adaptive waveforms use different grids and different integration histories. The fixed-step comparison measures policy sensitivity under the same implicit equations. The adaptive comparison independently checks the physical fixture response at the declared ports. It also checks C13 and C17 charge from their terminal voltages relative to bias. Junction charge/current comparisons in B2 are against the matched-step reference.

## Runtime implications and recommendation

Release timings used GCC 11.4.0 on WSL2 6.18.58.1 x86-64 on an i5-13600K, pinned to logical CPU 8. The policies rotate per case in one process sequence. Each executable render is host-free. The benchmark measures thread CPU and wall-clock intervals separately. Host load, frequency and scheduling were uncontrolled.

Each stereo row uses 128 frames and nominal trapezoidal at 120 Ω. Entries are CPU s/audio s followed by CPU block p99/max in ms. The raw report includes wall p50/p95/p99/max and deadline counts.

| Rate / stimulus | Weighted | Energy | Balanced | Wall misses, weighted / energy / balanced |
| --- | ---: | ---: | ---: | ---: |
| 48 kHz low level | 0.549, 2.18/2.27 | 0.515, 2.20/2.27 | 0.527, 2.20/2.21 | 0/0/0 of 114 |
| 96 kHz low level | 1.134, 2.10/2.13 | 1.024, 2.10/2.12 | 1.033, 2.11/2.13 | 84/52/61 of 225 |
| 48 kHz saturation | 1.733, 9.34/10.16 | 1.106, 4.59/4.62 | 1.310, 4.91/5.08 | 102/70/114 of 114 |
| 96 kHz saturation | 1.806, 3.91/4.20 | 1.927, 3.88/3.97 | 1.938, 4.13/4.22 | 225/225/225 of 225 |
| 48 kHz burst | 0.820, 7.74/10.27 | 0.757, 3.81/4.70 | 0.790, 4.51/4.78 | 105/64/68 of 450 |
| 96 kHz burst | 1.488, 3.12/3.71 | 1.502, 3.33/4.16 | 1.445, 2.75/3.09 | 809/831/811 of 900 |
| 48 kHz 7 kHz stress | 1.500, 4.80/6.46 | 1.399, 6.29/6.35 | 1.334, 5.70/5.74 | 282/282/282 of 282 |
| 96 kHz 7 kHz stress | 2.337, 4.97/5.27 | 2.231, 4.67/4.91 | 2.223, 4.78/4.91 | 564/564/564 of 564 |


At 48 kHz mono with one frame per call, the corrected burst CPU p99 was 102.67/20.25/17.48 µs, while maxima reached 295/397/375 µs. Its budget is 20.83 µs per frame. Lower effort tails help the typical expensive sample, while the extreme timing remains variable. At 48 kHz stereo saturation, balanced now completes the waveform but still misses all 114 deadlines in this run. At 96 kHz stereo saturation the balanced CPU average and p99 rose from 1.806 to 1.938 s/audio s and 3.91 to 4.13 ms. At 96 kHz stereo the 7 kHz stress misses every deadline under each policy. Weighted 96 kHz burst wall max was 10.32 ms with a 3.71 ms CPU max, illustrating the additional scheduling tail. These observations prevent inferring a deadline guarantee from either the Newton iteration bound or lower mean load.

The separate legacy-policy timing rerun crossed a 15% local warning threshold on 28 metrics despite exact numerical replay. Interleaved seven-repeat B1/B2/B2/B1 retests narrowed the differences. At 96 kHz stereo low level, mean CPU was 1.004–1.012 before and 1.004–1.006 after. At 96 kHz stereo stress it was 2.221–2.234 before and 2.258–2.292 after. At 48 kHz one-frame stereo low level it was 0.507–0.512 before and 0.529–0.540 after, with CPU p99 of 16.4–17.8 versus 18.0–18.2 µs. At 44.1 kHz mono low level one after run had p99 of 1.136 ms and the other 0.833 ms versus 0.835–0.844 ms before. The data show residual timing variation and a small repeatable mean cost increase in the tested one-frame and stress retests. The retest leaves the contribution of code generation versus machine variation unresolved. [Interleaved timing retest](../tools/benchmark/as18-b2-gcc11-default-retest.jsonl)

Keep both policies opt-in. Balanced Armijo is the better-bounded candidate for further study when row scales differ. Absolute energy is a useful independent ranking comparison and had lower p99 than balanced for some loads. The nominal evidence justifies continuing with these policies, while the tightened failures and stressed timing leave the deployment decision open. Investigate roundoff-aware trial selection with the same final acceptance tests, bounded recovery across failure runs, and the impact of a real resampler and loaded fixture before selecting production settings. AS-17, Windows/Cubase, and owner-approved AS-05 CPU and latency gates remain open.

## Verification and reproduction

GCC 11 Debug and Release used network-isolated CMake/CTest. Clang 14 Debug and Release, Clang 14 ASan/UBSan with leak detection, LLVM 14 formatting and configured clang-tidy all passed. Each CTest configuration passed 5/5. The five CTests cover the existing AS-14, AS-15 and AS-18 regressions and the new solver checks.

```bash
cmake --preset release -B "$build_dir"
cmake --build "$build_dir" --target all amber_signal_nv_solver_probe amber_signal_nv_solver_checks
ctest --test-dir "$build_dir" --output-on-failure --no-tests=error
bash tools/benchmark/replay_nv_solver.sh "$build_dir" "$results/default-probe"
(cd "$results/default-probe" && sha256sum -c "$repo/tools/benchmark/as18-b1-gcc11-probe.sha256")
taskset -c 8 "$build_dir/amber_signal_nv_benchmark" --suite --repeats 3 > "$results/default.jsonl"
python3 tools/benchmark/compare_nv_baseline.py \
    tools/benchmark/as18-b1-wsl2-gcc11-after.jsonl "$results/default.jsonl" --numerics-only --exact-numerics
taskset -c 8 python3 tools/benchmark/nv_convergence_matrix.py \
    "$build_dir/amber_signal_nv_benchmark" > "$results/matrix.jsonl"

g++-11 -std=c++20 -O3 -mfpmath=387 -ffp-contract=off -Isrc -Isrc/include \
    src/nv_circuit.cpp tools/ngspice/ba283-nv/nv_solver_probe.cpp -o "$results/x87-probe"
"$plot_python" -B tools/ngspice/ba283-nv/newton_convergence.py \
    --probe "$build_dir/amber_signal_nv_solver_probe" --reference "$results/x87-probe" \
    --model "$model_path" --out "$results/electrical"
```

Set `plot_python` to an interpreter with NumPy 2.2.6. Stage the model as in AS-09. The SPICE helper verifies its digest and keeps the model, logs and run decks outside the repository. The 212 raw waveform CSVs take about 12 GB outside the checkout. To inspect the plateau, build with `-DAMBER_NV_DIAGNOSTICS=ON`, then use `AMBER_NV_TRACE_FRAME` set to the frame in the plateau table with the probe arguments `burst 96000 2 trap 0.5 0.1 10 intact` and the selected search as the final argument. The four detailed traces have [recorded digests](../tools/benchmark/as18-b2-gcc11-plateau.sha256). The profiler and detailed I/O are excluded from the processing build.
