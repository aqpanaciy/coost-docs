# SPDX-License-Identifier: MIT
param([Parameter(Mandatory)][ValidateSet('verify','docs-html','docs-pdf','check-all')]$Action)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/environment.ps1"
Set-Location "$PSScriptRoot/.."
$work = $env:COOST_PROJECT
$build = "$work/build"
$env:BUNDLE_FROZEN = 'true'

function Invoke-CheckedProgram($Program, [string[]]$Arguments) {
    & $Program @Arguments
    if ($LASTEXITCODE) { throw "$Program exited with code $LASTEXITCODE" }
}

if ($Action -in 'verify','check-all') {
    Invoke-CheckedProgram xmake @('build')
    New-Item -ItemType Directory -Force "$build/reports" | Out-Null
    foreach ($source in Get-ChildItem snippets/strings -Filter '*.cc' -File) {
        $name = $source.BaseName + '_example'
        Write-Host "Running $name"
        Invoke-CheckedProgram "$build/bin/$name.exe"
    }
    $report = "$build/reports/unit-tests.xml"
    Invoke-CheckedProgram "$build/bin/api_tests.exe" @('--reporters=junit', "--out=$report")
    [xml]$results = Get-Content -Raw $report
    $count = $results.SelectNodes('//testcase').Count
    if (!$count) { throw 'No doctest cases ran' }
    Write-Host "Passed $count doctest case(s). Report: $report"
}

function Build-Edition($format, $output, [string[]]$options) {
    $dir = "$build/$format"
    New-Item -ItemType Directory -Force $dir | Out-Null
    $staged = "$dir/pending.$format"
    # Asciidoctor reports unresolved internal references at INFO in verbose mode.
    $env:ProgramData = $env:BUNDLE_USER_HOME
    $cli = @('exec','asciidoctor','-v','--failure-level','INFO','-S','unsafe',
             '-a','reproducible','-a','data-uri','-o',$staged)
    Invoke-CheckedProgram bundle ($cli + $options + @('docs/ru/book.adoc'))
    Move-Item -LiteralPath $staged -Destination "$dir/$output" -Force
    Write-Host "Built $dir/$output"
}

if ($Action -in 'docs-html','check-all') {
    Build-Edition html index.html @('-b','html5')
}
if ($Action -in 'docs-pdf','check-all') {
    Build-Edition pdf coost-reference-ru.pdf @('-r','asciidoctor-pdf','-b','pdf',
        '-a',"pdf-fontsdir=$work/fonts",'-a','pdf-theme=docs/themes/coost-theme.yml')
}
