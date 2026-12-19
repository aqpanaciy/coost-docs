# SPDX-License-Identifier: MIT
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/environment.ps1"
$p = $env:COOST_PROJECT
if (!(Test-Path "$rubyBin/ruby.exe")) {
    $archive = "$p/tmp/ruby.7z"
    Invoke-WebRequest 'https://github.com/oneclick/rubyinstaller2/releases/download/RubyInstaller-3.4.13-1/rubyinstaller-3.4.13-1-x64.7z' -OutFile $archive
    if ((Get-FileHash $archive).Hash -ne '228d698c2311dee6207017634faac64a07b7208cdc7a6a50972c4b19d9153a42') {
        throw 'Ruby archive checksum mismatch'
    }
    & "$env:SystemRoot\System32\tar.exe" -xf $archive -C $p
    if ($LASTEXITCODE) { throw 'Ruby extraction failed' }
}
$noto = 'https://raw.githubusercontent.com/notofonts/noto-fonts/ffebf8c1ee449e544955a7e813c54f9b73848eac'
$mono = 'https://raw.githubusercontent.com/JetBrains/JetBrainsMono/19371302b95d218af43299bce79ddbddd0bc364d'
$doctest = 'https://raw.githubusercontent.com/doctest/doctest/1da23a3e8119ec5cce4f9388e91b065e20bf06f5'
$files = @{
    'fonts/Noto-OFL.txt' = "$noto/LICENSE"
    'fonts/JetBrainsMono-OFL.txt' = "$mono/OFL.txt"
    'include/doctest/doctest.h' = "$doctest/doctest/doctest.h"
    'include/doctest/LICENSE.txt' = "$doctest/LICENSE.txt"
}
foreach ($family in 'NotoSerif', 'NotoSans', 'JetBrainsMono') {
    $base = if ($family -eq 'JetBrainsMono') { "$mono/fonts/ttf" } else { "$noto/hinted/ttf/$family" }
    foreach ($style in 'Regular', 'Bold', 'Italic', 'BoldItalic') {
        $file = "$family-$style.ttf"
        $files["fonts/$file"] = "$base/$file"
    }
}
foreach ($key in $files.Keys) {
    $dest = Join-Path $p $key
    if (!(Test-Path $dest)) {
        New-Item -ItemType Directory -Force (Split-Path $dest) | Out-Null
        Invoke-WebRequest $files[$key] -OutFile $dest
    }
}
foreach ($line in Get-Content "$PSScriptRoot/dependencies.sha256") {
    $hash, $path = $line -split '  ', 2
    if ((Get-FileHash "$p/$path").Hash -ne $hash) { throw "Dependency checksum mismatch: $path" }
}
Push-Location "$PSScriptRoot/.."
$originalData = $env:ProgramData
try {
    New-Item -ItemType Directory -Force $env:BUNDLE_USER_HOME | Out-Null
    $env:ProgramData = $env:BUNDLE_USER_HOME
    $env:BUNDLE_FROZEN = 'true'
    bundle install
    if ($LASTEXITCODE) { throw 'Bundle installation failed' }
} finally {
    $env:ProgramData = $originalData
    Pop-Location
}
