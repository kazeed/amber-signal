# Explicit Windows SDK provisioning, build and package verification. No host installation.
#requires -Version 7.3
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$SdkRoot,
    [Parameter(Mandatory)][string]$BuildDir,
    [Parameter(Mandatory)][string]$PackageDir,
    [Parameter(Mandatory)][string]$EvidenceDir,
    [switch]$HostDiagnostics
)

$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $false # Native exits are checked explicitly below.
Set-StrictMode -Version Latest
$repo = (Resolve-Path "$PSScriptRoot/../..").Path
$SdkRoot = [IO.Path]::GetFullPath($SdkRoot)
$BuildDir = [IO.Path]::GetFullPath($BuildDir)
$PackageDir = [IO.Path]::GetFullPath($PackageDir)
$EvidenceDir = [IO.Path]::GetFullPath($EvidenceDir)
# Preserve earlier packages, configure caches and evidence without mixing runs.
foreach ($path in @($BuildDir, $PackageDir, $EvidenceDir)) {
    if (Test-Path $path) { throw "Use a fresh output directory: $path" }
}
New-Item -ItemType Directory $EvidenceDir | Out-Null

function Invoke-Logged {
    param([string]$LogName, [string]$Program, [string[]]$Arguments)
    Write-Host "> $Program $($Arguments -join ' ')"
    & $Program @Arguments 2>&1 | Tee-Object -FilePath (Join-Path $EvidenceDir "$LogName.log")
    $code = $LASTEXITCODE
    if ($code -ne 0) { throw "$Program exited $code; see $LogName.log" }
}

