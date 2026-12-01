# check_kgs_decimals.ps1 - READ-ONLY. Lists every .fbd entry row whose Kgs has more than one decimal place
# (v0.25.15 rejects such a row when a file is opened). Changes nothing; writes nothing; prints to this window only.
# Usage:   powershell -ExecutionPolicy Bypass -File tools\check_kgs_decimals.ps1
#          powershell -ExecutionPolicy Bypass -File tools\check_kgs_decimals.ps1 -Path "D:\some\other\folder"
param([string]$Path = "C:\BalancingAct\data")

$inv = [System.Globalization.CultureInfo]::InvariantCulture
if (-not (Test-Path -LiteralPath $Path)) { Write-Host "Folder not found: $Path"; exit 1 }

$files = Get-ChildItem -LiteralPath $Path -Recurse -File -Filter *.fbd -ErrorAction SilentlyContinue
$badFiles = 0; $badRows = 0; $rowsSeen = 0
foreach ($f in $files) {
    $lines = [System.IO.File]::ReadAllLines($f.FullName, [System.Text.Encoding]::UTF8)
    $inData = $false; $n = 0; $hits = @()
    foreach ($line in $lines) {
        $n++
        if ($line -eq 'BEGIN') { $inData = $true; continue }
        if ($line -eq 'END')   { $inData = $false; continue }
        if (-not $inData -or $line.Length -eq 0) { continue }
        $parts = $line.Split('|')
        if ($parts.Length -lt 4) { continue }
        $rowsSeen++
        $kgs = 0.0
        if (-not [double]::TryParse($parts[2], [System.Globalization.NumberStyles]::Float, $inv, [ref]$kgs)) { continue }
        $tenths = $kgs * 10.0
        if ([math]::Abs($tenths - [math]::Round($tenths)) -ge 1e-6) { $hits += ("  line {0}: Kgs = {1}" -f $n, $parts[2]) }
    }
    if ($hits.Count -gt 0) {
        $badFiles++; $badRows += $hits.Count
        Write-Host ("{0}" -f $f.FullName.Substring($Path.Length).TrimStart('\'))
        $hits | ForEach-Object { Write-Host $_ }
    }
}
Write-Host ""
Write-Host ("Checked {0} file(s), {1} entry row(s). Rows with more than one decimal place: {2} (in {3} file(s))." -f $files.Count, $rowsSeen, $badRows, $badFiles)
if ($badRows -eq 0) { Write-Host "Nothing to fix: every file will open under the one-decimal rule." }
else { Write-Host "Tell Claude the result before installing v0.25.15; those files would be refused when opened." }
