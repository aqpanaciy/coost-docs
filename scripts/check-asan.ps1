# SPDX-License-Identifier: MIT
# Run only in the private instrumented workspace.
param([Parameter(Mandatory)][string]$Build, [switch]$ControlOnly)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/test-runner.ps1"
$reports = "$Build/reports"
New-Item $reports -ItemType Directory -Force | Out-Null
$control = Invoke-TestCase "$Build/bin/asan_probe.exe" ([pscustomobject]@{
    name='[probe] asan'; filename='scripts/asan_probe.cc'; skipped='false'
}) '' 30
$control | ConvertTo-Json | Set-Content "$reports/asan-control.json"
$rejected = $false
try { Assert-TestRun @($control) } catch { $rejected = $true }
if (!$rejected -or $control.Status -ne 'error' -or !$control.Exit -or
    $control.Detail -notmatch 'asan_probe: one byte beyond malloc' -or
    $control.Detail -notmatch 'ERROR: AddressSanitizer: heap-buffer-overflow' -or
    $control.Detail -notmatch 'WRITE of size 1') {
    throw 'Expected an ASan report and runner rejection of the negative control'
}
Write-Host "ASan negative control rejected (exit $($control.Exit))"
if ($ControlOnly) { return }
$exe = "$Build/bin/api_tests.exe"
$catalog = @(Get-TestCatalog $exe)
$cases = @(foreach ($module in 'strings','json','containers','memory','callbacks') {
    $group = @($catalog | Where-Object { $_.name.Split(']')[1] -ceq "[$module" })
    if (!$group.Count) { throw "Missing module $module" }
    $group
})
# Exercise one real stack switch and one subprocess separately from the core modules.
foreach ($name in '[contract][system] process identity and paths agree with Windows',
                 '[contract][coroutines] sleeping yields the only scheduler to a ready peer',
                 '[characterization][cli] invalid number stops parsing') {
    $case = @($catalog | Where-Object name -CEQ $name)
    if ($case.Count -ne 1) { throw "Missing boundary case $name" }
    $cases += $case
}
$results = @(foreach ($case in $cases) {
    Invoke-TestCase $exe $case '' 30
})
Write-TestReport $results $reports 'asan'
Assert-TestRun $results
if ($results | Where-Object Status -ne pass) { throw 'ASan requires a pass for every selected test' }
