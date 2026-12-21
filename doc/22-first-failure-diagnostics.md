# AS-22 — Experimental first-failure diagnostics

[Issue #22](https://github.com/kazeed/amber-signal/issues/22) · [Investigation and observed host facts](22-cubase-dop-investigation.md) · [Adapter contract](19-vst3-adapter.md) · [Windows packaging](20-windows-vst3.md)

## Purpose and unchanged behavior

This opt-in adapter facility captures the first processing rejection so the next Cubase DOP test can distinguish lifecycle/mode/buffer/automation rejection from an actual DSP failure. **The original Cubase cause remains unknown.** Successful scanning/loading (reported 71 ms), the Windows build and SDK validation do not establish that Cubase's audio calls satisfy this adapter's gates or that its solver converges for the vocal.

Enable `AMBER_VST3_HOST_DIAGNOSTICS=ON` with `AMBER_BUILD_VST3=ON`. The default plugin remains uninstrumented. The diagnostic build is experimental, adds one read-only parameter and fixed in-memory evidence, and retains the same plugin name and class IDs. Gain/bypass IDs, their automation, the 16-byte version-1 parameter state, all electrical equations, solver policies/tolerances, shunts, calibration and offline-only gate are unchanged. Rejected calls remain rejected. Status-report offsets use a bounded conditional calculation so even the minimum signed negative frame count is rejected/reported without signed underflow; valid-call offsets and rejection semantics are unchanged. Existing whole-block silencing, early returns that leave output untouched, the invalid latch and its ordinary reset behavior are unchanged.

No existing DSP instrumentation is enabled. `AMBER_NV_DIAGNOSTICS=ON` remains prohibited in a plugin: that separate facility can perform I/O/timing. No callback formatting, allocation, logging, file/network/OS calls, locks, waits or debugger traps are added. Controller parameter construction may allocate during initialization, as before. Output queue callbacks are host code; the plugin cannot guarantee the host's allocator implementation. Tests provision queue storage before processing.

## Generic First failure reason parameter

A diagnostic controller exposes **First failure reason**, ID `0x1003`, after the existing gain `0x1000`, bypass `0x1001` and render status `0x1002`. It is read-only and non-automatable, with integer-prefixed labels. The canonical normalized value is `code / 29`; the generic UI converts it through the SDK list parameter. It is not a continuous hardware/audio control and is not serialized into the component's preset state.

| Code | Label / first check that rejected processing |
| --- | --- |
| 0 | None captured |
| 1 | Not configured |
| 2 | Not active |
| 3 | Not processing |
| 4 | Negative frames |
| 5 | Block limit |
| 6 | Sample format |
| 7 | Bus count |
| 8 | Bus storage |
| 9 | Channel count |
| 10 | Channel arrays |
| 11 | Channel plane |
| 12 | Mode mismatch |
| 13 | Unknown mode |
| 14 | Automation queue count |
| 15 | Automation storage |
| 16 | Duplicate parameter queue |
| 17 | Automation point count |
| 18 | Automation point read |
| 19 | Automation offset |
| 20 | Automation value |
| 21 | Nonfinite input |
| 22 | DSP API result, or failed result without an available classified step |
| 23 | DSP model domain |
| 24 | DSP singular |
| 25 | DSP no descent |
| 26 | DSP iteration limit |
| 27 | DSP nonfinite input |
| 28 | Nonfinite output |
| 29 | Output range |

These explicit enum values are the stable adapter protocol; SDK `tresult` encodings are platform-specific. New reasons must not renumber/recycle existing values. A reason identifies the first **adapter rejection**, not proof of host noncompliance. Multiple conditions may be wrong; the existing check/short-circuit order determines the first code. For example, a zero-frame format mismatch is rejected before the mode check.

The reason is frozen at the first transition to invalid and survives ordinary setup, activation/processing resets, state restoration, terminate/reinitialize and subsequent failures. **Only a fresh processor object begins empty.** It may therefore describe an earlier initialization/preview/Auto Apply operation. The existing render-status field still describes current callback state: it can return to offline-so-far after reset while First failure reason deliberately retains an earlier code. Discard any render marked invalid; an old diagnostic reason is not itself a new rejection.

Code 0 means no published record in that instance, when delivered; it is not a proof of numerical/host acceptance. Cubase can omit or ignore output parameter changes after an error, leaving its UI stale. Verify the diagnostic artifact and fresh instance, and inspect the snapshot if UI updates are unavailable. The unavailable usable Bypass control remains a separate AS-22 observation and is not changed here.

## Snapshot schema and lifetime

`Processor::first_failure()` returns null until publication, or always null when diagnostics are disabled. Once non-null, it returns an immutable `FailureSnapshot` version 1 valid until that processor's destruction. A consumer must keep the processor alive while reading; do not retain its pointer across host instance deletion. No clear/reuse operation is provided.

The fixed record contains:

- The first reason, process-call count and observed callback sequence. Sequence numbers order setup/bus/activation/processing observations and process calls; they are not wall-clock timestamps or a full host trace. Resets have a separate count.
- Last requested setup, its SDK return and whether offline preparation ran, with the original `NvStatus`; last accepted setup and its sequence are separate. Check `present`, `preparation_attempted` and `accepted_setup_present` before interpreting default fields. A failed setup does not overwrite the accepted setup.
- Last bus negotiation, activation and processing-state requests/results, with sequence numbers. Mutable context follows SDK lifecycle exclusions. Concurrently allowed UI `setState` does not mutate this context: state-generation/gain/bypass bits come from the existing atomic settings path.
- Setup versus call mode, sample format, actual frame/bus counts, configured and observed channel counts, and bus activation bits. Mode values are the pinned SDK's realtime=0, prefetch=1, offline=2. Float formats are sample32=0 and sample64=1.
- First failure frame **within that block** and channel; `-1` means unavailable/not applicable. Process-call count is not an absolute file-frame position. Buffer direction is 0=input, 1=output, -1=unknown/not applicable.
- Flags: bits 0/1/2/3 initialized/configured/active/processing, bits 4/5 input/output bus pointer present, bit 6 complete audio bus metadata validated. Silence flags require bit 6; their default zero is not proof of nonsilence when metadata was unavailable. Channel counts may be partially known at a channel-count rejection; `-1` is unknown. Zero-frame and early lifecycle/format guards do not inspect unused audio storage for diagnostics.
- Current packed settings: low bits 0–1 shunt index, bit 2 bypass, remaining bits restoration generation. Automation failures retain the offending parameter/point/offset where known (`kNoParamId` / -1 otherwise). No extra host queue reads are added for diagnosis.
- Original `NvProcessResult` on a DSP-reported failure. When a step failed, the first nonconverged channel's existing `NvStepReport` is copied immediately, including status, solves, backtracks, residual and linear-solve metrics. Check `dsp_result_present` / `step_present`. An absent result does not imply that earlier frames in the block never ran DSP.

The DSP result/step copy happens before the next wet→invalid transition resets engine history. The tests reproduce the default burst where the engine's next report becomes converged/0 while the frozen record still contains the original failed step. No additional solve, retry or new tolerance is used to gather evidence.

Publication uses a lock-free uint32 phase: **0 Empty → 1 Writing → 2 Ready**. One strong compare/exchange claims the record; its winner copies fixed trivially-copyable storage and release-stores Ready. Readers acquire Ready before accessing immutable data. Losing writers return immediately; there is no spin, allocation, mutable-data seqlock or overwrite. Ordinary resets never change this storage. Do not inspect a partially written record at phase 1. This publication guarantee does not make concurrent host lifecycle violations safe for the underlying DSP; lifecycle exclusion still follows the SDK contract.

## Local reproduction and tests

Stage the unchanged official AS-19 SDK first. Example with CMake 3.31.6 already installed outside the checkout:

```sh
/tmp/amber-as19-tools/bin/cmake --preset release -B /tmp/amber-as22-diagnostics \
    -DAMBER_BUILD_VST3=ON -DAMBER_VST3_SDK_ROOT=/tmp/amber-as19-vst3sdk \
    -DAMBER_VST3_HOST_DIAGNOSTICS=ON
/tmp/amber-as19-tools/bin/cmake --build /tmp/amber-as22-diagnostics -j 6
ctest --test-dir /tmp/amber-as22-diagnostics --output-on-failure --no-tests=error
```

Set the diagnostic option OFF to validate the standard plugin. Each SDK test configuration compiles an opposite-profile adapter/test peer against the **same** DSP/SDK. There are now 11 CTests: the seven existing DSP tests, main adapter suite, peer suite, behavioral parity and the official validator for the selected plugin profile. A default plugin build with testing enabled may compile the diagnostic test peer; that does not enable diagnostics in the produced plugin. SDK-free builds remain seven tests and acquire no SDK dependency.

Both adapter suites execute the same calls, including errors, resets, state restoration, real overload failure, mono/stereo and float32/64. Each processing call observes ordinary C++ allocations and, on Linux, statically linked C allocation calls. The parity CTest compares temporary binary transcripts byte-for-byte: output sample bit patterns, SDK returns, old render status, silence flags and serialized parameter state across the complete scripted suite. The test executable writes these files only after returning from callbacks; no plugin logging/export facility is added. Successful transcripts are removed; failures retain them in the build directory. A checksum is printed only as a concise log identifier. Additional float buffers are mixed explicitly. Diagnostic parameter/snapshot differences are intentionally excluded. This is a deterministic implementation comparison, not a cryptographic guarantee, cross-platform waveform tolerance or evidence of complete host coverage.

First-failure tests cover zero-frame mode rejection, lifecycle/unsupported format/rate, null/mismatched buffers, automation and nonfinite input, first-wins retention across ordinary resets/restoration and later failures, fresh instance emptiness, generic enumeration/values, missing/refusing host output queues, immediate actual step capture and unchanged post-failure engine resets. A concurrent multi-writer/acquire-reader test checks coherent one-shot publication. The actual solver-failure index can differ across platforms; the snapshot is compared with the failing step just executed rather than imposing a new hardcoded electrical tolerance.

## Windows diagnostic artifact and PDB

The existing Windows workflow now has independent **standard** and **diagnostic** x64 Release variants, with unchanged SDK pins, MSVC selection, full CTests, PE checks and staged-bundle validator. No check is bypassed. The diagnostic variant passes `-HostDiagnostics` to the existing script. Its artifact name is:

`amber-signal-nv-offline-experimental-diagnostic-windows-x64-<built-commit>-<attempt>`

It includes the complete same-named `.vst3`, both MIT notices, existing evidence/checksums, `build-info.json` with `experimental_host_diagnostics: true`, `DIAGNOSTICS.md` and `symbols/Amber Signal NV Offline.pdb`. The PDB is outside the installable bundle. Adapter compilation adds `/Zi /Zo`; module linking uses `/DEBUG:FULL`. CMake generates the actual program-PDB path in `src/vst3/diagnostic-symbols-Release.txt`; packaging requires that file/PDB rather than guessing its location. The standard artifact name and plugin identity remain unchanged.

Manual Windows reproduction, with the already documented toolchain and fresh output directories:

```powershell
./tools/windows/build-vst3.ps1 `
    -SdkRoot "$env:TEMP/amber-as22/vst3sdk" `
    -BuildDir "$env:TEMP/amber-as22/diagnostic-build" `
    -PackageDir "$env:TEMP/amber-as22/diagnostic-package" `
    -EvidenceDir "$env:TEMP/amber-as22/diagnostic-evidence" `
    -HostDiagnostics
```

Windows build/PDB/artifact results for this change are **pending CI review**. No Actions polling, target installation or Cubase rerun is performed by this session. Use the reviewed run's built commit (which may be a synthetic PR merge), not an assumed branch head, when matching sources and symbols.

To inspect when Cubase drops failed-call parameter updates:

1. Download the matching reviewed diagnostic bundle, PDB and evidence; retain the exact build/source commit. Install manually as in AS-20. Keep only one standard/diagnostic bundle with these IDs in host search paths. Restart/rescan as needed and create a fresh DOP instance. Verify First failure reason is present; absent parameter is not a new DSP diagnosis.
2. In Visual Studio's native debugger, attach to the actual Cubase process in a disposable project. In Modules, load the matching program PDB for the plugin. Point source lookup at the exact recorded build revision. Avoid modifying live data or evaluating setters/reset functions.
3. Set an **external debugger** source breakpoint in `Processor::reject`, then step past `first_failure_.publish(record)`. Inspect `this->first_failure_` using the PDB's native type/atomic visualizers: phase must be 2, then expand `record_`. Alternatively retain `this` from a process breakpoint and inspect the live object's published member after processing. Do not use the pointer after the host destroys that instance. Member storage, not optimized-away local variables, is the evidence. `first_failure()` is a read-only accessor for programmatic consumers, with the same acquire/lifetime requirement.
4. Capture reason, setup attempts/results, accepted setup, transition sequences, flags, call modes, frame/channel and present DSP details before changing anything. Debugger output/dumps are external operations, not logging performed in the callback. Pausing the host changes timing and supplies no performance/real-time evidence. No plugin `DebugBreak` or callback export/file writer exists.

For the first Cubase rerun disable Auto Apply before adding a fresh diagnostic instance, record exact Cubase/Windows builds, project/source rate, event channels and selected interval, and inspect any reason appearing before manual Apply. Apply once to the original reproduction. Stop at the first captured cause. A code 12 indicates a rejected setup/call mode combination to inspect; 1–3 require setup/lifecycle context; 23–26 identify a DSP step failure with the frozen report. None authorizes a speculative acceptance, calibration or numerical change. The missing usable Bypass control remains outside this patch.

## Executed verification and limits

Local environment: Ubuntu 22.04 WSL2 x86-64, GCC 11.4.0, Clang/LLVM 14, Ninja 1.10.1, system CMake/CTest 3.22.1 and SDK-build CMake 3.31.6, pinned staged AS-19 SDK. Executed results:

- Diagnostic Release SDK configuration: **11/11 passed**, official Linux validator **47/47**.
- Standard Release SDK configuration: fresh network-isolated configure/build/test **11/11 passed**, validator **47/47**.
- SDK-free fresh Release configure/build/test in network isolation: **7/7 passed**.
- Clang Debug ASan/UBSan, leak detection, SDK diagnostic profile and its peer in network isolation: **11/11 passed**, no sanitizer failures. After the final test-transcript/lifecycle additions, the four SDK tests were rebuilt and rerun: **4/4 passed**.
- Configured LLVM 14 clang-tidy including adapter headers: passed, no enabled project diagnostics. Upstream/disabled-check warnings remain filtered under the existing policy.
- Workflow YAML/matrix and PowerShell script/inline workflow parsing: passed locally. This is not a substitute for Windows execution.
- Standalone Clang 14 ThreadSanitizer publication probe compiled but could not start on this WSL environment: exit 66, `FATAL: ThreadSanitizer: unexpected memory mapping`. No TSan pass or race-detector coverage is claimed. The concurrent publication assertions pass normally and under ASan/UBSan; TSan execution on a compatible environment remains a limitation.

CTest prints the same-build transcript checksum as a concise log identifier; byte-for-byte transcript comparison is authoritative. The checksum is not a permanent release signature. Final LLVM 14 formatting, document/workflow checks and `git diff --check` passed; final test counts/checksum are recorded in the PR handoff. No DSP/transformer source or AS-37 research is changed. The actual first Cubase cause and diagnostic UI delivery still require the bounded owner-run host test. Issue #22 remains open.


Sanitizer reproduction used the same staged SDK and flags as the existing repository sanitizer convention:

```sh
/tmp/amber-as19-tools/bin/cmake --preset debug -B /tmp/amber-as22-sanitized \
    -DCMAKE_C_COMPILER=clang-14 -DCMAKE_CXX_COMPILER=clang++-14 \
    -DAMBER_BUILD_VST3=ON -DAMBER_VST3_SDK_ROOT=/tmp/amber-as19-vst3sdk \
    -DAMBER_VST3_HOST_DIAGNOSTICS=ON \
    -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -fno-pie" \
    -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined -no-pie"
/tmp/amber-as19-tools/bin/cmake --build /tmp/amber-as22-sanitized -j 6
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=print_stacktrace=1 \
    ctest --test-dir /tmp/amber-as22-sanitized --output-on-failure --no-tests=error
clang-format-14 --dry-run --Werror src/vst3/*.hpp src/vst3/*.cpp tests/vst3_adapter_test.cpp
clang-tidy-14 -p /tmp/amber-as22-diagnostics --header-filter='(^|/)src/vst3/' \
    src/vst3/adapter.cpp src/vst3/factory.cpp tests/vst3_adapter_test.cpp
```

The standard, SDK-free and initial sanitizer configure/build/test sequences ran inside `unshare --user --map-root-user --net sh -eu -c '…'`. The final four-test sanitizer rerun used `ctest -R '^vst3\.'` after rebuilding the changed tests; it exercised both adapter profiles, raw transcript parity and the official validator. No production DSP source changed between these checks.
