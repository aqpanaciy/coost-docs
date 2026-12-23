# SPDX-License-Identifier: MIT
function Test-Listings($Build, $Dir, $Catalog, $Group) {
    $outputs = Get-Content -Raw tests/process-output.json | ConvertFrom-Json -AsHashtable
    $targets = @(Get-ChildItem snippets -Recurse -Filter '*.cc' -File | ForEach-Object { $_.BaseName + '_example' })
    foreach ($key in $outputs.Keys) {
        if ($key -cnotin $targets -and $key -cnotin $catalog.name) { throw "Unknown output fixture: $key" }
    }
    if ($Group -eq 'all') {
        $suffix = if ($IsWindows) { '.exe' } else { '' }
        New-Item -ItemType Directory -Force "$dir/listings" | Out-Null
        foreach ($name in $targets) {
            if (!$outputs[$name]) { throw "Missing output fixture: $name" }
            $terminal = if ($name -eq 'bright_example') { 'dumb' }
            $run = Invoke-Isolated "$build/bin/$name$suffix" -Terminal $terminal
            $run | ConvertTo-Json | Set-Content "$dir/listings/$name.json"
            if ($run.Timeout -or $run.Exit) { throw "$name failed in $($run.Dir): $($run.Err)" }
            $difference = Get-OutputDifference $run $outputs[$name]
            if ($difference) { throw "$name $difference" }
            Write-Host "$name $(($run.Out + $run.Err).Trim())"
        }
        # On Windows a pipe with a non-dumb TERM selects the terminal escape sequences.
        if ($IsWindows) {
            $run = Invoke-Isolated "$build/bin/bright_example.exe" -Terminal 'xterm'
            $run | ConvertTo-Json | Set-Content "$dir/bright-terminal.json"
            $line = (1..6 | ForEach-Object { "`e[1m`e[9$($_)m$('RGYBMC'[$_ - 1])`e[0m" }) -join ''
            $expected = @{ Out = ''; Err = "$line`n$line`n" }
            if ($run.Timeout -or $run.Exit -or (Get-OutputDifference $run $expected)) {
                throw 'Unexpected bright terminal output'
            }
        }
        $config = (Resolve-Path schema/prices.conf).Path
        foreach ($price in 11,13) {
            $params = @($config)
            if ($price -eq 13) { $params += '-p=13' }
            $run = Invoke-Isolated "$build/bin/orders_example$suffix" $params
            $run | ConvertTo-Json | Set-Content "$dir/listings/orders-price-$price.json"
            $expected = @{ Out=''; Err="amount=$($price * 3) error=invalid item`n" }
            $difference = Get-OutputDifference $run $expected
            if ($run.Timeout -or $run.Exit -or $difference) {
                throw "Order price $price failed in $($run.Dir): $difference $($run.Err)"
            }
            $log = Get-Content -Raw "$($run.Dir)/coost-network/orders_example.log"
            foreach ($marker in 'order accepted units=3','order rejected','server stopped: 127.0.0.1:') {
                if (!$log.Contains($marker)) { throw "Missing $marker in $($run.Dir)" }
            }
            Write-Host "Order configuration and log verified for price $price"
        }
    }
    return $outputs
}
