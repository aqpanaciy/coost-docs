# SPDX-License-Identifier: MIT
# Run in a separate pwsh process against a fresh diagnostics.ps1 -Mode heob build.
param(
    [Parameter(Mandatory)][string]$Work,
    [Parameter(Mandatory)][string]$Tool,
    [string]$Test,
    [ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Session = 'heob'
)
$ErrorActionPreference = 'Stop'
$Work = (Resolve-Path $Work).Path
$Tool = (Resolve-Path $Tool).Path
Set-Location "$PSScriptRoot/.."
. ./scripts/test-runner.ps1
$build = "$Work/coost-project/build"
$bin = "$build/bin"
$exe = "$bin/api_tests.exe"
$out = "$Work/$Session-reports"
$env:TEMP = (New-Item -ItemType Directory "$Work/$Session-temp").FullName
New-Item -ItemType Directory $out | Out-Null
$options = @('-l2','-E0','-oheob.txt','-xheob.xml')
$timer = [Diagnostics.Stopwatch]::StartNew()
$rows = [Collections.Generic.List[object]]::new()
$summary = [ordered]@{
    status='failed'; stage='identity'; options=$options; controls=@{}; selection=$Test
    run=$env:GITHUB_RUN_ID; attempt=$env:GITHUB_RUN_ATTEMPT
}

function Read-HeobReport($Run, $Text, $Xml) {
    if ($Run.Timeout) { return 'timeout' }
    if (!$Text -or !$Xml) { return 'missing' }
    try { [xml]$doc = $Xml } catch { return 'invalid' }
    if (!$doc.SelectSingleNode('/valgrindoutput[tool="heob"]/status[last()][state="FINISHED"]') -or
        !$doc.SelectSingleNode('/valgrindoutput/status[1][state="RUNNING"]') -or
        $Text -notmatch '(?m)^exit code: (-?\d+) ' -or [long]$Matches[1] -ne $Run.Exit -or
        $Text -notmatch '(?m)^process exit time: ') { return 'invalid' }
    if ($doc.SelectNodes('//error').Count) { return 'signal' }
    if ($Text -notmatch '(?m)^(no leaks found|leaks \((indirectly )?reachable\):)' -or
        $Text -match '(?m)^leaks \((?!(indirectly )?reachable\))') { return 'invalid' }
    return 'clear'
}

function Invoke-Observed($Program, [string[]]$Arguments, $Id, $Seconds=45) {
    $run = Invoke-Isolated "$Tool/heob64.exe" ($options + $Program + $Arguments) $Seconds
    $txt = Get-Content "$($run.Dir)/heob.txt" -Raw -ErrorAction SilentlyContinue
    $xml = Get-Content "$($run.Dir)/heob.xml" -Raw -ErrorAction SilentlyContinue
    $state = Read-HeobReport $run $txt $xml
    # heob also writes its startup banner to stdout. Remove only a verified copy.
    $banner = '^\r?\napplication: [^\n]+\ncommand line: [^\n]+\ndirectory: [^\n]+\nPID: [^\n]+\nprocess creation time: [^\n]+\nstdout: [^\n]+\nstderr: [^\n]+\n\r?\n'
    if ($run.Out -cmatch $banner -and $txt -and
        $txt.Replace([string][char]13,'').StartsWith($Matches[0].TrimEnd().Replace([string][char]13,''),[StringComparison]::Ordinal)) {
        $run.Out = $run.Out.Substring($Matches[0].Length)
    }
    # Keep raw files local. Export only the diagnostic body and stack basenames.
    if ($txt -match '(?s)system start time: [^\n]+\n(.*)') {
        $body = $Matches[1] -replace '(?im)[a-z]:[\\/][^\r\n]*[\\/]', ''
        $body | Set-Content "$out/$Id.txt"
    } elseif (!$run.Timeout) { $state = 'invalid' }
    if ($state -in 'clear','signal') {
        [xml]$doc = $xml
        foreach ($node in $doc.SelectNodes('//preamble|//args|//pid|//ppid|//dir')) {
            [void]$node.ParentNode.RemoveChild($node)
        }
        foreach ($node in $doc.SelectNodes('//obj|//file')) {
            $node.InnerText = [IO.Path]::GetFileName($node.InnerText)
        }
        $doc.Save("$out/$Id.xml")
    }
    [pscustomobject]@{ Run=$run; State=$state; Reachable=($txt -match '(?m)^leaks \(reachable\):') }
}

function Confirm-Control($Name, $Condition) {
    $summary.controls[$Name] = [bool]$Condition
    if (!$Condition) { throw "Unexpected heob control result: $Name" }
}

function Test-Controls {
    $clean = Invoke-Observed "$bin/heob_probe.exe" @('clean') clean
    Confirm-Control clean ($clean.State -eq 'clear' -and !$clean.Run.Exit)
    $text = Get-Content "$($clean.Run.Dir)/heob.txt" -Raw
    foreach ($bad in @($null,'','<broken','<valgrindoutput/>')) {
        if ((Read-HeobReport $clean.Run $text $bad) -notin 'missing','invalid') { throw 'Accepted bad XML' }
    }
    Confirm-Control reports ((Read-HeobReport $clean.Run '' '<x/>') -eq 'missing')
    $leak = Invoke-Observed "$bin/heob_probe.exe" @('leak') leak
    [xml]$doc = Get-Content "$out/leak.xml" -Raw
    Confirm-Control leak ($leak.State -eq 'signal' -and !$leak.Run.Exit -and
        $doc.SelectNodes('//error').Count -eq 1 -and
        $doc.SelectSingleNode('//error[kind="Leak_DefinitelyLost"]/xwhat[leakedblocks="1"]'))
    $summary.sourceLine = [bool]$doc.SelectSingleNode('//frame[fn="main" and file="heob_probe.cc" and line>0]')
    $probe = "$bin/runner_probes.exe"
    $case = Get-TestCatalog $probe | Where-Object name -CEQ '[probe] fail'
    $fail = Invoke-Observed $probe @('--reporters=xml',"--test-case=$($case.name)",'--out=result.xml') fail
    $result = Invoke-TestCase $probe $case -Captured $fail.Run
    Confirm-Control assertion ($fail.State -eq 'clear' -and $result.Status -eq 'fail' -and $result.Exit -eq 1)
    $timeout = Invoke-Observed $probe @('--test-case=[probe] timeout') timeout 2
    Confirm-Control timeout ($timeout.State -eq 'timeout' -and $timeout.Run.Err.Contains('phase=waiting'))
}

try {
    $meta = Get-Content "$build/reports/diagnostics.json" -Raw | ConvertFrom-Json
    $toolInfo = Get-Content "$Tool/tool.json" -Raw | ConvertFrom-Json
    $summary.tool = $toolInfo
    $summary.debug = $meta | Select-Object docs,coost,toolchain,library,build-info,runtime-info
    $summary.workingTree = [bool](git status --porcelain)
    if ($meta.status -ne 'passed' -or $meta.mode -ne 'heob' -or $meta.library -ne 'pinned' -or
        $meta.docs -cne (git rev-parse HEAD) -or $meta.coost -cne (Get-Content scripts/coost.rev -Raw).Trim() -or
        $meta.'build-info' -cne (& $exe --build-info) -or
        $toolInfo.heob -cne (Get-Content scripts/heob.rev -Raw).Trim() -or
        $toolInfo.heob -cne (git -C $Tool rev-parse HEAD) -or
        $toolInfo.dwarfstack -cne (git -C $Tool rev-parse HEAD:dwarfstack) -or
        $toolInfo.exe -cne (Get-FileHash "$Tool/heob64.exe").Hash -or
        $toolInfo.dll -cne (Get-FileHash "$Tool/dwarfstack64.dll").Hash) { throw 'Diagnostic input mismatch' }
    $summary.stage = 'controls'
    Test-Controls
    $summary.stage = 'catalog'
    $catalog = @(Get-TestCatalog $exe)
    $base = (Get-Content "$build/reports/summary.json" -Raw | ConvertFrom-Json).results
    Assert-TestRun $base
    if (!$catalog.Count -or (Compare-Object $catalog.name $base.Name -CaseSensitive)) { throw 'Catalog mismatch' }
    if ($Test) { $catalog = @($catalog | Where-Object name -CEQ $Test) }
    if (!$catalog.Count) { throw 'Empty selection' }
    $summary.selected = $catalog.Count
    $expected = Get-Content tests/process-output.json -Raw | ConvertFrom-Json -AsHashtable
    $expressions = @{}
    foreach ($row in Import-Csv coverage/api.csv) {
        if ($row.ExpectedExpression) { $expressions[$row.Test] = $row.ExpectedExpression }
    }
    $summary.stage = 'suite'
    foreach ($item in $catalog) {
        $id = '{0:D4}' -f ($rows.Count + 1)
        $name = $item.name
        $reference = $base | Where-Object Name -CEQ $name
        $row = [ordered]@{ id=$id; name=$name; baseline=$reference.Status; status='error'
            assertions=0; heob='error'; reachable=$false; matched=$false }
        try {
            if ($item.skipped -eq 'true') {
                $row.heob = 'skipped'
                $row.status = 'skip'
            } else {
                $obs = Invoke-Observed $exe @('--reporters=xml',"--test-case=$name",'--out=result.xml') $id
                $row.heob = $obs.State
                $row.reachable = $obs.Reachable
                $result = Invoke-TestCase $exe $item $expressions[$name] -ExpectedOutput $expected[$name] -Captured $obs.Run
                $row.status = $result.Status
                $row.assertions = $result.Assertions
            }
            $row.matched = $row.status -ceq $reference.Status -and $row.assertions -eq $reference.Assertions -and
                $row.heob -in 'clear','skipped' -and $row.status -in 'pass','skip','xfail'
        } catch {
            $_ | Out-File "$env:TEMP/$id.log"
        }
        $rows.Add([pscustomobject]$row)
        $row | ConvertTo-Json -Compress | Add-Content "$out/results.jsonl"
    }
    Assert-TestRun $rows
    if ($rows.Count -ne $catalog.Count -or ($rows | Where-Object { !$_.matched })) { throw 'heob comparison failed' }
    $summary.status = 'passed'
} finally {
    $summary.seconds = [math]::Round($timer.Elapsed.TotalSeconds,2)
    $summary.counts = @{}
    foreach ($group in $rows | Group-Object status) { $summary.counts[$group.Name] = $group.Count }
    $summary.checked = $rows.Count
    $summary.mismatches = @($rows | Where-Object { !$_.matched }).Count
    $summary.heob = @{}
    foreach ($group in $rows | Group-Object heob) { $summary.heob[$group.Name] = $group.Count }
    $summary.assertions = ($rows | Measure-Object assertions -Sum).Sum
    $summary.reachable = @($rows | Where-Object reachable).Count
    $summary | ConvertTo-Json -Depth 6 | Set-Content "$out/summary.json"
    Write-Host "heob $($summary.status): $out/summary.json"
}
