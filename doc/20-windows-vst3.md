# AS-20 — Windows x64 experimental offline VST3 build

[Issue #20](https://github.com/kazeed/amber-signal/issues/20) · [AS-19 adapter](https://github.com/kazeed/amber-signal/blob/main/doc/19-vst3-adapter.md) · [Dependency policy](https://github.com/kazeed/amber-signal/blob/main/doc/07-dependencies.md) · [Windows workflow](https://github.com/kazeed/amber-signal/actions/workflows/windows-vst3.yml)

## Result and evidence status

This change supplies a focused Windows x64 Release build, test and artifact workflow for **Amber Signal NV Offline**. It starts at merged `main` `200ea29`, containing PR #48; experimental PR #46 is excluded. No DSP, electrical equations, solver settings, supported shunts, calibration, plugin identity or offline processing policy changes are made. The existing SDK-free Linux workflow and CMake configuration are unchanged.

**Windows build success ≠ Cubase compatibility ≠ real-time readiness ≠ Neve 31102 fidelity.** The current processor remains the isolated BA283/AV NV research fixture with the AS-09 substitute transistor. Ordinary realtime/prefetch processing remains dry. Windows 11 installation and Cubase 15 Pro validation belong to AS-22.

The initial handoff stopped without observing CI. Independent review subsequently identified the Windows resource-copy failure described below. **The second independent review reports Windows compilation success and 8/9 CTests at `f9824e6`; complete validation and artifact success are still unverified.** Independent review must inspect the next Windows job, actual test/validator results and downloadable artifact before accepting Issue #20. The workflow uploads the plugin only after every build, test, PE inspection and packaged-bundle validator command succeeds. Evidence is uploaded even when the job fails. No Windows artifact was generated locally in WSL.

## Windows resource-copy quoting correction

[Completed Windows run 50802856922](https://github.com/kazeed/amber-signal/actions/runs/50802856922), for PR head `64cbab51`, failed while copying the SDK notice with `Target (for copy_if_different command) "Offline.vst3/Contents/Resources/LICENSE.txt" is not a directory.` The recorded run was inspected once for this correction; subsequent CI is not polled.

The pinned SDK's `smtg_target_add_plugin_resource` replaces the literal bundle name with `$(TargetFileName)` when `CMAKE_VS_MSBUILD_COMMAND` is set. Its custom command also omits `VERBATIM`. The replacement hides the spaces from CMake, producing an unquoted destination of this form:

```text
cmake -E copy_if_different .../vst3sdk/LICENSE.txt .../$(TargetFileName)/Contents/Resources/LICENSE.txt
```

MSBuild expands the macro to `Amber Signal NV Offline.vst3` after command generation. The command interpreter splits that destination into arguments; `copy_if_different` treats the last token, `Offline.vst3/Contents/Resources/LICENSE.txt`, as a multi-source destination directory. Source inspection and a local generation of the SDK's MSBuild branch reproduced the unquoted command; substituting the bundle name and executing its split arguments reproduced the exact error. The available Windows log did not contain the generated `.vcxproj` command itself.

The adapter now owns this one copy rule: use the SDK's full bundle/resource path properties, create the destination directory explicitly, and copy the pinned notice with `VERBATIM`. The output is a generated target source, with the original notice as a dependency, so a deleted notice is rebuilt. No SDK source/pin, plugin name, DSP or workflow is changed. The SDK MIT notice remains `Contents/Resources/LICENSE.txt`; the unchanged Windows packaging script still adds `Contents/Resources/AmberSignal-LICENSE.txt`.

Follow-up verification uses Ninja Release with spaces in both the build and staged SDK paths, all existing tests, SDK-free tests and notice-deletion/rebuild checks. A Linux Ninja Multi-Config probe copied the notice successfully but failed later in the SDK's bundle layout: `moduleinfotool` reported `dlopen failed` because the binary was emitted in an additional `Release` subdirectory beneath the Debug bundle. That probe's failure is retained in `/tmp/amber-as20-quote-build.log`; no unrelated Linux multi-config changes are included. Windows/MSBuild regeneration and validation remain for independent CI review.

Executed follow-up checks on the existing WSL/GCC environment: network-isolated Ninja Release with SDK/build paths containing spaces **9/9 CTests passed**, including official Linux validator **47/47**; SDK-free Release **7/7 passed**; deleting the copied SDK notice and rebuilding `amber_signal_nv` restored identical bytes/digest; LLVM 14 formatting and `git diff --check` passed. The new generated copy command contains quoted source/destination paths and no `$(TargetFileName)` substitution. Reproduction, using the already staged AS-19 SDK at a path containing spaces:

```sh
/tmp/amber-as19-tools/bin/cmake --preset release -B "/tmp/amber as20 quoted release" \
    -DAMBER_BUILD_VST3=ON -DAMBER_VST3_SDK_ROOT="/tmp/amber as20 SDK"
/tmp/amber-as19-tools/bin/cmake --build "/tmp/amber as20 quoted release" -j 6
ctest --test-dir "/tmp/amber as20 quoted release" --output-on-failure --no-tests=error
```


## Validator test path evaluation correction

The second independent Windows review at `f9824e6` reports that resource copying and compilation now succeed, with eight of nine CTests passing. The remaining `vst3.validator` argument contains literal nested configuration generator expressions from `SMTG_PLUGIN_PACKAGE_PATH`. Reading a custom property with `TARGET_PROPERTY` does not recursively evaluate expressions in its value.

The test now evaluates that value in the plugin target's context:

```cmake
"$<TARGET_GENEX_EVAL:amber_signal_nv,$<TARGET_PROPERTY:amber_signal_nv,SMTG_PLUGIN_PACKAGE_PATH>>"
```

A local configure-only Ninja Multi-Config reproduction used the SDK's Windows property shape, `…/VST3/$<$<CONFIG:Debug>:Debug>$<$<CONFIG:Release>:Release>/Amber Signal NV Offline.vst3`, and the actual test declaration extracted from the project. Before the fix, `ctest -C Release --show-only=json-v1` contained the literal expressions. After the fix, the generated CTest commands have exactly one bundle argument, `…/VST3/Release/Amber Signal NV Offline.vst3` for Release and `…/VST3/Debug/Amber Signal NV Offline.vst3` for Debug, with no unevaluated `$<…>` remaining. This checks command generation without attempting the unrelated full Linux multi-config package build.

Executed ordinary local Release checks in network isolation: SDK-enabled **9/9 CTests passed** (official Linux validator **47/47**), SDK-free **7/7 passed**, and `git diff --check` passed. The generated full-project validator command was also inspected and contains the resolved Release path as a single argument. Windows results for this correction remain for independent review; no CI is polled. No DSP, solver policy, SDK pin, plugin name or workflow changes are included.

## Toolchain and reproducibility

| Input | Selected configuration |
| --- | --- |
| Runner | GitHub-hosted `windows-2022`, Windows Server 2022 x64, English tooling |
| Generator | `Visual Studio 17 2022`, architecture `x64` |
| MSVC | `v143,version=14.44`, VS 2022 installation located with the runner's `vswhere.exe` |
| Windows SDK | `10.0.26100.0` |
| Configuration | `Release`; C++20 and the existing strict project warnings as errors |
| CMake / CTest | Runner-provided tools; CMake ≥3.25 required by the pinned SDK |
| Runtime | `CMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded` and `SMTG_USE_STATIC_CRT=ON`: consistent static Release CRT (`/MT`) across project and SDK targets |
| Script host | Existing runner PowerShell 7.3 or later |

The [runner inventory](https://github.com/actions/runner-images/blob/main/images/windows/Windows2022-Readme.md), inspected on 2026-12-21, listed VS 2022 17.14, CMake 3.31.6 and Windows SDK 10.0.26100.0. These are selection evidence, not measurements from this task's Windows job. Hosted images and patch versions can change. Every run captures the actual VS installation/version, CMake/CTest/Git versions, generated `CMakeCXXCompiler.cmake`, runner image identity and image version. The script does not install alternate compiler versions or retry with another toolchain. A missing selected toolset/SDK is a failed build to review.

This provides reproducible source identities and an explicit build recipe; it does not promise byte-identical binaries across different hosted image patches. To compare binaries, retain the recorded image/compiler patch, SDK, sources, configuration and `SHA256SUMS.txt`. SDK targets use upstream options; project DSP compilation retains the existing floating-point policy rather than inheriting the SDK's directory-local `/fp:fast` setting.

## Official VST3 SDK identity

The script explicitly stages [Steinberg VST3 SDK](https://github.com/steinbergmedia/vst3sdk) **3.8.1**, tag `v3.8.1_build_84`, outside the checkout. The enabled commits are exactly AS-19's pins:

| Path | Commit |
| --- | --- |
| SDK root | `3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96` |
| `base` | `fcf9da0bd27a16f7f03773a3a39822f28f5c8477` |
| `cmake` | `054c9143cbb8d47fc4694e473f2ee3b4d951a8f5` |
| `pluginterfaces` | `4f547e8e102b47de4a8b8aaf343c73b700786372` |
| `public.sdk` | `586dc5e6c8012c3e4b01c79389375cbe96bdb1da` |

Provisioning clones the official tag only when the SDK destination is absent, initializes only the four required submodules, checks every commit and rejects tracked modifications. CMake independently repeats AS-19's revision/cleanliness checks. Git's `core.autocrlf=false` is passed during provisioning so the SDK's notice/source bytes retain their upstream line endings. There are no committed SDK sources, caches, binaries or automatic downloads in ordinary CMake configuration. VSTGUI and unrelated examples stay disabled. SDK source identity does not establish publisher-signature verification.

## Windows CI execution

`.github/workflows/windows-vst3.yml` runs for PRs targeting `main`, pushes to `main` and manual dispatch. The existing Linux workflow remains responsible for LLVM 14 formatting/static analysis and sanitizer checks. Windows compilation applies the existing `/W4 /WX` policy to project code. It does not substitute a different runner LLVM version for the repository's configured LLVM 14 checks.

The Windows workflow now includes standard and opt-in diagnostic variants; [AS-22 diagnostics](22-first-failure-diagnostics.md) describes the additional PDB artifact and unchanged plugin identity. Each Windows job invokes `tools/windows/build-vst3.ps1` with fresh build/package directories under `RUNNER_TEMP`. No SDK cache is needed. The script:

1. Logs tool identities and verifies the SDK root/submodule commits and clean tracked content.
2. Configures VS 2022 x64 with the selected toolset, Windows SDK and static Release CRT, then builds all default targets including tests, module metadata generation and validator.
3. Runs **all existing CTests** with Release configuration and verbose output, preserving JUnit XML and the official validator's individual results. AS-22 now runs seven portable DSP tests, main/opposite-profile adapter tests, diagnostic parity and the selected plugin validator: eleven expected CTests. These counts are expectations for review, not reported Windows results.
4. Copies the complete built `.vst3` directory into a fresh staging directory, removes only optional `PlugIn.ico`/`desktop.ini` folder decorations, adds Amber Signal's MIT notice, and verifies the SDK notice's AS-19 SHA-256 digest.
5. Uses the configured compiler's `dumpbin.exe` to verify x64 PE machine type and exported `GetPluginFactory`, `InitDll` and `ExitDll`. It records PE imports and fails on any dependency outside its explicit Windows system/API-set allowlist. It does not silently omit a discovered redistributable DLL.
6. Runs **Steinberg's official validator again against the staged bundle** that will actually be uploaded. It preserves the exit status and full validator log. Generic validator success does not establish Direct Offline Processing or numerical fidelity.
7. Writes source/toolchain provenance, copies test/validator/import/export evidence into the package and hashes every packaged file. Only then may the workflow upload the plugin artifact.

Every native command's nonzero exit is fatal. There is no `continue-on-error`, test exclusion, changed numerical tolerance or green fallback. If any build/test/validator/import check fails, the plugin upload is skipped and diagnostics remain available in the evidence artifact. Fixes require review; this session will not repeatedly adjust versions in response to unobserved CI results.

The workflow reuses pinned `actions/checkout` v7.0.1 (`3d3c42e5aac5ba805825da76410c181273ba90b1`) and adds official `actions/upload-artifact` v7.0.2 (`cf430e030ddbb5b0abf93d22962f4752f3646cd9`). [Upload action source](https://github.com/actions/upload-artifact/tree/cf430e030ddbb5b0abf93d22962f4752f3646cd9) uses the hosted runner's Node 24 runtime. It is CI tooling, not a plugin dependency. Permissions are `contents: read`; no signing, installation, merging or publication to a release is performed.

## Reproduction on a Windows build machine

Install VS 2022 with the C++ desktop workload, MSVC v143 14.44 and Windows SDK 10.0.26100.0; use CMake ≥3.25, Git and PowerShell ≥7.3. CI uses tools already present on its runner. From the repository's primary checkout in PowerShell, with fresh output directories:

```powershell
$as20Root = Join-Path $env:TEMP 'amber-as20'
./tools/windows/build-vst3.ps1 `
    -SdkRoot (Join-Path $as20Root 'vst3sdk-3.8.1') `
    -BuildDir (Join-Path $as20Root 'build') `
    -PackageDir (Join-Path $as20Root 'package') `
    -EvidenceDir (Join-Path $as20Root 'evidence')
```

The script provisions an absent SDK once and verifies an existing one. Build, package and evidence paths must not already exist. For a repeat, choose fresh output names; preserve prior failure evidence instead of reusing its cache. No step installs the plugin into a host search path. The equivalent central configure/build/test commands, after explicit SDK staging, are:

```powershell
cmake -S . -B "$as20Root/build" -G 'Visual Studio 17 2022' `
    -A x64 -T 'v143,version=14.44' -DCMAKE_SYSTEM_VERSION=10.0.26100.0 `
    -DBUILD_TESTING=ON -DAMBER_BUILD_VST3=ON `
    "-DAMBER_VST3_SDK_ROOT=$as20Root/vst3sdk-3.8.1" `
    -DAMBER_NV_DIAGNOSTICS=OFF -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded `
    -DSMTG_USE_STATIC_CRT=ON -DSMTG_CREATE_BUNDLE_FOR_WINDOWS=ON
cmake --build "$as20Root/build" --config Release --parallel 2
ctest --test-dir "$as20Root/build" -C Release --verbose --no-tests=error
& "$as20Root/build/bin/Release/validator.exe" `
    "$as20Root/package/Amber Signal NV Offline.vst3"
```

Use the script for the copy, notice, PE import/export, staged validation and manifest steps between build/test and final packaging. Its `configure.log` records the actual `CMAKE_GENERATOR_INSTANCE` selected by `vswhere`. For an exact rerun, use that VS installation and the recorded compiler patch/image. A local reproduction has null Actions/runner fields in `build-info.json`; source/toolchain identities and test evidence remain recorded.

## Artifact and evidence download

After independent review confirms a successful Windows job, open that run's **Artifacts** section in the [Windows VST3 workflow](https://github.com/kazeed/amber-signal/actions/workflows/windows-vst3.yml). Both artifacts expire after 30 days:

- `amber-signal-nv-offline-experimental-windows-x64-<built-commit>-<attempt>` contains the plugin, documentation, notices, provenance and test/validator/import/export evidence.
- `amber-signal-nv-offline-windows-x64-evidence-<built-commit>-<attempt>` preserves configure/build/test/validator/PE logs, SDK pins, available CMake configuration diagnostics, JUnit XML, CTest's `Testing` directory, and `failure.txt` when the script fails inside its build/provisioning block.

The commit is the **actual checked-out build commit**. For a `pull_request` run GitHub normally builds a synthetic merge commit, which can differ from the PR head. Compare `build-info.json`'s `source_commit` and `pull_request_head` with the run's source before using the artifact. The package checksum list covers all files except the checksum list itself. The Actions artifact digest identifies its ZIP separately.

Manual CLI download, replacing placeholders with values from the reviewed run:

```powershell
gh run download <run-id> --repo kazeed/amber-signal `
    --name 'amber-signal-nv-offline-experimental-windows-x64-<built-commit>-<attempt>' `
    --dir ./amber-nv-download
```

Do not treat the evidence artifact from a failed job as a validated plugin package. A successful package has this core layout; diagnostic/provenance files also sit alongside the bundle:

```text
Amber Signal NV Offline.vst3/
  Contents/
    x86_64-win/
      Amber Signal NV Offline.vst3
    Resources/
      moduleinfo.json
      LICENSE.txt                 # Steinberg SDK MIT notice
      AmberSignal-LICENSE.txt     # Amber Signal MIT notice
build-info.json
CMakeCXXCompiler.cmake
tools.log
visual-studio.log
ctest.log
ctest.xml
packaged-validator.log
pe-dependents.log
pe-exports.log
SHA256SUMS.txt
README.md
```

The inner `.vst3` is the PE module; install the **outer directory**, preserving `Contents`, resources and notices. No non-system runtime DLL is accepted by the packaging check. `/MT` links the Release C/C++ runtime into the module; Windows supplies the approved system/API-set DLLs. A future change to `/MD` needs an explicit runtime packaging/redistribution decision rather than relaxing the current import check.

## Manual Windows 11 installation — AS-22 only

These are instructions for a later user-run installation. This task does not run them.

1. Review the successful Windows job and its counts/failures, download/extract the plugin artifact and retain its evidence. Compare the source commit and hashes with the selected run.
2. Close Cubase and other VST3 hosts. Preserve/remove an older copy deliberately; do not install multiple copies with the same class IDs into different search locations.
3. In an elevated PowerShell, copy the complete outer directory to the [standard Windows VST3 location](https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical%2BDocumentation/Locations%2BFormat/Plugin%2BLocations.html):

   ```powershell
   $as20Source = 'C:\path\to\amber-nv-download\Amber Signal NV Offline.vst3'
   $as20Destination = Join-Path $env:CommonProgramFiles 'VST3\Amber Signal NV Offline.vst3'
   if (Test-Path -LiteralPath $as20Destination) {
       throw 'An existing bundle is present; preserve/remove it before replacing it.'
   }
   New-Item -ItemType Directory -Force (Split-Path $as20Destination) | Out-Null
   Copy-Item -LiteralPath $as20Source -Destination $as20Destination -Recurse
   ```

4. The resulting path is normally `C:\Program Files\Common Files\VST3\Amber Signal NV Offline.vst3`. Keep the notices inside the bundle. Start Cubase 15 Pro, inspect its plugin scan/manager results, and attempt discovery in Direct Offline Processing. `OnlyOfflineProcess` may affect where it appears; discovery and actual `kOffline` calls remain unverified.
5. Record failures and complete the AS-22 checklist before trusting any render. To uninstall, close all hosts and remove that one outer bundle directory. No registry entry, installer or machine-wide runtime installation is required by this package recipe.

## Licensing and redistribution

Amber Signal's own code is MIT. The enabled SDK modules carry the identical pinned Steinberg MIT notice (SHA-256 `e86d79e19e4a33ebc442d2e0d083887dfc75a2a8de9fe17eeddedb84810ad74e`), retained as `Contents/Resources/LICENSE.txt`; the script verifies the copied bytes. SDK source is staged only on the runner. The optional upstream Steinberg icon and `desktop.ini` decorations are omitted from the distributed bundle, avoiding a need to treat that artwork as project MIT material. No new artwork is added.

Microsoft compiler/runtime licensing remains separate from both MIT notices. `/MT` avoids shipping or depending on separate Visual C++ runtime DLLs, but does not grant blanket redistribution rights to Microsoft's runtime code. Review the toolchain's applicable Visual Studio license and [Microsoft redistribution guidance](https://learn.microsoft.com/en-us/cpp/windows/redistributing-visual-cpp-files?view=msvc-170) when distributing artifacts. This task bundles no Visual Studio tools, SDK sources, redistributable installer, model card or historical circuit scans. The package is unsigned and experimental; installer software, code signing and public release approval are outside AS-20.

## Local verification and remaining acceptance

The bounded implementation session ran on Ubuntu 22.04 WSL2 x86-64, GCC 11.4.0, Ninja 1.10.1, system CMake/CTest 3.22.1 and SDK-build CMake 3.31.6:

- SDK-free fresh Release configure/build/CTest in a network-isolated namespace: **7/7 passed**.
- SDK-enabled fresh Release configure/build/CTest in a network-isolated namespace: **9/9 passed**, including official Linux validator **47 passed / 0 failed**.
- New workflow YAML parse and immutable action-pin structure: passed. Workflow SDK pins were compared with the unchanged AS-19 CMake pins.
- PowerShell 7.4.13 parser and local native-command helper checks: passed, including arguments containing spaces and nonzero-exit propagation. PowerShell was staged under `/tmp` for this syntax/helper verification only; it is not a project or artifact dependency. Its initial startup hit the workspace's read-only home cache; writable XDG cache/config/data directories under `/tmp` resolved that local environment constraint.
- Existing LLVM 14 formatting check over project source/tests, configured clang-tidy for the adapter translation units/headers, and `git diff --check`: passed. No enabled project diagnostics. Upstream SDK warnings remain under the existing separate warning policy.

The Linux commands were the following, each inside `unshare --user --map-root-user --net sh -eu -c '…'`:

```sh
cmake --preset release -B /tmp/amber-as20-portable
cmake --build /tmp/amber-as20-portable -j 6
ctest --test-dir /tmp/amber-as20-portable --output-on-failure --no-tests=error

/tmp/amber-as19-tools/bin/cmake --preset release -B /tmp/amber-as20-sdk \
    -DAMBER_BUILD_VST3=ON -DAMBER_VST3_SDK_ROOT=/tmp/amber-as19-vst3sdk
/tmp/amber-as19-tools/bin/cmake --build /tmp/amber-as20-sdk -j 6
ctest --test-dir /tmp/amber-as20-sdk --output-on-failure --no-tests=error
```

**Pending Windows evidence:** actual runner/compiler versions, MSVC build outcome, Windows CTest counts/results, packaged validator results, PE imports/exports, artifact download and checksum inspection. Complete Windows validation and a downloadable artifact remain unverified for the latest correction. The unchanged native-rate solver's convergence, aliasing and performance limitations continue to apply. A failed process return does not guarantee that a host discards already generated audio; the latched status and render rejection policy from AS-19 remain essential.

## AS-22 Cubase host-validation checklist

Use Windows 11 and Cubase 15 Pro, recording exact OS/Cubase/plugin commit, image/toolchain provenance, sample rate, buffer and offline settings. Preserve evidence and file bugs for each failure:

1. Install/discover/remove the complete bundle; test the plugin manager and Direct Offline Processing entry. Record scan/blocklist failures, missing dependencies and class IDs. Test on a target machine without the build toolchain to check deployment assumptions.
2. Verify actual **setup and per-call modes** for Direct Offline Processing, preview and export. The category name or an offline menu is insufficient proof. Ordinary realtime/prefetch must stay dry and must not run NV.
3. Test mono/stereo isolation, available Float32/64 processing, variable/zero blocks, silence flags, conservative infinite-tail behavior, reset/repeated renders, cancel/retry and offline→ordinary→offline transitions.
4. Verify the three electrical shunts, gain/bypass sample offsets, generic parameter UI, project/preset save/reopen, stable IDs and bias initialization after state/lifecycle resets.
5. Confirm the declared mapping of host input to G (`0.5 V/sample`) and loaded P to host output (`10 V/sample`), without confusing G with U or asserting measured console dBu calibration. Check all four supported offline rates and rejection of unsupported ones.
6. Reproduce a solver failure and verify both host return-code behavior and visible latched invalid status. Determine whether Cubase cancels, warns or commits partial/muted output. **Discard the entire render on any invalid status**; earlier blocks cannot be retracted. If status cannot be observed reliably, record that blocker before relying on output.
7. Record level steps, audible discontinuities, offline throughput, UI responsiveness and multiple-instance load. Do not infer live readiness, full-path accuracy, alias compliance or production failure recovery from a Windows validator pass. Repeat host validation after AS-17 or production AS-18 changes.

Issue #20 remains open. This task's PR uses `Refs #20` and must be reviewed independently; no CI polling, merge or automatic installation is part of the session.
