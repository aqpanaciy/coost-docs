# SPDX-License-Identifier: MIT
# Run only against the disposable fixtures produced by test-reproducibility.ps1.
param([Parameter(Mandatory)][string]$Work)
$ErrorActionPreference = 'Stop'
$root = (Get-Item -LiteralPath $Work).FullName
$left = "$root/lf/coost-project/build"
$right = "$root/crlf/coost-project/build"
$info = Get-Content "$right/reports/build.json" -Raw | ConvertFrom-Json
$scratch = (New-Item -ItemType Directory "$root/negative-$([guid]::NewGuid())").FullName
$fixture = "$scratch/build"
foreach ($path in 'reports/build.json','pdf/coost-reference-ru.pdf','html/index.html','SHA256SUMS') {
    [void][IO.Directory]::CreateDirectory((Split-Path "$fixture/$path"))
    Copy-Item -LiteralPath "$right/$path" -Destination "$fixture/$path"
}

function Confirm-Rejection($Label, $Path, $Offset) {
    $report = "$scratch/$Label.json"
    & pwsh -NoProfile -File "$PSScriptRoot/compare-editions.ps1" -Lf $left -Crlf $fixture `
        -DocsSha $info.docs -CoostSha $info.coost -Version $info.version -Report $report *> "$scratch/$Label.log"
    if (!$LASTEXITCODE) { throw "Accepted $Label" }
    $r = Get-Content $report -Raw | ConvertFrom-Json
    if ($r.status -ne 'failed' -or ($r.errors -join ' ') -notlike "*$Path*") {
        throw "Missing $Label diagnostic in $report"
    }
    if ($null -ne $Offset -and ($r.differences.Count -ne 1 -or $r.differences[0].file -ne $Path -or
        $r.differences[0].firstByte -ne $Offset)) { throw "Wrong first byte in $report" }
    Write-Host "Rejected $Label ($report)"
}

foreach ($path in 'pdf/coost-reference-ru.pdf','html/index.html') {
    $bytes = [IO.File]::ReadAllBytes("$fixture/$path")
    $bytes[42] = $bytes[42] -bxor 1
    [IO.File]::WriteAllBytes("$fixture/$path",$bytes)
    Confirm-Rejection ([IO.Path]::GetExtension($path).TrimStart('.')) $path 42
    Copy-Item -LiteralPath "$right/$path" -Destination "$fixture/$path" -Force
}
$original = $fixture
$fixture = "$scratch/absent"
Confirm-Rejection missing 'SHA256SUMS' $null
$fixture = $original

# Alter only one rendered fill color. Keep both original checkouts and editions intact.
$checkout = "$root/lf/coost-docs"
Copy-Item "$checkout/docs/images" "$scratch/images" -Recurse
$image = "$scratch/images/append.svg"
$text = [IO.File]::ReadAllText($image)
$changed = $text.Replace('#e1edf2','#e1edf3')
if ($changed -ceq $text) { throw 'Review the SVG mutation fixture' }
[IO.File]::WriteAllText($image,$changed)
$saved = @{}
foreach ($key in 'COOST_PROJECT','TEMP','TMP','XMAKE_CONFIGDIR','XMAKE_GLOBALDIR','BUNDLE_PATH',
    'BUNDLE_USER_HOME','BUNDLE_APP_CONFIG','GEM_SPEC_CACHE','PATH','BUNDLE_FROZEN','ProgramData') {
    $saved[$key] = [Environment]::GetEnvironmentVariable($key)
}
Push-Location $checkout
try {
    . "$checkout/scripts/environment.ps1"
    $env:PATH = "$PSScriptRoot/../../coost-project/rubyinstaller-3.4.13-1-x64/bin;$env:PATH"
    $env:BUNDLE_FROZEN = 'true'
    $env:ProgramData = $env:BUNDLE_USER_HOME
    bundle exec asciidoctor -v --failure-level INFO -S unsafe -a "reference-dir=$left/html" `
        -a reproducible -a data-uri -a "imagesdir=$scratch/images" -o "$fixture/html/index.html" docs/ru/book.adoc
    if ($LASTEXITCODE) { throw 'Cannot render the modified SVG' }
} finally {
    Pop-Location
    foreach ($key in $saved.Keys) { [Environment]::SetEnvironmentVariable($key,$saved[$key]) }
}
# Update the input checksum to prove that byte comparison catches a valid but different build.
$hash = (Get-FileHash "$fixture/html/index.html").Hash.ToLowerInvariant()
(Get-Content "$fixture/SHA256SUMS") -replace '^\w+  html/index.html$',"$hash  html/index.html" |
    Set-Content "$fixture/SHA256SUMS"
Confirm-Rejection svg 'html/index.html' $null
$svg = Get-Content "$scratch/svg.json" -Raw | ConvertFrom-Json
$a = $svg.builds.lf.files.'html/index.html'.svg
$b = $svg.builds.crlf.files.'html/index.html'.svg
if ($svg.differences.Count -ne 1 -or $svg.errors.Count -ne 1 -or
    @(Compare-Object $a $b).Count -ne 2) { throw 'Expected exactly one changed SVG' }
