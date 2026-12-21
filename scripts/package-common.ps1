# SPDX-License-Identifier: MIT
# Shared format and semantic checks. The verifier never opens paths from the ZIP.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$licenses = @('LICENSE.md','THIRD-PARTY-NOTICES.md','LICENSES/CC-BY-SA-4.0.txt',
              'LICENSES/MIT.txt','LICENSES/OFL-1.1.txt')
$editions = @('pdf/coost-reference-ru.pdf','html/index.html')
$reports = @('build.json','sources.sha256','summary.json','unit-tests.xml','generator.json',
             'coverage.csv','coverage.txt','guide.csv','overloads.csv','scenarios.csv')
$tools = 'mingw','msvc'
$utf8 = [Text.UTF8Encoding]::new($false,$true)
$skipName = '[contract][files] symbolic link points to a separate file'
$skipDetail = 'SKIP: Windows 1314 (ERROR_PRIVILEGE_NOT_HELD)'

function Get-Digest([byte[]]$Data) {
    [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($Data)).ToLowerInvariant()
}

function Get-JsonBytes($Value) {
    return ,$utf8.GetBytes((ConvertTo-Json -InputObject $Value -Depth 10) + "`n")
}

function Assert-Identity {
    if ($Version -cnotmatch '\A\d+\.\d+\.\d+\z' -or
        $DocsSha -cnotmatch '\A[0-9a-f]{40}\z' -or $CoostSha -cnotmatch '\A[0-9a-f]{40}\z') {
        throw 'Expected a numeric X.Y.Z version and two full lowercase Git SHAs'
    }
}

function Assert-Names($Expected, $Actual, $Label) {
    $names = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach ($n in $Expected) {
        if (!$names.Add($n)) { throw "$Label duplicate expected name: $n" }
    }
    foreach ($n in $Actual) {
        if (!$names.Remove($n)) { throw "$Label unexpected or duplicate: $n" }
    }
    if ($names.Count) { throw "$Label missing: $($names | Select-Object -First 1)" }
}

function Read-Digests([byte[]]$Bytes) {
    $map = @{}
    foreach ($line in $utf8.GetString($Bytes).TrimEnd("`r","`n") -split '\r?\n') {
        if ($line -cnotmatch '^([0-9a-f]{64})  ([a-zA-Z0-9_.-]+(?:/[a-zA-Z0-9_.-]+)*)$' -or
            $Matches[2] -match '(^|/)\.{1,2}(/|$)') { throw 'Malformed checksum entry' }
        $map.Add($Matches[2],$Matches[1])
    }
    return $map
}

function Get-ListingNames($Sources) {
    foreach ($path in $Sources.Keys) {
        if ($path -cmatch '^snippets/(?:[^/]+/)*([a-zA-Z0-9_]+)\.cc$') {
            "$($Matches[1])_example"
        }
    }
    'orders-price-11'
    'orders-price-13'
}

function Assert-ReportText($Name, $Text) {
    if ($Text -match '(?i)[a-z]:[\\/](?!/)|\\\\\\\\|(?:^|[\s"])\/(?:home|Users|tmp|private|var|mnt)/|-----BEGIN [^\r\n]*PRIVATE KEY-----|\b(?:gh[pousr]_|github_pat_)[a-z0-9_]{12,}|\b(?:password|token|access_token|api_key|apikey|authorization|secret)"?\s*[:=]\s*\S') {
        throw "Local path or sensitive data in $Name"
    }
}

