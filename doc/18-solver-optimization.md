# AS-18 Phase B1 — Nonlinear NV solver optimization

The isolated NV solver spent most of its driven-signal time evaluating trial states and solving the equilibrated 18×18 system. Dense elimination was the largest single timed kernel. Three changes lowered thread CPU cost by 35% for the 48 kHz stereo low-level case, 39% for its 96 kHz equivalent and 35% for the 96 kHz stress tone in the Release suite. The 134 cases reproduced their output digests and complete benchmark replay records. A separate convergence experiment found acceptable roots for all ten traced failures by changing trial ranking alone. The released research processor still follows the original Newton path. [Issue #18](https://github.com/kazeed/amber-signal/issues/18) · [Phase A](18-performance-baseline.md)

## Measurement and hotspot evidence

Measurements used GCC 11.4.0, CMake 3.22, Release `-O3 -DNDEBUG`, Ubuntu 22.04 x86-64 on WSL2 6.18.58.1 and an Intel Core i5-13600K. The 134-case before/after suite ran on logical CPU 8, with three repeats of each case through the unchanged Phase A executable. The baseline was merged PR #41 at `250cc63`. `CLOCK_THREAD_CPUTIME_ID` measures execution of the calling thread, and the monotonic wall clock includes scheduling delays. Physical core placement, host load and frequency were uncontrolled. [Before JSONL](../tools/benchmark/as18-b1-wsl2-gcc11-before.jsonl) · [After JSONL](../tools/benchmark/as18-b1-wsl2-gcc11-after.jsonl)

The separate `AMBER_NV_DIAGNOSTICS` build records inclusive elapsed times on the executing thread. It times the actual processor on logical CPU 10 with one timing repeat, the benchmark's warmup and its single-frame replay. Times include probe overhead and any scheduling gaps. The original implementation's Jacobian probe brackets individual stamps, so clock calls dominate some small intervals and perturb the total. The final implementation times assembly as one operation. Use the independent, uninstrumented thread clock for speed comparisons. Phase sums overlap as described below. [Raw timers and call counts](../tools/benchmark/as18-b1-wsl2-phase-times.csv)

| Instrumented workload, mono | Before/after total advance (ms) | Linear solves | Before/after total ns per solve | Before/after evaluation ns per solve | Before/after linear ns per solve | Before/after search ns per solve |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 48 kHz low level | 154 / 68 | 29,402 | 5,229 / 2,298 | 2,541 / 533 | 2,333 / 1,492 | 1,741 / 414 |
| 96 kHz low level | 304 / 132 | 57,122 | 5,330 / 2,310 | 2,600 / 536 | 2,358 / 1,496 | 1,761 / 408 |
| 96 kHz saturation | 545 / 234 | 102,874 | 5,295 / 2,276 | 2,642 / 525 | 2,359 / 1,475 | 2,221 / 504 |
| 96 kHz 7 kHz stress | 1,730 / 735 | 307,470 | 5,627 / 2,391 | 2,995 / 612 | 2,347 / 1,493 | 2,689 / 618 |
| 48 kHz corrected burst | 1,176 / 429 | 155,334 | 7,568 / 2,764 | 4,871 / 955 | 2,326 / 1,490 | 4,366 / 938 |
| 96 kHz subnormal | 174 / 115 | 19,745 | 8,805 / 5,847 | 2,603 / 602 | 5,497 / 4,895 | effectively zero |

At 96 kHz low level the original linear solve took approximately 2,358 ns per call, of which 350 ns were equilibration, 1,582 ns elimination, 206 ns back substitution and 220 ns the backward-error measurement, copies and unscaling combined. Total junction evaluation, including bias, was 536 ns per solve-equivalent. Of the 2,600 ns evaluation figure, approximately 396 ns were spent in its own junction evaluations and 943 ns were recorded directly inside stamp brackets. The remainder includes board and junction charge, KCL and branch-magnitude accumulation, temporary construction, control flow and the overhead of the nested clocks. This is an upper bound on the uninstrumented cost of those remaining operations. Before optimization, evaluation contained Jacobian assembly. Afterward, the split evaluation took 536 ns, of which 386 ns were junctions, leaving approximately 150 ns for residual/charge assembly, bookkeeping and nested-clock overhead. The separately timed Jacobian cost 64 ns and the process timer exceeded advance by 0.6 ms over the measured run. Search time includes candidate evaluation. The 48 kHz burst demanded 1.90 evaluations per solve versus 1.00 for the light tone and 1.16 for 96 kHz stress. For silence the advance timers recorded 62 ms before and 13 ms after across 20,160 samples. Their five linear solves came from offline bias preparation.

The scalar kernel check on the same machine measured 0.39 ns per value for the accumulation control, 0.40 ns for packed-division throughput in this loop, 1.21 ns for square root, 2.59 ns for `exp`, 7.21 ns for `expm1`, and 4.75 ns for `log1p`. The compiler emitted `divpd`, `sqrtsd` and scalar libm calls. These are throughput observations on independent normal operands. Serial pivots, back substitution and derivative dependencies give different instruction overlap. Each full 18×18 solve has 855 scalar-equivalent divisions through equilibration, elimination and substitution including final unscaling, plus a backward-error division, and 1,785 trailing matrix updates. Each valid junction evaluation has one square root, and the selected current and charge branches determine how many transcendental calls it makes. The measured phase split and the unchanged solve counts provided stronger grounds for optimizing memory access and redundant work than for approximating those functions.

## Solver changes and equivalence

- Row normalization accumulates per-column maxima during a row-major pass. Each matrix coefficient still undergoes the original two divisions. The next pass normalizes columns in contiguous memory. Partial pivot selection, row exchanges, rank guards and normalized backward-error measurement use the same equations. Tracking a separate growth maximum in each column removes the serial maximum dependency across elimination updates. Taking the maximum over those columns yields the same largest magnitude, including before a failed pivot return. A linear-algebra-only screen dropped the 96 kHz stereo low-level cost from 1.515 to 1.029 thread s/audio s over seven repeats per binary.
- Preparation computes the three devices' quiescent junction voltages, currents and charges once per instance. The rail, temperature and model are fixed and all three shunts have the same DC bias. The cached values supply the same reference terms in the incremental KCL equations on either channel. Runtime charge and voltage history stay per channel.
- Constant resistor derivatives form a compile-time matrix in their original stamp order. The shunt, current-law and charge-law stamps still follow in the original order. Evaluating a trial saves its constitutive values and derivatives. Only a trial that needs a linear correction assembles the dense Jacobian. An exact-silence step or rejected candidate skips that assembly. The node residual still accounts for every resistor, each transistor's conduction and every board and junction branch current. The solver retains the original current and voltage tests, cap, damping sequence and failed-step history policy. [AS-15 formulation and acceptance](15-nonlinear-amplifier.md#implicit-solve-and-lifecycle)

For this same compiler, platform and floating-point mode, the comparison tolerance was **zero**. These changes preserve the arithmetic of each element and the addends' order in each residual row, derivative stamp and elimination update. This justifies exact comparison independently of circuit-fidelity limits. All 20 probe CSVs were byte-identical with 17-digit reporting. This covers the 18-node DC point, 4.379919 mA rail current, conductance and charge Jacobians at bias and overload probes for all shunts, continuous complex P/G and P/U, 12 sampled low-level rate/shunt traces, the four nominal bursts, tightened failure history and long BE recovery. All 134 benchmark P bit-pattern digests and the full `numerics` objects matched. The replay reported zero ordinary C++ allocations, zero partition mismatches and zero nonfinite port outputs. Existing tests also exercise independent stereo drive, shunt transitions, rollback, reset and the independent AS-14 tangent. The numerical result under test is same-build bit parity. The mathematical equivalence of the changes also holds when floating-point code generation differs, where tests retain their existing electrical tolerances.

At 96 kHz trapezoidal the corrected burst retained −4.04245 dB compression, −5.27523 / +6.40992 V peaks, H2/H3 of −12.7316/−17.1041 dBc and H2–H10 THD of 28.1937%, measured over the last ten plateau cycles. The 96 kHz BE long run retained the roughly 422 ms gain-recovery point from AS-15 and +40.94 mV final-cycle mean P shift. Peak charge changes for C13, C17 and TR5 BC were 18.412 µC, 31.735 µC and 36.016 pC in that run. Lower-rate failed traces retain their failure history and cannot score continuous electrical parity. Extended independent ngspice and hardware comparisons remain open. [Frozen hashes](../tools/benchmark/as18-b1-gcc11-probe.sha256) · [AS-15 reference limits](15-nonlinear-amplifier.md#overload-recovery-and-convergence)

## Native-rate convergence investigation

| Corrected nominal mono trapezoidal burst | Frames | Iteration limit | No descent |
| --- | ---: | ---: | ---: |
| 44.1 kHz | 17,640 | 43 | 16 |
| 48 kHz | 19,200 | 284 | 145 |
| 88.2 kHz | 35,280 | 1 | 0 |
| 96 kHz | 38,400 | 0 | 0 |
| 96 kHz, all four Newton tolerances × 0.1 | 38,400 | 0 | 2 |

The offline probe captures the prior accepted 18-node deviation vector, junction offsets, all 16 branch charges and charge currents, and each iterate and candidate. It records full KCL/rescaling vectors, corrections, damping decisions, cumulative pivot growth/minimum pivot/backward error and the actual intrinsic BE/BC voltages. The underlying stage contains capacitive feedback through C8/C14 and C17, and DC feedback through R17. A larger drive change between samples can move the solution into a different transistor region while the implicit step must still account for charge inherited from the preceding sample. The current scale in the search includes the sum of absolute branch currents on each row, including displacement current. A low-current row as a device approaches weak injection can veto a trial that substantially reduces absolute KCL elsewhere. Conversely a full Newton step may strongly overshoot a forward junction and drive its exponential residual upward. Both mechanisms occurred during the plateau. [EX/10 283, p. 2, NV TR4–TR6](research/sources.md#neve-ba283) — source PDF p. 2 · [EH10067, p. 1, S–U feedback and T shunt](research/sources.md#neve-31102) — source PDF p. 1

At 48 kHz frame 2,502, the last full candidate reduced maximum absolute KCL from 59.13 µA to 18.53 µA, while its weighted merit rose from 6.36 million to 75.16 million. Ninety-five candidates over that frame reduced maximum absolute KCL and were rejected. At frame 3,658 a 3.62 V Newton direction at the last iterate encountered an extreme exponential excursion on the full trial, and even the halved trials exhausted the configured search. TR5 began that sample with intrinsic BE/BC of +0.564/−12.169 V, compared with TR6 at +0.716/−0.278 V. The observed paths pass between weak forward transport and stronger forward or saturated injection as the coupled voltages move. At 88.2 kHz frame 6,312 the last full proposal cut absolute KCL from 27.21 to 2.72 µA but raised normalized merit more than twelvefold. At other iteration-limit cases such as 48 kHz frame 3,511 and 44.1 kHz frame 2,696, the last candidate already had scaled KCL below one, after 24 solves. The iteration cap terminated before a new correction could confirm the voltage criterion. Increasing it would leave the many expensive damped trials and would give no remedy for no-descent failures.

The tightened 96 kHz failures are a different regime. At frames 23,430 and 32,518 (244.0625 and 338.7292 ms) the tail residuals were 1.90 and 0.98 fA and weighted merit 0.0355 and 0.0272. The full corrections were 8.61 and 0.91 pV in infinity norm, with the largest component relative to its own allowed bound exceeding that bound by 1.57× and 1.06×. The full candidate lowered absolute KCL in both cases and raised scaled merit. Junctions remained forward at BE and reverse at BC at both initial states. Trapezoidal charge-difference subtraction competes with the prior branch current and conduction at this scale. Small operand rounding can move the dominant residual between rows. Changing only GCC intermediate evaluation to x87 relocated the tightened failure to one at frame 23,412 and cleared the two SSE failure indices along that different trajectory. This supports a floating-point-sensitive merit plateau in the tail. It gives no independent high-precision reference for its trajectory.

For each selected failure the diagnostic retried from the **same** accepted state, input, gain, rate, integration rule and charge history. It used strict descent of the unweighted sum of squared nodal KCL residuals. The original normalized KCL and full-correction acceptance tests remained in effect, with the original caps. The retry did not commit to history. Minimum pivots in the traced original attempts were at least 6.65 × 10⁻⁶ and the largest normalized backward error was 2.33 × 10⁻¹⁶. A backward-stable linear correction can still point into a poor nonlinear region. The successful retries exhibit roots for the exact failed discrete problems, with no evidence of missing solutions in the traced set.

| Rate / frame | Original status | Original solves / backtracks | Retry solves / backtracks | Retry scaled KCL |
| --- | --- | ---: | ---: | ---: |
| 44.1 kHz / 2,627 | iteration limit | 24 / 85 | 10 / 0 | 0.481 |
| 44.1 kHz / 2,696 | iteration limit | 24 / 86 | 11 / 1 | 0.0000485 |
| 44.1 kHz / 3,713 | no descent | 11 / 88 | 9 / 3 | 0.780 |
| 48 kHz / 2,502 | iteration limit | 24 / 120 | 9 / 5 | 0.109 |
| 48 kHz / 2,694 | iteration limit | 24 / 100 | 7 / 2 | 0.119 |
| 48 kHz / 3,511 | iteration limit | 24 / 79 | 7 / 4 | 0.207 |
| 48 kHz / 3,658 | no descent | 16 / 133 | 10 / 8 | 0.000989 |
| 88.2 kHz / 6,312 | iteration limit | 24 / 92 | 10 / 0 | 0.00198 |
| 96 kHz / 23,430, tight | no descent | 5 / 14 | 5 / 0 | 0.192 |
| 96 kHz / 32,518, tight | no descent | 2 / 10 | 3 / 0 | 0.0506 |

This experiment identifies the existing search and seed combination as the limiting mechanism in the traced lower-rate cases. The last accepted voltage was the common seed of both attempts, so the merit change alone establishes a viable path in the traced set. The test does not measure a new uninterrupted trajectory or establish uniqueness, audible recovery or reliable worst-case convergence. A production merit strategy and predictor would need validation over complete trajectories, sharp edges, switching, tails and independently refined transient references. [Trace hashes](../tools/benchmark/as18-b1-gcc11-traces.sha256)

## Release cost and deadline tails

The table shows stereo, 128 frames, 120 Ω trapezoidal. Each pair is before → after. Time per audio second uses aggregate block intervals with all repeats. Block times are nearest-rank p50/p95/p99/max in milliseconds. Failed samples and backtracks are counted per channel over a single replay. Deadline columns count timing calls across the three repeats. Mono counts for the burst are given above.

| kHz / workload | CPU / wall s per audio s | CPU block ms | Wall block ms | After CPU / wall misses | Solves p50/p95/p99/max | Backtracks / failed |
| --- | --- | --- | --- | ---: | ---: | ---: |
| 48 low level | .768/.770 → .498/.498 | 2.02/2.22/2.45/2.56 → 1.29/1.52/1.62/1.64 | 2.02/2.24/2.49/2.56 → 1.29/1.52/1.62/1.64 | 0/0 of 114 | 3/3/3/3 | 0/0 |
| 96 low level | 1.561/1.561 → .955/.955 | 1.99/2.76/2.93/2.95 → 1.25/1.34/1.62/1.87 | 1.99/2.76/2.93/2.95 → 1.25/1.34/1.62/1.87 | 15/14 of 225 | 3/3/3/3 | 0/0 |
| 96 saturation | 2.750/2.750 → 1.830/1.830 | 3.56/4.69/5.01/5.02 → 2.33/3.67/4.06/4.18 | 3.56/4.69/5.01/5.02 → 2.33/3.67/4.06/4.18 | 225/225 of 225 | 5/7/8/11 | 2,704/0 |
| 96 7 kHz | 3.353/3.353 → 2.188/2.188 | 4.42/4.82/5.33/6.18 → 2.88/3.16/3.34/3.52 | 4.42/4.83/5.32/6.18 → 2.88/3.16/3.34/3.52 | 564/564 of 564 | 6/9/12/13 | 48,660/0 |
| 44.1 burst | .970/.970 → .640/.639 | 2.09/4.97/6.36/10.05 → 1.38/3.30/4.28/4.47 | 2.09/4.97/6.36/10.05 → 1.37/3.29/4.28/4.47 | 65/64 of 414 | 3/7/10/24 | 26,548/118 |
| 48 burst | 1.194/1.195 → .794/.794 | 2.11/8.13/8.73/9.52 → 1.34/5.83/6.24/6.72 | 2.11/8.13/8.74/9.52 → 1.34/5.84/6.24/6.72 | 105/105 of 450 | 3/7/24/24 | 138,194/858 |
| 88.2 burst | 1.738/1.738 → 1.127/1.131 | 2.10/4.04/4.28/4.62 → 1.34/2.64/2.93/4.32 | 2.09/4.04/4.28/4.62 → 1.34/2.64/2.98/5.45 | 256/257 of 828 | 3/6/8/24 | 5,062/2 |
| 96 burst | 2.198/2.200 → 1.443/1.446 | 2.77/3.84/4.48/5.01 → 1.78/2.69/3.71/4.05 | 2.77/3.85/4.55/5.55 → 1.78/2.69/3.75/6.34 | 803/803 of 900 | 4/6/7/11 | 2,680/0 |
| 96 silence | .146/.146 → .075/.075 | .184/.260/.387/.460 → .098/.104/.130/.229 | .184/.259/.386/.459 → .098/.104/.130/.228 | 0/0 of 225 | 0/0/0/0 | 0/0 |
| 96 tiny, 1 nV | 1.092/1.098 → .680/.680 | 1.42/1.64/1.80/2.11 → .89/1.02/1.16/1.39 | 1.42/1.65/1.96/3.71 → .89/1.02/1.16/1.39 | 2/2 of 225 | 2/2/2/2 | 0/0 |
| 96 subnormal | 1.241/1.241 → .964/.964 | 1.57/2.04/2.07/2.16 → 1.27/1.38/1.48/1.53 | 1.57/2.04/2.07/2.16 → 1.27/1.38/1.48/1.53 | 21/21 of 225 | 1/1/1/1 | 0/0 |

At 48 and 96 kHz the 128-frame sine used 0.247 and 0.477 thread s/audio s in mono, versus 0.498 and 0.955 in stereo. At 96 kHz stereo the sine p99 CPU/deadline ratios after the change at 1, 32, 128 and 1,024 frames were approximately 1.61, 1.37, 1.22 and 1.01, respectively. Maxima and exact per-block deadline ratios are in the JSONL, including the short last block. Work continues at close to two times mono in stereo across layouts.

All 134 suite means and block medians fell. Tail regressions were measurable. CPU p95 rose for 44.1 kHz stereo sine at block size one (16.48 → 17.43 µs) and 88.2 kHz stereo saturation (4.154 → 4.219 ms). The latter CPU p99 rose from 4.326 to 4.424 ms. Six CPU maxima and 18 wall maxima rose, including a 48 kHz single-frame mono sine CPU outlier (104 → 201 µs) and the 96 kHz stereo burst wall maximum (5.55 → 6.34 ms while CPU maximum fell). A seven-repeat, interleaved before/after/after/before retest improved the two p95s overall, but 88.2 kHz saturation remained variable, with after CPU p95 of 4.14/5.91 ms versus 4.28/5.52 ms before. The 44.1 kHz one-frame stereo CPU maxima remained higher in the retest even as p95 and p99 fell. At 96 kHz stereo the retest put mean low-level load at 1.027–1.041 s/audio s after the change. These tails and run variation rule out inferring a deadline guarantee from the faster average.

## Gradual underflow and offline FTZ/DAZ

An offline Linux x86-64 probe generated the same 9,600 input samples in gradual underflow before every mode comparison. It timed nine renders on CPU 8, then repeated one frame at a time to count solves and restore the old MXCSR before reporting. FTZ flushes tiny arithmetic results to zero. DAZ treats subnormal input operands as zero. They are tested independently here.

| Mode | Base silence / normal floor / subnormal, ns per frame | Optimized, ns per frame | Solves on subnormal input per render |
| --- | ---: | ---: | ---: |
| Gradual | 726 / 2,956 / 6,170 | 387 / 1,760 / 5,129 | 9,400 |
| FTZ only | 728 / 2,939 / 723 | 389 / 1,750 / 405 | 0 |
| DAZ only | 723 / 2,992 / 729 | 388 / 1,763 / 385 | 0 |
| FTZ and DAZ | 733 / 2,965 / 723 | 385 / 1,781 / 385 | 0 |

The normal floor is 10⁻²⁰ V peak and required 9,599 solves in every mode. The 10⁻³⁰⁸ V vector had 9,594 subnormal input samples. The input resistor converts that drive to roughly 10⁻³¹¹ A. In gradual mode, the equilibration RHS, elimination RHS and corrections can operate on subnormals, with no resolved voltage output in this test. The baseline's per-solve subnormal linear cost was about 5,497 ns versus 2,358 ns for a driven regular case. Back substitution alone rose from 206 to 1,451 ns. The same normal matrix can therefore have markedly different cost through operations on its RHS and correction. After optimization the subnormal case improved in absolute CPU time but was **2.91×** the normal-floor case, up from **2.09×**. In the FTZ-only experiment the source-current arithmetic underflow is enough to take the exact-zero path. DAZ gets there by treating the input operand as zero. All four modes returned zero P and recorded zero failures for both floor signals.

An explicit amplitude clamp would also change the input equation. Its output and stored-charge effects would need validation on nonzero histories. Scoped mode changes alter arithmetic in the entire callback region and need adapter and host review, even with save/restore. Platform-dependent controls, host behavior and the effect on long recovery must be measured independently of transistor-model fidelity. The processor retains gradual-underflow behavior when the caller uses that mode. It neither writes MXCSR nor truncates tiny input.

## Verification and reproduction

GCC 11 Debug and Release each passed 5/5 CTests in an unprivileged network namespace. Clang 14 Debug and Release each passed 5/5. Clang 14 ASan/UBSan with leak detection, `-fno-sanitize-recover=all` and a non-PIE test executable passed 5/5. LLVM 14 formatting and configured clang-tidy checks passed. The optional evidence tools built with both compilers. Timed replay was outside the sanitized and instrumented configurations. The production library has no profiling calls when the CMake option is off. Undefined symbols of the GCC Release circuit and processor objects covered math, project helpers and stack protection. The exercised processing code uses fixed-capacity state with no allocator, synchronization or I/O calls.

Build the merged Phase A and Phase B1 Release targets from their respective commits. These commands use directories outside the source tree. Use the same compiler, operating system, CPU affinity and floating-point environment for a zero-tolerance comparison.

```bash
cmake --preset release -B "$build_dir"
cmake --build "$build_dir" --target all amber_signal_nv_solver_probe
ctest --test-dir "$build_dir" --output-on-failure --no-tests=error
taskset -c 8 "$build_dir/amber_signal_nv_benchmark" --suite --repeats 3 > "$results/suite.jsonl"
python3 tools/benchmark/compare_nv_baseline.py "$baseline/suite.jsonl" "$results/suite.jsonl" \
    --exact-numerics --allow-increase 0.05

cmake --build "$build_dir" --target amber_signal_nv_solver_checks
bash tools/benchmark/replay_nv_solver.sh "$build_dir" "$results/probe"
(cd "$results/probe" && sha256sum --check "$repo/tools/benchmark/as18-b1-gcc11-probe.sha256")
taskset -c 8 "$build_dir/amber_signal_nv_solver_checks" denormals
taskset -c 8 "$build_dir/amber_signal_nv_solver_checks" kernels
```

The `equations` helper also builds against the baseline. Compile the Phase B1 `nv_solver_checks.cpp` with the baseline's `-Isrc -Isrc/include` headers and link the baseline Release `libamber_signal_dsp.a`. Use the baseline headers to keep the processor layout matched. For the pre-optimization instrumented profile use `f3447c8`, the instrumentation-only commit. Use Phase B1 head for the optimized profile and retry traces. `AMBER_NV_TRACE_FRAME` is a zero-based advance index, so use the mono probe without benchmark warmup when tracing exact frame numbers.

```bash
cmake --preset release -B "$diagnostic" -DAMBER_NV_DIAGNOSTICS=ON
cmake --build "$diagnostic" --target amber_signal_nv_benchmark amber_signal_nv_solver_probe
AMBER_NV_PROFILE=1 taskset -c 10 "$diagnostic/amber_signal_nv_benchmark" \
    --rate 96000 --signal stress --repeats 1 > "$results/profile.jsonl" 2> "$results/phases.csv"

while read -r rate frame tolerance; do
    AMBER_NV_RETRY=1 AMBER_NV_TRACE_FRAME="$frame" "$diagnostic/amber_signal_nv_solver_probe" \
        burst "$rate" 2 trap 0.5 "$tolerance" 10 intact >/dev/null 2>"$results/$rate-$frame.csv"
done <<'FRAMES'
44100 2627 1
44100 2696 1
44100 3713 1
48000 2502 1
48000 2694 1
48000 3511 1
48000 3658 1
88200 6312 1
96000 23430 0.1
96000 32518 0.1
FRAMES
```

For the intermediate-precision comparison, build the existing probe and `src/nv_circuit.cpp` together with `g++-11 -std=c++20 -O3 -mfpmath=387 -Isrc -Isrc/include` and run the tightened-burst line from the replay script. These commands need no SDK, ngspice or resampler.

## Implications for VST3 and remaining work

At 48 kHz, stereo low-level processing had about half a block of average CPU headroom on this machine. Saturation averaged 1.637 thread s/audio s, stress 1.466, and the burst took as much as 6.72 ms against a 2.67 ms budget. At 96 kHz even stereo low level was at or near the full CPU budget, with misses at 128 frames. Stress averaged 2.188 thread s/audio s and exceeded every block deadline. This leaves inadequate headroom for the full input range at both rates, with the oversampling filters, host overhead, additional instances and actual Windows scheduling still to measure.

Issue #18 retains full-trajectory evaluation of merit and predictors with capped work, production failure/recovery, an extended independent recovery reference, precision at tiny signals, actual interpolation/anti-alias filtering/decimation and reactive-source stability. Final AS-17 path, Windows/Cubase, and owner-approved AS-05 CPU and latency gates remain open. Measured speed describes the isolated stage using the AS-09 substitute transistor and fixture. [AS-05 acceptance](05-scope-and-acceptance.md) · [Phase A aliasing boundary](18-performance-baseline.md#alias-evidence-and-later-acceptance)
