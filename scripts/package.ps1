# SPDX-License-Identifier: MIT
param(
    [Parameter(Mandatory)][string]$Mingw,
    [Parameter(Mandatory)][string]$Msvc,
    [Parameter(Mandatory)][string]$Destination,
    [string]$ComparisonReport,
    [string]$SourceRoot = "$PSScriptRoot/..",
    [ValidatePattern('^[1-9][0-9]*$')][string]$ConfirmedSymlinkRun,
    [Parameter(Mandatory)][string]$Version,
    [Parameter(Mandatory)][string]$DocsSha,
    [Parameter(Mandatory)][string]$CoostSha,
    [switch]$Candidate
)
. "$PSScriptRoot/package-common.ps1"
. "$PSScriptRoot/test-runner.ps1"
Assert-Identity
$root = (Get-Item -LiteralPath $SourceRoot).FullName
$head = git -C $root rev-parse HEAD
if ($LASTEXITCODE -or $head -cne $DocsSha) { throw 'Documentation SHA differs from checkout' }
$modified = [bool](git -C $root status --porcelain -- . ':!vendor/cache')
if ($LASTEXITCODE -or ($modified -and !$Candidate)) { throw 'Final packaging needs a clean documentation checkout' }
$book = Get-Content -LiteralPath "$root/docs/ru/book.adoc"
if (!($book -cmatch ('^:revnumber: ' + [regex]::Escape($Version) + ' ')) -or
    $book -cnotcontains ":coost-revision: $($CoostSha.Substring(0,7))" -or
    (Get-Content -LiteralPath "$root/scripts/coost.rev" -Raw).Trim() -cne $CoostSha) {
    throw 'Book version or pinned coost SHA mismatch'
}
# Keep the diagnostic outside the destination, including when comparison fails.
if (!$ComparisonReport) { $ComparisonReport = "$Destination.comparison.json" }
& "$PSScriptRoot/compare-editions.ps1" -Mingw $Mingw -Msvc $Msvc -Version $Version `
    -DocsSha $DocsSha -CoostSha $CoostSha -Candidate:$Candidate -Report $ComparisonReport

$sourceNames = git -C $root -c core.quotepath=false ls-files --cached --others --exclude-standard -- . ':!vendor/cache'
if ($LASTEXITCODE) { throw 'Cannot enumerate sources' }
$files = @{}
$meta = [ordered]@{
    mode = $(if ($Candidate) { 'candidate' } else { 'final' })
    version = $Version
    docs = $DocsSha
    docsModified = $modified
    coost = $CoostSha
    symlinkCI = $null
    editions = [ordered]@{}
    comparison = [ordered]@{ tests = 0; listings = 0; differences = @() }
}
$fixtures = Get-Content -LiteralPath "$root/tests/process-output.json" -Raw | ConvertFrom-Json -AsHashtable
foreach ($price in 11,13) {
    $fixtures["orders-price-$price"] = @{Out=''; Err="amount=$($price * 3) error=invalid item`n"}
}
foreach ($tool in $tools) {
    $dir = (Get-Item -LiteralPath $(if ($tool -eq 'mingw') { $Mingw } else { $Msvc })).FullName
    $hashes = Read-Digests ([IO.File]::ReadAllBytes("$dir/SHA256SUMS"))
    $members = $editions + @($reports | ForEach-Object { "reports/$_" })
    Assert-Names $members $hashes.Keys "$tool input checksums"
    foreach ($path in $members) {
        $data = [IO.File]::ReadAllBytes("$dir/$path")
        if ((Get-Digest $data) -cne $hashes[$path]) { throw "$tool input SHA-256 mismatch: $path" }
        if ($path -in $editions) {
            if ($files.ContainsKey($path) -and (Get-Digest $files[$path]) -cne $hashes[$path]) {
                throw "Editions differ: $path"
            }
            $meta.editions[$path] = $hashes[$path]
            $files[$path] = $data
        } else {
            $files[$path.Replace('reports/',"reports/$tool/")] = $data
        }
    }

    $prefix = "reports/$tool"
    $sources = Read-Digests $files["$prefix/sources.sha256"]
    Assert-Names $sourceNames $sources.Keys "$tool sources"
    foreach ($file in $sourceNames) {
        if ((Get-FileHash -LiteralPath "$root/$file" -Algorithm SHA256).Hash -ne $sources[$file]) {
            throw "$tool source mismatch: $file"
        }
    }
    # Restrict the public metadata to the fields emitted by release.ps1.
    $info = $utf8.GetString($files["$prefix/build.json"]) | ConvertFrom-Json
    $info = $info | Select-Object date,version,coost,generator,docs,modified,sourcesSha256,toolchain,
        xmake,ruby,asciidoctor,pdf,powershell,compiler,generatorSha256,tests,exceptions,listings
    $files["$prefix/build.json"] = Get-JsonBytes $info
    $summary = $utf8.GetString($files["$prefix/summary.json"]) | ConvertFrom-Json
    $catalog = Import-Csv -LiteralPath "$root/coverage/api.csv" | Where-Object Test
    Assert-Names ($catalog.Test | Sort-Object -Unique -CaseSensitive) $summary.results.Name "$tool tests"
    $meta.comparison.tests = $summary.results.Count
    $meta.comparison.listings = @(Get-ListingNames $sources).Count - 2
    foreach ($map in 'coverage','overloads','guide','scenarios') {
        $rows = $utf8.GetString($files["$prefix/$map.csv"]) | ConvertFrom-Csv
        switch ($map) {
            coverage { $expected = $catalog.Count }
            overloads { $expected = @(Import-Csv "$root/coverage/overloads.csv").Count }
            guide { $expected = @(Import-Csv "$root/coverage/inventory.csv" | Where-Object Stage).Count }
            scenarios {
                $names = (Import-Csv "$root/coverage/scenarios.csv").Scenario
                Assert-Names $names ($rows.Scenario | Sort-Object -Unique -CaseSensitive) "$tool scenarios"
            }
        }
        if ($map -ne 'scenarios' -and $rows.Count -ne $expected) { throw "$tool incomplete $map report" }
    }
    $summary.results = @($summary.results | Select-Object Name,Source,Status,Assertions,Detail,Exit)
    $summary = $summary | Select-Object group,cases,assertions,counts,results
    $files["$prefix/summary.json"] = Get-JsonBytes $summary
    foreach ($name in (Get-ListingNames $sources)) {
        $run = Get-Content -LiteralPath "$dir/reports/listings/$name.json" -Raw | ConvertFrom-Json
        if (!$fixtures.Contains($name) -or $run.Exit -ne 0 -or $run.Timeout -ne $false -or
            (Get-OutputDifference $run $fixtures[$name])) { throw "$tool listing failed: $name" }
        # Do not publish process output, temporary paths or benchmark noise.
        $files["$prefix/listings/$name.json"] = Get-JsonBytes ([ordered]@{
            Exit = $run.Exit; Timeout = $run.Timeout; OutputVerified = $true
        })
    }
}
foreach ($file in $licenses) { $files[$file] = [IO.File]::ReadAllBytes("$root/$file") }
if ($ConfirmedSymlinkRun) {
    if ($Candidate) { throw 'A local candidate cannot claim final CI evidence' }
    # The caller confirms the individual test in the job logs. Bind the run to this commit.
    $api = "https://api.github.com/repos/aqpanaciy/coost-docs/actions/runs/$ConfirmedSymlinkRun"
    $run = Invoke-RestMethod $api -TimeoutSec 30
    if ($run.head_sha -cne $DocsSha -or $run.head_branch -cne 'main' -or
        $run.event -cne 'push' -or $run.name -cne 'Verify the book' -or $run.conclusion -cne 'success') {
        throw 'Expected a successful Verify the book run on main at the requested SHA'
    }
    $meta.symlinkCI = "https://github.com/aqpanaciy/coost-docs/actions/runs/$ConfirmedSymlinkRun"
}
$files['reports/release.json'] = Get-JsonBytes $meta
Assert-Payload $files

# A single same-volume directory rename publishes the pair. Never replace a previous release.
$target = [IO.Path]::GetFullPath($Destination,$PWD.Path)
if (Test-Path -LiteralPath $target) { throw "Destination already exists: $target" }
$stage = Join-Path (Split-Path $target) ('.package-' + [guid]::NewGuid().ToString('N'))
[void][IO.Directory]::CreateDirectory($stage)
try {
    $suffix = if ($Candidate) { '-candidate' } else { '' }
    $zip = "$stage/coost-docs-$Version$suffix.zip"
    Write-PackageZip $files $zip
    & "$PSScriptRoot/verify-package.ps1" -Archive $zip -Version $Version -DocsSha $DocsSha -CoostSha $CoostSha -Candidate:$Candidate
    [IO.Directory]::Move($stage,$target)
    Write-Host "Created $target"
} finally {
    if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Force -Recurse }
}
