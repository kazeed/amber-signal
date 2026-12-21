# AS-19 Part 1 — Experimental offline NV VST3

[Issue #19](https://github.com/kazeed/amber-signal/issues/19) · [Circuit boundary](CIRCUIT-MODEL.md) · [AS-15 processor](15-nonlinear-amplifier.md) · [AS-18 timing](18-performance-baseline.md) · [Dependency policy](07-dependencies.md)

## Result and boundary

`Amber Signal NV Offline` is a minimal native Steinberg VST3 adapter for the existing isolated BA283/AV NV research processor. It uses the host's generic parameter UI and is registered as `Fx|OnlyOfflineProcess`. This category is a host discovery hint; explicit mode checks in the callback enforce the offline gate independently. Compilation and SDK validation do **not** establish Cubase Direct Offline Processing compatibility.

This task starts at merged `main` `7706e3d` and excludes PR #46. The DSP equations, components, default weighted Newton search, dense linear solve, tolerances, fixed integration grid and failure/restart policy are unchanged. The adapter uses default `NvSolverOptions`: native-rate trapezoidal, with no oversampling. TF10015, BA284 and the full 31102 path remain outside the experiment. No custom editor, audio device access, install rule or CI workflow is added.

The electrical source remains the AS-09 substitute-transistor fixture described in [AS-15](15-nonlinear-amplifier.md#circuit-and-equations). Open, 330 Ω and 120 Ω mean external **T–V shunts**, with board R19 retained. These are three supported local electrical configurations, not a reconstruction of continuous or complete 31102 sensitivity positions. Historical evidence: EX/10 283, source PDF p. 2, NV TR4–TR6; EH10067, source PDF p. 1, BA283/AV S/T/U wiring. See the [source catalogue](research/sources.md#neve-31102) and [AS-04 boundary](04-component-model.md).

## SDK identity, enabled closure and licensing

Source: [official Steinberg VST3 SDK](https://github.com/steinbergmedia/vst3sdk). Version **3.8.1**, tag `v3.8.1_build_84`. The opt-in CMake configuration requires these exact clean Git commits, checks their tracked changes, and never obtains dependencies itself:

| Repository path | Immutable commit | Source |
| --- | --- | --- |
| SDK root | `3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96` | [vst3sdk](https://github.com/steinbergmedia/vst3sdk/tree/3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96) |
| `base` | `fcf9da0bd27a16f7f03773a3a39822f28f5c8477` | [vst3_base](https://github.com/steinbergmedia/vst3_base/tree/fcf9da0bd27a16f7f03773a3a39822f28f5c8477) |
| `cmake` | `054c9143cbb8d47fc4694e473f2ee3b4d951a8f5` | [vst3_cmake](https://github.com/steinbergmedia/vst3_cmake/tree/054c9143cbb8d47fc4694e473f2ee3b4d951a8f5) |
| `pluginterfaces` | `4f547e8e102b47de4a8b8aaf343c73b700786372` | [vst3_pluginterfaces](https://github.com/steinbergmedia/vst3_pluginterfaces/tree/4f547e8e102b47de4a8b8aaf343c73b700786372) |
| `public.sdk` | `586dc5e6c8012c3e4b01c79389375cbe96bdb1da` | [vst3_public_sdk](https://github.com/steinbergmedia/vst3_public_sdk/tree/586dc5e6c8012c3e4b01c79389375cbe96bdb1da) |

Only those submodules are staged. SDK documentation, tutorials and VSTGUI submodules are unused. VSTGUI, plugin examples, hosting examples, automatic plugin links and automatic post-build validation are disabled. The SDK's validator and module metadata utility remain available; CTest runs the validator explicitly. Inspection of the enabled CMake/helper sources found no download rules. Core SDK static libraries, SDK entry/factory helpers and module metadata generation use this pinned closure. No SDK code enters the portable DSP target.

The five `LICENSE.txt` files are identical MIT notices, copyright 2026 Steinberg Media Technologies GmbH, SHA-256 `e86d79e19e4a33ebc442d2e0d083887dfc75a2a8de9fe17eeddedb84810ad74e`. CMake copies that complete notice into the bundle's `Contents/Resources/LICENSE.txt`. Preserve it in any binary package alongside Amber Signal's own MIT license, audit target runtime dependencies, and review [Steinberg's separate trademark guidance](https://www.steinberg.net/developers/vstsdk/) before distribution. The SDK's optional Windows package icon is an upstream asset and must be reviewed in AS-20; this Linux build packages no icon. Historical scans and the external transistor model retain their separate rights limitations. Git commit checks establish source identity, not publisher signature verification; no upstream signed artifact was used.

## Architecture and persistent identities

The portable `amber_signal_dsp` target remains SDK-free. `src/vst3/adapter.*` builds as `amber_signal_vst3_adapter`, linked only by the optional VST3 module and SDK-bound tests. `factory.cpp` registers a separate processor and controller; no custom view is created. SDK reference-counted containers own buses and parameter objects. The processor stores its engine and workspaces inline and borrows host buffers/queues only during a call.

| Identity | Value / meaning |
| --- | --- |
| Processor FUID | `3D0C2719C52740DCA67B157F2F858B91` |
| Controller FUID | `5D1B75CFDC894340B49EDCD10295EA28` |
| `0x1000` | NV T–V shunt: open / 330 Ω / 120 Ω; automatable list |
| `0x1001` | Bypass; automatable, SDK bypass flag |
| `0x1002` | Render status; read-only list, output parameter changes |

The gain list follows the pinned SDK `StringListParameter`/`FromNormalized` contract: canonical values 0, 0.5 and 1 map to indices 0, 1 and 2; bin boundaries are 1/3 and 2/3. Bypass switches at 0.5. Gain and bypass are step events applied **before** the sample at their offset. There is no interpolation of electrical shunt values. Both channels receive the same parameter choice but retain independent circuit history. Mono→mono and stereo→stereo are supported; mixed layouts and sidechains are rejected. Float32 and Float64 host buffers are converted through the same double-precision engine. Corresponding in-place buffers are supported; arbitrary partial/cross-plane overlap is outside the buffer contract.

Input parameter queues are preflighted before audio/history changes: finite normalized values in [0,1], strictly increasing unique offsets per recognized parameter, at most one queue per recognized parameter, no more points than frames (one at offset zero for a zero-frame flush), and at most 64 total queues. Unknown IDs are ignored. Invalid recognized automation invalidates the render. Zero-frame parameter flushes require no audio buses. Buses and format are checked for nonzero audio calls; malformed host buffer pointers/counts return `kInvalidArgument`, with invalid status when an output queue is supplied. Memory beyond a malformed buffer contract cannot safely be cleared.

State is exactly four little-endian uint32 fields: magic `0x41534E56`, version 1, gain index 0–2, bypass 0–1. Truncated, unknown-version and invalid-value states fail without changing settings. State restores parameters, not capacitor/transistor history, solver policy, sample rate or failure status. A restored state starts the next render at bias. `getState` takes one atomic snapshot. A lock-free uint32 holds parameters and a restoration generation; the audio thread uses one bounded compare/exchange when committing automation. A concurrent restore wins over that block's parameter commit and is applied at the next block boundary. Controller state restoration uses the same parser. Host lifecycle calls follow the SDK's thread/exclusion rules.

## Host sample and voltage calibration

This fixed calibration is an **adapter engineering assumption**, not measured Neve hardware or dBu alignment:

- Source drive at G relative to V: `G_volts[n] = host_input[n] * 0.5 V`.
- Loaded P deviation from the solved DC operating point: `host_output[n] = P_volts[n] / 10 V`.
- Thus a host sine of peak 1 drives G at 0.5 V peak; a host sample 0.0002 drives 100 µV. An electrical P deviation of +6 V becomes +0.6 host sample.

G is the ideal fixture source **before** the existing 1 kΩ source resistance; it is not board terminal U. The existing loaded P boundary and circuit bias are unchanged. Bus names display the two scales. No dB/dBu control, input/output trim, clipping, limiter or hidden gain compensation is added. Relative to the electrical P/G transfer the wet host path includes a factor of 0.05 (about −26.02 dB); the resulting level depends on the selected shunt and waveform. Bypass and unsupported ordinary modes are unity host-domain dry paths. Switching wet/bypass can therefore cause a level step. Samples outside ±1 are accepted when finite; they are not silently clipped or guaranteed to converge.

## Supported modes and reset behavior

The primary contract is the pinned [ProcessModes definition and switching rules](https://github.com/steinbergmedia/vst3_pluginterfaces/blob/4f547e8e102b47de4a8b8aaf343c73b700786372/vst/ivstaudioprocessor.h#L124), also described in the [official interface documentation](https://steinbergmedia.github.io/vst3_doc/vstinterfaces/namespaceSteinberg_1_1Vst.html). Realtime/prefetch switching may occur in `process()`; crossing the offline boundary requires `setupProcessing()` while inactive. `IoMode::kOfflineProcessing`, transport state, CPU spare time and factory category alone do not authorize a solve.

| Setup / process mode | Behavior |
| --- | --- |
| Both `kOffline` | Native NV processing if not bypassed/invalid, only at 44.1, 48, 88.2 or 96 kHz |
| `kRealtime` or `kPrefetch` setup, either ordinary process mode | Unity dry; no nonlinear solve or electrical history advancement; finite positive sample rates accepted |
| One offline mode, other mode ordinary | Contract mismatch: silence, failure return, latched invalid status; no nonlinear solve |
| Unknown mode | Reject setup, or invalidate the process call |
| Bypassed valid call | Unity dry, while still applying parameter events; failure latch cannot be hidden by bypass |

A successful new setup, activation/deactivation, `setProcessing` lifecycle reset, or parameter state restore clears failure and resets the circuit to bias. Entering wet after bypass also resets to bias, with the current shunt applied at the first wet sample. Dry calls do not advance charge. Proper offline→ordinary→offline transitions reprepare/reset and produce the same initial offline output as a fresh instance, regardless of dry duration. State restore triggers its reset at the next block boundary. There is no implicit seek detection from transport context; the host must provide the lifecycle reset for an independent render. Pause/resume behavior in Cubase needs testing.

The adapter reports zero added latency, because it does no lookahead or resampling; this does not remove the circuit's phase response. It conservatively reports `kInfiniteTail`, because this session establishes no finite threshold for charge settling. The host must bound offline duration/tail explicitly; test Cubase's handling in AS-22. Input silence flags substitute zero drive but do not skip a wet solver step or discard an existing tail. Host denormal arithmetic is preserved. No scoped FTZ/DAZ change or tiny-signal clamp is introduced.

## Failure visibility and handling

Every single-frame engine result is checked, including failed steps and nonfinite-input counts. Default solver failures retain the DSP's existing hold/restart policy internally; the adapter rejects their output. On solver failure, nonfinite audio, invalid recognized automation or mode mismatch, it silences **the entire current output block on both channels**, latches invalid, and silences subsequent calls until an explicit lifecycle/state reset. No expensive retries or production recovery changes are introduced. A successfully emitted earlier block cannot be retracted. **Discard the entire offline render if any block becomes invalid.** This is an experiment containment rule, not production failure recovery.

The bounded API check found that [IAudioProcessor::process](https://github.com/steinbergmedia/vst3_pluginterfaces/blob/4f547e8e102b47de4a8b8aaf343c73b700786372/vst/ivstaudioprocessor.h#L347) returns `tresult`; it specifies no transactional render cancellation/discard guarantee. The adapter returns `kResultFalse` for invalid processing and `kInvalidArgument` for malformed audio contracts. These are host-visible failure signals, **not proof that Cubase will abort, warn, discard or avoid committing audio**. No further host-failure API investigation was undertaken.

The safe additional mechanism is the read-only render-status parameter, published through `ProcessData::outputParameterChanges`, with normalized values:

| Value | Meaning |
| --- | --- |
| 0 | Dry / unsupported ordinary mode |
| 0.5 | Offline, no failure observed so far; includes valid bypass |
| 1 | INVALID: discard the entire render; latched until reset |

The host must supply/consume output parameter changes and display/update the generic controller parameter for this indicator to appear. A null/refusing host output queue cannot receive status; the callback does not allocate a replacement, send a UI message, log, lock or perform I/O. Host queue callbacks are borrowed host code and must provision their own storage; the plugin cannot guarantee the host's allocator behavior. The tests provision fixed-capacity SDK queues before the callback and verify status delivery and zero allocations on the exercised path. No success status asserts circuit fidelity or future convergence. AS-22 must verify actual visibility and failure handling before anyone relies on offline output in Cubase.

## Reproduction

All paths below are outside source/build directories. Provision the SDK once with network access; the subsequent configure, build and test need no network. Use a new destination for initial acquisition and retain it for offline builds:

```sh
export AS19_SDK=/tmp/amber-as19-vst3sdk
git clone --branch v3.8.1_build_84 --depth 1 \
    https://github.com/steinbergmedia/vst3sdk.git "$AS19_SDK"
git -C "$AS19_SDK" checkout --detach 3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96
git -C "$AS19_SDK" submodule update --init --depth 1 base cmake pluginterfaces public.sdk
git -C "$AS19_SDK" submodule status
```

The SDK needs **CMake ≥3.25**. The ordinary DSP path still needs only the repository's CMake ≥3.22. This WSL session staged CMake 3.31.6 in an external Python venv (`python3 -m venv /tmp/amber-as19-tools`, then `/tmp/amber-as19-tools/bin/pip install cmake==3.31.6`). This is a local build tool, not a runtime dependency or CMake download rule. Set `AS19_CMAKE` to an already installed suitable CMake:

```sh
export AS19_CMAKE=/tmp/amber-as19-tools/bin/cmake
"$AS19_CMAKE" --preset release -B /tmp/amber-as19-release \
    -DAMBER_BUILD_VST3=ON -DAMBER_VST3_SDK_ROOT="$AS19_SDK"
"$AS19_CMAKE" --build /tmp/amber-as19-release -j 6
ctest --test-dir /tmp/amber-as19-release --output-on-failure --no-tests=error
```

The Linux bundle is `/tmp/amber-as19-release/VST3/Release/Amber Signal NV Offline.vst3`. There is no automatic link into a plugin search path. To verify the original dependency-free path using the system CMake:

```sh
cmake --preset debug -B /tmp/amber-as19-portable
cmake --build /tmp/amber-as19-portable -j 6
ctest --test-dir /tmp/amber-as19-portable --output-on-failure --no-tests=error
```

`AMBER_NV_DIAGNOSTICS=ON` is rejected with the plugin enabled: the optional DSP evidence instrumentation can perform I/O/timing and must not enter this callback. An unstaged/wrong/modified SDK is rejected. SDK acquisition and generated source/build artifacts are not committed. AS-19 added no CI workflow. [AS-20](20-windows-vst3.md) now supplies Windows SDK provisioning, validation and artifact automation alongside the unchanged DSP-only workflow; its Windows results require independent CI review.

## Executed local verification

Environment: primary checkout on Ubuntu 22.04 WSL2 x86-64, kernel `6.18.58.1-microsoft-standard-WSL2`, GCC 11.4.0, Clang 14.0.0, Ninja 1.10.1; system CMake/CTest 3.22.1 and SDK-build CMake 3.31.6. All final checks below were executed on 2026-12-21:

| Configuration / check | Actual result |
| --- | --- |
| GCC 11 Release, opt-in SDK build | Build succeeded; **9/9 CTests passed** (all seven existing tests, adapter contracts, SDK validator) |
| GCC 11 Debug, SDK disabled, CMake 3.22.1 | Fresh configure/build/test in `unshare --user --map-root-user --net`: **7/7 passed** |
| Clang 14 Debug, SDK enabled, ASan/UBSan | Fresh configure/build/test in the same network isolation: **9/9 passed**, leak detection enabled, no sanitizer failures |
| Steinberg validator inside each SDK CTest run | **47 tests passed, 0 failed** per run; generic SDK checks use ordinary dry processing and do not certify offline NV or Cubase |
| LLVM 14 formatting / configured clang-tidy | Passed for all new project translation units and adapter headers; no enabled project diagnostics |
| Negative CMake checks | Missing SDK, plugin plus diagnostics, and plugin with CMake 3.22 each failed with the intended diagnostic |

Project-owned C++ compiled with the existing strict warnings as errors. Upstream SDK code emitted GCC format warnings and Clang pragma-pack warnings; these are isolated from the project's warning policy and were not patched. Clang-tidy reported only filtered upstream/disabled-check warnings. The portable DSP implementation and electrical/performance test tolerances have no changes.

The focused adapter test covers processor/controller creation and termination, factory/controller IDs, all parameter metadata, normalization over 301 points, all six gain/bypass state combinations, malformed/truncated/versioned state, mono/stereo at all four rates, exact comparison with separately rendered G/P voltage fixtures, gain offsets 0/17/79, deterministic resets and restores, stereo drive in both directions, mode mismatches, realtime/prefetch switching, offline re-entry, bypass offsets 0/31/100, zero-frame parameter flush, Float32 silence/in-place processing, nonfinite input, invalid automation, and the actual default-policy 48 kHz overload failure. After ordinary-mode setup it snapshots the entire trivially copyable nonlinear engine's object storage and verifies that repeated realtime/prefetch calls do not modify any charge/history/diagnostic bytes. Offline re-entry is compared with a fresh bias-initialized render.

All exercised `process()` calls run under allocation observation, including the first wet call, parameter changes, dry calls, failure, output-status publication and reset-following calls. Tests intercept ordinary C++ `new`/`new[]`; Linux linker wrapping also observes `malloc`, `calloc`, `realloc` and `aligned_alloc` from statically linked code. **Zero callback allocations were observed.** This does not instrument arbitrary code in a real host or prove host queue implementations allocate nothing. The callback's own buffers, automation cursors and engine workspace are fixed-size; source review found no allocator, synchronization, logging, filesystem or network operation in that path. Solver work retains its existing hard iteration/backtrack caps.

Sanitizer reproduction (SDK already staged):

```sh
unshare --user --map-root-user --net sh -eu -c '
    /tmp/amber-as19-tools/bin/cmake --preset debug -B /tmp/amber-as19-sanitized \
        -DCMAKE_C_COMPILER=clang-14 -DCMAKE_CXX_COMPILER=clang++-14 \
        -DAMBER_BUILD_VST3=ON -DAMBER_VST3_SDK_ROOT=/tmp/amber-as19-vst3sdk \
        -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -fno-pie" \
        -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined -no-pie"
    /tmp/amber-as19-tools/bin/cmake --build /tmp/amber-as19-sanitized -j 6
    ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=print_stacktrace=1 \
        ctest --test-dir /tmp/amber-as19-sanitized --output-on-failure --no-tests=error
'
clang-format-14 --dry-run --Werror src/vst3/adapter.hpp src/vst3/adapter.cpp \
    src/vst3/factory.cpp tests/vst3_adapter_test.cpp
clang-tidy-14 -p /tmp/amber-as19-release --header-filter='(^|/)src/vst3/' \
    src/vst3/adapter.cpp src/vst3/factory.cpp tests/vst3_adapter_test.cpp
```

The portable network-isolated run used the three ordinary DSP commands above inside the same `unshare` wrapper. No target-Windows build, installation, Cubase run or GitHub Actions polling was performed. No local verification failures remain.

## AS-20 / AS-22 verification still required

[AS-20](https://github.com/kazeed/amber-signal/issues/20) must pin a supported Windows x64/MSVC toolchain and Windows SDK; reproduce the staged SDK closure and dependency notices; build/package the `.vst3` with runtime dependencies, version metadata and reviewed icon/asset rights; run the Windows Steinberg validator plus adapter tests; and preserve artifact provenance and validation logs. Check strict warnings, floating-point options, CRT choices and exported entry/factory symbols. Verify installation/discovery locations and removal on Windows 11 as a separate task. No Windows build or installation was performed here.

[AS-22](https://github.com/kazeed/amber-signal/issues/22) must record exact Windows 11, Cubase 15 Pro, plugin SHA, sample rate and offline settings, then verify:

1. Whether `OnlyOfflineProcess` is discovered in Direct Offline Processing, preview and export, and which **actual setup and per-call modes** each path requests. Dry preview may be the expected result. A menu labelled offline does not establish `kOffline` calls.
2. Whether non-success process returns stop/warn/discard a render; whether the generic UI receives/displays the latched status; whether earlier blocks or muted failure blocks are committed anyway. Preserve a forced/reproducible failing fixture and reject the entire output on invalid status. If status cannot be observed reliably, record that blocker before treating offline renders as usable.
3. Proper inactive setup when crossing offline boundaries; repeated offline renders and offline→realtime/prefetch→offline resets; independent jobs, pause/resume, seek, cancel/retry and state restoration. Verify behavior when the host reuses an instance.
4. Mono/stereo isolation, both float formats if available, in-place buffers, variable/zero blocks, silence flags, output tails, conservative infinite-tail behavior, zero added latency, gain/bypass sample offsets and automation persistence.
5. Project/preset save/reopen, stable IDs and generic labels, all four supported offline rates, rejection of unsupported offline rates, and the explicit G/P voltage calibration. Check level steps, extreme finite/nonfinite inputs where test tooling permits, and audible artifacts without silently clipping output.
6. Offline cost, UI responsiveness and instance load on the target machine. Ordinary live/prefetch calls must remain dry and must not run NV. This milestone supplies no live-readiness, alias-compliance, full-path fidelity or production recovery approval. Revalidate after AS-17 or production AS-18 changes.

Issue #19 stays open for owner review and remaining target-platform acceptance; the Part 1 PR uses `Refs #19` and is not merged automatically.
