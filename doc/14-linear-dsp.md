# AS-14 — Portable linear NV processing

The C++20 library processes a small-signal tangent of the isolated BA283/AV NV fixture at 44.1, 48, 88.2 and 96 kHz. It supports mono or independent stereo with timed selection of the open, 330 Ω and 120 Ω T–V shunts. It operates in volts at the electrical generator G and loaded output P. The public processor is an engineering fixture. Its buffer, state and control contracts provide a starting point for AS-15. It covers the chosen SPICE model near bias. Hardware fidelity, nonlinear processing, and the complete A/B-to-D path still require separate evidence. [Issue #14](https://github.com/kazeed/amber-signal/issues/14) · [AS-13 decision record](13-dsp-architecture.md)

## API and ownership

| Operation | Contract |
| --- | --- |
| `prepare(rate, layout, initial_gain)` | Accepts the four exact rates in hertz and mono or stereo. Builds fixed-size solve maps for all three shunts. Success installs the new configuration and resets both channels. Unsupported rate, invalid configuration or factorization failure returns a typed status and leaves the previous configuration and state usable. Prepare off the audio thread. |
| `reset()` | Restores initial gain and zero voltage/charge deviation from the fixed bench equilibrium. This retains the underlying quiescent capacitor voltages. Preparation and explicit reset perform no turn-on simulation. Repreparing at a different rate intentionally discards the old history. A caller that changes rate during a stream must allow for a discontinuity. |
| `process(input, output, events)` | Synchronous planar spans of equally sized double arrays, one plane per prepared channel. All have the input frame count. A corresponding input/output pair may share the same entire range. Reject partial overlaps and any cross-channel overlap, including shared input planes. Correctly shaped zero-frame buffers and an empty event list are a no-op. One frame and arbitrary block lengths use the same path. |
| `NvGainEvent` | Each offset is an index in `[0, frames)` and the list is strictly increasing. Duplicate, descending and out-of-range events are invalid. Apply the event before its frame, in both channels, and keep it for subsequent frames and calls. An actual shunt change receives one backward Euler step with previous stored charge. A repeated setting keeps the existing recurrence. These are isolated shunt settings. Physical EK20149 contact positions and transition behaviour remain open. |
| Status and diagnostics | Before writing output or accepting events, validate shape, aliasing and the entire event list. Rejected calls preserve buffers and the accepted state. A nonfinite input sample contributes zero volts for that channel and increments the input count. If arithmetic produces a nonfinite candidate, output zero and reset that channel's history to bias at the current gain. Count each failed step separately. Both recoveries return `recovered_samples` and processing continues. `input_terminal_voltage(channel)` returns U after the last sample, zero after bias reset, or an empty result for an unavailable channel. |
| Lifetime | Each processor owns its prepared maps and mutable channel histories. The caller owns all buffers and the event storage, whose lifetime must cover the call. Use a single owner at a time for prepare, process, reset and queries. Publish timed controls from any other thread outside this API. Stereo shares gain and maps, with separate charge, history and U diagnostics per channel. |

`NvLinearProcessor` is the public fixed-circuit fixture. Its fixed-size arrays, row-equilibrated elimination, and state lifecycle are implementation building blocks. The API does not expose a generic simulator, file format or SDK type. The library uses the normal C++ floating-point environment. It preserves finite subnormal values subject to that environment and sets no policy to flush charge or silence. Long-tail subnormal cost, crossed-thread handoff, host scheduling, and deliberate fault concealment for a production nonlinear stage belong to later validation. [Public header](../src/include/amber_signal/dsp/nv_linear.hpp) · [AS-13 lifecycle](13-dsp-architecture.md#c20-boundaries-and-state-lifecycle)

## From continuous charge to one audio sample

The AS-09 bench fixes N at +15 V relative to V, sets 25 °C, drives U from generator G through 1 kΩ, and loads P with 100 kΩ. The 18 free variables include twelve circuit nodes and six intrinsic B′/C′ voltages. The capacitor network includes the ten board capacitors and the charge derivatives of the six transistor junctions. EH R31, C14 and C8 carry the S–U feedback. R17 and C17 couple the emitter feedback and T–V load into the same equations. Changing the shunt adds conductance to the T diagonal and leaves internal R19 connected. The isolated T shunts share the AS-09 DC bias because C17 blocks DC. [EX/10 283 p. 2](research/sources.md#neve-ba283) — source PDF p. 2 · [EH10067 p. 1](research/sources.md#neve-31102) — source PDF p. 1 · [AS-09 fixture](09-ngspice-reference.md#electrical-boundary-and-audit) · [AS-11 KCL](11-nonlinear-model-and-solver.md#full-circuit-kcl-and-feedback)

Write the small voltage deviation from the solved DC operating point as $x$. Then $q=Cx$ is incremental nodal charge and

$$
Gx+\dot q=b\,v_G.
$$

$G$ is the assembled conduction derivative, including both feedback paths, and $C$ is the assembled charge derivative. The sole nonzero entry of $b$ is $1/(1\,\mathrm{k}\Omega)$ at U. The transistor charges have cross derivatives, so $C$ need not be symmetric. The committed sparse constants are the AS-13 linearization of the pinned 2N3904 substitute with the audited through-D source map. The model card stays outside the repository. No values are fitted to the AS-10 gain or phase curves. [AS-09 model provenance](09-ngspice-reference.md#simulator-and-model-provenance) · [AS-13 DC and Jacobian](13-dsp-architecture.md#dc-and-jacobian)

Let $r$ be the internal sample rate, which equals the caller's rate in this fixture. A trapezoidal step solves and updates

$$
(G+2rC)x_n=bv_{G,n}+w_{n-1},\qquad
w_n=4rCx_n-w_{n-1},
$$

where $w_n=2r q_n+\dot q_n$ is a history in amperes. It stores the charge and the previous capacitor currents needed to approximate the continuous trajectory. Zero history is consistent with the settled zero-input bias. The C5_B6 row of $C$ is zero and the S row is the negative sum of E5 and the TR5 intrinsic-node rows. The implementation enforces those charge relations in the history and in $r q_n$ to avoid carrying algebraic error from a previous step. These algebraic directions still balance conduction and the source at the new step. Both feedback paths participate in the solve at every sample.

On an actual shunt change, solve $(G_{new}+rC)x_n=bv_{G,n}+r q_{n-1}$ and set $w_n=3r q_n-r q_{n-1}$ for subsequent trapezoidal steps. Backward Euler starts the change with the old stored charge and evaluates only the new circuit conductance over the step. The new history includes its resulting charge derivative. This specifies an ideal timed change for fixture testing. Physical contact bounce, gain smoothing and click audibility are unassessed.

Preparation builds each 18-by-18 solve map with row equilibration and partial-pivot elimination against identity right-hand sides. A processing step uses a fixed matrix-vector multiply, a 44-entry sparse charge multiply and bounded history updates and finite checks. No solve factorization, iterations, allocation, locks, logging, file I/O or blocking synchronization are in that path. Validation is bounded by the channel count and the number of events, which cannot exceed the frame count. Exceptions cannot escape `process`. A test intercepts ordinary C++ allocations on exercised paths. Source inspection and the GCC Release object's undefined-symbol check cover external calls that the allocator hook cannot observe. This establishes bounded work, with callback deadlines and CPU budget still to measure. [Implementation](../src/nv_linear.cpp) · [Processing contract tests](../tests/nv_linear_test.cpp)

## Validation and measured limitations

The transfer test drives a 50 µV peak sine at G and reads loaded P and diagnostic U. It demodulates all three over the final coherent 50 ms window after 200 ms startup, or after 4 s at 20 Hz. The longer low-frequency startup resolves the slow bias settling. An initial 200 ms 20 Hz run exceeded the stepping comparison by up to 0.0165 dB. Extending settling retained the original tolerances. The sweep has 72 configurations, from four rates, three shunts and six frequencies at 20, 100, 1,000, 10,000, 18,000 and 20,000 Hz. Errors are absolute gain in dB and wrapped phase in degrees from the complex ratio between measured and reference transfer. No gain, polarity or time offset is fitted.

- **Matched step.** An independent complex frequency-domain solve evaluates the AS-13 tangent at the bilinear-mapped frequency $r\tan(\pi f/r)/\pi$. P/G and P/U are both tested against it. Across all cases the largest errors were **0.000659 dB** and **0.0000188°**, within the regression tolerances of 0.001 dB and 0.02°. That check isolates implementation error from sample-rate warping.
- **Continuous reference.** The 20, 100, 1,000, 10,000 and 20,000 Hz rows use AS-10 ngspice data. The 18 kHz row compares to the continuous AS-13 tangent. At 1 kHz across rates and shunts, errors vs AS-10 were ≤0.0000067 dB and ≤0.000787° across both transfers. P/G also passed the 0.001 dB and 0.002° gates against the AS-09 50 µV transient at 1 kHz. The corresponding values are reconstructed from the AS-09 AC and transient-minus-AC entries. [AS-10 representative data](../tools/ngspice/ba283-nv/linear-representative.csv) · [AS-09 comparison data](../tools/ngspice/ba283-nv/reference.json)
- **Transitions.** At 48 kHz one short voltage sequence exercises all three shunts with 16 samples and three changes. An independent voltage-form solve compares U and P on every frame within 1 pV. Separate tests check exact block-partition equality through events, unchanged-gain events, same-channel aliasing, gain reset and stereo independence.

| Rate | Max P/G error, sampled 40 Hz–18 kHz (dB / °) | Max P/U error, sampled 40 Hz–18 kHz (dB / °) | Max P/G error, all six tones (dB / °) |
| --- | ---: | ---: | ---: |
| 44.1 kHz | 0.1742 / 8.943 | 0.0382 / 5.710 | 0.7149 / 25.405 |
| 48 kHz | 0.0954 / 5.690 | 0.0208 / 3.686 | 0.2562 / 11.496 |
| 88.2 kHz | 0.0107 / 0.877 | 0.00231 / 0.577 | 0.0175 / 1.266 |
| 96 kHz | 0.00864 / 0.718 | 0.00187 / 0.473 | 0.0139 / 1.027 |

The in-band columns summarize the tested 100, 1,000, 10,000 and 18,000 Hz points over all shunts. Both transfers at all rates pass the provisional AS-05 0.25 dB / 3° limits at 100 Hz, 1 kHz and 10 kHz. The native 44.1 and 48 kHz trials exceed the phase limit at 18 kHz. The two higher rates stay within both limits at the sampled in-band points. The `dsp.nv_transfer` output retains continuous errors at all frequencies, including 20 Hz and 20 kHz outside the proposed comparison band. It gates on the matched-step reference at every point and on the continuous limits at the supported comparison points. Neither sparse-band agreement nor an ideal sampled source establishes a continuous-band, resampled, production or hardware pass. [AS-05 provisional L1 criteria](05-scope-and-acceptance.md#fidelity-criteria-and-procedures)

## Reproduction and handoff

The standalone build and tests need only CMake, Ninja and a C++20 compiler. The processing and electrical regression fixtures are compiled from the checked-in source. Python, ngspice, network access and plugin SDKs are unnecessary for CMake, CTest and execution.

```bash
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
ctest --preset debug -V -R '^dsp.nv_transfer$'
cmake --preset release
cmake --build --preset release
ctest --preset release
```

The three CTest cases are `dsp.sample_rate`, `dsp.nv_linear` and `dsp.nv_transfer`. The latter runs 72 tone cases at two measurement ports, twelve AS-09 sine checks and one 16-frame switch trace. Its same-build report reproduced byte for byte. To regenerate the audited stamps and test data for review, use the existing optional AS-10 Python 3.10/NumPy 2.2.6 environment and stage the same external AS-09 model. The generator verifies the digest, uses the AS-13 bias solve, and reads committed AS-09/AS-10 comparison data. [Optional environment setup](10-linear-characterization.md#reproduction-and-artifacts) · [Generator](../tools/ngspice/ba283-nv/export_linear_dsp.py)

```bash
export OPENBLAS_NUM_THREADS=1
generated="$(mktemp -d)"
"$runs/plot-env/bin/python" -B tools/ngspice/ba283-nv/export_linear_dsp.py \
    --model "$model_path" --out "$generated/data"
cmp "$generated/data/nv_tangent.inc" src/nv_tangent.inc
cmp "$generated/data/nv_reference.inc" tests/nv_reference.inc
```

AS-15 should retain the signed node/branch contracts and fixture boundaries, replace the frozen derivatives with assembled nonlinear conduction and charge, and use the accepted bias and charge state for each bounded iteration. Use AS-14 as a small-signal oracle and retain the independent AS-09 and AS-10 comparisons. Test matched backward Euler and trapezoidal steps, derivative accuracy away from bias, overload/recovery and tiny-signal convergence before selecting internal rate, anti-aliasing, retry ceiling or failure policy. AS-18 measures actual callback cost and latency, including any resampler and both channels. Transformer modelling remains gated by [Issue #37](https://github.com/kazeed/amber-signal/issues/37). [AS-15](https://github.com/kazeed/amber-signal/issues/15) · [AS-18](https://github.com/kazeed/amber-signal/issues/18)
