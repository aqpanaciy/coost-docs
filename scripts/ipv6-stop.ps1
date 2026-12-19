# SPDX-License-Identifier: MIT
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/environment.ps1"
. "$PSScriptRoot/test-runner.ps1"
Set-Location "$PSScriptRoot/.."
$build = "$env:COOST_PROJECT/build"
xmake build echo_example
if ($LASTEXITCODE) { throw 'Failed to build echo_example' }
$dir = "$build/reports/ipv6-stop"
New-Item -ItemType Directory -Force $dir | Out-Null
$revision = git -C ../coost rev-parse HEAD
$exe = "$build/bin/echo_example.exe"
# One attempt per mode. Never replace a native failure with a workaround result.
$native = Invoke-Isolated $exe @('native') 6
$wake = Invoke-Isolated $exe @() 6
$record = [ordered]@{
    revision=$revision; os=[Environment]::OSVersion.VersionString
    deadlineSeconds=6; native=$native; workaround=$wake
}
$record | ConvertTo-Json -Depth 4 | Set-Content "$dir/result.json"
Get-Content "$dir/result.json"
if ($native.Err -notmatch 'echo=ok connections=0 before-stop port=\d+') { throw 'Native probe did not reach stop' }
if ($native.Timeout) {
    Write-Warning 'Native IPv6 stop timed out. The recorded exit code belongs to the terminated child.'
} elseif ($native.Exit -or $native.Err -notmatch 'echo=X stopped') {
    throw 'Unexpected failure during native stop'
} else {
    Write-Host 'Native IPv6 stop returned. Review the workaround for this revision.'
}
if ($wake.Timeout -or $wake.Exit -or $wake.Err.Trim() -cne 'echo=X stopped') { throw 'IPv6 wake-up failed' }
