# AS-18 Phase B3 — Streaming oversampling feasibility

The 2× research fixture runs the original isolated NV solver at 88.2 or 96 kHz, with causal interpolation and antialias filtering at the host boundaries. It reduces selected audible folds and improves the 18 kHz phase comparison. The nonlinear solve still dominates total cost, and the measured stereo chain lacks deadline headroom. The oversampling path remains a research option. [Issue #18](https://github.com/kazeed/amber-signal/issues/18) · [Phase B1 solver costs](18-solver-optimization.md) · [Phase B2 convergence](18-newton-convergence.md)

## Budget before measuring the chain

The merged B1 Release measurements below are 128-frame stereo, 120 Ω, trapezoidal, weighted search, in thread seconds per audio second. A cost of 1.00 consumes the full available audio time on the processing thread. The columns headed “2× estimate” double the native sample work at unchanged effort per internal sample. The higher measured native rates provide a second solver-only estimate at 44.1/48 kHz host rates. Filter work and deadline tails need measurement with the reconstructed input.

| Host rate | Native low / 7 kHz stress | Native CPU p99 / deadline, low / stress | 2× estimate low / stress | Existing higher grid measured, low / stress |
| --- | ---: | ---: | ---: | ---: |
| 44.1 kHz | .460 / 1.440 | .560 / 1.742 | .920 / 2.880 | .892 / 2.208 at 88.2 kHz |
| 48 kHz | .498 / 1.466 | .609 / 1.791 | .997 / 2.933 | .955 / 2.188 at 96 kHz |
| 88.2 kHz | .892 / 2.208 | 1.087 / 2.481 | 1.784 / 4.417 | Unmeasured at 176.4 kHz |
| 96 kHz | .955 / 2.188 | 1.217 / 2.506 | 1.909 / 4.375 | Unmeasured at 192 kHz |

AS-05 provisionally reserves 75% of each block outside the plugin at p99.9, with additional worst-call and actual Cubase stress criteria. At 128 frames, its 25% plugin share is 0.726 ms at 44.1 kHz and 0.667 ms at 48 kHz, including the circuit, filters, and any adapter work. The native low-level p99 already exceeds that share. Reserve margin for the DAW, scheduling delays, other instances and processing across the full input range. A generous standalone screen with 30% reserved would allow at most 2.03/1.87 ms at the two rates. These figures are standalone budgeting comparisons. Host acceptance uses the measured Cubase workload. [B1 timing records](../tools/benchmark/as18-b1-wsl2-gcc11-after.jsonl) · [AS-05 D05/D06](05-scope-and-acceptance.md#owner-decision-record)

## Filter construction and streaming contract

Both rate changes use a 63-tap, symmetric Kaiser-windowed half-band FIR at the internal rate $F_i=2F_h$. Its cutoff is $F_i/4=F_h/2$. For tap displacement $d=k-31$, use the ideal $\sin(\pi d/2)/(\pi d)$ times the Kaiser window $I_0(8.6\sqrt{1-(d/31)^2})/I_0(8.6)$. Set the center tap to 0.5 and scale the symmetric nonzero off-center taps to sum to 0.5. The generator is a project-owned Python standard-library implementation of this formula. The C++ fixture stores its first 16 even-phase coefficients, mirrors them and computes the odd phase from the center tap. Input zero-insertion uses gain two, giving unity DC gain at each phase. Output convolution uses unity gain and keeps the even high-rate phase. Each filter uses 16 symmetric products per host frame per channel and one center contribution. [Coefficient generator](../tools/benchmark/design_nv_halfband.py) · [Streaming implementation](../src/nv_oversampling.cpp)

| Host / internal rate | Single-filter magnitude error through 18 kHz | Worst magnitude from host rate minus 18 kHz to internal Nyquist | Round-trip FIR delay |
| --- | ---: | ---: | ---: |
| 44.1 / 88.2 kHz | −0.000431 to +0.000400 dB | −86.09 dB from 26.1 kHz | 31 host frames, 0.703 ms |
| 48 / 96 kHz | −0.000247 to +0.000303 dB | −89.15 dB from 30 kHz | 31 host frames, 0.646 ms |

Each FIR has constant 31 internal sample group delay in its passband. The filter-only cascade doubles the tabulated magnitude deviations in dB. At host Nyquist each stage is −6.02 dB. Its transition band extends above 18 kHz, where the design allows weaker rejection. An output component above host Nyquist has the tabulated rejection once it can fold at or below 18 kHz. A nonlinear product already folded into the internal baseband passes the decimator. There is also residual image energy at the solver input above the transition. These boundaries explain why stopband attenuation and observed alias suppression have different values.

Startup starts from zero filter history and the existing circuit bias. FIR startup and tail are causal and evolve across calls. A host gain event at frame $n$ takes effect at internal tick $2n+31$, at the center delay of interpolation. Its output transition then passes through the decimator. This aligns the hard circuit shunt event with the delayed source grid and prevents a host-block boundary from rescheduling the switch. Reset clears both histories and pending gain events and restores the prepared gain and circuit bias. The wrapper validates the complete host block before advancing, processes fixed-capacity 128-frame chunks, and holds independent per-channel filter and circuit state. The original solver still applies its research hold and BE restart after failure. The antialias filter keeps advancing on held internal output, so a failed internal tick does not imply a held host sample. The result counts failed **internal channel samples**.

CTest checks the coefficient formula against the measured impulse, pass/stop band response, direct zero-stuffed and full-rate convolution, cascade delay, exact same-grid circuit and automation replay, independent stereo state, arbitrary partitions, in-place operation, invalid input, reset and recovery. Averaged measurements of the circuit phase are kept separate from filter delay.

## Spectral and numerical comparison

Direct and 2× processing receive the same voltage samples at generator G, ahead of the declared 1 kΩ source, with the 120 Ω T shunt and loaded P output. The same EX/10 283 through-D circuit, transistor substitute, charge equations and trapezoidal integration rule are used on their respective grids. The B3 spectral comparisons use balanced Armijo so that the nominal saturation and corrected burst produce complete trajectories at both grids. The runtime matrix also measures the default weighted search and absolute energy. Invalid renders remain marked and excluded from spectral scores. [EX/10 283 p. 2, NV TR4–TR6](research/sources.md#neve-ba283) — source PDF p. 2 · [AS-15 electrical fixture](15-nonlinear-amplifier.md#circuit-and-equations)

ngspice 36 independently computes the periodic stimuli from a continuous baseband reconstruction using the FIR gains and input delay at the host tone frequencies. Residual FIR images are measured by the filter test and omitted in the continuous reference. Compare the 250–350 ms coherent windows on a common 20 Hz–18 kHz band. The SPICE maximum internal step is 0.3125 µs with a 1 µs export grid. At 48 kHz the 7 kHz stress and multitone references were also repeated at half the maximum step. Their in-band complex spectra changed by −101.1 and −82.7 dBc, respectively. For 2×, apply the decimator magnitude to the reference bins and remove only the known FIR delay from the actual output, preserving circuit phase. Refined reference bins include finite-startup leakage and export error, which bound comparisons close to their floors. The direct host run uses the same nominal drive and band for scoring. At 48 kHz, aliases can share physical harmonic or intermodulation bins, especially in the multitone case. The complex residual includes integration and other waveform differences as well as foldover. [AS-09 model provenance](09-ngspice-reference.md#simulator-and-model-provenance) · [Spectral evidence driver](../tools/ngspice/ba283-nv/oversampling_evidence.py)

| Host / probe | Native P/G (dB, °) | Aligned 2× P/G (dB, °) | Continuous matched reference (dB, °) |
| --- | ---: | ---: | ---: |
| 44.1 kHz / 1 kHz | 26.54904, −0.12143 | 26.54899, −0.12084 | 26.54904, −0.12065 |
| 48 kHz / 1 kHz | 26.54904, −0.12131 | 26.54900, −0.12081 | 26.54904, −0.12065 |
| 44.1 kHz / 18 kHz | 26.75340, −14.21482 | 26.59055, −6.14848 | 26.57923, −5.27232 |
| 48 kHz / 18 kHz | 26.67457, −10.96151 | 26.58819, −5.98943 | 26.57923, −5.27232 |

At 18 kHz the 2× phase difference versus SPICE is 0.88° and 0.72° after counting the known delay. Direct differences are 8.94° and 5.69°. Two FIRs change in-band magnitude by less than 0.001 dB and add linear phase. The measured remaining phase comparison is primarily the finer circuit integration grid.

| 7 kHz, 0.3 V stress | Native | 2× | SPICE comparison floor at the bin |
| --- | ---: | ---: | ---: |
| 44.1 kHz, 9.1 kHz fold | −39.20 dBc | −126.24 dBc | −128.95 dBc |
| 44.1 kHz, 4.9 kHz fold | −65.96 dBc | −126.83 dBc | −124.92 dBc |
| 48 kHz, 13 kHz fold | −36.72 dBc | −75.44 dBc | −108.96 dBc |
| 48 kHz, 1 kHz fold | −60.32 dBc | −88.08 dBc | −106.02 dBc |
| 44.1 kHz, other example at 11.2 kHz | −58.38 dBc | −52.80 dBc | −129.63 dBc |
| 48 kHz, other example at 2 kHz | −57.17 dBc | −54.84 dBc | −118.34 dBc |

The total off-harmonic in-band RMS in this test fell from −32.02 to −49.83 dBc at 44.1 kHz and from −35.51 to −50.29 dBc at 48 kHz. The 48 kHz 13 kHz fold improves by 38.71 dB, while some folds increase. At 96 kHz the fourteenth 7 kHz harmonic can fold from 98 to 2 kHz before the output filter sees it. The legitimate 14 kHz harmonic changes from −29.28 to −27.29 dBc at 44.1 kHz and from −27.60 to −27.29 dBc at 48 kHz. The finer grid changes the nonlinear waveform, and the FIR response at 14 kHz is very close to unity. Moderate-drive RMS spectral residual relative to SPICE improved from −96.91/−98.31 to −106.67/−107.61 dBc at the two host rates. Strong 1 kHz saturation improved from −42.13/−43.40 to −54.86/−55.75 dBc. Multitone complex residual improved from −19.19/−22.53 to −37.82/−39.53 dBc. These probe levels are in fixture volts and use no dBFS mapping or independently measured knee. They do not score the full AS-05 alias grid. [Spectra, reference refinements and filter response](../tools/benchmark/as18-b3-spectra.json)

| Host grid, balanced corrected burst | Compression native / 2× (dB) | 2× plateau P min / max (V) | H2–H10 THD native / 2× (%) | Long gain recovery native / 2× (ms) | Final mean P native / 2× (mV) |
| --- | ---: | ---: | ---: | ---: | ---: |
| 44.1 kHz | −4.063 / −4.043 | −5.301 / +6.487 | 28.201 / 28.190 | 420 / 421 | 40.773 / 41.005 |
| 48 kHz | −4.040 / −4.042 | −5.304 / +6.470 | 28.220 / 28.193 | 421 / 421 | 40.806 / 41.069 |

The last-cycle comparison is near 1.5 s, with the causal render window shortened by the output alignment. B2 measured 422 ms and about +41.03 mV for the independently refined continuous burst with its analytic envelope. B3 uses a filtered host-grid envelope and compares that result as context, while the independent same-step replay recreates the actual reconstructed drive and delayed events. The output peak differences between direct and aligned 2× gain-change renders were 69/56 mV over the two runs, including the changed integration grid and the filtered hard transitions. The 1.5 s recovery and automation replays match the full block render exactly when the same high-rate grid and filters are used. Fitted transformer termination, reactive-source stability and final loaded-path accuracy remain separate gates. [B2 extended ngspice](18-newton-convergence.md#independent-extended-ngspice-reference)

## Runtime results

GCC 11.4.0 Release ran on an Intel Core i5-13600K under Ubuntu WSL2 6.18.58.1 x86-64, pinned to logical CPU 8. The 93 workload configurations use three repeats. Every configuration times native processing, the complete 2× host path, the isolated solver on the identical reconstructed input and delayed events, and the two filters on the reconstructed drive and recorded high-rate P. Filter-only timings include workspace access. These are sequential clock brackets, so totals from separate passes do not add exactly. In every 2× case, a one-host-frame replay matched the block render bit for bit and counted the same internal failures. Separately processing the reconstructed stream with the existing solver and decimator also matched the full-chain output digest. The benchmark observed zero ordinary C++ allocations during replay.

This table uses 128-frame stereo, weighted search and nominal trapezoidal. Mean costs are thread seconds per audio second. Full-path times are p50/p95/p99/max in ms over the three repeats. All four timing records, including wall throughput and CPU/wall quantiles of isolated work, are in the matrix.

| Host / workload | Native / 2× solver / filters / full CPU cost | Full CPU block ms | Full wall block ms | Full CPU / wall misses | Native → 2× failed steps |
| --- | ---: | ---: | ---: | ---: | ---: |
| 44.1 kHz low level | 0.459 / 0.904 / 0.001 / 0.889 | 2.55/2.76/2.97/3.13 | 2.55/2.76/2.97/3.13 | 2/2 of 105 | 0 → 0 |
| 44.1 kHz saturation | 1.084 / 1.710 / 0.001 / 1.697 | 4.92/5.34/5.61/5.94 | 4.92/5.34/5.61/5.94 | 105/105 of 105 | 126 → 6 |
| 44.1 kHz 7 kHz stress | 1.439 / 2.248 / 0.001 / 2.215 | 6.39/6.85/7.13/7.65 | 6.39/6.85/7.13/7.64 | 261/261 of 261 | 0 → 0 |
| 44.1 kHz burst | 0.648 / 1.144 / 0.001 / 1.128 | 2.70/5.15/5.37/7.13 | 2.70/5.15/5.37/7.13 | 129/129 of 414 | 118 → 2 |
| 44.1 kHz recovery | 0.520 / 1.253 / 0.001 / 0.991 | 2.68/4.76/5.24/6.56 | 2.68/4.76/5.23/6.56 | 225/227 of 1551 | 118 → 2 |
| 48 kHz low level | 0.566 / 1.013 / 0.001 / 1.068 | 2.58/4.03/4.36/4.38 | 2.58/4.03/4.36/4.38 | 31/31 of 114 | 0 → 0 |
| 48 kHz saturation | 1.664 / 1.827 / 0.001 / 1.903 | 4.71/7.54/8.00/8.14 | 4.71/7.54/8.00/8.13 | 114/114 of 114 | 864 → 0 |
| 48 kHz 7 kHz stress | 1.559 / 2.321 / 0.002 / 2.332 | 5.86/9.04/9.95/10.23 | 5.86/9.05/9.95/10.23 | 282/282 of 282 | 0 → 0 |
| 48 kHz burst | 0.810 / 1.444 / 0.001 / 1.462 | 3.59/6.00/7.51/8.16 | 3.59/6.00/7.51/8.16 | 397/397 of 450 | 858 → 0 |
| 48 kHz recovery | 0.600 / 1.256 / 0.001 / 1.259 | 3.55/4.65/6.15/7.87 | 3.55/4.65/6.15/7.87 | 1549/1545 of 1689 | 858 → 0 |


Median stereo filter-only time across the 128-frame workload matrix was at most 5.7 µs per block, about 0.21% of even the shorter 48 kHz budget. Timing variability appeared in the short filter passes and the solver. Separate seven-repeat weighted low-level retests averaged 0.892/0.963 thread s/audio s at 44.1/48 kHz, with CPU p99 of 2.88/3.07 ms and wall misses of 4/245 and 30/266. Weighted 7 kHz stress missed every call in both the primary matrix and the retest. In the primary matrix, changing weighted block size among 32, 128, 256 and 1,024 left all stressed stereo calls over budget at both rates. Weighted mono 2× stress still averaged 1.14 and 1.32 thread s/audio s at 44.1/48 kHz. [Runtime matrix](../tools/benchmark/as18-b3-wsl2-gcc11-matrix.jsonl) · [Seven-repeat retest](../tools/benchmark/as18-b3-wsl2-gcc11-retest.jsonl)

At 44.1 kHz default 2×, three isolated internal steps failed per channel in sustained saturation and one did so per channel in the corrected burst. The burst failure was internal frame 6,343 (71.916 ms), with an iteration-limit report and a held P/U pair. The subsequent restart resumed with a 0.609 V internal P change before decimation. All nominal energy and balanced runs completed, including long recovery and automation. At 48 kHz, the forced zero-backtrack 2× burst failed 65,596 internal channel samples with no descent, with a longest run of 23,936 internal ticks per channel (249.33 ms). Finite output and a mean CPU cost of 0.509 accompanied that failed render.

| 128-frame stereo 2× | Search | 7 kHz thread s/audio s | Newton solves p50/p95/p99/max | Backtracks p50/p95/p99/max | Burst failed internal samples |
| --- | --- | ---: | ---: | ---: | ---: |
| 44.1 kHz | weighted | 2.215 | 6/11/13/14 | 0/15/33/39 | 2 |
| 44.1 kHz | energy | 2.076 | 6/9/10/11 | 0/4/6/8 | 0 |
| 44.1 kHz | balanced | 2.044 | 6/8/9/11 | 0/4/8/8 | 0 |
| 48 kHz | weighted | 2.332 | 6/9/12/13 | 0/7/16/17 | 0 |
| 48 kHz | energy | 2.176 | 6/9/10/11 | 0/3/5/5 | 0 |
| 48 kHz | balanced | 2.226 | 6/8/9/10 | 0/3/5/8 | 0 |

## Feasibility and next engineering decision

1. **Numerically valid but too slow.** At nominal tolerances the opt-in searches complete the 2× matrix, including corrected burst and long recovery. At 48 kHz weighted also completes the nominal cases, and at 44.1 kHz weighted retains the overload failures in the runtime table. In the seven-repeat stereo stress runs the best CPU p99 was 6.75 ms at 44.1 kHz and 6.51 ms at 48 kHz, with all calls missing the 2.90/2.67 ms deadlines. These are 2.33× and 2.44× the respective block allotments before host overhead.
2. **Fast enough in selected cases with numerical or spectral limitations.** Direct native low-level stereo fits the raw deadline in the 48 kHz primary run, although it exceeds the provisional plugin share and its 18 kHz phase differs substantially from the reference. Direct native stress also exposes audible-band folds. A low cost for a failed overload or a held waveform gives no usable processing budget.
3. **Potentially viable with defined margins after solver work.** For the measured 2× stress p99, the bare deadline requires at least a 2.33×/2.44× reduction at 44.1/48 kHz respectively. A standalone target leaving 30% of each block free calls for roughly 3.3×/3.5×. AS-05's 25% plugin share requires at least 9.3×/9.8× at those p99s, even before assessing p99.9 on Windows. The 31-frame FIR delay uses 0.703/0.646 ms of the provisional 1 ms objective, leaving 0.297/0.354 ms for other algorithmic delay. Above 48 kHz host rate this fixture has no 2× operating mode. Extending rates would first require a separate cost and spectral justification.

**Recommendation. Keep this chain as a research fixture and defer a live Cubase prototype.** The 18-node solver needs a substantial reduction in worst-case work before improving the filter's already small cost could matter. B1's factorization measurements support testing exact structured elimination or fixed sparsity with the original pivot/conditioning safeguards, charge-history reconstruction and same-step numerical audits. B2's energy policies reduce backtracking in some stressed cases and warrant bounded recovery work. Removing their measured backtracking alone would leave the observed raw deadlines unmet. Carry the genuine streaming reconstruction and rate conversion into any candidate comparison, check folds already generated on the internal grid, and rerun the complete path on the owner’s Windows target with measured scheduling margin, latency compensation and host load. [B1 hotspot evidence](18-solver-optimization.md#measurement-and-hotspot-evidence) · [B2 tight-step limits](18-newton-convergence.md#tight-recovery-and-floating-point-limits)

## Reproduction and checks

```bash
cmake --preset release -B "$build_dir"
cmake --build "$build_dir"
ctest --test-dir "$build_dir" --output-on-failure --no-tests=error
taskset -c 8 python3 tools/benchmark/nv_oversampling_matrix.py \
    "$build_dir/amber_signal_nv_benchmark" > "$results/matrix.jsonl"
"$plot_python" -B tools/ngspice/ba283-nv/oversampling_evidence.py \
    --benchmark "$build_dir/amber_signal_nv_benchmark" --model "$model_path" \
    --out "$results/electrical" --jobs 4
taskset -c 8 "$build_dir/amber_signal_nv_benchmark" --oversampled \
    --rate 48000 --channels 2 --signal stress --search balanced --repeats 7
```

GCC 11 and Clang 14 Debug/Release and Clang 14 ASan/UBSan with leak detection each passed **6/6 CTests**. GCC verification ran in an unprivileged network namespace. LLVM 14 formatting and configured clang-tidy passed. The native harness replay on CPU 16 reproduced the B1 numerical objects and output digests in all 134 cases against the archived CPU 8 run. This comparison checks the case identities and numerical objects across affinities. The same-machine timing comparator requires matching affinity metadata.

The optional reference driver uses NumPy 2.2.6 and ngspice 36, with the verified external AS-09 model staged outside the checkout. Raw reference decks, logs and CSVs remain outside source directories. The streaming C++ tests and benchmark use the standalone offline CMake build with no external model or Python dependency. The benchmark `--dump` option preserves the left host-grid input and output and the actual two internal voltages per frame in both directions. The timing matrix sets physical source levels, policy, gain, host rate, layout and partition. Wall gaps, Newton solve and backtrack quantiles, failure reasons, holds, resume counts and failure-run lengths are recorded per render.
