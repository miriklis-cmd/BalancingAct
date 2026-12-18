# stage5d_pc.ps1 - step 5d (v0.28.25): makes THIS PC's tunnel key. Run on each PC that should reach the database (the Lenovo first).
#
# What it does: creates a key pair (ed25519, no passphrase, so the app can open the tunnel by itself later) in
#   %LOCALAPPDATA%\BalancingAct\tunnel_key        (the PRIVATE key: it never leaves this PC; only this Windows user can read it)
#   %LOCALAPPDATA%\BalancingAct\tunnel_key.pub    (the PUBLIC key: this is the one line you paste on the Linux Dell)
# and prints the public line. It changes nothing else, contacts nothing, and never prints the private key.
#
# USAGE (normal PowerShell, not the Visual Studio one):
#   powershell -ExecutionPolicy Bypass -File .\tools\stage5d_pc.ps1 -Label lenovo
# Then on the Linux Dell:  bash stage5d_dell.sh addkey lenovo   and paste the line this script printed.
#
# -Force makes a NEW key (the old one stops working once you remove it on the Linux Dell with removekey).

param(
    [Parameter(Mandatory = $true)][string]$Label,
    [switch]$Force
)

$ErrorActionPreference = 'Stop'

if ($Label -notmatch '^[A-Za-z0-9_-]{1,32}$') { throw "The label may only use letters, digits, - and _ (up to 32), for example: lenovo" }
if (-not (Get-Command ssh-keygen -ErrorAction SilentlyContinue)) {
    throw "ssh-keygen was not found. Use a normal PowerShell window (not the Visual Studio one). Windows' OpenSSH Client must be installed (Settings > Apps > Optional features)."
}

$folder = Join-Path $env:LOCALAPPDATA 'BalancingAct'
if (-not (Test-Path -LiteralPath $folder)) { New-Item -ItemType Directory -Path $folder | Out-Null }
$key = Join-Path $folder 'tunnel_key'
$pub = "$key.pub"

if ((Test-Path -LiteralPath $key) -and -not $Force) {
    Write-Host "A tunnel key already exists for this PC (not changed). Its PUBLIC line is:"
}
else {
    if ($Force) { Remove-Item -LiteralPath $key, $pub -Force -ErrorAction SilentlyContinue }
    # One single argument string, so the empty passphrase ("") reaches ssh-keygen intact on every PowerShell version.
    $p = Start-Process -FilePath ssh-keygen -ArgumentList "-q -t ed25519 -N `"`" -C fbm-$Label -f `"$key`"" -NoNewWindow -Wait -PassThru
    if ($p.ExitCode -ne 0 -or -not (Test-Path -LiteralPath $key)) { throw "ssh-keygen failed (exit code $($p.ExitCode))." }

    # Only this Windows user may read the private key. (SSH on Windows refuses a key that other users can read.)
    $me = [System.Security.Principal.WindowsIdentity]::GetCurrent().Name
    & icacls.exe $key /inheritance:r | Out-Null
    & icacls.exe $key /grant:r "${me}:(R,W)" | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "Could not lock down the key file's permissions." }
    Write-Host "Made a new tunnel key for this PC. Its PUBLIC line is:"
}

Write-Host ""
Get-Content -LiteralPath $pub
Write-Host ""
Write-Host "Fingerprint:"
& ssh-keygen.exe -l -f $pub
Write-Host ""
Write-Host "Next, on the Linux Dell:   bash stage5d_dell.sh addkey $Label    (paste the line above when asked)"
Write-Host "The private key stays here: $key"
