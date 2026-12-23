# SPDX-License-Identifier: MIT
# Run with the gen binary built for the active toolchain.
param([Parameter(Mandatory)][string]$Build)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/test-runner.ps1"
$tool = if ($IsWindows) { "$Build/bin/gen.exe" } else { "$Build/bin/gen" }
$schemaDir = New-Item -ItemType Directory (Join-Path $env:TEMP ([guid]::NewGuid().ToString('N')))
$schema = Join-Path $schemaDir 'sample.proto'
$missing = Invoke-Isolated $tool @($schema)
if ($missing.Timeout -or $missing.Exit -ne 0 -or
    ($missing.Out + $missing.Err) -notmatch 'failed to open proto file' -or
    (Test-Path "$($missing.Dir)/sample.h")) {
    throw "Review missing-input behavior for coost 0ee31c1 in $($missing.Dir)"
}
$results = @([pscustomobject]@{ Input='missing'; Exit=$missing.Exit; Header=$false; Result='pass' })
foreach ($type in 'int','int64','double','bool','string') {
    # Never accept a header left by an earlier call, even on exit code zero.
    "object Sample { $type value }" | Set-Content -LiteralPath $schema -Encoding ascii
    $run = Invoke-Isolated $tool @($schema)
    $header = "$($run.Dir)/sample.h"
    $field = if ($type -eq 'string') { 'co::string' } else { $type }
    if ($run.Timeout -or $run.Exit -ne 0 -or !(Test-Path $header -PathType Leaf) -or
        !(Select-String -Quiet -Path $header -Pattern "^\s*$field value;\s*$")) {
        throw "Expected a fresh $field field in $header. Exit $($run.Exit) $($run.Err)"
    }
    $results += [pscustomobject]@{ Input=$type; Exit=$run.Exit; Header=$true; Result='pass' }
}
$results | ConvertTo-Json | Set-Content "$Build/reports/generator.json"
Write-Host 'Generator CLI: missing input and five fresh typed headers verified.'
