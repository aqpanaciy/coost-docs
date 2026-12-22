# SPDX-License-Identifier: MIT
param([Parameter(Mandatory)][string]$Destination)
$ErrorActionPreference = 'Stop'
$revision = (Get-Content "$PSScriptRoot/heob.rev" -Raw).Trim()
if ($revision -cnotmatch '^[0-9a-f]{40}$') { throw 'Invalid heob revision' }
if (Test-Path $Destination) { throw 'Use an empty destination path' }
$dir = New-Item -ItemType Directory -Path $Destination
$env:PATH = "$(Split-Path (Get-Command gcc.exe).Source);$env:PATH"
if ((gcc -dumpmachine) -ne 'x86_64-w64-mingw32') { throw 'Expected x64 w64devkit' }
Push-Location $dir
try {
    git clone --no-checkout https://github.com/aqpanaciy/heob.git .
    if ($LASTEXITCODE) { throw 'Cannot clone heob' }
    git checkout --detach $revision
    if ($LASTEXITCODE -or (git rev-parse HEAD) -cne $revision) { throw 'Unexpected heob checkout' }
    $url = git config -f .gitmodules submodule.dwarfstack.url
    $dwarf = git rev-parse HEAD:dwarfstack
    if ($url -cne 'https://github.com/ssbssa/dwarfstack.git' -or
        $dwarf -cne '3a25bb5ae81420d84daaa6c81433043af81718eb') { throw 'Unexpected dwarfstack pin' }
    git submodule update --init -- dwarfstack
    if ($LASTEXITCODE -or (git -C dwarfstack rev-parse HEAD) -cne $dwarf) { throw 'Cannot obtain dwarfstack' }
    make BITS=64 PREF= heob64.exe
    if ($LASTEXITCODE) { throw 'Cannot build heob64' }
    New-Item -ItemType Directory dwarfstack/build64 | Out-Null
    make -C dwarfstack/build64 -f ../Makefile -j4 bin/dwarfstack.dll
    if ($LASTEXITCODE) { throw 'Cannot build dwarfstack' }
    Copy-Item dwarfstack/build64/bin/dwarfstack.dll dwarfstack64.dll
    @{
        heob=$revision; dwarfstack=$dwarf; gcc=(gcc -dumpfullversion)
        exe=(Get-FileHash heob64.exe).Hash; dll=(Get-FileHash dwarfstack64.dll).Hash
    } | ConvertTo-Json | Set-Content tool.json
} finally { Pop-Location }
