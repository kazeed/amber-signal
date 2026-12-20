# AS-18 Phase B4 — exact zero-aware elimination

## Decision and scope

Retain the dense default. Keep `NvLinearSolve::exact_zero` as a selectable research alternative pending a separate owner decision. This bounded change skips only rows with an **exactly zero** elimination-column entry, after the original full partial-pivot search. It preserves the 18-node equations, dual derivatives, charge branches, integration, scaling, pivot threshold, growth accounting, backward-error calculation, Newton bounds and final normalized per-node KCL and full-voltage-correction acceptance tests. It does not resolve the real-time or production recovery gates.

Baseline is merged PR #44, `b924b7f1ce9236fa8c95e5790741736f87c9dcde792cc05a2f118e240f7e7d17`. [Issue #18](https://github.com/kazeed/amber-signal/issues/18) remains open. This continues [AS-13](13-dsp-architecture.md), [AS-15](15-nonlinear-amplifier.md), [B1](18-solver-optimization.md), [B2](18-newton-convergence.md) and [B3](18-oversampling-feasibility.md). Electrical claims remain limited to the isolated EX/10 283 through-D NV circuit, TR4–TR6, and the declared AS-09 substitute/termination fixture. See [EX/10 283 p. 2](research/sources.md#neve-ba283) — source PDF p. 2 and [EH10067 p. 1, R31 and NV connections](research/sources.md#neve-31102) — source PDF p. 1. No fitted-device or transformer claim is added.

## Baseline and profiling method

The original kernel copies its matrix and right-hand side, divides each row by its infinity norm, then each column by its maximum magnitude. It searches **every remaining row** for the largest absolute pivot, retaining the first on ties. The rejection threshold remains `18 * epsilon`, with finite diagonal checks. Gaussian elimination updates the RHS alongside the matrix. Reverse substitution is followed by a residual against a saved equilibrated matrix and RHS. The recorded normwise backward error is `||Ay-b||inf / (||A||inf ||y||inf + ||b||inf)`; column unscaling recovers the correction. The existing implementation reports that error; this milestone adds no new acceptance threshold. Rejected nonlinear steps retain the previous voltage/charge/current and request the existing BE restart.

Measurements use GCC 11.4.0, C++20, `-O3 -DNDEBUG`, strict project warnings, Intel i5-13600K, Ubuntu WSL2 x86-64. No fast-math, FTZ/DAZ ownership change or external numerical library. The benchmark records OS, CPU, compiler, affinity and floating-point mode. Full-chain and kernel timing use logical CPU 8; diagnostic profiling uses CPU 16; electrical replay uses CPU 18. Initial native-suite timing overlaps verification work and is retained for numerical regression, **not** used to infer a reliable speedup. Other-core work and WSL scheduling can affect clocks and frequency even with affinity.

The uninstrumented full-chain matrix alternates dense/candidate order by case and uses three repeats after warmup. Each pair compares complete output digests and complete numerical replay objects. Cases span host 44.1/48 kHz, mono/stereo, low level, saturation, 7 kHz stress, corrected burst, 1.5 s recovery and automation, plus stereo stress at 32/256/1024 frames. The B3 streaming interpolator, nonlinear solver and antialias decimator are unchanged. Timings separately measure native, reconstructed high-rate solver, filters and complete chain, with thread CPU and wall p50/p95/p99/max, deadline counts and allocation checks. Individual records retain first/last failure, holds/resumes and backtracking. Quantiles have finite-window uncertainty; max is an observed value, not a bound.

A rotated three-round retest compares the actual original B3 `nv_circuit.cpp`, the new dense comparator and the candidate on the same machine. The original source is compiled against the unchanged prefix of the appended options structure and linked with the same benchmark and unchanged other DSP objects. It ignores the appended selector. This avoids attributing compiler changes in the comparator to the optimization.

