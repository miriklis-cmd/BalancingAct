# stage0_pc.ps1 - READ-ONLY facts about THIS PC for the PostgreSQL Stage 0 (POSTGRES_INTEGRATION_PROPOSAL.md, section 12, steps C2-C7, plus a check
# for libpq, the PostgreSQL client library chosen on 2026-12-18). NOT YET RUN: written without PowerShell available, so review it before running.
# Changes nothing, installs nothing, writes no file; everything is printed in this window. It never contacts the Linux Dell.
# Usage:   powershell -ExecutionPolicy Bypass -File tools\stage0_pc.ps1
# Optional: -Exe "C:\path\to\FishBalanceManager.exe" -WinUIExe "C:\path\to\FishBalanceWinUI.exe" (so it can say whether each is 32 or 64-bit).
# Copy everything it prints back to Claude. Black out other devices' names in the Tailscale lines first if you want to.
param([string]$Exe = "", [string]$WinUIExe = "")

function Show-ExeType([string]$label, [string]$path) {
    if (-not $path) { Write-Host ("{0}: no path given (skipped)" -f $label); return }
    if (-not (Test-Path -LiteralPath $path)) { Write-Host ("{0}: not found at {1}" -f $label, $path); return }
    $b = [IO.File]::ReadAllBytes($path)
    $pe = [BitConverter]::ToInt32($b, 0x3C)
    $code = '{0:X4}' -f [BitConverter]::ToUInt16($b, $pe + 4)
    $name = switch ($code) { '014C' { 'x86 (32-bit)' } '8664' { 'x64 (64-bit)' } 'AA64' { 'ARM64' } default { 'unknown' } }
    Write-Host ("{0}: machine code {1} = {2}" -f $label, $code, $name)
}

Write-Host "===== Stage 0 (this PC: $env:COMPUTERNAME), $(Get-Date -Format 'yyyy-MM-dd HH:mm') ====="
Write-Host ""
Write-Host "C2 Windows:"
Write-Host ([Environment]::OSVersion.VersionString)
Write-Host ("64-bit Windows: {0}" -f [Environment]::Is64BitOperatingSystem)
Write-Host ""
Write-Host "C3 Tailscale:"
if (Get-Command tailscale -ErrorAction SilentlyContinue) { Write-Host "installed"; & tailscale status 2>&1 | ForEach-Object { "  $_" } } else { Write-Host "not found on PATH" }
Write-Host ""
Write-Host "C4 Executables (the exe path may be found automatically if the app is running):"
if (-not $Exe) { $p = Get-Process FishBalanceManager -ErrorAction SilentlyContinue | Select-Object -First 1; if ($p) { $Exe = $p.Path } }
if (-not $WinUIExe) { $p2 = Get-Process FishBalanceWinUI -ErrorAction SilentlyContinue | Select-Object -First 1; if ($p2) { $WinUIExe = $p2.Path } }
Show-ExeType "Win32 app" $Exe
Show-ExeType "WinUI app" $WinUIExe
Write-Host ""
Write-Host "C5 ODBC drivers (the design now uses libpq, so this is for information only):"
Get-OdbcDriver -ErrorAction SilentlyContinue | Select-Object Name, Platform | Format-Table -AutoSize | Out-String | Write-Host
Write-Host "libpq: looking for libpq.dll and psql.exe on PATH (libpq is the chosen client library):"
$found = $false
foreach ($d in ($env:PATH -split ';')) {
    if ($d -and (Test-Path -LiteralPath (Join-Path $d 'libpq.dll'))) { Write-Host ("  libpq.dll in {0}" -f $d); $found = $true }
}
if (-not $found) { Write-Host "  libpq.dll not found on PATH" }
if (Get-Command psql -ErrorAction SilentlyContinue) { Write-Host ("  psql.exe: {0}" -f (Get-Command psql).Source) } else { Write-Host "  psql.exe not found on PATH" }
Write-Host ""
Write-Host "C6 Is the existing admin tunnel listening on this PC (port 15432)? (does not contact the Dell)"
$t = Get-NetTCPConnection -LocalPort 15432 -State Listen -ErrorAction SilentlyContinue
if ($t) { Write-Host "yes, listening" } else { Write-Host "nothing listening" }
Write-Host ""
Write-Host "C7 OpenSSH client:"
if (Get-Command ssh -ErrorAction SilentlyContinue) { & ssh -V 2>&1 | ForEach-Object { "  $_" } } else { Write-Host "ssh not found" }
Write-Host ""
Write-Host "===== Done. Nothing was changed. ====="
