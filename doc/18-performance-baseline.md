# AS-18 Phase A — Nonlinear NV performance baseline

The isolated AS-15 nonlinear solver can process light mono workloads faster than real time on the measured WSL2 machine. It cannot cover the full live workload. The 48 kHz stereo low-level sine spent **0.788 thread seconds per audio second** on average, yet five of 114 blocks overran their individual allotments. At 96 kHz, stereo needed **1.507 seconds** for the same low-level workload and **3.330 seconds** for the sustained stress tone. These were CPU-time overruns inside the standalone processor. A VST3 wrapper would still need budget for the host, other tracks and any resampler. [Issue #18](https://github.com/kazeed/amber-signal/issues/18) · [Measured JSONL baseline](../tools/benchmark/as18-wsl2-gcc11-baseline.jsonl)

## What is timed

`amber_signal_nv_benchmark` calls the public AS-15 `NvNonlinearProcessor::process` with preallocated, disjoint planar input and output buffers and precomputed sample-offset events. It prepares bias and coefficients outside the clock brackets, warms the processor on the first 10 ms or the full vector if shorter, then resets before each measured render. Sample/event generation, buffer slicing, compilation, file output, result aggregation and numerical replay are outside wall-clock brackets. The last block can be short. Its deadline uses its actual frame count.

Each block gets a monotonically increasing wall-clock interval and, when supported, the enclosing calling-thread CPU interval. Linux uses `CLOCK_THREAD_CPUTIME_ID`. Windows uses `GetThreadTimes`, whose accounting granularity can be coarse for short blocks. Thread readings include the surrounding wall-clock reads. An empty 1,001-bracket calibration had a median wall duration of 13 ns on this run. No clock cost is subtracted. The Windows path has not been measured. Hardware counters, affinity changes, and floating-point mode changes are outside the executable's timing path.

For each clock the report retains p50, p95, p99 and max block time and the same quantiles of `time / (frames / rate)`. A ratio greater than one consumes the whole block budget. It also reports raw over-budget counts and each repeat's sum of block intervals. `*_seconds_per_audio_second` divides the total measured work by `audio duration × repeats`. This real-time **cost** is the inverse of audio-seconds-per-processing-second speed. A mean below one does not establish that the longest callbacks fit. With three repeats and large blocks, some p99 values are effectively maxima. Keep the sample count alongside those figures.

A paired block with wall time exceeding thread time by more than both 50 µs and 10% of wall time goes into `wall_thread_gap_outliers`. The report retains those blocks in the ordinary wall quantiles and miss counts. Separate gap-filtered wall statistics and the CPU quantiles help distinguish time spent descheduled from solver work. Interrupts, CPU migration and clock accounting can also affect the difference. Gap detection is a diagnostic heuristic, with no promise to classify every disturbance. In the 134-case suite, 14 of 216,324 timed blocks were flagged. The largest observed gap was 2.531 ms on an 88.2 kHz stereo tiny-signal block with 4.141 ms wall and 1.609 ms thread time. The thread budget of 1.451 ms was already exceeded even before the gap.

## Fixtures and machine

All amplitudes are **peak volts at generator G**, ahead of the AS-09 1 kΩ source resistance. Output is loaded P relative to V. Stereo drives both independent channels with identical samples so that both do the work. The baseline uses the 120 Ω local T shunt except when automation changes it. Selection of open or 330 Ω and BE or trapezoidal stepping is available in the CLI. There is no digital-full-scale voltage mapping in these experiments and the settings do not represent measured EK20149 detents. [AS-15 electrical fixture and status](15-nonlinear-amplifier.md#circuit-and-equations)

| Workload | Deterministic stimulus | Default duration |
| --- | --- | ---: |
| `silence`, `subnormal`, `tiny` | Zero, a 1 kHz sine at (10^{-308}) V, or a 1 kHz sine at 1 nV. | 0.1 s |
| `sine`, `moderate`, `saturation` | 1 kHz at 100 µV, 50 mV and 0.5 V respectively. | 0.1 s |
| `burst`, `recovery` | Phase-continuous AS-09 1 kHz burst with 100 µV baseline, 50–51 ms ramp to 0.5 V, high through 150 ms, down by 151 ms. The latter extends the same stimulus through the long tail. | 0.4 / 1.5 s |
| `automation` | 1 kHz at 20 mV. Starting at sample 17, cycle open → 330 Ω → 120 Ω at integer `floor(0.003 × rate)` intervals. | 0.1 s |
| `stress` | Sustained 7 kHz at 0.3 V. Same analytic source as the strong AS-15 alias diagnostic. | 0.25 s |
| `failure` | The 100 µV sine with three consecutive finite `double::max()` samples starting at 2 ms. This is a fault injection, outside the electrical drive range. | 0.05 s |

The suite crosses 44.1, 48, 88.2 and 96 kHz with mono/stereo and blocks of 1, 32, 64, 128, 256, 512 and 1024 frames for `sine` (56 cases). It crosses those rates and layouts at 128 frames for the nine other regular stimuli (72 cases). The recovery default in the suite uses BE. Other regular cases use trapezoidal. Six additional 96 kHz mono cases vary burst tolerances and damping, compare BE at the same steps or inject the three-sample fault. This is a structured matrix of 134 configurations, with three timed repeats each. It is not a full Cartesian product of stimulus, block size, shunt and integrator. Five supplemental rows include matched trapezoidal long recovery at 96 kHz and seven-repeat near-zero comparisons.

The recorded Release run used GCC 11.4.0, CMake 3.22.1 and Ninja 1.10.1 on Ubuntu 22.04.1 x86-64, WSL2 kernel 6.18.58.1, on a 13th Gen Intel Core i5-13600K. WSL exposed 20 logical CPUs. The benchmark was pinned to virtual CPU 8. This does not identify a physical P-core or guarantee an exclusive core or fixed CPU frequency. Builds used the default Release preset (`-O3 -DNDEBUG`), with no solver source changes. Other verification ran on separate virtual CPU affinities. Windows host load, power and scheduling were uncontrolled. The benchmark was run as an offline, single-threaded process without audio-device callbacks or priority tuning.

## Measured processing cost

At 128 frames the deadline is 2.90 / 2.67 / 1.45 / 1.33 ms at 44.1 / 48 / 88.2 / 96 kHz respectively. On the 100 µV workload, Newton took 3 solves per sample at every recorded percentile. The stereo cost roughly doubled because both channel states advance independently.

| Rate | Mono thread cost (s/audio s) | Stereo thread cost (s/audio s) | Stereo thread block time p50 / p95 / p99 / max (ms) | Stereo thread overruns |
| --- | ---: | ---: | ---: | ---: |
| 44.1 kHz | 0.365 | 0.725 | 2.051 / 2.367 / 2.775 / 2.908 | 1 / 105 |
| 48 kHz | 0.390 | 0.788 | 2.030 / 2.640 / 2.782 / 2.792 | 5 / 114 |
| 88.2 kHz | 0.703 | 1.495 | 2.007 / 2.694 / 2.777 / 2.979 | 207 / 207 |
| 96 kHz | 0.756 | 1.507 | 1.987 / 2.168 / 2.328 / 2.549 | 225 / 225 |

At 96 kHz stereo, increasing the block from 1 to 1024 frames reduced the p99 thread/deadline ratio from 2.253 to 1.646 for the sine. Even the largest block overran on all 30 measured calls. Bigger blocks amortize call and clock overhead. Every frame still needs its own nonlinear solve and the native sample rate sets the number of frames to process per second.

| 96 kHz / 128 frames, 120 Ω | Mono thread cost | Stereo thread cost | Stereo wall cost | Stereo thread overruns | Solves p50 / p95 / p99 / max |
| --- | ---: | ---: | ---: | ---: | ---: |
| Silence | 0.070 | 0.144 | 0.144 | 0 / 225 | 0 / 0 / 0 / 0 |
| Moderate, 50 mV | 0.882 | 1.734 | 1.733 | 225 / 225 | 3 / 4 / 4 / 4 |
| Saturation, 0.5 V | 1.364 | 2.699 | 2.699 | 225 / 225 | 5 / 7 / 8 / 11 |
| Corrected burst | 1.102 | 2.180 | 2.181 | 900 / 900 | 4 / 6 / 7 / 11 |
| Long recovery, BE | 0.727 | 1.455 | 1.455 | 3,375 / 3,375 | 3 / 4 / 5 / 11 |
| Gain automation | 0.808 | 1.609 | 1.608 | 225 / 225 | 3 / 3 / 4 / 4 |
| Sustained 7 kHz stress | 1.670 | 3.330 | 3.330 | 564 / 564 | 6 / 9 / 12 / 13 |

In the converged 96 kHz stereo stress case, the thread spent about 35 µs per stereo frame against a 10.42 µs frame budget. Each Newton iteration evaluates the coupled transistor and charge equations, stamps an 18-by-18 Jacobian and solves for a correction. The dense factorization alone scales roughly with the cube of that dimension. Harder drive can increase Newton iterations and backtracking. The resulting block-time tail matters even if many other frames are cheap. At 48 kHz stereo the 7 kHz stress tone still cost 2.29 thread seconds per audio second with no failed solver steps. Load and numerical convergence are independent constraints.

### Numerical limits and failure behaviour

At default tolerance the corrected mono trapezoidal burst failed **59 / 17,640** samples at 44.1 kHz, **429 / 19,200** at 48 kHz, **1 / 35,280** at 88.2 kHz, and **0 / 38,400** at 96 kHz. The mono saturation tone failed 63, 432, 3 and 0 samples at those rates respectively. Identical stereo input doubled these counts. On the BE extended recovery fixture the corresponding mono counts were 54, 57, 1 and 0. Failed traces are marked `failed_steps`, even when the processor provides finite held output. Treat the measured work on them as failure-path cost.

At 96 kHz mono the nominal burst's trapezoidal p50/p95/p99/max was 4/6/7/11 solves versus BE's 2/5/7/11 at the same step. The minimum scaled pivots were (7.39 	imes 10^{-6}) and (9.54 	imes 10^{-6}) respectively. Maximum accepted KCL was 53.0 pA and 33.9 pA, and worst normalized linear backward errors were below (4 	imes 10^{-16}) in both cases. The pivot minima are diagnostics and not reciprocal condition estimates. In the matched 1.5 s test BE cost 0.727 s/audio s with p99 deadline ratio 1.20, while trapezoidal cost 0.951 with p99 ratio 1.43. Both converged at that rate.

Holding method, rate, source and all other settings fixed, scale all four 96 kHz trapezoidal current/voltage tolerances together.

| Tolerance scale | Failures in 38,400 frames | Backtracks | Max accepted KCL (pA) |
| --- | ---: | ---: | ---: |
| 10 | 0 | 1,340 | 577 |
| 1 | 0 | 1,340 | 53.0 |
| 0.5 | 0 | 1,340 | 25.7 |
| 0.1 | 2 | 1,383 | 5.53 |

At 0.1 the `no_descent` failures recur at sample **23,430 (244.0625 ms)** and **32,518 (338.7292 ms)**. The last reported absolute KCL residuals were (1.90 	imes 10^{-15}) A and (9.78 	imes 10^{-16}) A. They occur in the recovery tail, far below the peak residual seen during overload. Tightening affects both residual and correction acceptance. The measurements show a line-search failure at small residual, with no evidence of a singular pivot. Identifying the mechanism requires a local trace of correction norm, merit and roundoff near those frames.

Each failing frame reproduced the previous accepted U and P. The next accepted outputs after the two failures moved by at most 0.248 mV. The three-sample fault probe returned three `singular` results at 2 ms, held both ports, and resumed with a 0.522 mV step. With backtracking disabled, 32,829 failures included a consecutive run of 23,967 frames, about 250 ms, and a resume jump of 0.462 V. Its lower apparent CPU cost corresponds to a failed render. The separate AS-15 rollback test checks that accepted voltage, charge and charge-current history remain intact. Those tests establish the research policy's observable behaviour. Audibility, drift relative to an uninterrupted refined reference, escalation and a production-safe policy remain open. [AS-15 failure policy and tests](15-nonlinear-amplifier.md#implicit-solve-and-lifecycle)

## Processing safety and near zero

The timed path uses the existing AS-15 processor. It owns fixed-capacity per-channel voltage and charge state, takes non-owning spans, and has bounded per-frame event and solver work. Static inspection found no recursion, allocation, locks, logging, file I/O or blocking synchronization in the processing path. `process` is `noexcept`. Each channel sample has a hard ceiling of 32 factorizations and 417 constitutive/Jacobian evaluations, with lower default limits. Even a bounded call can overrun its deadline. Source inspection and undefined-symbol checks on the two GCC Release NV objects identified math calls and no allocator, synchronization or I/O calls. These checks cover project code and observed linkage, with no guarantee about every build, library implementation, or future adapter.

A separate untimed single-frame replay uses the public processor, replays the same gain events, observes ordinary scalar and array C++ allocations, and reads each channel's last step. Across the 134-case suite it checked 3,056,505 channel samples. It found zero observed ordinary allocations and zero nonfinite outputs. Every replay matched the block render bit for bit, including deterministic failed output. This hook does not intercept direct C allocation, aligned allocation or OS memory operations. The CTest smoke test checks the allocation, partition and failure invariants, the zero-drive path and the JSON schema without scoring speed.

With x86 FTZ/DAZ off at 96 kHz mono, seven near-zero repeats gave these CPU costs:

| G input | Median solves | Subnormal input samples per render | Thread cost (s/audio s) |
| --- | ---: | ---: | ---: |
| Exact zero | 0 | 0 | 0.073 |
| 1 kHz, (10^{-20}) V peak | 1 | 0 | 0.284 |
| 1 kHz, (10^{-308}) V peak | 1 | 9,594 | 0.614 |
| 1 kHz, 1 nV peak | 2 | 0 | 0.551 |

The normal and subnormal floor-level runs both took one solve, while the subnormal stimulus took about 2.16× as much thread time. Multiplying even a tiny drive by the source conductance can enter the subnormal range before the solver accepts a near-zero result. There were no observed subnormal U or P outputs in these runs. Interior state and arithmetic are not instrumented for a subnormal count. The stimulus is a numerical stress probe. This result leaves the choice of a validated numerical floor, FTZ/DAZ or another mitigation for later work.

## Alias evidence and later acceptance

AS-15 sampled an analytic 7 kHz input directly at 48 and 384 kHz. At 0.3 V peak, selected 1 and 13 kHz bins were −57.0 and −36.7 dBc at 48 kHz against −95.5 and −83.2 dBc at 384 kHz. Those are diagnostic fold candidates alongside integration and settling differences. The 384 kHz model bypasses input interpolation and output rate conversion. [AS-15 alias diagnostic](15-nonlinear-amplifier.md#distortion-edges-and-aliasing)

Measurement of an actual oversampling path needs host-grid input reconstruction and specified interpolation, a low-pass with defined passband and stopband before output decimation, and matching volts, loading and reference signals. Measure absolute gain/phase and group delay across native rates. Separate resampler latency from circuit phase. Include both filters and the increased solve count in callback timing, and compare against a converged, properly bandwidth-matched reference. The reactive-source stability question and AS-10's negative ultrasonic input resistance also require justified terminations before a loaded stability assessment. [AS-10 port impedances](10-linear-characterization.md#port-impedances) · [AS-05 provisional budgets](05-scope-and-acceptance.md#owner-decision-record)

The next engineering decision is how to obtain enough numerical and timing margin on the isolated stage before adding rate conversion. Use the measured cost and failure tails to profile device evaluation, Jacobian assembly and factorization separately, then test a bounded non-convergence policy against the intact reference. Compare candidate integration and resampling paths before choosing a supported range. Phase C still needs AS-17's complete path, Windows/Cubase measurements on the intended PC and UA Volt 2, workload and deadline testing, verified latency, and owner approval of the release budgets. This phase implements no transformer, BA284, resampler or host adapter.

## Reproduction and regression tracking

```bash
build_dir="$(mktemp -d)"
results="$(mktemp -d)"
cmake --preset release -B "$build_dir"
cmake --build "$build_dir" --target amber_signal_nv_benchmark
bench="$build_dir/amber_signal_nv_benchmark"
taskset -c 8 "$bench" --suite --repeats 3 > "$results/release.jsonl"
"$bench" --help
```

Use a valid local CPU affinity or omit `taskset` where unavailable. Substitute the Debug preset to check a Debug build. Reproduce the supplemental cases at 96 kHz, mono, 128 frames, initial 120 Ω shunt. Use `--signal recovery --method trap --repeats 3` for the extra matched long-tail row. Use `--signal silence`, `subnormal` or `tiny` at `--seconds 0.1 --repeats 7`. For the normal floor row use `--signal sine --peak-v 1e-20 --seconds 0.1 --repeats 7`. Each invocation prints an environment record followed by case records. When combining reports, keep one matching environment record and all corresponding case rows.

The versioned JSONL format records environment and fixture configuration, nearest-rank wall/CPU summaries, per-repeat totals, deadline exceedance and gap flags. The numerical object contains one single-frame replay's counts, pivots, residuals, up to 16 chronological failure examples and the last failed frame. `sample_channels` counts frames times channels. `timed_blocks` counts calls across all timing repeats. Numeric null means unavailable or nonfinite, and nonfinite residual reports are counted explicitly. `render_status` separates every converged trace from an observed numerical failure. The output digest is a same-build regression marker over the output double bit patterns. A benchmark exit of zero means the measurement and its invariants completed, even when the recorded solver encountered failures.

For machine-local regressions use the optional Python standard-library comparator on matching JSONL records. It compares identity and failure counts, and uses median render cost and p99 block time (with at least 100 blocks) for converged cases. Choose a tolerance from repeat measurements on the actual machine. For example, `--allow-increase 0.15` compares with a user-selected 15% allowance. The 134 standard cases reproduced the same output digests and complete solver replay records on a second virtual CPU. No timing threshold runs in CI. [Comparator](../tools/benchmark/compare_nv_baseline.py) · [Benchmark source](../tools/benchmark/nv_benchmark.cpp)

Phase A locally passed network-isolated GCC Debug and Release CTest, Clang Debug and Release CTest, and ASan/UBSan CTest with leak detection, each 5/5. Project formatting and static analysis passed. The build, smoke test and benchmark need only the C++20 toolchain and CMake/Ninja. Python is optional for comparison of reports. ngspice and plugin SDKs remain outside the standalone build.
