# SPDX-License-Identifier: MIT
function Read-CoverageIndex($Catalog, $Path = 'coverage/api.csv') {
    $rows = Import-Csv -LiteralPath $Path
    $headers = @(Get-ChildItem ../coost/include/co -File -Filter '*.h' -Name)
    $delta = Compare-Object ($headers + 'gen') ($rows.Header | Sort-Object -Unique) -CaseSensitive
    if ($delta) { throw "API inventory mismatch: $($delta.InputObject -join ', ')" }
    if (!(Test-Path ../coost/gen/gen.cc)) { throw 'Missing coost generator' }

    $sections = Get-ChildItem docs/ru -Filter *.adoc -Recurse | Get-Content |
        ForEach-Object { if ($_ -match '^\[\[([\w-]+)\]\]') { $Matches[1] } }
    $tests = [Collections.Generic.Dictionary[string,string]]::new([StringComparer]::Ordinal)
    foreach ($case in $Catalog) {
        if ($case.name -cnotmatch '^\[(contract|characterization|regression)\]\[([a-z0-9_-]+)\] .+') {
            throw "Missing evidence or module: $($case.name)"
        }
        $tests[$case.name] = $Matches[1]
        $links = @($rows | Where-Object Test -CEQ $case.name)
        if (!$links.Count) { throw "Unmapped test: $($case.name)" }
        if (@($links.ExpectedExpression | Sort-Object -Unique -CaseSensitive).Count -gt 1) {
            throw "Conflicting expectations: $($case.name)"
        }
    }
    foreach ($row in $rows) {
        if ($row.Section -and $row.Section -cnotin $sections) { throw "Unknown section: $($row.Section)" }
        if ($row.Status -eq 'pending' -and !$row.Test) { continue }
        if ($row.Status -ne 'mapped' -or !$row.Symbol -or !$row.Section -or !$row.Basis -or
            !$row.Platform -or !$row.Evidence -or !$row.Test -or $tests[$row.Test] -cne $row.Evidence -or
            !$row.Listing -or !(Test-Path -LiteralPath $row.Listing -PathType Leaf)) {
            throw "Invalid evidence for $($row.Header) $($row.Symbol): $($row.Test)"
        }
    }
    return $rows
}

. "$PSScriptRoot/scenarios.ps1"

function Write-CoverageReport($Index, $Results, $Directory, $OverloadPath = 'coverage/overloads.csv') {
    $outcomes = [Collections.Generic.Dictionary[string,string]]::new([StringComparer]::Ordinal)
    foreach ($result in $Results) { $outcomes[$result.Name] = $result.Status }
    $revision = (Select-String '^:coost-revision: (.+)' docs/ru/book.adoc).Matches[0].Groups[1].Value
    $checkout = 'archive'
    if (Test-Path ../coost/.git) {
        $checkout = git -C ../coost rev-parse HEAD
        if ($LASTEXITCODE) { throw 'Cannot determine coost revision' }
        if (git -C ../coost status --porcelain) { $checkout += ' (modified)' }
    }

    $exe = if ($IsLinux) { "$build/bin/api_tests" } else { "$build/bin/api_tests.exe" }
    $buildInfo = Invoke-Isolated $exe @('--build-info')
    if ($buildInfo.Exit -or $buildInfo.Timeout) { throw 'Cannot determine test toolchain' }
    $info = $buildInfo.Out
    $platform = if ($info.StartsWith('MSVC ')) { 'windows-msvc-x64' }
        elseif ($info.StartsWith('MinGW-w64 ')) { 'windows-mingw-x86_64' }
        elseif ($info.StartsWith('GCC ')) { 'linux-gcc-x86_64' }
        elseif ($info.StartsWith('Clang ')) { 'linux-clang-x86_64' }
        else { throw "Unsupported build: $info" }
    if ($info -notmatch '__cplusplus=(\d+)') { throw "Missing __cplusplus in $info" }
    $cpp17 = [long]$Matches[1] -ge 201703
    $targets = @{}
    foreach ($entry in Import-Csv coverage/inventory.csv) {
        if ($entry.Target -in 'cplusplus17','msvc-legacy-cplusplus') {
            $targets["$($entry.Header):$($entry.Line)"] = $entry.Target
        }
    }
    $mapped = foreach ($row in $Index) {
        $state = if (!$row.Test) { 'pending' }
            elseif (!$outcomes.ContainsKey($row.Test)) { 'not-run' }
            else { $outcomes[$row.Test] }
        $copy = $row.PSObject.Copy()
        $copy.Platform = $platform
        $copy | Select-Object *, @{n='Result';e={$state}}
    }
    $mapped | Export-Csv "$Directory/coverage.csv"
    $overloads = foreach ($link in Import-Csv $OverloadPath) {
        $target = $targets["$($link.Header):$($link.Line)"]
        $status = if ($IsLinux -and $link.Header -eq 'sock.h' -and $link.Line -in '85','88') { 'not-applicable' }
            elseif ($target -and (($target -eq 'cplusplus17') -ne $cpp17)) { 'not-applicable' }
            elseif ($outcomes.ContainsKey($link.Test)) { $outcomes[$link.Test] }
            else { 'not-run' }
        $link | Select-Object *, @{n='Result';e={$status}}
    }
    $overloads | Export-Csv "$Directory/overloads.csv"
    Write-ScenarioReport $overloads $Directory
    $headers = @($Index.Header | Where-Object { $_ -ne 'gen' } | Sort-Object -Unique)
    $passed = @($mapped | Where-Object { $_.Header -ne 'gen' -and $_.Result -eq 'pass' })
    $hit = @($passed.Header | Sort-Object -Unique)
    $symbols = @($mapped | Where-Object { $_.Symbol -and $_.Header -ne 'gen' } | Group-Object Header,Symbol)
    $verified = @($symbols | Where-Object { @($_.Group | Where-Object Result -ne 'pass').Count -eq 0 })
    $generator = ($mapped | Where-Object Header -eq gen | Select-Object -ExpandProperty Result -Unique) -join ', '
    $lines = @(
        "coost reference: $revision, checkout: $checkout"
        "Build: $($info.Trim())"
        "Headers with passing evidence: $($hit.Count)/$($headers.Count)"
        "Indexed symbols with all rows passing: $($verified.Count)/$($symbols.Count) (curated subset)"
        "Generator (separate): $generator"
        "Headers without passing evidence: $(($headers | Where-Object { $_ -notin $hit }) -join ', ')"
    )
    $lines | Set-Content "$Directory/coverage.txt"
    $lines | ForEach-Object { Write-Host $_ }
}
