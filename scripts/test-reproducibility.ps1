# SPDX-License-Identifier: MIT
# Render the committed book twice without changing the developer's checkout.
param(
    [Parameter(Mandatory)][string]$Work,
    [string]$CiMingw, [string]$CiMsvc
)
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath($Work,$PWD.Path)
if (Test-Path -LiteralPath $root) { throw "Use a fresh directory: $root" }
[void][IO.Directory]::CreateDirectory($root)
$source = (Get-Item "$PSScriptRoot/..").FullName
$saved = @{}
foreach ($key in 'COOST_PROJECT','TEMP','TMP','XMAKE_CONFIGDIR','XMAKE_GLOBALDIR','BUNDLE_PATH',
    'BUNDLE_USER_HOME','BUNDLE_APP_CONFIG','GEM_SPEC_CACHE','PATH','BUNDLE_FROZEN','ProgramData') {
    $saved[$key] = [Environment]::GetEnvironmentVariable($key)
}
$config = [ordered]@{status='failed'; checkouts=@{}}
function Invoke-GitChecked {
    $out = git @args
    if ($LASTEXITCODE) { throw "Git failed: $args" }
    $out
}

function Invoke-Render($Checkout, $Format, $Log) {
    & pwsh -NoProfile -File "$Checkout/scripts/run.ps1" -Action "docs-$Format" *> $Log
    if ($LASTEXITCODE) { throw "Cannot render $Format. See $Log" }
}

try {
    $sha = Invoke-GitChecked -C $source rev-parse HEAD
    $pin = Invoke-GitChecked -C $source show HEAD:scripts/coost.rev
    $config.docs = $sha
    $config.coost = $pin
    Invoke-GitChecked -C $source bundle create "$root/docs.bundle" HEAD
    Invoke-GitChecked -C "$source/../coost" archive -o "$root/library.tar" $pin include/co
    foreach ($style in 'lf','crlf') {
        $base = "$root/$style"
        $checkout = "$base/coost-docs"
        $project = "$base/coost-project"
        $build = "$project/build"
        $setting = if ($style -eq 'lf') { 'input' } else { 'true' }
        Invoke-GitChecked -c advice.detachedHead=false clone -q -c "core.autocrlf=$setting" "$root/docs.bundle" $checkout
        if ((Invoke-GitChecked -C $checkout rev-parse HEAD) -cne $sha) { throw "Wrong $style checkout" }
        $lines = Invoke-GitChecked -C $checkout ls-files --eol
        $lines | Set-Content "$base/eol.txt"
        $bad = @($lines | Where-Object { $_ -match '^i/(lf|crlf|mixed)\s+' -and $_ -notmatch "\sw/$style\s" })
        $images = @($lines | Where-Object { $_ -match '\tdocs/images/.*\.svg$' })
        if ($bad.Count -or $images.Count -lt 3 -or ($images -notmatch "\sw/$style\s")) {
            throw "Unexpected line endings in $base/eol.txt"
        }
        [void][IO.Directory]::CreateDirectory("$base/coost")
        tar -xf "$root/library.tar" -C "$base/coost"
        if ($LASTEXITCODE) { throw 'Cannot unpack public headers' }
        [void][IO.Directory]::CreateDirectory("$project/bundle")
        foreach ($dir in 'fonts','gems','include') {
            Copy-Item -LiteralPath "$source/../coost-project/$dir" -Destination $project -Recurse
        }
        . "$checkout/scripts/environment.ps1"
        $env:PATH = "$source/../coost-project/rubyinstaller-3.4.13-1-x64/bin;$env:PATH"
        $env:BUNDLE_FROZEN = 'true'
        $env:ProgramData = $env:BUNDLE_USER_HOME
        $deps = [ordered]@{}
        foreach ($line in Get-Content "$checkout/scripts/dependencies.sha256") {
            $hash,$file = $line -split '  ',2
            if ((Get-FileHash "$project/$file").Hash -ne $hash) { throw "Dependency mismatch: $file" }
            $deps[$file] = $hash
        }
        $deps['Gemfile.lock'] = (Get-FileHash "$checkout/Gemfile.lock").Hash
        $version = (Select-String '^:revnumber: ([0-9.]+) ' "$checkout/docs/ru/book.adoc").Matches[0].Groups[1].Value
        $order = if ($style -eq 'lf') { 'html','pdf' } else { 'pdf','html' }
        Push-Location $checkout
        try {
            $info = [ordered]@{
                docs=$sha; coost=$pin; version=$version; toolchain=$style; modified=$false
                lineEndings=$images; renderOrder=$order; dependencies=$deps
                ruby=(ruby --version); powershell=$PSVersionTable.PSVersion.ToString()
                asciidoctor=(bundle exec asciidoctor --version | Select-Object -First 1)
                pdf=(bundle exec asciidoctor-pdf --version | Select-Object -First 1)
            }
            $config.checkouts[$style] = $info
            foreach ($format in $order) { Invoke-Render $checkout $format "$base/$format.log" }
            if (Invoke-GitChecked status --porcelain) { throw "Modified checkout: $style" }
        } finally { Pop-Location }
        [void][IO.Directory]::CreateDirectory("$build/reports")
        $info | ConvertTo-Json -Depth 6 | Set-Content "$build/reports/build.json"
        @('reports/build.json','pdf/coost-reference-ru.pdf','html/index.html') | ForEach-Object {
            (Get-FileHash "$build/$_").Hash.ToLowerInvariant() + "  $_"
        } | Set-Content "$build/SHA256SUMS"
    }
    $pair = @{
        Lf="$root/lf/coost-project/build"; Crlf="$root/crlf/coost-project/build"
        DocsSha=$sha; CoostSha=$pin; Version=$version
    }
    & "$PSScriptRoot/compare-editions.ps1" @pair -CiMingw $CiMingw -CiMsvc $CiMsvc -Report "$root/comparison.json"
    $config.status = 'passed'
} catch {
    $config.error = $_.Exception.Message
    throw
} finally {
    foreach ($key in $saved.Keys) { [Environment]::SetEnvironmentVariable($key,$saved[$key]) }
    $config | ConvertTo-Json -Depth 8 | Set-Content "$root/checkouts.json"
}
