# SPDX-License-Identifier: MIT
# Run in a separate pwsh process. The build always uses a new sibling layout.
param(
    [Parameter(Mandatory)][ValidateSet('mingw','msvc')][string]$Toolchain,
    [ValidateSet('debug','asan','heob')][string]$Mode = 'debug',
    [string]$Release,
    [string]$Work,
    [switch]$DeferComparison,
    [switch]$UseWorkingTree
)
$ErrorActionPreference = 'Stop'
Set-Location "$PSScriptRoot/.."
$root = $PWD.Path
$project = (Resolve-Path ../coost-project).Path
if (!$Release) { $Release = "$project/build" }
$Release = [IO.Path]::GetFullPath($Release,$root)
if (!$Work) { $Work = "$project/build/$Toolchain-$Mode-$([guid]::NewGuid().ToString('N').Substring(0,8))" }
$Work = [IO.Path]::GetFullPath($Work,$root)
if ($Mode -eq 'asan' -and $Toolchain -ne 'msvc') { throw 'ASan requires MSVC x64' }
if (Test-Path -LiteralPath $Work) { throw "Use a fresh directory: $Work" }
$docs = git rev-parse HEAD
if ($LASTEXITCODE) { throw 'Cannot identify documentation checkout' }
$pin = (Get-Content scripts/coost.rev -Raw).Trim()
if ($pin -cnotmatch '^[0-9a-f]{40}$') { throw 'Invalid coost pin' }
$build = "$Work/coost-project/build"
$reports = "$build/reports"
New-Item $reports -ItemType Directory -Force | Out-Null
Write-Host "Diagnostic workspace: $Work"
$report = [ordered]@{status='failed'; toolchain=$Toolchain; mode=$Mode; docs=$docs; coost=$pin}

function Invoke-Step($Name, $Program, [string[]]$Arguments) {
    $report.stage = $Name
    & $Program @Arguments *> "$reports/$Name.log"
    if ($LASTEXITCODE) {
        Get-Content "$reports/$Name.log" -Tail 16
        throw "$Name failed. See $reports/$Name.log"
    }
}

