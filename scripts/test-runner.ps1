# SPDX-License-Identifier: MIT
# Each child gets fresh process state, a working directory and a time limit.
function Invoke-Isolated($Exe, [string[]]$Arguments, [int]$Seconds = 15, [string]$Terminal) {
    $dir = New-Item -ItemType Directory -Path (Join-Path $env:TEMP ([guid]::NewGuid().ToString('N')))
    $proc = [Diagnostics.Process]::new()
    $info = $proc.StartInfo
    $info.FileName = $Exe
    $info.WorkingDirectory = $dir.FullName
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $true
    $info.RedirectStandardOutput = $info.RedirectStandardError = $true
    foreach ($key in 'TMP','TEMP','TMPDIR') { $info.Environment[$key] = $dir.FullName }
    if ($Terminal) { $info.Environment['TERM'] = $Terminal }
    foreach ($arg in $Arguments) { $info.ArgumentList.Add($arg) }
    try {
        if (!$proc.Start()) { throw "Cannot start $Exe" }
        $stdout = $proc.StandardOutput.ReadToEndAsync()
        $stderr = $proc.StandardError.ReadToEndAsync()
        $timeout = !$proc.WaitForExit(1000 * $Seconds)
        if ($timeout) {
            $proc.Kill($true)
            if (!$proc.WaitForExit(5000)) { throw "Cannot stop $Exe" }
        }
        if (!$stdout.Wait(2000) -or !$stderr.Wait(2000)) { throw "I/O timeout in $Exe" }
        [pscustomobject]@{ Exit=$proc.ExitCode; Timeout=$timeout; Out=$stdout.Result
            Err=$stderr.Result; Dir=$dir.FullName }
    } finally { $proc.Dispose() }
}

function Get-TestCatalog($Exe) {
    $run = Invoke-Isolated $Exe @('--reporters=xml','--list-test-cases','--no-skip','--out=list.xml')
    if ($run.Exit -or $run.Timeout) { throw "Test discovery failed: $($run.Err)" }
    [xml]$list = Get-Content -Raw (Join-Path $run.Dir list.xml)
    $items = $list.SelectNodes('/doctest/TestCase')
    $names = @{}
    foreach ($item in $items) {
        if ($item.name -match '[*,?]' -or $names.ContainsKey($item.name)) {
            throw "Use a unique literal doctest name without filter metacharacters: $($item.name)"
        }
        $names[$item.name] = $true
        $item
    }
}

function Get-OutputDifference($Run, $Expected) {
    foreach ($stream in 'Out','Err') {
        $actual = $Run.$stream.Replace("`r`n","`n")
        if ($stream -eq 'Err' -and $Expected.Contains('ErrPattern')) {
            if ($actual -cnotmatch $Expected.ErrPattern) { return "Unexpected stderr: $actual" }
            continue
        }
        if (!$actual.Equals($Expected[$stream], [StringComparison]::Ordinal)) {
            return "Unexpected $stream stream: $(ConvertTo-Json -InputObject $actual -Compress) expected $(ConvertTo-Json -InputObject $Expected[$stream] -Compress)"
        }
    }
}

