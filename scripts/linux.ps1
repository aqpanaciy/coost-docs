# SPDX-License-Identifier: MIT
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateSet('gcc','clang')][string]$Toolchain,
    [Parameter(Mandatory)][ValidateSet('release','debug')][string]$Mode,
    [ValidateRange(1,128)][int]$Jobs = 6,
    [switch]$Full
)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
if (!$IsLinux) { throw 'Run this script under Linux' }
Set-Location "$PSScriptRoot/.."
. "$PSScriptRoot/test-runner.ps1"
$Toolchain = $Toolchain.ToLowerInvariant()
$Mode = $Mode.ToLowerInvariant()
$build = [IO.Path]::GetFullPath("$PSScriptRoot/../../coost-project/build/linux/$Toolchain/$Mode")
$bin = "$build/bin"
$reports = if ($Full) { "$build/reports" } else { "$build/smoke" }
$env:XMAKE_CONFIGDIR = "$build/config"
$env:XMAKE_GLOBALDIR = "$build/global"
$env:TEMP = $env:TMP = $env:TMPDIR = "$build/tmp"
New-Item -ItemType Directory -Force $reports,$env:TEMP,$env:XMAKE_CONFIGDIR,$env:XMAKE_GLOBALDIR | Out-Null

# Invalidate earlier success before overwriting any part of this report.
@{ status = 'running' } | ConvertTo-Json | Set-Content "$reports/build.json"

function Assert-Revision($Expected) {
    $actual = git -C ../coost rev-parse HEAD
    if ($Expected -cnotmatch '^[0-9a-f]{40}$' -or $actual -cne $Expected) {
        throw "Revision mismatch: expected $Expected, found $actual"
    }
    if (git -C ../coost status --porcelain) { throw 'Dirty coost checkout' }
}

function Assert-Binary($Name, $ExpectedMode) {
    $info = Invoke-Isolated "$bin/$Name" @('--build-info')
    $runtime = Invoke-Isolated "$bin/$Name" @('--runtime-info')
    foreach ($run in $info,$runtime) {
        if ($run.Exit -or $run.Timeout -or $run.Err) { throw "Cannot inspect $Name" }
    }
    $flags = if ($ExpectedMode -eq 'debug') { 'checked-stl _DEBUG' } else { 'optimized NDEBUG' }
    if ($info.Out.Trim() -cne "$compiler linux-x86_64-$ExpectedMode __cplusplus=201703" -or
        $runtime.Out.Trim() -cnotmatch "^bits=64 x86_64 libstdc\+\+=\d+ $flags$") {
        throw "Build mismatch: $($info.Out) $($runtime.Out)"
    }
    [ordered]@{ build=$info.Out.Trim(); runtime=$runtime.Out.Trim() }
}

function Assert-Rejected([scriptblock]$Action, $Prefix) {
    try { & $Action | Out-Null }
    catch {
        if (!$_.Exception.Message.StartsWith($Prefix)) { throw }
        return
    }
    throw "Negative control accepted: $Prefix"
}

$pin = (Get-Content -Raw scripts/coost.rev).Trim()
Assert-Revision $pin
Assert-Rejected { Assert-Revision ('0' * 40) } 'Revision mismatch:'
$compiler = if ($Toolchain -eq 'gcc') { "GCC $(g++ -dumpfullversion)" } else { "Clang $(clang++ -dumpversion)" }
& "$PSScriptRoot/setup-doctest.ps1"
xmake f -p linux -a x86_64 -m $Mode "--toolchain=$Toolchain" -o $build
xmake build -j $Jobs
xmake build -j $Jobs runner_probes

$listings = @(Get-ChildItem snippets -Recurse -Filter '*.cc' | ForEach-Object { "$($_.BaseName)_example" })
foreach ($name in $listings + @('gen','api_tests','runner_probes','system_probe')) {
    /usr/bin/test -x "$bin/$name"
}
foreach ($schema in 'orders','records') {
    /usr/bin/test -s "$build/generated/$schema.h"
}
$api = Assert-Binary api_tests $Mode
$probes = Assert-Binary runner_probes $Mode
$other = if ($Mode -eq 'debug') { 'release' } else { 'debug' }
Assert-Rejected { Assert-Binary api_tests $other } 'Build mismatch:'