The separate linear benchmark exercises the **same kernel called by Newton**, on a deterministic corpus of `G + alpha C` matrices reconstructed at accepted corrected-burst/recovery states across four rates, all shunts and BE/TR. Its fixed RHS probes numerical solve equivalence; these are accepted-state matrices, not a claim to capture every rejected Newton trial. Nine alternated rounds each perform eight corpus passes; all corrections, scaled pivots, growth and backward errors are checked before timing. A cumulative observable checksum prevents dead-code elimination. The complete-chain diagnostic profile additionally covers actual rejected trials.

Instrumented profiles separate constitutive junction evaluation, evaluation/stamping, Jacobian assembly, equilibration, pivot search, factor updates, substitution, backward verification and Newton trial/search work. `evaluation` includes junctions; `backtracking` includes trial evaluations; `newton` includes all its children. Thus inclusive columns must not be added. Search bookkeeping can be estimated as `newton - evaluation - jacobian - linear`, and non-device evaluation as `evaluation - junctions`. Verification includes column unscaling. Timers inside 18-pivot solves have material overhead, including clock calls and accumulation outside child intervals. These are diagnostic wall-clock brackets, not unbiased cycle estimates. The structure-enabled profile has further large counting overhead; use the separate timing-only profile and the uninstrumented kernel/chain for performance conclusions.

## Fixed and numerical structure

The union of passive two-node stamps and each transistor's intrinsic collector/base/emitter 3×3 derivative block contains **68/324 possible entries (21.0%)**, including diagonals. Nodes follow `nv_circuit.hpp`. This is a conservative symbolic stamp envelope; cancellations can remove entries. Both methods and all three shunts share that envelope. The gain shunt changes an already present diagonal; rate and integration change coefficients, not connections.

```text
              u p s t b4 c4 e4 c5 e5 e6 bias nf c4' b4' c5' b5' c6' b6'
u             101010000000000000
p             010000000100000000
s             101000001000000000
t             000100100000000000
b4            100011100010010000
c4_b5         000011000001100100
e4            000110100100110000
c5_b6         000000010000001001
e5            001000001010001100
e6            010000100100000011
bias_node     000010001010000000
nfilt         000001000001000000
tr4_c         000001100000110000
tr4_b         000010100000110000
tr5_c         000000011000001100
tr5_b         000001001000001100
tr6_c         000000000100000011
tr6_b         000000010100000011
```

The actual Newton structure collection spans 54 runs: all shunts, BE/TR, saturation, 7 kHz stress, corrected burst and long recovery, each solver, at 96 kHz, plus both solvers on the 44.1/48 kHz failing burst and the tightened 96 kHz recovery. Across **18,226,756 kernel calls**, including warmup, timed renders, sample replay and bias, input counts ranged **56–68**, unchanged by equilibration. The retained elimination workspace ranged **91–126** nonzeros. Its lower triangle retains original elimination-column entries rather than stored normalized L multipliers: those counts describe workspace fill, not a compressed LU storage claim. `pattern` values 1/2/3 identify input/eliminated/both occupancy in workspace row positions; after pivoting these are not original physical row identities. Tiny nonzero counts below absolute `1e-12` are diagnostic only and never define a dropped entry.

Actual scaled pivot **workspace row choices** vary at columns 4 (4/13), 6 (6/12), 8 (8/14), 9 (9/16), 13 (13/15), 15 (15/16/17) and 16 (16/17). Remaining columns select one observed row. These are observations over the fixture, not a proof of future fixed pivots. A separate standard-library Python elimination of DC and deliberately overloaded probe Jacobians spans all gains, four rates and both methods. **All 48** raw-versus-equilibrated pivot sequences differ. Its scaled update count is **454–461 versus 1,785** dense trailing-matrix updates, with **101–102 of 153** elimination rows exactly zero. Floating-point underflow/cancellation and difficult Newton trials justify testing exact zeros at runtime rather than assuming this empirical pattern is universal.

