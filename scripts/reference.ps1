# SPDX-License-Identifier: MIT
# Derive navigation from the same mappings as the test report.
param([Parameter(Mandatory)][string]$Destination)

& "$PSScriptRoot/guide.ps1" -Destination $Destination
$guide = Import-Csv coverage/guide.csv
$rows = Import-Csv coverage/api.csv | Where-Object Status -eq mapped
$headers = @(Get-ChildItem ../coost/include/co -File -Filter '*.h' -Name)
if (Compare-Object ($headers + 'gen') ($rows.Header | Sort-Object -Unique) -CaseSensitive) {
    throw 'The reference must cover every public header and gen'
}
$entries = foreach ($row in $rows) {
    $label = $row.Symbol -creplace '^co::','' -replace '\((?!\)).*$',''
    $key = $label.TrimStart('_').ToUpperInvariant()
    # Keep operators such as <= and [] literal inside cross references.
    $label = [Net.WebUtility]::HtmlEncode($label).Replace('[','&#91;').Replace(']','&#93;').Replace('__','&#95;&#95;')
    # A literal operator== is parsed as a named attribute with an empty value.
    $label = $label.Replace('==','&#61;&#61;')
    [pscustomobject]@{ Letter=$key[0]; Label=$label; Section=$row.Section }
}
$index = foreach ($letter in ($entries | Group-Object Letter | Sort-Object Name)) {
    $links = foreach ($item in ($letter.Group | Sort-Object Label,Section -Unique)) {
        $name = $item.Label
        if ($name -eq 'string::append' -and $item.Section -ne 'append-length') {
            $name += " ($($item.Section))"
        }
        if ($item.Section -eq 'file-paths' -and $name -ne 'fs::isdir') {
            $name += ' (пути)'
        }
        if ($item.Section -eq 'file-owner' -and $name -in 'fs::file::file','fs::dir::open') {
            $name += ' (владение)'
        }
        if ($name -eq 'fs::file::write') {
            $name += $(if ($item.Section -eq 'sys-disk') { ' (2 аргумента)' } else { ' (1 аргумент)' })
        }
        if ($item.Section -eq 'transfer-base') {
            $name += ' (базовый класс)'
        }
        if ($item.Section -eq 'owners' -and $name -in 'shared::shared','unique::unique') {
            $name += ' (пустой)'
        }
        if ($item.Section -eq 'cc-shared-count' -and $name -eq 'go') {
            $name += ' (группа ожидания)'
        }
        if (($item.Section -eq 'guide-signal' -and $name -eq 'event::wait') -or
            ($item.Section -eq 'guide-gate' -and $name -eq 'sync_event::wait')) {
            $name += ' (без тайм-аута)'
        }
        if ($name -eq 'bind') {
            $name += $(if ($item.Section -eq 'net-packets') { ' (UDP)' } else { ' (TCP)' })
        }
        "xref:$($item.Section)[$name]"
    }
    "*$($letter.Name)*  " + ($links -join ' · ')
    ''
}
$index | Set-Content "$Destination/symbols.adoc" -Encoding utf8

# Each scope note must point to a listed example for that header.
$scope = Import-Csv coverage/scope.csv
if ($scope.Count -ne $headers.Count + 1 -or
    (Compare-Object ($headers + 'gen') ($scope.Header | Sort-Object -Unique) -CaseSensitive)) {
    throw 'Review the scope notes for the current inventory'
}
foreach ($item in $scope) {
    if (!$item.Note -or !($rows | Where-Object { $_.Header -ceq $item.Header -and $_.Section -ceq $item.Section })) {
        throw "Missing scope note or example for $($item.Header)"
    }
}
foreach ($part in 0,1,2) {
    $table = foreach ($item in ($scope | Select-Object -Skip ($part * 12) -First 12)) {
        $extra = @($guide | Where-Object Header -ceq $item.Header | Select-Object -ExpandProperty Section -Unique)
        $jump = foreach ($section in $extra) { "xref:${section}[$($extra.IndexOf($section)+1)]" }
        $suffix = if ($extra.Count) { " Карточки: " + ($jump -join ', ') } else { '' }
        "|xref:$($item.Section)[$($item.Header)] |$($item.Note)$suffix"
    }
    $table | Set-Content "$Destination/headers-$part.adoc" -Encoding utf8
}