# Exercise UTF-8 paths, spaces and child-specific temporary directories.
$env:TEMP = $env:TMP = $env:TMPDIR = "$build/tmp/smoke µ"
New-Item -ItemType Directory -Force $env:TEMP | Out-Null
Test-Runner "$bin/runner_probes" "$reports/probes"
$catalog = @(Get-TestCatalog "$bin/api_tests")
$catalog.name | Sort-Object -CaseSensitive | Set-Content "$reports/catalog.txt"
if ($Full) {
    . "$PSScriptRoot/coverage.ps1"
    . "$PSScriptRoot/listings.ps1"
    & "$PSScriptRoot/check-generator.ps1" -Build $build
    python3 -B scripts/linux_fixtures.py $build $Toolchain
    $index = Read-CoverageIndex $catalog "$reports/linux-api.csv"
    $outputs = Test-Listings $build $reports $catalog 'all'
    if ($index.Where({ $_.ExpectedExpression })) { throw 'Review Linux expected failures before running' }
    $results = @(foreach ($case in $catalog) {
        Invoke-TestCase "$bin/api_tests" $case -ExpectedOutput $outputs[$case.name]
    })
    Write-TestReport $results $reports 'all'
    Write-CoverageReport $index $results $reports "$reports/linux-overloads.csv"
    $missing = Import-Csv "$reports/scenarios.csv" | Where-Object {
        $_.Role -eq 'Direct' -and $_.Result -ne 'pass' -and
            !($_.Header -eq 'mem.h' -and $_.Line -eq '390' -and $_.Result -eq 'not-applicable')
    }
    if ($missing) { throw "Unconfirmed Linux scenarios: $($missing.Scenario -join ', ')" }
    Assert-TestRun $results
    if ($results.Where({ $_.Status -ne 'pass' })) { throw 'Incomplete Linux catalog' }

    # Repeat timing-sensitive groups in fresh processes, including the slow calendar cases.
    $timed = @($catalog | Where-Object {
        $_.filename -match 'tests[\\/](concurrency|network)[\\/]' -or $_.name -match '\[system\]'
    })
    foreach ($attempt in 2,3) {
        $repeat = @(foreach ($case in $timed) {
            Invoke-TestCase "$bin/api_tests" $case -ExpectedOutput $outputs[$case.name]
        })
        Write-TestReport $repeat "$reports/repeat-$attempt" 'timing'
        Assert-TestRun $repeat
        if ($repeat.Where({ $_.Status -ne 'pass' })) { throw 'Incomplete Linux repeat' }
    }
} else {
    $outputs = Get-Content -Raw tests/process-output.json | ConvertFrom-Json -AsHashtable
    foreach ($name in 'hello_example','orders_example') {
        $run = Invoke-Isolated "$bin/$name" @()
        $run | ConvertTo-Json | Set-Content "$reports/$name.json"
        $difference = Get-OutputDifference $run $outputs[$name]
        if ($run.Exit -or $run.Timeout -or $difference) { throw "$name failed: $difference" }
    }
    $case = @($catalog | Where-Object name -CEQ '[contract][strings] append preserves bytes after an embedded zero')
    if ($case.Count -ne 1) { throw 'Missing smoke test' }
    $results = @(Invoke-TestCase "$bin/api_tests" $case[0])
    Write-TestReport $results $reports 'linux-smoke'
    Assert-TestRun $results
}
Assert-Revision $pin
[ordered]@{
    status = 'passed'
    suite = if ($Full) { 'full' } else { 'smoke' }
    docs = git rev-parse HEAD
    modified = [bool](git status --porcelain)
    coost = $pin
    api = $api
    probes = $probes
    listings = $listings.Count
    discovered = $catalog.Count
    rejected = @('wrong revision','wrong mode')
} | ConvertTo-Json -Depth 4 | Set-Content "$reports/build.json"
Write-Host "$($api.build) $($api.runtime) listings=$($listings.Count) discovered=$($catalog.Count)"
