# SPDX-License-Identifier: MIT
# Run in a separate workspace for each compiler.
param([Parameter(Mandatory)][ValidateSet('mingw','msvc')]$Toolchain)
$ErrorActionPreference = 'Stop'
Set-Location "$PSScriptRoot/.."
. ./scripts/environment.ps1
$build = "$env:COOST_PROJECT/build"
$reports = "$build/reports"
New-Item -ItemType Directory -Force $reports | Out-Null
$pin = (Get-Content scripts/coost.rev -Raw).Trim()
$version = (Select-String '^:revnumber: ([0-9.]+) ' docs/ru/book.adoc).Matches[0].Groups[1].Value
$revision = (Select-String '^:coost-revision: (.+)' docs/ru/book.adoc).Matches[0].Groups[1].Value

function Assert-Checkout {
    $head = git -C ../coost rev-parse HEAD
    if ($LASTEXITCODE -or $pin -cne $head -or !$head.StartsWith($revision)) { throw "Expected coost $pin" }
    $changes = git -C ../coost status --porcelain
    if ($LASTEXITCODE -or $changes) { throw 'Expected an unchanged coost checkout' }
}

function Test-Consistency([switch]$Preflight) {
    $options = @()
    if ($Preflight) {
        . "$PSScriptRoot/test-runner.ps1"
        $catalog = @(Get-TestCatalog "$build/bin/api_tests.exe")
        ConvertTo-Json -InputObject @($catalog.name) | Set-Content "$reports/catalog.json"
        $options += '--preflight'
    } else {
        bundle exec ruby scripts/pdf_links.rb "$build/pdf/coost-reference-ru.pdf" > "$reports/pdf-links.json"
        if ($LASTEXITCODE) { throw 'Invalid links in pdf/coost-reference-ru.pdf' }
    }
    python -B scripts/check_consistency.py $build $docs $Toolchain @options
    if ($LASTEXITCODE) { throw "API consistency failed. See $reports/consistency.json" }
}

function Invoke-Stage($Name, [string[]]$Arguments) {
    $log = "$reports/$Name.log"
    & xmake @Arguments *> $log
    $code = $LASTEXITCODE
    Get-Content $log -Tail 10
    if ($code) { throw "xmake $Name exited with $code. See $log" }
}

Assert-Checkout
$docs = git rev-parse HEAD
if ($LASTEXITCODE) { throw 'Cannot identify the documentation checkout' }
# Fingerprint local edits as well as HEAD. Exclude Bundler installation caches.
$source = git -c core.quotepath=false ls-files --cached --others --exclude-standard -- . ':!vendor/cache'
if ($LASTEXITCODE) { throw 'Cannot enumerate sources' }
$source | Sort-Object -CaseSensitive | ForEach-Object {
    (Get-FileHash -LiteralPath $_).Hash.ToLowerInvariant() + "  $_"
} | Set-Content "$reports/sources.sha256"
$env:BUNDLE_FROZEN = 'true'
$env:ProgramData = $env:BUNDLE_USER_HOME
$info = [ordered]@{
    date = (Get-Date -Format 'yyyy-MM-dd')
    version = $version
    coost = $pin
    generator = "coost/gen@$pin"
    docs = $docs
    modified = [bool](git status --porcelain -- . ':!vendor/cache')
    sourcesSha256 = (Get-FileHash "$reports/sources.sha256").Hash
    toolchain = $Toolchain
    xmake = ((xmake --version | Select-Object -First 1) -replace '\x1B\[[0-9;]*m','')
    ruby = (ruby --version)
    asciidoctor = (bundle exec asciidoctor --version | Select-Object -First 1)
    pdf = (bundle exec asciidoctor-pdf --version | Select-Object -First 1)
    powershell = $PSVersionTable.PSVersion.ToString()
}
$info | ConvertTo-Json | Set-Content "$reports/build.json"
if ($Toolchain -eq 'mingw') {
    $sdk = Split-Path -Parent (Split-Path -Parent (Get-Command g++).Source)
    Invoke-Stage configure @('f','-p','mingw','-a','x86_64','-m','release',"--mingw=$sdk",'-o',$build)
} else {
    Invoke-Stage configure @('f','-p','windows','-a','x64','-m','release','-o',$build)
}
try {
    Invoke-Stage compile @('build','-j','6')
    $info.compiler = & "$build/bin/api_tests.exe" --build-info
    $expected = if ($Toolchain -eq 'mingw') {
        '^MinGW-w64 .* mingw-x86_64-release __cplusplus=[0-9]+$'
    } else {
        '^MSVC .* windows-x64-release __cplusplus=[0-9]+$'
    }
    if ($LASTEXITCODE -or $info.compiler -notmatch $expected) { throw "Unexpected compiler: $($info.compiler)" }
    $runtime = & "$build/bin/api_tests.exe" --runtime-info
    $expectedRuntime = if ($Toolchain -eq 'mingw') {
        'bits=64 crt=mingw optimized NDEBUG'
    } else {
        'bits=64 crt=MD iterators=0 NDEBUG'
    }
    if ($LASTEXITCODE -or $runtime -cne $expectedRuntime) { throw "Unexpected Release runtime: $runtime" }
    $info.runtime = $runtime
    $info.generatorSha256 = (Get-FileHash "$build/bin/gen.exe").Hash
    $info | ConvertTo-Json | Set-Content "$reports/build.json"
    Test-Consistency -Preflight
    Invoke-Stage runner @('verify-runner')
    Invoke-Stage check @('check-all')
    Test-Consistency
    python -B scripts/test_consistency.py $build
    if ($LASTEXITCODE) { throw "Consistency self-test failed" }
    $scenarios = Import-Csv "$reports/scenarios.csv"
    $incomplete = @($scenarios | Where-Object { $_.Role -eq 'Direct' -and $_.Result -ne 'pass' -and $_.Result -ne 'not-applicable' })
    if ($incomplete.Count) { throw "Unconfirmed required scenarios: $($incomplete.Scenario -join ', ')" }
    if (!(Select-String -Quiet -SimpleMatch "Built $build/pdf/coost-reference-ru.pdf" "$reports/check.log")) {
        throw 'Release requires the canonical PDF path. Close any viewer locking the file.'
    }
} finally {
    Assert-Checkout
}
$summary = Get-Content "$reports/summary.json" -Raw | ConvertFrom-Json
$info.tests = $summary.counts
$info.exceptions = @($summary.results | Where-Object Status -ne pass | Select-Object Name,Status,Detail)
$info.listings = @(Get-ChildItem snippets -Recurse -Filter *.cc).Count
$info | ConvertTo-Json -Depth 5 | Set-Content "$reports/build.json"
if ((Get-FileHash "$build/pdf/guide.csv").Hash -ne (Get-FileHash "$build/html/guide.csv").Hash) {
    throw 'The PDF and HTML declaration maps differ'
}
Copy-Item "$build/html/guide.csv" "$reports/guide.csv" -Force
$files = @('reports/guide.csv','reports/scenarios.csv',
           'pdf/coost-reference-ru.pdf','html/index.html','reports/build.json',
           'reports/sources.sha256','reports/summary.json','reports/unit-tests.xml','reports/coverage.csv',
           'reports/coverage.txt','reports/overloads.csv','reports/generator.json')
$files | ForEach-Object {
    $file = $_
    (Get-FileHash "$build/$file").Hash.ToLowerInvariant() + "  $file"
} | Set-Content "$build/SHA256SUMS"
