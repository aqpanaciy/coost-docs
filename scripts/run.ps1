# SPDX-License-Identifier: MIT
param([Parameter(Mandatory)][ValidateSet('verify','verify-runner','docs-html','docs-pdf','check-all')]$Action,
      [ValidatePattern('^[a-z0-9_-]+$')][string]$Group = 'all')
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

. "$PSScriptRoot/test-runner.ps1"
if ($Action -eq 'verify-runner') {
    Invoke-CheckedProgram xmake @('build','runner_probes')
    Test-Runner "$build/bin/runner_probes.exe" "$build/reports/probes"
}

if ($Action -in 'verify','check-all') {
    Invoke-CheckedProgram xmake @('build')
    . "$PSScriptRoot/coverage.ps1"
    $dir = "$build/reports"
    if ($Group -ne 'all') { $dir += "/groups/$Group" }
    $exe = "$build/bin/api_tests.exe"
    $catalog = @(Get-TestCatalog $exe)
    $index = Read-CoverageIndex $catalog
    if ($Group -eq 'all') {
        foreach ($source in Get-ChildItem snippets/strings -Filter '*.cc' -File) {
            $name = $source.BaseName + '_example'
            $run = Invoke-Isolated "$build/bin/$name.exe"
            if ($run.Timeout -or $run.Exit) { throw "$name failed in $($run.Dir): $($run.Err)" }
            Write-Host "$name $(($run.Out + $run.Err).Trim())"
        }
    }
    $results = @(foreach ($case in $catalog) {
        if ($Group -ne 'all' -and $case.name -notmatch "^\[$Group\]|^\[\w+\]\[$Group\]") { continue }
        $row = $index | Where-Object Test -eq $case.name | Select-Object -First 1
        Invoke-TestCase $exe $case $row.ExpectedExpression
    })
    Write-TestReport $results $dir $Group
    Write-CoverageReport $index $results $dir
    Assert-TestRun $results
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
