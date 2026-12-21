# SPDX-License-Identifier: MIT
param([Parameter(Mandatory)][string]$Release, [Parameter(Mandatory)][string]$DebugRoot)
$ErrorActionPreference = 'Stop'
$report = [ordered]@{status='failed'; differences=@()}
function Read-Run($Root) {
    $summary = Get-Content "$Root/reports/summary.json" -Raw | ConvertFrom-Json
    $cases = [Collections.Generic.Dictionary[string,string]]::new([StringComparer]::Ordinal)
    foreach ($r in $summary.results) {
        $skip = $r.Name -ceq '[contract][files] symbolic link points to a separate file' -and
            $r.Status -ceq 'skip' -and $r.Detail -ceq 'SKIP: Windows 1314 (ERROR_PRIVILEGE_NOT_HELD)'
        if (!$skip -and $r.Status -cne 'pass') { throw "$Root unexpected $($r.Status): $($r.Name)" }
        $cases.Add($r.Name,"$($r.Status)/$($r.Assertions)/$($r.Exit)")
    }
    if ($summary.group -ne 'all' -or !$cases.Count -or $summary.cases -ne $cases.Count) {
        throw "Incomplete run in $Root"
    }
    $listings = @(Get-ChildItem "$Root/reports/listings" -Filter '*.json' -File)
    foreach ($item in $listings) {
        $run = Get-Content -LiteralPath $item.FullName -Raw | ConvertFrom-Json
        if ($run.Timeout -or $run.Exit -ne 0) { throw "Listing failed: $item" }
        $cases.Add("listing/$($item.BaseName)", 'pass')
    }
    $generator = @(Get-Content "$Root/reports/generator.json" -Raw | ConvertFrom-Json)
    foreach ($g in $generator) {
        if ($g.Result -ne 'pass') { throw "Generator failed: $($g.Input)" }
        $cases.Add("generator/$($g.Input)", "$($g.Result)/$($g.Exit)/$($g.Header)")
    }
    if (!$listings.Count -or !$generator.Count) { throw "Missing listings or generator in $Root" }
    return $cases
}
try {
    $a = Read-Run $Release
    $b = Read-Run $DebugRoot
    $report.differences = @(foreach ($name in (@($a.Keys) + @($b.Keys) | Sort-Object -Unique -CaseSensitive)) {
        if (!$a.ContainsKey($name) -or !$b.ContainsKey($name) -or $a[$name] -cne $b[$name]) {
            [ordered]@{name=$name; release=$a[$name]; debug=$b[$name]}
        }
    })
    $summary = Get-Content "$DebugRoot/reports/summary.json" -Raw | ConvertFrom-Json
    $report.tests = $summary.counts
    $report.assertions = $summary.assertions
    $report.listings = @($b.Keys | Where-Object { $_.StartsWith('listing/') }).Count
    $report.generator = @($b.Keys | Where-Object { $_.StartsWith('generator/') }).Count
    if ($report.differences.Count) { throw 'Debug and Release outcomes differ' }
    $report.status = 'passed'
} catch {
    $report.error = $_.Exception.Message
    throw
} finally {
    $report | ConvertTo-Json -Depth 6 | Set-Content "$DebugRoot/reports/modes.json"
}
