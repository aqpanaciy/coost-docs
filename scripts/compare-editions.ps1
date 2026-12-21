# SPDX-License-Identifier: MIT
# Read finished editions as bytes. Never rewrite a build or extract an archive.
[CmdletBinding(DefaultParameterSetName='Release')]
param(
    [Parameter(Mandatory,ParameterSetName='Release')][string]$Mingw,
    [Parameter(Mandatory,ParameterSetName='Release')][string]$Msvc,
    [Parameter(ParameterSetName='Release')][switch]$Candidate,
    [Parameter(Mandatory,ParameterSetName='Eol')][string]$Lf,
    [Parameter(Mandatory,ParameterSetName='Eol')][string]$Crlf,
    [string]$CiMingw, [string]$CiMsvc,
    [Parameter(Mandatory)][string]$DocsSha,
    [Parameter(Mandatory)][string]$CoostSha,
    [Parameter(Mandatory)][string]$Version,
    [Parameter(Mandatory)][string]$Report
)
. "$PSScriptRoot/package-common.ps1"
$target = [IO.Path]::GetFullPath($Report,$PWD.Path)
[void][IO.Directory]::CreateDirectory((Split-Path $target))
$result = [ordered]@{
    docs=$DocsSha; coost=$CoostSha; version=$Version; status='failed'
    builds=[ordered]@{}; differences=@(); errors=@()
}

function Get-EditionDetails([string]$Name, [byte[]]$Bytes) {
    $record = [ordered]@{ bytes=$Bytes.Length; sha256=(Get-Digest $Bytes) }
    if ($Name.EndsWith('.html')) {
        try {
            $text = $utf8.GetString($Bytes)
            $record.utf8 = $true
        } catch {
            $text = [Text.Encoding]::UTF8.GetString($Bytes)
            $record.utf8 = $false
        }
        $record.bom = $text.StartsWith([string][char]0xfeff,[StringComparison]::Ordinal)
        $record.crlf = [regex]::Matches($text,"`r`n").Count
        $record.svg = @(foreach ($m in [regex]::Matches($text,'data:image/svg\+xml;base64,([A-Za-z0-9+/=]+)')) {
            try { Get-Digest ([Convert]::FromBase64String($m.Groups[1].Value)) }
            catch { 'invalid base64' }
        })
    } else {
        $text = [Text.Encoding]::Latin1.GetString($Bytes)
        $record.metadata = @([regex]::Matches($text,'/(?:CreationDate|ModDate|Producer|Creator)\s*\([^)]{0,160}\)') |
            ForEach-Object { Get-Digest $utf8.GetBytes($_.Value) })
    }
    $record.localPath = $text -match '(?i)file:///|[a-z]:[\\/](?:Users|chat_gpt|a)[\\/]'
    return $record
}

function Find-FirstDifference([byte[]]$A, [byte[]]$B) {
    if ([Linq.Enumerable]::SequenceEqual[byte]($A,$B)) { return -1 }
    $limit = [Math]::Min($A.Length,$B.Length)
    for ($i=0; $i -lt $limit; ++$i) {
        if ($A[$i] -ne $B[$i]) { return $i }
    }
    return $limit
}

try {
    Assert-Identity
    $eol = $PSCmdlet.ParameterSetName -eq 'Eol'
    if ($eol) { $dirs = [ordered]@{lf=$Lf; crlf=$Crlf} }
    else { $dirs = [ordered]@{mingw=$Mingw; msvc=$Msvc} }
    if ($CiMingw -or $CiMsvc) {
        if (!$CiMingw -or !$CiMsvc -or $Candidate) { throw 'CI comparison needs both artifacts and clean builds' }
        $dirs['ci-mingw'] = $CiMingw
        $dirs['ci-msvc'] = $CiMsvc
    }
    $baseline = @{}
    foreach ($label in $dirs.Keys) {
        $dir = [IO.Path]::GetFullPath($dirs[$label],$PWD.Path)
        $entry = [ordered]@{ files=[ordered]@{} }
        $result.builds[$label] = $entry
        try {
            $sums = Read-Digests ([IO.File]::ReadAllBytes("$dir/SHA256SUMS"))
            $raw = [IO.File]::ReadAllBytes("$dir/reports/build.json")
            if ((Get-Digest $raw) -ne $sums['reports/build.json']) { throw 'Invalid build.json checksum' }
            $info = $utf8.GetString($raw) | ConvertFrom-Json
            $entry.environment = $info | Select-Object docs,coost,version,modified,toolchain,compiler,
                xmake,ruby,asciidoctor,pdf,powershell,sourcesSha256,dependencies,lineEndings,renderOrder
            $tool = $label -replace '^ci-',''
            if ($info.toolchain -cne $tool -or
                ($tool -eq 'mingw' -and $info.compiler -cnotmatch '^MinGW-w64 GCC .+ mingw-x86_64-release ') -or
                ($tool -eq 'msvc' -and $info.compiler -cnotmatch '^MSVC .+ windows-x64-release ')) {
                throw 'Compiler or target mismatch'
            }
            if ($info.docs -cne $DocsSha -or $info.coost -cne $CoostSha -or $info.version -cne $Version -or
                $info.modified -isnot [bool] -or ($info.modified -and !$Candidate)) {
                throw 'Unexpected revision, version or modified sources'
            }
            if ($tool -in 'mingw','msvc') {
                $sources = [IO.File]::ReadAllBytes("$dir/reports/sources.sha256")
                $hash = Get-Digest $sources
                if ($hash -ne $info.sourcesSha256 -or $hash -ne $sums['reports/sources.sha256']) {
                    throw 'Source manifest checksum mismatch'
                }
                $manifest = Read-Digests $sources
                $entry.environment.dependencies = [ordered]@{
                    'Gemfile.lock' = $manifest['Gemfile.lock']
                    'scripts/dependencies.sha256' = $manifest['scripts/dependencies.sha256']
                }
                $entry.environment.renderOrder = 'html','pdf'
            }
            foreach ($file in $editions) {
                try {
                    $bytes = [IO.File]::ReadAllBytes("$dir/$file")
                    $details = Get-EditionDetails $file $bytes
                    $entry.files[$file] = $details
                    if (!$baseline.ContainsKey($file)) {
                        $baseline[$file] = @{label=$label; bytes=$bytes}
                    } else {
                        $offset = Find-FirstDifference $baseline[$file].bytes $bytes
                        if ($offset -ge 0) {
                            $result.differences += [ordered]@{
                                file=$file; reference=$baseline[$file].label; build=$label; firstByte=$offset
                            }
                            $result.errors += "Editions differ: $file ($label), first byte offset $offset"
                        }
                    }
                    if ($file.EndsWith('.html') -and !$details.utf8) { throw 'Invalid UTF-8' }
                    if (!$bytes.Length -or $details.sha256 -cne $sums[$file]) { throw 'Missing or invalid checksum' }
                } catch { $result.errors += "$label $file - $($_.Exception.Message)" }
            }
        } catch { $result.errors += "$label - $($_.Exception.Message)" }
    }
    if ($result.errors.Count) { throw ($result.errors -join "`n") }
    $result.status = 'passed'
} catch {
    if (!$result.errors.Count) { $result.errors += $_.Exception.Message }
    throw
} finally {
    [IO.File]::WriteAllBytes($target,(Get-JsonBytes $result))
    Write-Host "Edition comparison: $($result.status) ($target)"
}