Push-Location $repo
try {
    if (-not $IsWindows -or -not [Environment]::Is64BitProcess) {
        throw 'Run this script under 64-bit PowerShell 7 on Windows.'
    }
    $sourceSha = (git rev-parse HEAD).Trim()
    if ($LASTEXITCODE -ne 0) { throw 'git rev-parse HEAD failed' }
    Invoke-Logged tools cmake @('--version')
    Invoke-Logged ctest-version ctest @('--version')
    Invoke-Logged git-version git @('--version')
    $vswhere = "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe"
    $vs = & $vswhere -latest -products '*' -version '[17.0,18.0)' `
        -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if ($LASTEXITCODE -ne 0 -or -not $vs) { throw 'Visual Studio 2022 C++ tools not found' }
    Invoke-Logged visual-studio $vswhere @('-latest', '-products', '*', '-version', '[17.0,18.0)',
        '-requires', 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64', '-format', 'json')

    $pins = [ordered]@{
        '.' = '3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96'
        'base' = 'fcf9da0bd27a16f7f03773a3a39822f28f5c8477'
        'cmake' = '054c9143cbb8d47fc4694e473f2ee3b4d951a8f5'
        'pluginterfaces' = '4f547e8e102b47de4a8b8aaf343c73b700786372'
        'public.sdk' = '586dc5e6c8012c3e4b01c79389375cbe96bdb1da'
    }
    if (-not (Test-Path $SdkRoot)) {
        # Avoid CRLF conversion of the pinned SDK license bytes and source files.
        Invoke-Logged sdk-clone git @('-c', 'core.autocrlf=false', 'clone', '--branch', 'v3.8.1_build_84',
            '--depth', '1', 'https://github.com/steinbergmedia/vst3sdk.git', $SdkRoot)
    }
    Invoke-Logged sdk-submodules git @('-C', $SdkRoot, '-c', 'core.autocrlf=false',
        'submodule', 'update', '--init', '--depth', '1', 'base', 'cmake', 'pluginterfaces', 'public.sdk')
    foreach ($module in $pins.Keys) {
        $directory = Join-Path $SdkRoot $module
        $revision = (git -C $directory rev-parse HEAD).Trim()
        if ($LASTEXITCODE -ne 0 -or $revision -ne $pins[$module]) {
            throw "SDK revision mismatch at ${module}: expected $($pins[$module]), got $revision"
        }
        Invoke-Logged "sdk-clean-$($module.Replace('.', 'root'))" git @('-C', $directory, 'diff', 'HEAD', '--quiet')
        "$module $revision" | Tee-Object -FilePath "$EvidenceDir/sdk-pins.txt" -Append
    }
    $diagnosticsOption = if ($HostDiagnostics) { 'ON' } else { 'OFF' }
    Invoke-Logged configure cmake @('-S', $repo, '-B', $BuildDir,
        '-G', 'Visual Studio 17 2022', '-A', 'x64', '-T', 'v143,version=14.44',
        "-DCMAKE_GENERATOR_INSTANCE=$vs", '-DCMAKE_SYSTEM_VERSION=10.0.26100.0',
        '-DBUILD_TESTING=ON', '-DAMBER_BUILD_VST3=ON',
        "-DAMBER_VST3_HOST_DIAGNOSTICS=$diagnosticsOption", "-DAMBER_VST3_SDK_ROOT=$SdkRoot",
        '-DAMBER_NV_DIAGNOSTICS=OFF', '-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded',
        '-DSMTG_USE_STATIC_CRT=ON', '-DSMTG_CREATE_BUNDLE_FOR_WINDOWS=ON')
    Invoke-Logged build cmake @('--build', $BuildDir, '--config', 'Release', '--parallel', '2')
    # Full verbose output preserves the official validator's individual results and counts.
    Invoke-Logged ctest ctest @('--test-dir', $BuildDir, '-C', 'Release', '--verbose',
        '--output-on-failure', '--no-tests=error', '--output-junit', "$EvidenceDir/ctest.xml")

    $compilerFile = @(Get-ChildItem "$BuildDir/CMakeFiles/*/CMakeCXXCompiler.cmake")
    if ($compilerFile.Count -ne 1) { throw 'Expected one generated compiler identity file' }
    Copy-Item -LiteralPath $compilerFile[0].FullName -Destination $EvidenceDir
    $compilerText = Get-Content -Raw -LiteralPath $compilerFile[0].FullName
    $compilerMatch = [regex]::Match($compilerText, 'set\(CMAKE_CXX_COMPILER "([^"]+)"\)')
    if (-not $compilerMatch.Success) { throw 'Cannot locate the configured MSVC compiler' }
    $dumpbin = Join-Path (Split-Path $compilerMatch.Groups[1].Value) 'dumpbin.exe'
    if (-not (Test-Path $dumpbin)) { throw "dumpbin not found beside configured compiler: $dumpbin" }

    $bundleName = 'Amber Signal NV Offline.vst3'
    $bundle = Join-Path $PackageDir $bundleName
    New-Item -ItemType Directory $PackageDir | Out-Null
    Copy-Item -LiteralPath "$BuildDir/VST3/Release/$bundleName" -Destination $bundle -Recurse -Force
    # The SDK adds optional branded folder artwork on Windows. Do not redistribute it.
    foreach ($decoration in @('PlugIn.ico', 'desktop.ini')) {
        $item = Join-Path $bundle $decoration
        if (Test-Path $item) { Remove-Item -LiteralPath $item -Force }
    }
    $binary = Join-Path $bundle 'Contents/x86_64-win/Amber Signal NV Offline.vst3'
    $resources = Join-Path $bundle 'Contents/Resources'
    foreach ($required in @($binary, "$resources/moduleinfo.json", "$resources/LICENSE.txt")) {
        if (-not (Test-Path -LiteralPath $required -PathType Leaf)) { throw "Missing package file: $required" }
    }
    $licenseHash = (Get-FileHash -Algorithm SHA256 "$resources/LICENSE.txt").Hash.ToLowerInvariant()
    if ($licenseHash -ne 'e86d79e19e4a33ebc442d2e0d083887dfc75a2a8de9fe17eeddedb84810ad74e') {
        throw 'Packaged SDK notice does not match AS-19 license bytes'
    }
    Copy-Item -LiteralPath "$repo/LICENSE" -Destination "$resources/AmberSignal-LICENSE.txt"
    Copy-Item -LiteralPath "$repo/doc/20-windows-vst3.md" -Destination "$PackageDir/README.md"

    Invoke-Logged pe-headers $dumpbin @('/headers', $binary)
    if (-not (Select-String -Quiet -Path "$EvidenceDir/pe-headers.log" -Pattern '8664 machine \(x64\)')) {
        throw 'Packaged plugin is not Windows x64 PE'
    }
    Invoke-Logged pe-exports $dumpbin @('/exports', $binary)
    foreach ($symbol in @('GetPluginFactory', 'InitDll', 'ExitDll')) {
        if (-not (Select-String -Quiet -Path "$EvidenceDir/pe-exports.log" -Pattern "\b$symbol\b")) {
            throw "Missing VST3 module export: $symbol"
        }
    }
    Invoke-Logged pe-dependents $dumpbin @('/dependents', $binary)
    $imports = @([regex]::Matches((Get-Content -Raw "$EvidenceDir/pe-dependents.log"),
        '(?im)^\s+([a-z0-9_.-]+\.dll)\s*$') | ForEach-Object { $_.Groups[1].Value })
    if ($imports.Count -eq 0) { throw 'Could not extract PE dependencies' }
    # /MT includes the Release C/C++ runtime. The bundle may depend only on Windows APIs.
    foreach ($dll in $imports) {
        if ($dll -notmatch '^(?i:kernel32|kernelbase|user32|advapi32|shell32|ole32|oleaut32|ntdll|ws2_32)\.dll$' -and
            $dll -notmatch '^(?i:api-ms-win-|ext-ms-win-)[a-z0-9_.-]+\.dll$') {
            throw "Unreviewed non-system runtime dependency: $dll; see pe-dependents.log"
        }
    }
    # Validate exactly the staged bundle that will be uploaded, after decoration removal.
    Invoke-Logged packaged-validator "$BuildDir/bin/Release/validator.exe" @($bundle)

    if ($HostDiagnostics) {
        $pdbPath = (Get-Content -Raw "$BuildDir/src/vst3/diagnostic-symbols-Release.txt").Trim()
        if (-not (Test-Path -LiteralPath $pdbPath -PathType Leaf)) { throw "Missing diagnostic PDB: $pdbPath" }
        New-Item -ItemType Directory "$PackageDir/symbols" | Out-Null
        Copy-Item -LiteralPath $pdbPath -Destination "$PackageDir/symbols"
        Copy-Item -LiteralPath "$repo/doc/22-first-failure-diagnostics.md" -Destination "$PackageDir/DIAGNOSTICS.md"
    }
    $provenance = [ordered]@{
        source_commit = $sourceSha
        repository = 'https://github.com/kazeed/amber-signal'
        configuration = 'Release'
        experimental_host_diagnostics = [bool]$HostDiagnostics
        architecture = 'x64'
        generator = 'Visual Studio 17 2022'
        toolset = 'v143,version=14.44'
        windows_sdk = '10.0.26100.0'
        runtime = 'MultiThreaded (/MT); no non-system runtime DLLs permitted'
        vst3_sdk_version = '3.8.1'
        vst3_sdk_pins = $pins
        powershell_version = $PSVersionTable.PSVersion.ToString()
        runner_image = $env:ImageOS
        runner_image_version = $env:ImageVersion
        actions_run_id = $env:GITHUB_RUN_ID
        actions_run_attempt = $env:GITHUB_RUN_ATTEMPT
        pull_request_head = $env:AS20_PR_HEAD
        system_imports = $imports
        verification = 'Full CTest suite and official validator on staged bundle passed; inspect evidence for counts'
    }
    $provenance | ConvertTo-Json -Depth 4 | Set-Content -Encoding utf8 "$PackageDir/build-info.json"
    Copy-Item -LiteralPath "$EvidenceDir/tools.log", "$EvidenceDir/visual-studio.log", $compilerFile[0].FullName `
        -Destination $PackageDir
    Copy-Item -LiteralPath "$EvidenceDir/ctest.log", "$EvidenceDir/ctest.xml", "$EvidenceDir/packaged-validator.log", `
        "$EvidenceDir/pe-dependents.log", "$EvidenceDir/pe-exports.log" -Destination $PackageDir
    $hashes = @(Get-ChildItem -LiteralPath $PackageDir -Recurse -File -Force | Sort-Object FullName | ForEach-Object {
        $relative = [IO.Path]::GetRelativePath($PackageDir, $_.FullName).Replace('\', '/')
        "$((Get-FileHash -Algorithm SHA256 -LiteralPath $_.FullName).Hash.ToLowerInvariant())  $relative"
    })
    $hashes | Set-Content -Encoding utf8 "$PackageDir/SHA256SUMS.txt"
    Write-Host "Validated experimental package staged at $PackageDir; source $sourceSha"
} catch {
    $_ | Out-String | Set-Content -Encoding utf8 "$EvidenceDir/failure.txt"
    throw
} finally {
    Pop-Location
}
