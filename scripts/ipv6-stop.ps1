# SPDX-License-Identifier: MIT
param([switch]$IncludeWildcard)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/environment.ps1"
. "$PSScriptRoot/test-runner.ps1"
Set-Location "$PSScriptRoot/.."
$build = "$env:COOST_PROJECT/build"
xmake build echo_example
if ($LASTEXITCODE) { throw 'Failed to build echo_example' }
$dir = "$build/reports/native-stop"
New-Item -ItemType Directory -Force $dir | Out-Null
$revision = git -C ../coost rev-parse HEAD
if (git -C ../coost status --porcelain) { $revision += ' (modified)' }
$modes = [ordered]@{ v4='127.0.0.1'; v6='::1' }
if ($IncludeWildcard) {
    $modes.any4 = '0.0.0.0'
    $modes.any6 = '::'
}
$results = foreach ($mode in $modes.Keys) {
    $run = Invoke-Isolated "$build/bin/echo_example.exe" @($mode) 6
    $log = Get-Content -Raw "$($run.Dir)/coost-network/echo_example.log" -ErrorAction SilentlyContinue
    $ip = $modes[$mode]
    $expected = if ($mode.StartsWith('any')) { 'EOF stopped' } else { 'echo=X stopped' }
    $passed = !$run.Timeout -and $run.Exit -eq 0 -and $run.Err.Contains("before-stop bind=$ip port=") -and
        $run.Err.TrimEnd().EndsWith($expected) -and $log -and $log.Contains("server stopped: $ip") -and
        $log -notmatch 'connectex bind local address failed'
    [pscustomobject]@{ Address=$ip; Passed=$passed; Process=$run; Log=$log }
}
$record = [ordered]@{
    revision=$revision; os=[Environment]::OSVersion.VersionString
    deadlineSeconds=6; results=$results
}
$record | ConvertTo-Json -Depth 5 | Set-Content "$dir/result.json"
$results | Format-Table Address,Passed,@{n='Exit';e={$_.Process.Exit}},@{n='Timeout';e={$_.Process.Timeout}}
if ($results | Where-Object { !$_.Passed }) { throw "Native shutdown failed. See $dir/result.json" }
