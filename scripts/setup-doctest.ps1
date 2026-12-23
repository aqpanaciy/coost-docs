# SPDX-License-Identifier: MIT
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath("$PSScriptRoot/../../coost-project")
$doctest = 'https://raw.githubusercontent.com/doctest/doctest/1da23a3e8119ec5cce4f9388e91b065e20bf06f5'
$files = @{
    'include/doctest/doctest.h' = "$doctest/doctest/doctest.h"
    'include/doctest/LICENSE.txt' = "$doctest/LICENSE.txt"
}
$manifest = Get-Content "$PSScriptRoot/dependencies.sha256"
foreach ($path in $files.Keys) {
    $expected = @($manifest | Where-Object { $_.EndsWith("  $path") })
    if ($expected.Count -ne 1) { throw "Missing or ambiguous checksum for $path" }
    $dest = Join-Path $root $path
    if (!(Test-Path -LiteralPath $dest)) {
        New-Item -ItemType Directory -Force (Split-Path $dest) | Out-Null
        Invoke-WebRequest $files[$path] -OutFile $dest
    }
    if ((Get-FileHash -LiteralPath $dest).Hash -ne ($expected[0] -split '  ')[0]) {
        throw "Dependency checksum mismatch: $path"
    }
}
