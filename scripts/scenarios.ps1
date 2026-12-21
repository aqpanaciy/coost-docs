# SPDX-License-Identifier: MIT
# Expand the remaining review rows by first line, retaining full case-sensitive keys.
function Read-ScenarioMap {
    $remaining = [Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    foreach ($row in Import-Csv coverage/review.csv) {
        if ($row.Test) { continue }
        $key = "$($row.Header):$($row.Line.Split('|')[0])"
        $remaining[$key] += @($row)
    }
    $ids = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $map = [Collections.Generic.Dictionary[string,object]]::new([StringComparer]::Ordinal)
    foreach ($case in Import-Csv coverage/scenarios.csv) {
        if (!$case.Scenario -or !$ids.Add($case.Scenario) -or !$case.Direct -or !$case.Acceptance -or
            ([bool]$case.Context -ne [bool]$case.ContextBasis)) {
            throw "Incomplete or repeated scenario: $($case.Scenario)"
        }
        foreach ($role in 'Direct','Context') {
            if (!$case.$role) { continue }
            foreach ($line in $case.$role.Split('|')) {
                $short = "$($case.Header):$line"
                if (!$remaining.ContainsKey($short)) { throw "Unknown or repeated scenario line: $short" }
                foreach ($row in $remaining[$short]) {
                    $key = "$($row.Header):$($row.Line):$($row.Symbol)"
                    $map.Add($key, [pscustomobject]@{
                        Scenario=$case.Scenario; Role=$role; Header=$row.Header
                        Line=$row.Line; Symbol=$row.Symbol
                        Basis=$(if ($role -eq 'Direct') { $case.Acceptance } else { $case.ContextBasis })
                    })
                }
                [void]$remaining.Remove($short)
            }
        }
    }
    if (!$map.Count) { throw 'Empty scenario map' }
    if ($remaining.Count) { throw "Missing scenario lines: $($remaining.Keys -join ', ')" }
    return $map
}

function Write-ScenarioReport($Overloads, $Directory) {
    $map = Read-ScenarioMap
    $linked = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $rows = foreach ($link in $Overloads) {
        $key = "$($link.Header):$($link.Line):$($link.Symbol)"
        $entry = $map[$key]
        if (!$entry) { continue }
        if ($entry.Role -ne 'Direct') { throw "Unexpected direct link for context: $key" }
        $entry | Select-Object *, @{n='Test';e={$link.Test}}, @{n='Result';e={$link.Result}}
        [void]$linked.Add($key)
    }
    $context = foreach ($key in $map.Keys) {
        $entry = $map[$key]
        if ($entry.Role -eq 'Context') {
            $entry | Select-Object *, @{n='Test';e={''}}, @{n='Result';e={''}}
        } elseif (!$linked.Contains($key)) {
            throw "Missing direct evidence: $($entry.Scenario) $($entry.Symbol)"
        }
    }
    @($rows) + @($context) | Sort-Object Scenario,Role,Header,Line,Symbol,Test -CaseSensitive |
        Export-Csv "$Directory/scenarios.csv" -Encoding utf8
}
