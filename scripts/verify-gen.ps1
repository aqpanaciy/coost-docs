# SPDX-License-Identifier: MIT
param([ValidateSet('mingw','msvc')][string]$Toolchain = 'mingw')
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/environment.ps1"
. "$PSScriptRoot/test-runner.ps1"
Set-Location "$PSScriptRoot/.."
$root = Join-Path $env:TEMP ("schema-" + [guid]::NewGuid().ToString('N'))
$docs = "$root/coost-docs"
New-Item -ItemType Directory -Path $docs | Out-Null
Write-Host "Disposable build: $root"
$revision = git -C ../coost rev-parse HEAD
if ($LASTEXITCODE -or (git -C ../coost status --porcelain)) { throw 'Expected a clean library checkout' }
git -C ../coost archive --format=zip "--output=$root/coost.zip" HEAD
if ($LASTEXITCODE) { throw 'Cannot export coost' }
Expand-Archive -LiteralPath "$root/coost.zip" -DestinationPath "$root/coost"
Copy-Item xmake.lua, schema, service, snippets, scripts, tests -Destination $docs -Recurse
New-Item -ItemType Directory -Path "$root/coost-project/include" -Force | Out-Null
Copy-Item "$env:COOST_PROJECT/include/doctest" "$root/coost-project/include" -Recurse
Set-Location $docs
. ./scripts/environment.ps1
$build = "$env:COOST_PROJECT/build"
if ($Toolchain -eq 'mingw') {
    $mingw = Split-Path -Parent (Split-Path -Parent (Get-Command g++).Source)
    xmake f -p mingw -a x86_64 -m release "--mingw=$mingw" -o $build
} else {
    xmake f -p windows -a x64 -m release -o $build
}
if ($LASTEXITCODE) { throw 'Configuration failed' }
foreach ($type in 'int','int64') {
    if ($type -eq 'int64') {
        $schema = (Get-Content schema/orders.proto -Raw).Replace('int units', 'int64 units')
        Set-Content schema/orders.proto $schema -Encoding utf8 -NoNewline
    }
    xmake build -j 6 orders_example *> "$root/$type.log"
    if ($LASTEXITCODE) { Get-Content "$root/$type.log" -Tail 16; throw "Example build failed: $type" }
    if (!(Select-String -Quiet -SimpleMatch "$type units;" "$build/generated/orders.h")) {
        throw "Stale generated field: $type"
    }
    foreach ($source in 'client.cc','server.cc') {
        if (!(Select-String -Quiet -SimpleMatch $source "$root/$type.log")) { throw "Missing compilation of $source" }
    }
    $run = Invoke-Isolated "$build/bin/orders_example.exe"
    if ($run.Exit -or $run.Timeout -or $run.Err.Trim() -cne 'amount=21 error=invalid item') {
        throw "Example failed: $($run.Err)"
    }
    xmake build -j 6 api_tests *> "$root/$type-tests.log"
    if ($LASTEXITCODE) { Get-Content "$root/$type-tests.log" -Tail 16; throw 'Test build failed' }
    $exe = "$build/bin/api_tests.exe"
    $cases = @(Get-TestCatalog $exe | Where-Object name -Match '\[generated\]')
    if ($cases.Count -ne 4) { throw 'Missing generated interface tests' }
    $results = @(foreach ($case in $cases) { Invoke-TestCase $exe $case '' })
    Write-TestReport $results "$root/$type-results" $type
    Assert-TestRun $results
    Write-Host "$revision $type verified"
}