try {
    $report.stage = 'snapshot'
    $files = git ls-files --cached --others --exclude-standard -- . ':!vendor/cache'
    if ($LASTEXITCODE) { throw 'Cannot enumerate sources' }
    foreach ($file in $files) {
        $path = "$Work/coost-docs/$file"
        [void][IO.Directory]::CreateDirectory((Split-Path $path))
        Copy-Item -LiteralPath $file -Destination $path
    }
    git -C ../coost archive --format=tar -o "$Work/co.tar" $pin
    if ($LASTEXITCODE) { throw "Cannot export $pin" }
    New-Item "$Work/coost" -ItemType Directory | Out-Null
    tar -xf "$Work/co.tar" -C "$Work/coost"
    if ($LASTEXITCODE) { throw 'Cannot unpack coost' }
    $report.library = 'pinned'
    if ($UseWorkingTree) {
        if ($Mode -ne 'asan') { throw 'Working tree experiments are limited to ASan' }
        $head = git -C ../coost rev-parse HEAD
        if ($LASTEXITCODE -or $head -cne $pin) { throw 'Expected the pinned coost base' }
        $changed = git -C ../coost diff --name-only HEAD -- src include gen
        if ($LASTEXITCODE -or !$changed) { throw 'Expected tracked changes to coost sources' }
        $report.library = 'working-tree experiment'
        $report.overlay = @{}
        foreach ($file in $changed) {
            $report.overlay[$file] = (Get-FileHash -LiteralPath "../coost/$file").Hash
            Copy-Item -LiteralPath "../coost/$file" -Destination "$Work/coost/$file" -Force
        }
    }
    Copy-Item "$project/include" "$Work/coost-project" -Recurse
    Set-Location "$Work/coost-docs"
    . ./scripts/environment.ps1
    if ($Toolchain -eq 'mingw') {
        $sdk = Split-Path -Parent (Split-Path -Parent (Get-Command g++).Source)
        $platform = @('-p','mingw','-a','x86_64',"--mingw=$sdk")
        $expected = '^MinGW-w64 GCC .+ mingw-x86_64-'
        $runtime = 'bits=64 crt=mingw checked-stl _DEBUG'
    } else {
        $platform = @('-p','windows','-a','x64')
        $expected = '^MSVC .+ windows-x64-'
        $runtime = 'bits=64 crt=MDd iterators=0 _DEBUG'
    }
    $buildMode = if ($Mode -eq 'heob') { 'debug' } else { $Mode }
    Invoke-Step configure xmake (@('f') + $platform + @('-m',$buildMode,'-o',$build))
    if ($Mode -eq 'asan') {
        $vs = & "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.ASAN -property installationPath
        if (!$vs) { throw 'Install Visual Studio C++ AddressSanitizer' }
        $dll = Get-Item "$vs/VC/Tools/MSVC/*/bin/Hostx64/x64/clang_rt.asan_dynamic-x86_64.dll" |
            Sort-Object FullName -Descending | Select-Object -First 1
        if (!$dll) { throw 'Missing x64 ASan runtime' }
        $env:PATH = "$($dll.Directory.FullName);$env:PATH"
        $report.sanitizer = $dll.FullName
        $runtime = 'bits=64 crt=MD iterators=0 asan'
        Invoke-Step control-build xmake @('build','asan_probe')
        Invoke-Step control pwsh @('-NoProfile','-File','scripts/check-asan.ps1','-Build',$build,'-ControlOnly')
        $report.control = 'rejected'
        Invoke-Step compile xmake @('build','-j','6','api_tests')
    } else {
        Invoke-Step compile xmake @('build','-j','6')
    }
    $report.stage = 'identity'
    foreach ($arg in 'build-info','runtime-info') {
        $value = & "$build/bin/api_tests.exe" "--$arg" 2> "$reports/$arg.log"
        if ($LASTEXITCODE) { throw "Cannot read $arg. See $reports/$arg.log" }
        $report[$arg] = $value
    }
    if ($report['build-info'] -cnotmatch ($expected + $buildMode + ' __cplusplus=[0-9]+$') -or
        $report['runtime-info'] -cne $runtime) { throw 'Unexpected diagnostic compiler or runtime' }
    if ($Mode -eq 'asan') {
        Invoke-Step instrumented pwsh @('-NoProfile','-File','scripts/check-asan.ps1','-Build',$build)
    } else {
        Invoke-Step npos "$build/bin/npos_probe.exe" @()
        $report.npos = 'passed'
        Invoke-Step runner xmake @('verify-runner')
        Invoke-Step check pwsh @('-NoProfile','-File','scripts/run.ps1','debug-check')
        if ($Mode -eq 'heob') {
            Invoke-Step control-build xmake @('build','heob_probe')
            $report.status = 'passed'
            return
        }
        if ($DeferComparison) {
            # Independent CI workers meet only in the mandatory matrix job.
            $report.stage = 'awaiting-matrix'
            $report.status = 'passed'
            return
        }
        $report.stage = 'compare'
        $baseline = Get-Content "$Release/reports/build.json" -Raw | ConvertFrom-Json
        if ($baseline.docs -cne $docs -or $baseline.coost -cne $pin -or $baseline.toolchain -cne $Toolchain -or
            $baseline.compiler -cne ($report['build-info'] -creplace '-debug ', '-release ')) {
            throw 'Mismatched Release revision or compiler'
        }
        $report.release = $baseline.compiler
        & ./scripts/compare-modes.ps1 -Release $Release -DebugRoot $build
    }
    $report.status = 'passed'
} catch {
    $report.error = $_.Exception.Message
    throw
} finally {
    $report | ConvertTo-Json | Set-Content "$reports/diagnostics.json"
    Write-Host "$Mode $($report.status): $reports/diagnostics.json"
}
