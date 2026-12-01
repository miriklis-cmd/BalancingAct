# stage0_scan_fbd.ps1 - READ-ONLY inventory of .fbd files for the PostgreSQL Stage 0 (see POSTGRES_INTEGRATION_PROPOSAL.md, section 12).
# NOT YET RUN and not yet tested on Windows (written without a PowerShell available). Review before running.
# Changes nothing, writes no file, installs nothing; prints to this window only. Nothing is rewritten, normalised or repaired.
# Output contains: relative file names (= trading dates), counts, minimum/maximum numbers and SHA-256 hashes.
# It prints NO supplier names, species names, notes or individual prices, and no Debtor/Cash text.
# Usage:  powershell -ExecutionPolicy Bypass -File tools\stage0_scan_fbd.ps1 -Path "C:\BalancingAct\data" -Label PC1
param([string]$Path = "C:\BalancingAct\data", [string]$Label = "PC")

$inv = [System.Globalization.CultureInfo]::InvariantCulture
$flt = [System.Globalization.NumberStyles]::Float
if (-not (Test-Path -LiteralPath $Path)) { Write-Host "Folder not found: $Path"; exit 1 }
Write-Host "Machine label: $Label   Folder: $Path   (read-only scan)"
$files = Get-ChildItem -LiteralPath $Path -Recurse -File -Filter *.fbd -ErrorAction SilentlyContinue
Write-Host ("Found {0} .fbd file(s) in total (all sub-folders)." -f $files.Count)
Write-Host ""
Write-Host "Per file (CSV): folder,file,sha256,finalized,rows,rowsNoDate,rowsDateNotFinalized,distinctDates,kgsMin,kgsMax,priceMin,priceMax,kgsMoreThan1dp,priceMoreThan2dp,priceMoreThan4dp,negatives"
foreach ($f in $files) {
    $rel = $f.FullName.Substring($Path.Length).TrimStart('\')
    $folder = Split-Path -Parent $rel; if (-not $folder) { $folder = "." }
    $hash = (Get-FileHash -LiteralPath $f.FullName -Algorithm SHA256).Hash
    $lines = [System.IO.File]::ReadAllLines($f.FullName, [System.Text.Encoding]::UTF8)
    $fin = ""; $inData = $false
    $rows = 0; $noDate = 0; $differ = 0; $kMin = $null; $kMax = $null; $pMin = $null; $pMax = $null
    $k1 = 0; $p2 = 0; $p4 = 0; $neg = 0; $dates = @{}
    foreach ($line in $lines) {
        if ($line.StartsWith('FINALIZED=')) { $fin = $line.Substring(10).Trim(); continue }
        if ($line -eq 'BEGIN') { $inData = $true; continue }
        if ($line -eq 'END')   { $inData = $false; continue }
        if (-not $inData -or $line.Length -eq 0) { continue }
        $p = $line.Split('|')
        if ($p.Length -lt 4) { continue }
        $rows++
        $kgs = 0.0; $price = 0.0
        if ([double]::TryParse($p[2], $flt, $inv, [ref]$kgs)) {
            if ($kgs -lt 0) { $neg++ }
            if ($null -eq $kMin -or $kgs -lt $kMin) { $kMin = $kgs }
            if ($null -eq $kMax -or $kgs -gt $kMax) { $kMax = $kgs }
            if ([math]::Abs($kgs * 10.0 - [math]::Round($kgs * 10.0)) -ge 1e-6) { $k1++ }
        }
        if ([double]::TryParse($p[3], $flt, $inv, [ref]$price)) {
            if ($price -lt 0) { $neg++ }
            if ($null -eq $pMin -or $price -lt $pMin) { $pMin = $price }
            if ($null -eq $pMax -or $price -gt $pMax) { $pMax = $price }
            if ([math]::Abs($price * 100.0 - [math]::Round($price * 100.0)) -ge 1e-6) { $p2++ }
            if ([math]::Abs($price * 10000.0 - [math]::Round($price * 10000.0)) -ge 1e-6) { $p4++ }
        }
        $d = ""; if ($p.Length -ge 5) { $d = $p[4].Trim() }
        if ($d -eq "") { $noDate++ } else { $dates[$d] = 1; if ($fin -ne "" -and $d -ne $fin) { $differ++ } }
    }
    Write-Host ("{0},{1},{2},{3},{4},{5},{6},{7},{8},{9},{10},{11},{12},{13},{14},{15}" -f $folder, $f.Name, $hash, $fin, $rows, $noDate, $differ, $dates.Count, $kMin, $kMax, $pMin, $pMax, $k1, $p2, $p4, $neg)
}
Write-Host ""
Write-Host "Same file name appearing more than once on this machine (e.g. history\ and backups\), with differing SHA-256:"
$files | Group-Object Name | Where-Object { $_.Count -gt 1 } | ForEach-Object {
    $h = $_.Group | ForEach-Object { (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash } | Select-Object -Unique
    Write-Host ("{0}: {1} copies, {2} distinct content(s)" -f $_.Name, $_.Count, @($h).Count)
}
Write-Host ""
Write-Host "Done. Nothing was changed."
