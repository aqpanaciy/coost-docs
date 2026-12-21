# SPDX-License-Identifier: MIT
# Exercise the CLI exit codes against disposable copies of two real release builds.
param(
    [Parameter(Mandatory)][string]$Mingw,
    [Parameter(Mandatory)][string]$Msvc,
    [Parameter(Mandatory)][string]$Work,
    [string]$SourceRoot = "$PSScriptRoot/..",
    [Parameter(Mandatory)][string]$Version,
    [Parameter(Mandatory)][string]$DocsSha,
    [Parameter(Mandatory)][string]$CoostSha
)
. "$PSScriptRoot/package-common.ps1"
Assert-Identity
$work = [IO.Path]::GetFullPath($Work,$PWD.Path)
if (Test-Path -LiteralPath $work) { throw "Use a fresh test directory: $work" }
[void][IO.Directory]::CreateDirectory($work)
$id = @('-Version',$Version,'-DocsSha',$DocsSha,'-CoostSha',$CoostSha,'-Candidate')
$package = "$PSScriptRoot/package.ps1"
$verify = "$PSScriptRoot/verify-package.ps1"
$pair = "$work/good"
$name = "coost-docs-$Version-candidate.zip"
$good = "$pair/$name"
$copy = "$work/$name"

function Invoke-Check($Label, $Script, $Arguments, $ErrorPattern) {
    $log = "$work/$Label.log"
    & pwsh -NoProfile -File $Script @Arguments *> $log
    $code = $LASTEXITCODE
    $message = (Get-Content $log -Raw) -replace '\x1b\[[0-9;]*m',''
    if ($ErrorPattern) {
        if (!$code -or $message -notmatch $ErrorPattern) { throw "Unexpected result for $Label ($code): $message" }
    } elseif ($code) { throw "Failed $Label ($code): $message" }
    Write-Host "$Label OK (exit $code)"
}

$build = @('-SourceRoot',$SourceRoot,'-Mingw',$Mingw) + $id
$make = $build + @('-Msvc',$Msvc,'-Destination',$pair)
Invoke-Check create $package $make ''
Invoke-Check valid $verify ($id + @('-Archive',$good)) ''
$before = (Get-FileHash $good,"$good.sha256").Hash
Invoke-Check existing $package $make 'already exists'
Invoke-Check same-compiler $package ($build + @('-Msvc',$Mingw,'-Destination',$pair)) 'compiler or target'
Invoke-Check bad-revision $package ($make -replace "^$DocsSha$",('0' * 40)) 'Documentation SHA'

function Copy-TestZip {
    Copy-Item -LiteralPath $good -Destination $copy -Force
    Copy-Item -LiteralPath "$good.sha256" -Destination "$copy.sha256" -Force
}

function Test-Mutation($Label, $Change, $Expected, [switch]$Rehash) {
    Copy-TestZip
    $zip = [IO.Compression.ZipFile]::Open($copy,'Update')
    try {
        & $Change $zip
        if ($Rehash) {
            $zip.GetEntry('SHA256SUMS').Delete()
            $lines = foreach ($entry in $zip.Entries) {
                $stream = $entry.Open()
                try { $hash = (Get-FileHash -InputStream $stream).Hash.ToLowerInvariant() }
                finally { $stream.Dispose() }
                "$hash  $($entry.FullName)"
            }
            Set-TestEntry $zip SHA256SUMS ($lines -join "`n")
        }
    } finally { $zip.Dispose() }
    (Get-FileHash $copy).Hash.ToLowerInvariant() + "  $name" | Set-Content "$copy.sha256"
    Invoke-Check $Label $verify ($id + @('-Archive',$copy)) $Expected
}

function Set-TestEntry($Zip, $Key, $Value) {
    $entry = $Zip.GetEntry($Key)
    if ($entry) { $entry.Delete() }
    $stream = $Zip.CreateEntry($Key).Open()
    try { $stream.Write($utf8.GetBytes($Value)) } finally { $stream.Dispose() }
}

Copy-TestZip
('0' * 64) + "  $name" | Set-Content "$copy.sha256"
Invoke-Check outer $verify ($id + @('-Archive',$copy)) 'External SHA-256'
Test-Mutation corrupt { param($z) Set-TestEntry $z 'html/index.html' 'broken' } 'Internal SHA-256'
Test-Mutation missing { param($z) $z.GetEntry('LICENSES/MIT.txt').Delete() } 'Package missing' -Rehash
Test-Mutation extra { param($z) Set-TestEntry $z 'unexpected.exe' 'extra' } 'Package unexpected' -Rehash
Test-Mutation checksum { param($z) Set-TestEntry $z SHA256SUMS 'bad digest' } 'Malformed checksum'
Test-Mutation unsafe { param($z) Set-TestEntry $z '../escape' 'unsafe' } 'Unsafe ZIP'
Test-Mutation duplicate { param($z) [void]$z.CreateEntry('LICENSE.md') } 'Duplicate ZIP'
Test-Mutation forged {
    param($z)
    $reader = [IO.StreamReader]::new($z.GetEntry('reports/release.json').Open())
    try { $content = $reader.ReadToEnd() } finally { $reader.Dispose() }
    Set-TestEntry $z 'reports/release.json' ($content.Replace($CoostSha,('0' * 40)))
} 'Release identity' -Rehash
Test-Mutation incomplete {
    param($z)
    $z.GetEntry('reports/msvc/listings/keys_example.json').Delete()
} 'Package missing' -Rehash
Test-Mutation private-path {
    param($z)
    Set-TestEntry $z 'reports/mingw/coverage.txt' 'C:\Users\example\temporary'
} 'Local path' -Rehash
Test-Mutation secret {
    param($z)
    Set-TestEntry $z 'reports/msvc/coverage.txt' 'api_key=example'
} 'sensitive data' -Rehash
Test-Mutation generator {
    param($z)
    Set-TestEntry $z 'reports/mingw/generator.json' '[{"Input":"missing","Exit":0,"Header":false,"Result":"pass"}]'
} 'generator missing' -Rehash
Test-Mutation unexplained-skip {
    param($z)
    $reader = [IO.StreamReader]::new($z.GetEntry('reports/msvc/summary.json').Open())
    try { $summary = $reader.ReadToEnd() | ConvertFrom-Json } finally { $reader.Dispose() }
    $summary.results[0].Status = 'skip'
    Set-TestEntry $z 'reports/msvc/summary.json' ($summary | ConvertTo-Json -Depth 6)
} 'unexpected result' -Rehash
Test-Mutation assertion-drift {
    param($z)
    $reader = [IO.StreamReader]::new($z.GetEntry('reports/msvc/summary.json').Open())
    try { $summary = $reader.ReadToEnd() | ConvertFrom-Json } finally { $reader.Dispose() }
    $cases = @($summary.results | Where-Object Assertions -gt 1)
    ++$cases[0].Assertions
    --$cases[1].Assertions
    Set-TestEntry $z 'reports/msvc/summary.json' ($summary | ConvertTo-Json -Depth 6)
} 'Different status' -Rehash
if (Compare-Object $before (Get-FileHash $good,"$good.sha256").Hash) { throw 'Original pair changed' }
Invoke-Check preserved $verify ($id + @('-Archive',$good)) ''