function Invoke-TestCase($Exe, $Case, [string]$ExpectedExpression, [int]$Seconds = 15, $ExpectedOutput, $Captured) {
    $name = $Case.name
    $result = [pscustomobject]@{ Name=$name; Source=$Case.filename.Replace('\','/')
        Status='skip'; Assertions=0; Detail='doctest::skip'; Exit=$null; Directory=$null }
    if ($Case.skipped -eq 'true') { return $result }
    $run = if ($Captured) { $Captured } else {
        Invoke-Isolated $Exe @('--reporters=xml',"--test-case=$name",'--out=result.xml') $Seconds
    }
    $result.Exit = $run.Exit
    $result.Directory = $run.Dir
    $result.Status = 'error'
    $result.Detail = "exit=$($run.Exit) $($run.Err)"
    if ($run.Timeout) {
        $result.Status = 'timeout'
        $result.Detail = "Exceeded $Seconds seconds. $name. $($run.Err.Trim())"
        return $result
    }
    try {
        [xml]$doc = Get-Content -Raw (Join-Path $run.Dir result.xml)
        $active = $doc.SelectNodes('//TestCase[not(@skipped="true")]')
        if ($active.Count -ne 1 -or $active[0].name -cne $name) { throw 'Expected exactly one matching case' }
        $stats = $active[0].OverallResultsAsserts
        $result.Assertions = [int]$stats.successes + [int]$stats.failures
        if (!$stats -or !$result.Assertions) { throw 'No completed assertions' }
        if ($run.Exit -eq 0 -and $stats.test_case_success -eq 'true' -and [int]$stats.failures -eq 0) {
            $result.Status = if ($ExpectedExpression) { 'xpass' } else { 'pass' }
            $result.Detail = if ($ExpectedExpression) { "Expected failure: $ExpectedExpression" } else { '' }
        } elseif ($run.Exit -eq 1 -and $stats.test_case_success -eq 'false') {
            $failed = $active[0].SelectNodes('Expression[@success="false"]')
            $result.Status = 'fail'
            $result.Detail = $active[0].InnerText.Trim()
            if ($ExpectedExpression -and $failed.Count -eq 1 -and [int]$stats.failures -eq 1 -and
                $failed[0].Original.Trim() -ceq $ExpectedExpression) { $result.Status = 'xfail' }
        }
    } catch { $result.Detail += ' Missing or incomplete doctest report' }
    if ($result.Status -eq 'pass' -and $name -ceq '[contract][files] symbolic link points to a separate file' -and
        $run.Out.TrimEnd() -ceq 'SKIP: Windows 1314 (ERROR_PRIVILEGE_NOT_HELD)') {
        $result.Status = 'skip'
        $result.Detail = $run.Out.TrimEnd()
    }
    if ($ExpectedOutput -and $result.Status -eq 'pass') {
        $difference = Get-OutputDifference $run $ExpectedOutput
        if ($difference) {
            $result.Status = 'fail'
            $result.Detail = $difference
        }
    }
    return $result
}

function Write-TestReport($Results, $Directory, $Group) {
    New-Item -ItemType Directory -Force $Directory | Out-Null
    $counts = [ordered]@{}
    foreach ($status in 'pass','fail','skip','xfail','xpass','error','timeout') {
        $counts[$status] = @($Results | Where-Object Status -eq $status).Count
    }
    $assertions = [int]($Results | Measure-Object Assertions -Sum).Sum
    foreach ($case in $Results) {
        if ($case.Status -in 'pass','skip','xfail' -or !$case.Directory) { continue }
        $dest = "$Directory/failures/$(Split-Path $case.Directory -Leaf)"
        New-Item -ItemType Directory -Force $dest | Out-Null
        $case | ConvertTo-Json | Set-Content "$dest/case.json"
        Get-ChildItem $case.Directory -File -Recurse -Include *.xml,*.log,*.fatal,diagnostic.txt |
            Copy-Item -Destination $dest
    }
    $summary = [ordered]@{ group=$Group; cases=$Results.Count; assertions=$assertions; counts=$counts; results=$Results }
    if ($Group -eq 'all' -and (Test-Path .git) -and (Test-Path ../coost/.git)) {
        $summary.docs = git rev-parse HEAD
        if ($LASTEXITCODE) { throw 'Cannot identify the documentation test revision' }
        $summary.coost = git -C ../coost rev-parse HEAD
        if ($LASTEXITCODE) { throw 'Cannot identify the library test revision' }
    }
    $summary | ConvertTo-Json -Depth 5 | Set-Content "$Directory/summary.json"
    [xml]$xml = '<testsuites><testsuite name="coost-docs"/></testsuites>'
    $suite = $xml.testsuites.testsuite
    $suite.SetAttribute('tests', [string]$Results.Count)
    $suite.SetAttribute('assertions', [string]$assertions)
    $suite.SetAttribute('failures', [string]($counts.fail + $counts.xpass))
    $suite.SetAttribute('errors', [string]($counts.error + $counts.timeout))
    $suite.SetAttribute('skipped', [string]($counts.skip + $counts.xfail))
    foreach ($item in $Results) {
        $node = $suite.AppendChild($xml.CreateElement('testcase'))
        $node.SetAttribute('classname', $item.Source)
        $node.SetAttribute('name', $item.Name)
        $node.SetAttribute('status', $item.Status)
        if ($item.Status -eq 'pass') { continue }
        $kind = switch ($item.Status) {
            { $_ -in 'skip','xfail' } { 'skipped' }
            { $_ -in 'error','timeout' } { 'error' }
            default { 'failure' }
        }
        $child = $node.AppendChild($xml.CreateElement($kind))
        $child.SetAttribute('type',$item.Status)
        $child.InnerText = $item.Detail
        Write-Host "$($item.Status): $($item.Name) $($item.Detail)"
    }
    $xml.Save("$Directory/unit-tests.xml")
    Write-Host "$Group cases=$($Results.Count) assertions=$assertions" ($counts | ConvertTo-Json -Compress)
}

function Assert-TestRun($Results) {
    if (!$Results.Count) { throw 'No matching tests' }
    if (!($Results | Where-Object Status -ne 'skip')) { throw 'No active tests' }
    if ($Results | Where-Object Status -notin 'pass','skip','xfail') { throw 'Test run failed' }
}

function Test-Runner($Exe, $Directory) {
    $original = $env:COOST_PROBE
    $wanted = @{ fail='fail'; xfail='xfail'; xpass='xpass'; skip='skip'
        crash='error'; timeout='timeout'; isolation='pass' }
    $catalog = @(Get-TestCatalog $Exe)
    $results = @(foreach ($case in $catalog) {
        $id = $case.name.Split(' ')[1]
        $expected = if ($id -in 'xfail','xpass') { '2 + 2 == 5' }
        $limit = if ($id -eq 'timeout') { 1 } else { 15 }
        Invoke-TestCase $Exe $case $expected $limit
    })
    Write-TestReport $results $Directory 'runner-probes'
    $sample = @{Out=''; Err="time=23 us`n"}
    $pattern = @{Out=''; ErrPattern='^time=\d+ us\n$'}
    if (Get-OutputDifference $sample $pattern) { throw 'Variable timing was rejected' }
    $sample.Err = "missing`n"
    if (!(Get-OutputDifference $sample $pattern)) { throw 'Missing timing was accepted' }
    $wrongOutput = Invoke-TestCase $Exe ($catalog | Where-Object name -eq '[probe] isolation') '' -ExpectedOutput @{Out="missing`n"; Err=''}
    if ($wrongOutput.Status -ne 'fail' -or $wrongOutput.Detail -notlike 'Unexpected Out stream*') {
        throw 'Missing process output was accepted'
    }
    $mismatch = Invoke-TestCase $Exe ($catalog | Where-Object name -eq '[probe] fail') '2 + 2 == 6'
    if ($mismatch.Status -ne 'fail') { throw 'An unrelated failure was accepted' }
    $dirs = @($results.Directory | Where-Object { $_ } | Sort-Object -Unique)
    if ($dirs.Count -ne $results.Count - 1) { throw 'Case directories were reused' }
    foreach ($id in $wanted.Keys) {
        $result = $results | Where-Object Name -eq "[probe] $id"
        if ($result.Status -ne $wanted[$id]) { throw "Unexpected classification: $id" }
        if ($id -eq 'crash' -and (!$result.Exit -or $result.Detail -notmatch 'probe: abort')) {
            throw 'Missing crash diagnostic'
        }
        if ($id -eq 'timeout' -and $result.Detail -notmatch 'schedulers=4 phase=waiting') {
            throw 'Missing timeout parameters or checkpoint'
        }
        if ($id -in 'fail','xpass','crash','timeout') {
            $rejected = $false
            try { Assert-TestRun @($result) } catch { $rejected = $true }
            if (!$rejected) { throw "Unexpected success: $id" }
        }
    }
    $emptyRejected = $false
    try { Assert-TestRun @() } catch { $emptyRejected = $_.Exception.Message -eq 'No matching tests' }
    if (!$emptyRejected -or $env:COOST_PROBE -cne $original) { throw 'Empty selection or environment isolation failed' }
    Write-Host 'Runner probes passed, including rejection of an empty selection.'
}