function Assert-BuildReport($Files, $Tool, $Listings, $Meta) {
    $prefix = "reports/$Tool"
    $build = $utf8.GetString($Files["$prefix/build.json"]) | ConvertFrom-Json
    $pattern = if ($Tool -eq 'mingw') { '^MinGW-w64 GCC [\d.]+ mingw-x86_64-release ' }
               else { '^MSVC [\d.]+ windows-x64-release ' }
    if ($build.toolchain -cne $Tool -or $build.compiler -cnotmatch ($pattern + '__cplusplus=\d+$')) {
        throw "$Tool compiler or target mismatch"
    }
    if ($build.docs -cne $DocsSha -or $build.coost -cne $CoostSha -or $build.version -cne $Version -or
        $build.generator -cne "coost/gen@$CoostSha" -or $build.generatorSha256 -notmatch '^[a-f0-9]{64}$' -or
        $build.modified -isnot [bool] -or $build.modified -ne $Meta.docsModified -or
        (!$Candidate -and $build.modified)) { throw "$Tool revision, version or clean state mismatch" }
    if ($build.sourcesSha256 -ne (Get-Digest $Files["$prefix/sources.sha256"])) {
        throw "$Tool source fingerprint mismatch"
    }
    $coverage = $utf8.GetString($Files["$prefix/coverage.txt"])
    if (!$coverage.Contains("checkout: $CoostSha") -or !$coverage.Contains("Build: $($build.compiler)") -or
        !$coverage.Contains('Generator (separate): pass')) { throw "$Tool inconsistent coverage metadata" }
    $gen = $utf8.GetString($Files["$prefix/generator.json"]) | ConvertFrom-Json
    Assert-Names @('missing','int','int64','double','bool','string') $gen.Input "$Tool generator"
    foreach ($g in $gen) {
        if ($g.Exit -ne 0 -or $g.Result -cne 'pass' -or $g.Header -ne ($g.Input -ne 'missing')) {
            throw "$Tool generator failed for $($g.Input)"
        }
    }
    if ($build.listings -ne ($Listings.Count-2) -or $build.listings -le 0) { throw "$Tool incomplete listings" }
    foreach ($name in $Listings) {
        $listing = $utf8.GetString($Files["$prefix/listings/$name.json"]) | ConvertFrom-Json
        if ($listing.Exit -ne 0 -or $listing.Timeout -ne $false -or $listing.OutputVerified -ne $true) {
            throw "$Tool invalid listing $name"
        }
    }
    $summary = $utf8.GetString($Files["$prefix/summary.json"]) | ConvertFrom-Json
    $cases = [Collections.Generic.Dictionary[string,string]]::new([StringComparer]::Ordinal)
    $skips = 0
    $assertions = 0
    foreach ($case in $summary.results) {
        if ($case.PSObject.Properties['Directory']) { throw "$Tool private workspace in summary" }
        if ($case.Status -ceq 'skip' -and $case.Name -ceq $skipName -and $case.Detail -ceq $skipDetail) {
            ++$skips
        } elseif ($case.Status -cne 'pass' -or $case.Detail) { throw "$Tool unexpected result: $($case.Name)" }
        if ($case.Exit -ne 0 -or $case.Assertions -isnot [long] -or $case.Assertions -lt 0) {
            throw "$Tool invalid test record: $($case.Name)"
        }
        $assertions += $case.Assertions
        $cases.Add($case.Name,"$($case.Status):$($case.Assertions)")
    }
    if (!$cases.Count -or $summary.group -cne 'all' -or $summary.cases -ne $cases.Count -or
        $summary.assertions -ne $assertions -or $assertions -le 0) { throw "$Tool incomplete test summary" }
    foreach ($status in 'pass','skip','fail','xfail','xpass','timeout','error') {
        $count = switch ($status) { pass { $cases.Count-$skips } skip { $skips } default { 0 } }
        if ($summary.counts.$status -ne $count -or $build.tests.$status -ne $count) {
            throw "$Tool incorrect count for $status"
        }
    }
    if ($build.exceptions.Count -ne $skips -or ($skips -and
        ($build.exceptions[0].Name -cne $skipName -or $build.exceptions[0].Status -cne 'skip' -or
         $build.exceptions[0].Detail -cne $skipDetail))) { throw "$Tool inconsistent skip evidence" }
    $xml = [xml]$utf8.GetString($Files["$prefix/unit-tests.xml"])
    $suite = $xml.testsuites.testsuite
    Assert-Names $cases.Keys $suite.testcase.name "$Tool JUnit"
    if ($suite.tests -ne "$($cases.Count)" -or $suite.assertions -ne "$assertions" -or
        $suite.failures -ne '0' -or $suite.errors -ne '0' -or $suite.skipped -ne "$skips") {
        throw "$Tool inconsistent JUnit totals"
    }
    foreach ($test in $suite.testcase) {
        if (!$cases[$test.name].StartsWith("$($test.status):")) { throw "$Tool JUnit status mismatch" }
    }
    $rows = $utf8.GetString($Files["$prefix/coverage.csv"]) | ConvertFrom-Csv
    Assert-Names $cases.Keys ($rows.Test | Sort-Object -Unique -CaseSensitive) "$Tool test coverage"
    foreach ($row in $rows) {
        if (!$cases[$row.Test].StartsWith("$($row.Result):")) { throw "$Tool coverage mismatch: $($row.Test)" }
    }
    $overloads = $utf8.GetString($Files["$prefix/overloads.csv"]) | ConvertFrom-Csv
    foreach ($row in $overloads) {
        if (!$cases.ContainsKey($row.Test) -or
            ($row.Result -ne 'not-applicable' -and !$cases[$row.Test].StartsWith("$($row.Result):"))) {
            throw "$Tool overload mismatch: $($row.Test)"
        }
    }
    $direct = 0
    foreach ($row in ($utf8.GetString($Files["$prefix/scenarios.csv"]) | ConvertFrom-Csv)) {
        if ($row.Role -eq 'Direct') {
            ++$direct
            if (!$cases.ContainsKey($row.Test) -or $row.Result -notin 'pass','not-applicable' -or
                ($row.Result -eq 'pass' -and !$cases[$row.Test].StartsWith('pass:'))) {
                throw "$Tool unconfirmed scenario $($row.Scenario)"
            }
        }
    }
    if (!$direct) { throw "$Tool missing direct scenarios" }
    return $cases
}

