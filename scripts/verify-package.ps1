# SPDX-License-Identifier: MIT
# Verify a detached pair without extracting or trusting any member paths.
param(
    [Parameter(Mandatory)][string]$Archive,
    [Parameter(Mandatory)][string]$Version,
    [Parameter(Mandatory)][string]$DocsSha,
    [Parameter(Mandatory)][string]$CoostSha,
    [switch]$Candidate
)
. "$PSScriptRoot/package-common.ps1"
Assert-Identity
$path = (Get-Item -LiteralPath $Archive).FullName
$suffix = if ($Candidate) { '-candidate' } else { '' }
$name = "coost-docs-$Version$suffix.zip"
if ([IO.Path]::GetFileName($path) -cne $name) { throw "Expected $name" }
$outer = Read-Digests ([IO.File]::ReadAllBytes("$path.sha256"))
if ($outer.Count -ne 1 -or $outer.Keys -cnotcontains $name -or
    $outer[$name] -ne (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash) {
    throw 'External SHA-256 mismatch'
}

$files = @{}
$zip = [IO.Compression.ZipFile]::OpenRead($path)
try {
    $total = 0L
    foreach ($entry in $zip.Entries) {
        $key = $entry.FullName
        if ($key -cnotmatch '\A[a-zA-Z0-9_.-]+(?:/[a-zA-Z0-9_.-]+)*\z' -or
            $key -match '(^|/)\.{1,2}(/|$)' -or (($entry.ExternalAttributes -shr 16) -band 0xf000) -eq 0xa000) {
            throw "Unsafe ZIP path or link: $key"
        }
        if ($files.ContainsKey($key)) { throw "Duplicate ZIP member: $key" }
        $total += $entry.Length
        if ($total -gt 256MB -or $entry.Length -gt 64MB -or $files.Count -ge 4096) {
            throw 'ZIP exceeds package safety limits'
        }
        $stream = $entry.Open()
        try {
            $bytes = [byte[]]::new($entry.Length)
            $stream.ReadExactly($bytes,0,$bytes.Length)
            if ($stream.ReadByte() -ne -1) { throw "Invalid ZIP length: $key" }
            $files[$key] = $bytes
        } finally { $stream.Dispose() }
    }
} finally { $zip.Dispose() }
if ($files.Keys -cnotcontains 'SHA256SUMS') { throw 'Missing SHA256SUMS' }
$hashes = Read-Digests $files['SHA256SUMS']
$files.Remove('SHA256SUMS')
Assert-Names $hashes.Keys $files.Keys 'Internal checksum list'
foreach ($key in $files.Keys) {
    if ((Get-Digest $files[$key]) -cne $hashes[$key]) { throw "Internal SHA-256 mismatch: $key" }
}
Assert-Payload $files
Write-Host "Verified $name ($($files.Count) internal hashes and external SHA-256)"
