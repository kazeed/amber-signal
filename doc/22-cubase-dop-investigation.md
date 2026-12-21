# AS-22 — First Cubase DOP silent-render investigation

[Issue #22](https://github.com/kazeed/amber-signal/issues/22) · [AS-19 adapter](19-vst3-adapter.md) · [AS-20 PR #49](https://github.com/kazeed/amber-signal/pull/49)

## Finding and scope gate

**The first Cubase failure cause is not yet known.** The current adapter collapses mode, lifecycle, buffer, automation, nonfinite-audio and solver failures into the same INVALID status. Several distinct paths reproduce silence locally. The UI indication does not establish that the nonlinear solver failed, or that its indication belongs to the latest Auto Apply operation.

This report proposes the minimum diagnostic patch and tests before any behavior change. It does not implement instrumentation, relax fail-closed handling, change lifecycle/mode acceptance, alter DSP equations/tolerances/shunts/calibration, or change bypass UI. The investigation branch starts from merged AS-19 `200ea29`, separately from open AS-20 PR #49. `git diff e4d7cb5 -- src/vst3/adapter.cpp src/vst3/adapter.hpp src/nv_nonlinear.cpp` is empty: these inspected files match the reported Windows artifact head.

## Host evidence and missing data

The owner reports:

| Item | Observed/reported value |
| --- | --- |
| PR head | `e4d7cb5b8402e8958bff3adea4956bcdd98ebc0214dd9d3c36ac56e98208d92e` |
| Actual synthetic build commit | `b6df128102cb8f8930310124347fe6f517e76ff71da8dc2233b717cb6c9bc51c` |
| Windows CI run / artifact | [50847255828](https://github.com/kazeed/amber-signal/actions/runs/50847255828) / `17458325701` |
| Windows verification | 9/9 CTests; official validator 47/47, including the staged bundle |
| Host | Cubase 15 Pro on Windows 11; exact maintenance/build version not recorded |
| Discovery | Plugin appears in Direct Offline Processing; generic controls and all three shunts are displayed |
| Audio result | Vocal event appears silent after processing with Open, 330 Ω and 120 Ω |
| Status | Screenshot described by the owner shows an invalid-render indication; Auto Apply enabled |
| Bypass | No usable Bypass control in the generic DOP interface, despite exported SDK bypass parameter |

Project rate, source-file rate, actual event channel count, negotiated plugin layout, float format, callback sequence, first INVALID timing and instance/reset reuse remain unknown. A stereo output indication does not establish the recording's layout. No screenshot/audio was supplied to this session, no Cubase execution was performed here, and the reported CI was not polled. Treat these as owner observations rather than measurements made by the agent.

## Actual adapter failure paths

References below describe the unchanged [processor/controller](../src/vst3/adapter.cpp), [adapter state](../src/vst3/adapter.hpp) and [NV processing result](../src/nv_nonlinear.cpp).

| Stage | Actual behavior and diagnostic implication |
| --- | --- |
| `setupProcessing` | Rejects uninitialized/active calls, nonpositive maximum block size, unsupported float format/mode and invalid rate. These early rejections do not clear a prior configuration. After initial validation it clears `configured_`; offline `prepare` failure then returns false without retaining its `NvStatus`. Supported public offline rates are 44.1/48/88.2/96 kHz. A failed setup is not itself an `invalid_` latch; a subsequent process call can latch an outer-guard error. Record attempted and accepted setups separately. |
| Bus negotiation | Accepts matching mono or stereo only, while inactive. Every accepted `setBusArrangements`, including an identical arrangement, sets `configured_=false`. A call after setup would require another setup before activation. Its occurrence in Cubase is unknown. |
| Activation/processing | `setActive(true)` fails if unconfigured. Every accepted `setActive` clears `processing_` and resets the engine/latch, even a repeated activation. `setProcessing(true)` requires active; accepted processing-state calls reset the engine/latch. Callback order must be captured before interpreting these assumptions as either adapter or host defects. |
| Outer `process` guard | Requires configured, active and processing; rejects negative/oversized frames, setup/call float mismatch, and nonzero-audio bus/pointer/channel mismatches. Returns `kInvalidArgument` and publishes INVALID before DSP. It does **not** fill output buffers on this early return; host-provided zero contents can look silent. Do not equate every error path with explicit block clearing. |
| Mode gate | Requires both accepted setup mode and per-call mode to be `kOffline` for a solve. A mismatched offline boundary or unknown mode latches invalid in `process_audio`. Matched realtime/prefetch returns unity dry without advancing the engine. A DOP label or `IoMode` is not a recorded `ProcessData` mode. |
| Zero-frame calls | Outer lifecycle/format guards and the mode/automation gates run even at zero frames. A mismatched zero-frame flush can latch invalid before the first audio sample. Successful gain updates do not clear it. Existing tests cover a zero-frame flush only while configured/active/processing, with matching mode/format. |
| Buffer storage | After valid outer shape, missing channel-pointer arrays or individual planes return `kInvalidArgument` and INVALID without clearing output. A nonzero mono/stereo mismatch is rejected earlier. Bus activation is inherited from the SDK; this adapter's buffer checks do not branch on bus active state. |
| Silence flags | A flagged input channel substitutes zero drive without reading that channel's samples. At bias this can produce exact zero output with **successful** offline status. Silence flags alone do not set `invalid_`. With stored charge they need not mean zero output. |
| Automation | Invalid queue count/storage, duplicate recognized queue, excessive points, failed point reads, non-increasing/out-of-range offsets, nonfinite/out-of-range values are collapsed to one boolean failure. Unknown IDs are ignored, subject to the total queue-count cap. Preflight runs before mode checking. The parser needs a reason/detail result for diagnostics, without extra host queue reads. |
| Input/output samples | Nonfinite effective input, nonfinite output or host-float range overflow latches invalid. Finite samples beyond ±1 are accepted; there is no clipping. Record the sample at the existing read/check rather than scanning audio again. |
| DSP result | A non-OK `NvProcessResult`, failed-step count or nonfinite-input count latches invalid. `recovered_samples` includes a failed solve; it is not a validated render. Existing `NvStepReport` supplies model-domain, singular, no-descent and iteration-limit distinctions. These are currently discarded by the adapter. |
| Block rejection | Once invalid is set in `process_audio` with usable buffers, the entire current block is zeroed on both channels and later calls remain zero until an existing lifecycle/state reset. Earlier output cannot be retracted. Output parameter delivery is optional and its success is not checked. |

A successful setup, accepted activation/processing-state call or applied parameter-state restoration can clear `invalid_`. Changing the shunt, ordinary processing, or setting bypass does not clear it. A correct later offline call therefore cannot establish a clean test after an earlier error. Auto Apply and unknown instance reuse make the three gain observations non-independent.

**Capture the step report immediately.** If the solver fails at frame N, the next frame sees `wet=false` while `was_wet_=true` and calls `engine_.reset()`. This clears `last_step()` even though `invalid_` stays latched. If frame N ended the block, the same reset happens in the next call. Inspecting the engine only after the render can miss the failure entirely.

The controller's read-only status is not a timestamped history. `setComponentState` restores gain/bypass, not this indicator; host delivery/display may retain an older status. Neither an apparent zero waveform nor an old INVALID field is sufficient evidence of a particular current callback failure.

## Official contracts checked

The pinned [SDK processing header](https://github.com/steinbergmedia/vst3_pluginterfaces/blob/4f547e8e102b47de4a8b8aaf343c73b700786372/vst/ivstaudioprocessor.h) documents setup when crossing offline boundaries; realtime/prefetch can switch per call. It describes `process` in processing state, while `AudioBusBuffers` also describes parameter flushes when not processed. The [component interface](https://github.com/steinbergmedia/vst3_pluginterfaces/blob/4f547e8e102b47de4a8b8aaf343c73b700786372/vst/ivstcomponent.h) documents activation and bus state, and permits state restoration while processing. Capture the actual calls; do not conclude Cubase violates the API merely because the adapter rejects a call, especially a no-audio parameter operation.

Silence flags are optional; the processing header requires valid sample memory even for flagged active channels, and allows null sample addresses for inactive buses. The current adapter is stricter about plane pointers. The [parameter queue interface](https://github.com/steinbergmedia/vst3_pluginterfaces/blob/4f547e8e102b47de4a8b8aaf343c73b700786372/vst/ivstparameterchanges.h) describes the transmitted curve/points. No host-specific offset behavior has been observed here. These are compatibility questions for a trace, not authorization to accept malformed data or weaken the offline gate.

`kIsBypass` marks a special bypass parameter in the [controller interface](https://github.com/steinbergmedia/vst3_pluginterfaces/blob/4f547e8e102b47de4a8b8aaf343c73b700786372/vst/ivsteditcontroller.h); it does not establish a usable control in Cubase's DOP generic UI. Record the missing control as a separate host observation. The adapter's bypass would not recover an already invalid render anyway. Do not change flags/add a duplicate control as a presumed silence fix.

## Bounded local evidence

A temporary host-call replay harness reused the existing AS-19 fixture, all five adapter contract test functions, allocation interception and the exact existing Release test compile/link settings. Production sources were unchanged. It added only controlled calls and read-only access to the existing step report through the test friend. The synthetic overload is the existing 48 kHz/120 Ω research burst; it is not the owner's vocal.

Executed on WSL2 x86-64, GCC 11.4.0, using the previously built Release SDK/adapter libraries whose production sources match both merged AS-19 and `e4d7cb5`. The generated harness, object/binary and raw output remain outside the checkout in `/tmp/amber-as22-probe/`; these are local evidence, not a Windows artifact. `probe.cpp` and `results.txt` preserve the concrete local call sequences/output. Original test functions and every added `Fixture::run()` passed their no-observed-allocation assertion.

| Controlled sequence/input | Observed return/status and output |
| --- | --- |
| Fresh valid offline fixture, 96 kHz stereo low-level signal | OK / offline-so-far; nonzero output |
| Matched realtime setup/call | OK / dry; bit-equal dry audio and unchanged engine history |
| Offline setup, realtime audio call | False / INVALID; whole block zero |
| Offline setup, realtime **zero-frame** call, followed by correct offline calls with gains 0/.5/1 | Initial flush false / INVALID; all three later gain calls remain invalid/zero; existing processing reset then restores nonzero success |
| Zero-frame call after `setProcessing(false)` | Invalid argument / INVALID; rejected before audio processing |
| Repeated `setActive(true)`, then audio without a new processing start | Invalid argument / INVALID; sentinel-filled output remains untouched |
| Same stereo arrangement accepted after setup, before activation | Activation rejected; process invalid argument / INVALID |
| Attempted 192 kHz offline setup followed by activation/process | Setup and activation rejected; process invalid argument / INVALID; this is a synthetic unsupported rate, not an assumption about the project |
| Input channel count 1 while configured stereo; separately null first input plane | Invalid argument / INVALID |
| Fresh bias, input silence bits set | OK / offline-so-far; zero output, without INVALID |
| Gain event at offset `numSamples` (128) | False / INVALID; block zero |
| NaN at input frame 17 | False / INVALID; block zero |
| Default 48 kHz overload, one frame per call for at most 7,680 frames | First failure at frame **2,502**, channel 0: `iteration_limit`, 24 solves, false / INVALID. After the next call, report reads `converged`, 0 solves, while INVALID persists |

Linux return numbers printed by this harness are 0=OK, 1=False and 2=InvalidArgument; do not use those numeric platform encodings as a portable diagnostic protocol. Use named adapter reason codes and retain the actual SDK `tresult` separately.

These observations establish ambiguity and a diagnostic blind spot. They do **not** identify Cubase's modes, rate/layout or first failure. The matched low-level fixture also shows that this adapter is not universally silent under every valid invocation.

## Minimum next implementation — proposal at investigation time

The approved implementation and reason-code/PDB guide are now recorded in [First-failure diagnostics](22-first-failure-diagnostics.md). The findings below remain the investigation baseline; no speculative host or numerical fix is implied.

First implement explicit failure capture, not a full logging framework:

1. Add an adapter-only `FailureReason` enum and small fixed first-failure snapshot. Distinguish lifecycle gates (`not_configured`, `not_active`, `not_processing`), frame/format/bus/plane checks, mode mismatch/unknown mode, automation rejection, nonfinite input, DSP API failure, each existing Newton failure type, and nonfinite/unrepresentable output. Preserve existing check order and return values. Reason codes describe an **adapter rejection** until the call trace establishes who violated which contract.
2. Save last requested setup, last accepted setup and setup/prepare return status, plus the last bus/activation/processing transitions and their results. Do not let a failed setup look like an accepted offline request. Update only bounded fixed fields, respecting SDK lifecycle exclusions; concurrently allowed `setState` observations use atomic generation/value data rather than reading or writing process-owned history from the UI thread.
3. On the first transition to invalid, capture immediately before later resets can erase evidence: phase, monotonic call index, epoch/reset generation, frame offset/channel, configured/active/processing flags, accepted setup mode and current call mode, sample rate/max block/actual frames/float format, bus activation/channel/pointer-presence metadata, silence flags, current gain/bypass, offending parameter ID/point when applicable, and existing `NvProcessResult`/`NvStepReport` when the DSP actually ran. Use a validity mask for unavailable fields; never dereference invalid buffers to populate diagnostics. Reuse values already inspected, without extra host queue reads or changing the solve's arithmetic.
4. Publish one immutable record through a lock-free uint32 Empty/Writing/Ready protocol: one bounded compare/exchange, fixed POD copy, release publication; readers require acquire-Ready. No spins/waits and no plain-data seqlock copying concurrently written fields. If already captured, retain the first record. Do not clear diagnostic evidence in automatic lifecycle resets; a **fresh instance** starts the next diagnostic capture. Existing `invalid_` reset behavior stays exactly as it is. This record identifies the first process failure since creation; inspect it before the first manual Apply so a bootstrap rejection is not confused with a later render.
5. Add one read-only, non-automatable generic parameter, e.g. proposed unused ID `0x1003`, showing the first reason. Keep the existing render-status parameter and gain/bypass IDs/state format. Publish only normalized numeric values through the normal host output queue. Host may ignore failed-call output changes: retain the snapshot for independent inspection using an adapter-symbol/PDB-enabled diagnostic build and an external debugger after processing. Do not rely solely on UI delivery, or on `last_step()` after the block. New generic visibility is a test requirement, not an assumption.

Keep this diagnostic addition opt-in and separate from `AMBER_NV_DIAGNOSTICS`: the latter contains stream output/timers and is intentionally prohibited in a plugin build. No callback file/console/debug-string output, formatting, environment reads, allocation, SDK message allocation/send, clock/OS calls, locks or debugger traps. Host-owned output queues remain host code; tests pre-provision their storage. No audio samples need be logged or exported; first-failure values and shape metadata suffice initially.

A broader host-call trace is **deferred** unless the snapshot fails to distinguish the cause. The last accepted/attempted setup and lifecycle transitions should already distinguish the requested host/lifecycle-versus-DSP cases. A cross-thread logger or GUI/export feature would be a larger change than this first diagnostic step.

## Minimum diagnostic tests — proposed, not implemented

- Mode matrix, zero-frame flushes with matching/mismatching modes or float format, and processing=false flushes: exact first reason, return, original output behavior, and no DSP advancement for rejected/dry calls. Include the reproduced zero-frame poison → all shunts → existing reset sequence.
- Lifecycle replays: rejected setup, unsupported rate, repeated activation, arrangement after setup, and proper offline re-entry. Assert attempted versus accepted setup and the transition that changed the gating flag. Do not change what the adapter accepts in this patch.
- Each buffer/automation/sample rejection group, Float32/64 and mono/stereo: reason/detail/first offset; maintain sentinel output on existing early returns and whole-block silence on the existing valid-buffer failure path.
- The unchanged default burst: snapshot retains `iteration_limit` at frame 2,502 in this build even after the engine report is reset. Other platforms may move that index; validate first captured failure against the same executed DSP trajectory, not a new cross-platform hardcoded numerical tolerance. Existing rollback tests cover other solver statuses without modifying production policy.
- First failure wins over later errors and automatic resets; a fresh processor clears diagnostics. Concurrent acquire readers never see partially published data. UI reason agrees with the record when the host accepts output changes, and absent/refusing output queues cannot lose the in-memory cause.
- Existing adapter/SDK/DSP tests, allocation observation including first capture and status publication, plus instrumented-versus-uninstrumented parity of samples, statuses, parameters and reset behavior for the same calls. Run supported sanitizers for the new storage/publication code. No safe-live-processing claim follows.

## Bounded Cubase rerun after the diagnostic patch

Use the same identified artifact provenance plus the diagnostic build SHA/PDB, recording exact Cubase maintenance version, Windows version, project and source-file rates, actual event channels/negotiated buses, selected source interval and DOP settings. Preserve the source event/failed result; inspect in a disposable project.

1. Disable Auto Apply **before** adding a fresh diagnostic instance; record whether a first reason already appears before any manual Apply. Do not change gains on a previously invalid instance to infer independent behavior.
2. Apply once to the same source interval/settings that produced the observation, initially at Open. Capture first reason and frozen metadata, including whether failure preceded all audio or had a concrete sample offset. If the generic UI cannot deliver it, inspect the fixed snapshot with the external debugger; no callback logging is enabled. Stop after obtaining the first cause.
3. Only if this first reproduction succeeds, use a fresh instance for the next shunt; record absence of reproduction instead of assuming the fault is fixed. A separately declared low-level synthetic fixture may establish the host-call baseline, but does not replace the vocal reproduction or justify changing calibration.
4. Replay the captured sequence locally. Classify **before-DSP mode/lifecycle/buffer/automation rejection**, **actual failed DSP step**, or **successful zero effective input/stale status**. Only that evidence can justify a narrowly scoped compatibility or subsequent numerical task. A genuine solver failure is reported as an invalid trajectory, not corrected by arbitrary trim/tolerance changes.

Continue discarding the entire invalid render. Bypass UI compatibility remains a separate AS-22 observation. This investigation stops at the diagnostic proposal; implementing it and changing behavior are later reviewable steps. Issue #22 remains open.