| Algorithm | Assessment |
| --- | --- |
| Fixed pivot schedule / no-pivot sparse LU | Rejected: observed pivot variability and the role of equilibration defeat a stability argument based only on physical sparsity. |
| General compressed sparse LU | Deferred: symbolic envelope is sparse, but dynamic row swaps and fill need bookkeeping; 18 nodes may be too small to amortize it. No measured implementation advantage is claimed. |
| Fixed permutation / blocked dense LU | Deferred: may improve fill/locality, but changes operation order and needs an additional pivot/conditioning study. Dense BLAS blocking offers little obvious amortization at this size. |
| Zero-aware dense elimination | Implemented: preserves adaptive row pivoting and dense fixed storage, skips only an exactly zero multiplier row. No graph tables, heap workspace or numerical threshold. |
| Exact passive-node Schur complement | Next research candidate: pre-factor the fixed linear passive subblock per rate/method/shunt, retain all nonlinear ports and RHS history, recover eliminated voltages before acceptance. Requires proof of nonsingularity/scaling and full unreduced KCL/correction audits; not implemented or assumed safe here. |

## Numerical safety and equivalence

After scaling, initially every matrix magnitude is at most one. A zero elimination-column entry has zero multiplier for a finite nonzero pivot. Subtracting zero changes no real-valued matrix coefficient or RHS. The candidate retains the dense order for every nonzero update, every pivot comparison, every nonzero RHS update, every substitution and residual sum. No nonzero transistor derivative, charge or coupling is omitted. For the growth report, a skipped unchanged entry was either initially at most one (the report's initial lower bound) or was already included in a prior update maximum. Thus omitting its repeated maximum does not hide growth. IEEE signed-zero details need not be bitwise identical internally; the acceptance evidence below checks values and observable digests rather than assuming that proof implies arbitrary bit-pattern identity.

Storage is fixed `std::array`, loops are bounded by 18 and existing iteration/backtrack limits. No callback allocation, lock, logging, new retry, regularization or tolerance change. Diagnostics remain behind the existing explicit offline build flag. Selector validation rejects unknown values. The public default remains dense, including bias preparation. Both paths use the same deterministic failure/rollback implementation.

The 134-case native suite reproduces **all original B1 output digests and full numerical objects** on GCC, and all 134 candidate records equal dense. The 73 extended differential trajectories cover four rates × three shunts × two integration methods × three search policies, plus 10× tighter 96 kHz recovery. They follow independently committed dense/candidate states for 1.5 s, including the corrected burst and gain changes at 0.8/1.0 s. Every voltage, branch charge, branch current, accepted gain, restart flag and report field equals its counterpart at every tick. Every accepted state passes reassembled original per-node normalized KCL and full-correction audits using the dense kernel from the identical prior history. Every failed step retains history. Tightened recovery retains the two failures rather than hiding them.

CTest adds row-permuted, severely scaled, dense-fill and rank-deficient kernel cases, a short stress/forced-domain-failure matrix and candidate stereo/partition/failure replay for all searches. Complete-chain benchmark replay independently verifies the same reconstructed high-rate stream, delayed gain events, stereo channel state and one-frame versus varied-block processing. All paired matrix numerical objects and output digests match; ordinary allocation counts are zero.

The B2 independently converged matched-step/reference evidence remains applicable to the unchanged dense trajectories; identical candidate electrical histories transfer that comparison without adding a new reference error. B4's reassembled audit itself shares constitutive code and is not an independent physical simulator. No new ngspice refinement or claim to fix B2's remaining fixed-grid/physical-model uncertainty is made. Cross-compiler arithmetic may differ; each compiler must compare its own dense/candidate trajectories.

## Measurements

Timing-only profile medians across the 24 workload configurations per solver, ns per linear solve. Values are inclusive brackets with timer overhead; factor updates exclude pivot search.

| Phase | Dense | Exact zero |
| --- | ---: | ---: |
| junctions | 388.1 | 389.3 |
| evaluation (inclusive) | 541.3 | 544.9 |
| non-device evaluation (difference) | 154.3 | 154.9 |
| jacobian | 68.6 | 68.3 |
| equilibration | 334.6 | 335.5 |
| pivot_selection | 377.3 | 375.8 |
| factorization | 873.8 | 561.2 |
| substitution | 208.1 | 208.2 |
| verification | 153.9 | 153.4 |
| linear | 2752.1 | 2425.2 |
| backtracking | 472.1 | 488.3 |
| newton | 3610.7 | 3288.2 |
| search/bookkeeping (difference) | 230.4 | 231.8 |

The uninstrumented linear corpus contains **6,836 matrices**. Dense/candidate corrections and reports all equal. Maximum raw infinity-norm residual is **2.792e-18 A**, and scaled normwise backward error **3.026e-16**. Batch-mean CPU ns/solve across nine rounds:

| Solver | Min | Median | Max |
| --- | ---: | ---: | ---: |
| dense | 1413.4 | 1433.1 | 1488.6 |
| exact-zero | 1102.5 | 1136.2 | 1147.2 |

Linear-kernel median speedup is **1.261×** (20.7% CPU reduction). These are batch means, not individual-solve tail quantiles. The reconstructed solver block quantiles below supply actual signal-chain solver tails.

Complete 2× chain, 128-frame stereo, weighted search, three repeats. Every time cell is **p50/p95/p99/max ms**. D = dense; Z = exact zero. Deadline misses are CPU/wall; solver failures are internal channel samples per render.

| Host / signal | Solver | CPU block ms | Wall block ms | Misses CPU/wall | Failures |
| --- | --- | --- | --- | ---: | ---: |
| 44100 / sine | D | 2.57/4.10/4.12/4.15 | 2.57/4.10/4.12/4.15 | 12/12 of 105 | 0 |
| 44100 / sine | Z | 2.15/2.47/2.68/2.77 | 2.15/2.47/2.68/2.80 | 0/0 of 105 | 0 |
| 44100 / saturation | D | 4.90/5.52/6.92/7.56 | 4.90/5.52/6.92/7.55 | 105/105 of 105 | 6 |
| 44100 / saturation | Z | 4.18/4.90/6.42/7.00 | 4.18/4.90/6.42/7.00 | 105/105 of 105 | 6 |
| 44100 / stress | D | 6.44/7.66/10.24/10.35 | 6.44/7.66/10.24/10.35 | 261/261 of 261 | 0 |
| 44100 / stress | Z | 5.44/5.77/6.57/6.80 | 5.44/5.78/6.57/6.79 | 261/261 of 261 | 0 |
| 44100 / burst | D | 2.73/5.31/5.57/5.96 | 2.73/5.30/5.57/5.96 | 130/129 of 414 | 2 |
| 44100 / burst | Z | 2.26/4.46/4.67/4.90 | 2.26/4.46/4.67/4.90 | 106/107 of 414 | 2 |
| 44100 / recovery | D | 2.74/4.78/5.34/6.67 | 2.74/4.78/5.34/6.67 | 274/275 of 1551 | 2 |
| 44100 / recovery | Z | 2.27/3.99/4.48/6.02 | 2.27/3.99/4.48/6.02 | 206/206 of 1551 | 2 |
| 44100 / automation | D | 2.76/4.35/4.41/4.43 | 2.76/4.35/4.41/4.44 | 26/26 of 105 | 0 |
| 44100 / automation | Z | 2.29/2.57/3.47/3.65 | 2.29/2.57/3.47/3.65 | 2/2 of 105 | 0 |
| 48000 / sine | D | 2.53/2.68/2.84/2.91 | 2.53/2.67/2.84/2.90 | 7/7 of 114 | 0 |
| 48000 / sine | Z | 2.13/3.46/3.49/3.56 | 2.13/3.46/3.49/3.56 | 18/18 of 114 | 0 |
| 48000 / saturation | D | 4.82/7.62/7.79/8.32 | 4.82/7.62/7.79/8.32 | 114/114 of 114 | 0 |
| 48000 / saturation | Z | 3.88/4.34/4.68/6.47 | 3.88/4.34/4.68/6.47 | 114/114 of 114 | 0 |
| 48000 / stress | D | 5.86/7.85/9.51/10.15 | 5.86/7.85/9.51/10.15 | 282/282 of 282 | 0 |
| 48000 / stress | Z | 5.03/7.65/8.19/8.36 | 5.03/7.65/8.19/8.36 | 282/282 of 282 | 0 |
| 48000 / burst | D | 3.60/4.94/5.40/8.02 | 3.60/4.95/5.40/8.02 | 411/411 of 450 | 0 |
| 48000 / burst | Z | 3.30/5.31/6.43/6.83 | 3.30/5.31/6.43/6.83 | 427/427 of 450 | 0 |
| 48000 / recovery | D | 3.58/5.73/6.13/8.01 | 3.58/5.73/6.14/8.01 | 1651/1651 of 1689 | 0 |
| 48000 / recovery | Z | 2.97/4.76/5.09/6.45 | 2.97/4.77/5.09/6.83 | 981/981 of 1689 | 0 |
| 48000 / automation | D | 2.79/4.55/4.65/4.67 | 2.79/4.55/4.65/4.67 | 114/114 of 114 | 0 |
| 48000 / automation | Z | 2.29/3.37/3.85/3.95 | 2.29/3.37/3.95/8.15 | 11/11 of 114 | 0 |

Isolated solver on the identical FIR-reconstructed high-rate input and gain events, 128-frame stereo. The raw matrix also includes mono and varied blocks.

| Host / signal | Solver | CPU block ms | Wall block ms |
| --- | --- | --- | --- |
| 44100 / sine | dense | 2.56/2.77/2.89/4.09 | 2.56/2.77/2.89/4.09 |
| 44100 / sine | exact-zero | 2.14/2.34/2.42/2.44 | 2.14/2.34/2.42/2.44 |
| 44100 / stress | dense | 6.40/6.90/7.53/8.43 | 6.40/6.96/7.68/8.43 |
| 44100 / stress | exact-zero | 5.47/5.95/6.80/7.81 | 5.47/5.94/7.03/9.81 |
| 48000 / sine | dense | 2.55/2.74/2.98/2.99 | 2.55/2.74/2.99/3.60 |
| 48000 / sine | exact-zero | 2.13/3.46/3.47/3.47 | 2.13/3.46/3.47/3.47 |
| 48000 / stress | dense | 5.89/9.03/9.60/9.81 | 5.89/9.03/9.60/9.81 |
| 48000 / stress | exact-zero | 4.94/6.97/7.91/8.49 | 4.94/6.97/7.91/8.49 |

Rotated original/dense/candidate retest, three rounds of three repeats each. Cost is median thread seconds/audio second across rounds; p99 columns give the range of round p99s rather than a pooled percentile.

| Host / signal | Implementation | CPU cost | CPU p99 range ms | Wall p99 range ms | Largest CPU/wall block ms |
| --- | --- | ---: | --- | --- | --- |
| 44100 / sine | original | 0.920 | 2.99–4.05 | 2.99–4.05 | 4.29/4.29 |
| 44100 / sine | dense | 0.908 | 3.02–3.91 | 3.02–4.00 | 4.00/8.02 |
| 44100 / sine | exact-zero | 0.759 | 2.52–3.45 | 2.52–3.45 | 3.51/3.51 |
| 44100 / stress | original | 2.238 | 7.20–8.22 | 7.31–8.22 | 8.53/8.53 |
| 44100 / stress | dense | 2.259 | 8.68–10.26 | 8.67–10.26 | 10.62/10.62 |
| 44100 / stress | exact-zero | 1.912 | 6.21–7.28 | 6.21–7.44 | 8.40/10.47 |
| 48000 / sine | original | 0.986 | 3.02–3.10 | 3.02–3.49 | 3.49/4.91 |
| 48000 / sine | dense | 0.967 | 2.78–2.99 | 2.78–2.99 | 3.58/3.57 |
| 48000 / sine | exact-zero | 0.819 | 2.51–2.71 | 2.50–3.00 | 3.00/7.06 |
| 48000 / stress | original | 2.215 | 6.46–7.37 | 6.56–7.58 | 8.83/9.08 |
| 48000 / stress | dense | 2.227 | 6.59–7.62 | 6.64–8.35 | 8.37/23.20 |
| 48000 / stress | exact-zero | 1.875 | 5.63–8.06 | 5.63–8.07 | 8.20/18.36 |

Against the original B3 implementation, median complete-chain speedup is **44.1 kHz sine: 1.212×, 44.1 kHz stress: 1.171×, 48 kHz sine: 1.204×, 48 kHz stress: 1.181×**. Stress CPU savings are about 15%; they do not justify a claim that the full factor-update reduction transfers to the whole circuit. Some individual p99 comparisons regress despite lower mean cost. The rotated retest makes the throughput improvement credible while retaining scheduling-sensitive tails.

Amdahl’s law gives `S_total = 1 / ((1-f) + f/S_linear)`. An illustrative `f=0.75` and measured linear speedup 1.261 predict only **1.184×** overall. The instrumented linear share is itself timer-inflated and is not an exact estimate of `f`; the measured complete-chain speedups are the decision evidence. Even infinitely fast factor updates cannot remove constitutive evaluation, scaling, pivot selection, residual verification or Newton trial work.

All paired full-matrix outputs and numerical histories match. At 44.1 kHz 2×, saturation retains six failed internal channel samples, and burst/recovery retain two, both channels at frame **6,343 (71.916 ms)** with iteration limit. First and last burst failure are the same frame; one subsequent BE restart resumes per channel. At 48 kHz these nominal renders have no failed steps. Stress solve/backtrack quantiles and all first/last failure details remain in raw `numerics`/`backtrack_quantiles`; there is no reduction of effort concealed as faster arithmetic. All observed ordinary allocation counts are zero.

At 44.1 kHz the median retest stress CPU p99 is **6.589 ms**, versus **2.902 ms** raw and **0.726 ms** provisional 25% plugin share. This still needs **2.27×** further reduction for the raw deadline, **9.08×** for that share (p99.9 remains unmeasured). Even the best observed stress round misses the raw requirement.

At 48 kHz the median retest stress CPU p99 is **6.217 ms**, versus **2.667 ms** raw and **0.667 ms** provisional 25% plugin share. This still needs **2.33×** further reduction for the raw deadline, **9.33×** for that share (p99.9 remains unmeasured). Even the best observed stress round misses the raw requirement.

Every stressed 2× stereo block missed its deadline across the primary block-size matrix and retest. Retaining the candidate as research infrastructure is justified by repeatable savings and exact replay; replacing the default requires a separate owner-approved decision. The next promising exact optimization is passive-subblock elimination with unchanged nonlinear port coupling and full recovered-state audits, not further FIR tuning.


## Reproduction and retained evidence

All files linked below are project-generated evidence, not third-party source material. Build outside source directories:

```bash
cmake --preset release -B /tmp/as18-b4-release
cmake --build /tmp/as18-b4-release --target all amber_signal_nv_linear_benchmark amber_signal_nv_solver_checks
ctest --test-dir /tmp/as18-b4-release --output-on-failure --no-tests=error
taskset -c 18 /tmp/as18-b4-release/amber_signal_nv_structured_tests --extended
# Three-repeat interleaved full matrix and isolated linear kernel:
taskset -c 8 python3 tools/benchmark/nv_structured_matrix.py /tmp/as18-b4-release/amber_signal_nv_benchmark
taskset -c 8 /tmp/as18-b4-release/amber_signal_nv_linear_benchmark
bash tools/benchmark/build_nv_original.sh /tmp/as18-b4-release /tmp/as18-b4-original
taskset -c 8 python3 tools/benchmark/nv_structured_retest.py \
  /tmp/as18-b4-release/amber_signal_nv_benchmark /tmp/as18-b4-original/original-benchmark
cmake --preset release -B /tmp/as18-b4-profile -DAMBER_NV_DIAGNOSTICS=ON
cmake --build /tmp/as18-b4-profile --target amber_signal_nv_benchmark
taskset -c 16 python3 tools/benchmark/nv_structure_profile.py /tmp/as18-b4-profile/amber_signal_nv_benchmark
taskset -c 16 python3 tools/benchmark/nv_structure_profile.py /tmp/as18-b4-profile/amber_signal_nv_benchmark --timing-only
python3 tools/benchmark/nv_structure_analysis.py /tmp/as18-b4-release/amber_signal_nv_solver_checks
```

The native regression reproduction uses `--suite --repeats 3` with and without `--linear exact-zero`, followed by `compare_nv_baseline.py --numerics-only --exact-numerics`. The comparator now includes `path` in case identity, avoiding accidental comparisons between direct and reconstructed paths; linear selection intentionally remains outside identity for A/B comparisons. No archived digest is edited.

Retained raw evidence: [native dense](../tools/benchmark/as18-b4-native-dense.jsonl), [native candidate](../tools/benchmark/as18-b4-native-exact-zero.jsonl), [structure profiles](../tools/benchmark/as18-b4-profile.jsonl), [timing-only profiles](../tools/benchmark/as18-b4-phase-times.jsonl), [scaling probes](../tools/benchmark/as18-b4-scaling.json), [GCC electrical trajectories](../tools/benchmark/as18-b4-electrical.csv), [Clang electrical trajectories](../tools/benchmark/as18-b4-clang-electrical.csv), [interleaved chain matrix](../tools/benchmark/as18-b4-matrix.jsonl), [linear kernel](../tools/benchmark/as18-b4-linear.csv), [original/dense/candidate retest](../tools/benchmark/as18-b4-retest.jsonl).

Local verification (all executed, no hosted CI polling):

| Configuration | Result |
| --- | --- |
| GCC 11 Debug | 7/7 CTests, 36.56 s |
| GCC 11 Release | 7/7 CTests |
| Clang 14 Debug | 7/7 CTests, 31.77 s |
| Clang 14 Release | 7/7 CTests, 1.43 s |
| Clang 14 Debug ASan/UBSan, leak detection | 7/7 CTests, 97.12 s |
| LLVM 14 formatting | Passed project source/tests and changed C++ tools |
| Configured clang-tidy 14 | Passed source/tests and changed C++ tools |
| GCC and Clang extended electrical replay | 73 trajectories each; 7,604,100 ticks each, 603 identical failed steps per solver/compiler |
| Native archived numerical comparison | 134/134 exact numerical objects and output digests |

Configurations use `cmake -S . -B /tmp/as18-b4-<config> -G Ninja -DCMAKE_CXX_COMPILER=/usr/bin/{g++-11,clang++-14} -DCMAKE_BUILD_TYPE={Debug,Release} -DCMAKE_EXPORT_COMPILE_COMMANDS=ON`, then `cmake --build` and `ctest --output-on-failure`. Sanitizers add `-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -fno-pie` and executable linker flags `-fsanitize=address,undefined -no-pie`, with `ASAN_OPTIONS=detect_leaks=1`. No configure step downloads dependencies. Formatting uses `clang-format-14 --style=file --dry-run --Werror`; static analysis uses `run-clang-tidy-14 -quiet -clang-tidy-binary clang-tidy-14 -p <clang-debug-build> "$PWD/(src|tests)/"` and direct `clang-tidy-14` for the two changed C++ tools. [Retained check summary](../tools/benchmark/as18-b4-verification.txt).


Production failure recovery, FTZ/DAZ ownership, spectral acceptance, AS-17 complete-path revalidation, Windows/Cubase p99.9/worst-call headroom and owner approval remain open. No default replacement, host-rate extension or merge is authorized by this milestone.
