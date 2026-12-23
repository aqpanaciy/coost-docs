# SPDX-License-Identifier: MIT
param([Parameter(Mandatory)][ValidateSet('verify','verify-runner','docs-html','docs-pdf','debug-check','check-all')]$Action,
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

if ($Action -in 'verify','debug-check','check-all') {
    Invoke-CheckedProgram xmake @('build')
    . "$PSScriptRoot/coverage.ps1"
    $dir = "$build/reports"
    if ($Group -ne 'all') { $dir += "/groups/$Group" }
    $exe = "$build/bin/api_tests.exe"
    $catalog = @(Get-TestCatalog $exe)
    $index = Read-CoverageIndex $catalog
    if ($Group -in 'all','generated') {
        New-Item -ItemType Directory -Force "$build/reports" | Out-Null
        & "$PSScriptRoot/check-generator.ps1" -Build $build
    }
    $outputs = Get-Content -Raw tests/process-output.json | ConvertFrom-Json -AsHashtable
    $targets = @(Get-ChildItem snippets -Recurse -Filter '*.cc' -File | ForEach-Object { $_.BaseName + '_example' })
    foreach ($key in $outputs.Keys) {
        if ($key -cnotin $targets -and $key -cnotin $catalog.name) { throw "Unknown output fixture: $key" }
    }
    if ($Group -eq 'all') {
        New-Item -ItemType Directory -Force "$dir/listings" | Out-Null
        foreach ($name in $targets) {
            if (!$outputs[$name]) { throw "Missing output fixture: $name" }
            $terminal = if ($name -eq 'bright_example') { 'dumb' }
            $run = Invoke-Isolated "$build/bin/$name.exe" -Terminal $terminal
            $run | ConvertTo-Json | Set-Content "$dir/listings/$name.json"
            if ($run.Timeout -or $run.Exit) { throw "$name failed in $($run.Dir): $($run.Err)" }
            $difference = Get-OutputDifference $run $outputs[$name]
            if ($difference) { throw "$name $difference" }
            Write-Host "$name $(($run.Out + $run.Err).Trim())"
        }
        # On Windows a pipe with a non-dumb TERM selects the terminal escape sequences.
        if ($IsWindows) {
            $run = Invoke-Isolated "$build/bin/bright_example.exe" -Terminal 'xterm'
            $run | ConvertTo-Json | Set-Content "$dir/bright-terminal.json"
            $line = (1..6 | ForEach-Object { "`e[1m`e[9$($_)m$('RGYBMC'[$_ - 1])`e[0m" }) -join ''
            $expected = @{ Out = ''; Err = "$line`n$line`n" }
            if ($run.Timeout -or $run.Exit -or (Get-OutputDifference $run $expected)) {
                throw 'Unexpected bright terminal output'
            }
        }
        $config = (Resolve-Path schema/prices.conf).Path
        foreach ($price in 11,13) {
            $params = @($config)
            if ($price -eq 13) { $params += '-p=13' }
            $run = Invoke-Isolated "$build/bin/orders_example.exe" $params
            $run | ConvertTo-Json | Set-Content "$dir/listings/orders-price-$price.json"
            $expected = @{ Out=''; Err="amount=$($price * 3) error=invalid item`n" }
            $difference = Get-OutputDifference $run $expected
            if ($run.Timeout -or $run.Exit -or $difference) {
                throw "Order price $price failed in $($run.Dir): $difference $($run.Err)"
            }
            $log = Get-Content -Raw "$($run.Dir)/coost-network/orders_example.log"
            foreach ($marker in 'order accepted units=3','order rejected','server stopped: 127.0.0.1:') {
                if (!$log.Contains($marker)) { throw "Missing $marker in $($run.Dir)" }
            }
            Write-Host "Order configuration and log verified for price $price"
        }
    }
    $results = @(foreach ($case in $catalog) {
        if ($Action -eq 'verify' -and $Group -ne 'slow' -and $case.name -match '^\[\w+\]\[slow\]') { continue }
        if ($Group -ne 'all' -and $case.name -notmatch "^\[$Group\]|^\[\w+\]\[$Group\]") { continue }
        $row = $index | Where-Object Test -CEQ $case.name | Select-Object -First 1
        Invoke-TestCase $exe $case $row.ExpectedExpression -ExpectedOutput $outputs[$case.name]
    })
    Write-TestReport $results $dir $Group
    Write-CoverageReport $index $results $dir
    Assert-TestRun $results
}

function Build-Edition($format, $output, [string[]]$options) {
    $dir = "$build/$format"
    New-Item -ItemType Directory -Force $dir | Out-Null
    & "$PSScriptRoot/reference.ps1" -Destination $dir
    $staged = "$dir/pending.$format"
    # Asciidoctor reports unresolved internal references at INFO in verbose mode.
    $env:ProgramData = $env:BUNDLE_USER_HOME
    $cli = @('exec','asciidoctor','-v','--failure-level','INFO','-S','unsafe',
             '-a',"reference-dir=$dir",'-a','reproducible','-a','data-uri','-o',$staged)
    Invoke-CheckedProgram bundle ($cli + $options + @('docs/ru/book.adoc'))
    try {
        [IO.File]::Move($staged, "$dir/$output", $true)
    } catch [IO.IOException], [UnauthorizedAccessException] {
        # Windows viewers can hold the previous edition open without delete sharing.
        if ($format -ne 'pdf' -or !(Test-Path -LiteralPath "$dir/$output" -PathType Leaf)) { throw }
        try {
            [IO.File]::Open("$dir/$output", 'Open', 'Read', 'None').Dispose()
            throw
        } catch [IO.IOException] {
            if (($_.Exception.HResult -band 0xffff) -ne 32) { throw }
        }
        $version = (Select-String '^:revnumber: ([0-9.]+) ' docs/ru/book.adoc).Matches[0].Groups[1].Value
        Write-Warning "$output is in use. Publishing a separate PDF for version $version."
        $output = "coost-reference-ru-$version.pdf"
        [IO.File]::Move($staged, "$dir/$output", $true)
    }
    Write-Host "Built $dir/$output"
}

if ($Action -in 'docs-html','check-all') {
    # Asciidoctor encodes SVG bytes verbatim in HTML data URIs.
    $images = New-Item -ItemType Directory -Path "$work/tmp/images-$([guid]::NewGuid())"
    try {
        Copy-Item docs/images/* -Destination $images.FullName -Recurse
        foreach ($svg in Get-ChildItem $images.FullName -Recurse -File -Filter '*.svg') {
            $text = [IO.File]::ReadAllText($svg.FullName).Replace("`r`n", "`n")
            [IO.File]::WriteAllText($svg.FullName, $text)
        }
        Build-Edition html index.html @('-b','html5','-a',"imagesdir=$($images.FullName)")
    } finally {
        Remove-Item -LiteralPath $images.FullName -Recurse -Force
    }
}
if ($Action -in 'docs-pdf','check-all') {
    Build-Edition pdf coost-reference-ru.pdf @('-r','asciidoctor-pdf','-b','pdf',
        '-a',"pdf-fontsdir=$work/fonts",'-a','pdf-theme=docs/themes/coost-theme.yml')
}
