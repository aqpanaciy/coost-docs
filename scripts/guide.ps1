# SPDX-License-Identifier: MIT
# Join the source snapshot to reader-facing sections without inventing test results.
param([Parameter(Mandatory)][string]$Destination)
$ErrorActionPreference = 'Stop'
$routes = Import-Csv coverage/guide.csv
$inventory = Import-Csv coverage/inventory.csv
$book = Get-Content docs/ru/chapters/guide.adoc -Raw
$seen = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
$groups = @{}
$links = [Collections.Generic.Dictionary[string,string]]::new([StringComparer]::Ordinal)
$review = foreach ($route in $routes) {
    $id = $route.Section
    if (!$book.Contains("[[$id]]") -or !$book.Contains("include::{reference-dir}/$id.adoc[]") -or
        !(Test-Path -LiteralPath $route.Listing -PathType Leaf)) {
        throw "Missing section, signature include or listing for $id"
    }
    if (!$groups.ContainsKey($id)) { $groups[$id] = [Collections.Generic.List[object]]::new() }
    $items = @($inventory | Where-Object {
        $_.Header -ceq $route.Header -and $_.Stage -and
        [int]($_.Line.Split('|')[0]) -ge [int]$route.First -and
        [int]($_.Line.Split('|')[0]) -le [int]$route.Last
    })
    if (!$items.Count) { throw "Empty section range $id / $($route.Header)" }
    foreach ($row in $items) {
        $key = "$($row.Source):$($row.Line):$($row.Name)"
        if (!$seen.Add($key)) { throw "Overlapping routes for $key" }
        $groups[$id].Add($row)
        $links["$($row.Name)|$id"] = $id
        [pscustomobject]@{
            Header=$row.Header; Source=$row.Source; Line=$row.Line; Symbol=$row.Name
            Signature=$row.Signature; Section=$id; Listing=$route.Listing
            Evidence=$(switch ($row.Decision) {
                required { 'pending' }
                recheck { 'recheck' }
                default { $row.Decision }
            })
        }
    }
}
if ($review.Count -ne @($inventory | Where-Object Stage).Count) { throw 'Incomplete guide mapping' }
# Associate only explicitly reviewed declarations with evidence. A name match
# alone cannot distinguish overloads or establish that a test passed.
$api = Import-Csv coverage/api.csv
$byKey = [Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
foreach ($item in $review) {
    $item | Add-Member NoteProperty Tests ''
    $byKey.Add("$($item.Header):$($item.Line):$($item.Symbol)", $item)
}
foreach ($link in Import-Csv coverage/overloads.csv) {
    $key = "$($link.Header):$($link.Line)"
    $item = $byKey["${key}:$($link.Symbol)"]
    if (!$item) {
        # Older index entries include a parameter list after the symbol.
        $name = $link.Symbol.Split('(')[0]
        $item = $byKey["${key}:$name"]
    }
    $match = @($api | Where-Object {
        $_.Header -ceq $link.Header -and $_.Symbol -ceq $link.Symbol -and
        $_.Test -ceq $link.Test -and $_.Status -eq 'mapped'
    })
    if (!$item -or
        $match.Count -ne 1 -or
        $item.Evidence -notin 'pending','recheck','mapped' -or $link.Test -cin $item.Tests.Split('|')) {
        throw "Invalid overload evidence: $key $($link.Test)"
    }
    if ($item.Tests) { $item.Tests += '|' }
    $item.Tests += $link.Test
    if ($item.Evidence -eq 'pending') { $item.Evidence = 'mapped' }
}
foreach ($symbol in 'gen CLI','output','failure') {
    $item = @($review | Where-Object { $_.Header -eq 'gen' -and $_.Symbol -ceq $symbol })
    if ($item.Count -ne 1 -or $item[0].Tests -or !(Test-Path scripts/check-generator.ps1)) {
        throw "Invalid generator scenario: $symbol"
    }
    $item[0].Evidence = 'cli'
    $item[0].Tests = 'scripts/check-generator.ps1'
}
. "$PSScriptRoot/scenarios.ps1"
$matrix = Read-ScenarioMap
foreach ($item in $review) {
    $key = "$($item.Header):$($item.Line):$($item.Symbol)"
    $entry = $matrix[$key]
    $item | Add-Member NoteProperty Scenario $(if ($entry) { $entry.Scenario } else { '' })
    $item | Add-Member NoteProperty ContextBasis ''
    if ($entry) {
        if ($entry.Role -eq 'Context') {
            if ($item.Evidence -ne 'pending' -or $item.Tests) { throw "Unexpected context link: $key" }
            $item.Evidence = 'context'
            $item.ContextBasis = $entry.Basis
        } elseif ($item.Evidence -ne 'mapped' -or !$item.Tests) {
            throw "Missing direct link: $key"
        }
        [void]$matrix.Remove($key)
    }
    if ($item.Evidence -eq 'pending' -or ($item.Evidence -in 'mapped','recheck' -and !$item.Tests)) {
        throw "Unreviewed guide declaration: $key"
    }
}
if ($matrix.Count) { throw "Missing guide declarations: $($matrix.Keys -join ', ')" }
$review | Export-Csv "$Destination/guide.csv" -Encoding utf8
foreach ($id in $groups.Keys) {
    $block = & {
        $last = ''
        $lineCount = 0
        foreach ($row in $groups[$id]) {
            $owner = $row.Name -creplace '::[^:]+$', ''
            if (!$row.Name.Contains('::')) { $owner = '' }
            if ($row.Name -match '^co::(now|mono_time)\.') { $owner = $row.Name.Split('.')[0] }
            if ($row.Name -eq 'co::print().flush') { $owner = 'co::print()' }
            $context = $row.Header + $(if ($owner) { "   $owner" })
            $sig = $row.Signature
            if ($row.Target -eq 'cplusplus17') { $sig = '[C++17] ' + $sig }
            if ($row.Target -eq 'msvc-legacy-cplusplus') { $sig = '[MSVC] ' + $sig }
            $lines = @()
            while ($sig.Length -gt 68) {
                $cut = $sig.LastIndexOf(' ',68)
                if ($cut -le 3) { break }
                $lines += $sig.Substring(0,$cut)
                $sig = '    ' + $sig.Substring($cut+1)
            }
            $lines += $sig
            # Keep each declaration on one page and repeat the context for long lists.
            if ($context -cne $last -or $lineCount + $lines.Count -gt 12) {
                if ($last) { '....'; '' }
                ".$context"
                '[%unbreakable]'
                '....'
                $last = $context
                $lineCount = 0
            }
            $lines
            $lineCount += $lines.Count
        }
        '....'
        ''
    }
    $block | Set-Content "$Destination/$id.adoc" -Encoding utf8
}
$entries = foreach ($key in $links.Keys) {
    $label = $key.Split('|')[0]
    $sort = $label -creplace '^co::','' -replace '^_+',''
    $safe = [Net.WebUtility]::HtmlEncode($label).Replace('[','&#91;').Replace(']','&#93;').Replace('_','&#95;')
    [pscustomobject]@{Letter=$sort.Substring(0,1).ToUpperInvariant(); Sort=$sort; Link="xref:$($links[$key])[$safe]"}
}
$index = foreach ($letter in ($entries | Group-Object Letter | Sort-Object Name)) {
    $ordered = @($letter.Group | Sort-Object Sort,Link)
    for ($i=0; $i -lt $ordered.Count; $i+=8) {
        $end = [Math]::Min($i+7,$ordered.Count-1)
        "*$($letter.Name)*  " + ($ordered[$i..$end].Link -join ' · ')
        ''
    }
}
$index | Set-Content "$Destination/guide-index.adoc" -Encoding utf8