function Assert-Payload($Files) {
    $meta = $utf8.GetString($Files['reports/release.json']) | ConvertFrom-Json
    $mode = if ($Candidate) { 'candidate' } else { 'final' }
    if ($meta.version -cne $Version -or $meta.docs -cne $DocsSha -or $meta.coost -cne $CoostSha -or
        $meta.mode -cne $mode -or $meta.docsModified -isnot [bool]) { throw 'Release identity or mode mismatch' }
    if ($utf8.GetString($Files[$editions[0]],0,5) -cne '%PDF-' -or
        !$utf8.GetString($Files[$editions[1]]).StartsWith('<!DOCTYPE html>')) {
        throw 'Invalid PDF or HTML edition'
    }
    foreach ($key in $editions) {
        if ($meta.editions.$key -cne (Get-Digest $Files[$key])) { throw "Edition hash mismatch: $key" }
    }
    $sources = Read-Digests $Files['reports/mingw/sources.sha256']
    $listings = @(Get-ListingNames $sources)
    $expected = $licenses + $editions + 'reports/release.json'
    foreach ($tool in $tools) {
        foreach ($file in $reports) { $expected += "reports/$tool/$file" }
        foreach ($listing in $listings) { $expected += "reports/$tool/listings/$listing.json" }
    }
    Assert-Names $expected $Files.Keys 'Package'
    foreach ($name in $Files.Keys) {
        if (!$Files[$name].Length) { throw "Empty package file: $name" }
        if ($name.StartsWith('reports/')) { Assert-ReportText $name $utf8.GetString($Files[$name]) }
    }
    foreach ($file in $licenses) {
        if ((Get-Digest $Files[$file]) -cne $sources[$file]) { throw "License or notice mismatch: $file" }
    }
    foreach ($file in 'sources.sha256','guide.csv') {
        if ((Get-Digest $Files["reports/mingw/$file"]) -ne (Get-Digest $Files["reports/msvc/$file"])) {
            throw "Builds disagree on $file"
        }
    }
    $left = Assert-BuildReport $Files mingw $listings $meta
    $right = Assert-BuildReport $Files msvc $listings $meta
    Assert-Names $left.Keys $right.Keys 'Test comparison'
    foreach ($name in $left.Keys) {
        if ($left[$name] -cne $right[$name]) {
            throw "Different status or assertion count for '$name': mingw=$($left[$name]) msvc=$($right[$name])"
        }
    }
    if ($meta.comparison.tests -ne $left.Count -or $meta.comparison.listings -ne ($listings.Count-2) -or
        $meta.comparison.differences.Count -ne 0) { throw 'Inconsistent comparison report' }
    $skipped = $left.ContainsKey($skipName) -and $left[$skipName].StartsWith('skip:')
    if ($skipped -and !$Candidate -and
        $meta.symlinkCI -cnotmatch '^https://github\.com/aqpanaciy/coost-docs/actions/runs/[1-9][0-9]*$') {
        throw 'Final package requires CI evidence for the Windows 1314 skip'
    }
}

function Write-PackageZip($Files, $Path) {
    $lines = foreach ($name in ($Files.Keys | Sort-Object -CaseSensitive)) {
        (Get-Digest $Files[$name]) + "  $name"
    }
    $zip = [IO.Compression.ZipFile]::Open($Path,'Create')
    try {
        foreach ($name in @($Files.Keys) + 'SHA256SUMS') {
            $stream = $zip.CreateEntry($name).Open()
            try {
                if ($name -eq 'SHA256SUMS') { $stream.Write($utf8.GetBytes(($lines -join "`n") + "`n")) }
                else { $stream.Write($Files[$name]) }
            } finally { $stream.Dispose() }
        }
    } finally { $zip.Dispose() }
    $hash = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
    [IO.File]::WriteAllText("$Path.sha256", "$hash  $([IO.Path]::GetFileName($Path))`n")
}
