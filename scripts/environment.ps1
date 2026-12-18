# SPDX-License-Identifier: MIT
$env:COOST_PROJECT = [IO.Path]::GetFullPath("$PSScriptRoot/../../coost-project")
$env:TEMP = $env:TMP = Join-Path $env:COOST_PROJECT 'tmp'
New-Item -ItemType Directory -Force $env:TEMP | Out-Null
$env:XMAKE_CONFIGDIR = Join-Path $env:COOST_PROJECT 'config'
$env:XMAKE_GLOBALDIR = Join-Path $env:COOST_PROJECT 'global'
$env:BUNDLE_PATH = Join-Path $env:COOST_PROJECT 'gems'
$env:BUNDLE_USER_HOME = Join-Path $env:COOST_PROJECT 'bundle'
$env:BUNDLE_APP_CONFIG = Join-Path $env:COOST_PROJECT 'bundle-config'
$env:GEM_SPEC_CACHE = Join-Path $env:COOST_PROJECT 'gem-spec-cache'
$rubyBin = Join-Path $env:COOST_PROJECT 'rubyinstaller-3.4.13-1-x64/bin'
if (($env:PATH -split ';') -notcontains $rubyBin) { $env:PATH = "$rubyBin;$env:PATH" }
