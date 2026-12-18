# install_libpq.ps1 - step 5c (v0.28.13): copies the PostgreSQL client library (libpq.dll and the files it needs) next to the app.
#
# WHY: the app talks to the price-history database through libpq.dll, which is loaded at run time from the app's own folder.
# libpq.dll is NOT in the GitHub repo (it is a binary; .gitignore keeps it out). You copy it from a PostgreSQL install.
#
# It never changes the PostgreSQL install and never runs anything from it; it only COPIES files, and only after showing you the list.
#
# USAGE (normal PowerShell, not the Visual Studio one). Windows blocks unsigned scripts, so start it like this (applies to this one run only):
#   powershell -ExecutionPolicy Bypass -File .\tools\install_libpq.ps1 -AppFolder "<folder that holds FishBalanceWinUI.exe>"
#   ... -From "<a PostgreSQL bin folder>"      # if it is not found automatically
#   ... -All                                      # copy every DLL from the bin folder
# The WinUI app runs from the AppX folder under its build output (x64\Debug\FishBalanceWinUI\AppX): put the files there (and in its parent too).
# WinUI app = 64-bit (default). The Win32 app is 32-bit and needs a 32-bit libpq (later step): use -Bits 32 then.

param(
    [Parameter(Mandatory = $true)][string]$AppFolder,
    [string]$From = "",
    [ValidateSet(32, 64)][int]$Bits = 64,
    [switch]$All
)

$ErrorActionPreference = 'Stop'

function Get-DllBits([string]$path) {
    $fs = [System.IO.File]::OpenRead($path)
    try {
        $br = New-Object System.IO.BinaryReader($fs)
        if ($fs.Length -lt 0x100) { return 0 }
        $fs.Position = 0x3C
        $pe = $br.ReadInt32()
        if ($pe -le 0 -or $pe -gt $fs.Length - 6) { return 0 }
        $fs.Position = $pe
        if ($br.ReadUInt32() -ne 0x00004550) { return 0 }   # "PE\0\0"
        $machine = $br.ReadUInt16()
        if ($machine -eq 0x8664) { return 64 }
        if ($machine -eq 0x014c) { return 32 }
        return 0
    } finally { $fs.Close() }
}

if (-not (Test-Path -LiteralPath $AppFolder -PathType Container)) { throw "App folder not found: $AppFolder" }

# Where to look for libpq.dll.
$candidates = @()
if ($From) { $candidates += $From }
else {
    foreach ($root in @($env:ProgramFiles, ${env:ProgramFiles(x86)})) {
        if (-not $root) { continue }
        $pg = Join-Path $root 'PostgreSQL'
        if (Test-Path $pg) { Get-ChildItem $pg -Directory | Sort-Object Name -Descending | ForEach-Object { $candidates += (Join-Path $_.FullName 'bin') } }
        $ad = Join-Path $root 'pgAdmin 4'
        if (Test-Path $ad) { Get-ChildItem $ad -Recurse -Filter libpq.dll -ErrorAction SilentlyContinue | ForEach-Object { $candidates += $_.DirectoryName } }
    }
}
$candidates = $candidates | Select-Object -Unique

$source = $null
foreach ($c in $candidates) {
    $lib = Join-Path $c 'libpq.dll'
    if (Test-Path -LiteralPath $lib) {
        $b = Get-DllBits $lib
        Write-Host ("Found {0}  ({1}-bit)" -f $lib, $b)
        if ($b -eq $Bits -and -not $source) { $source = $c }
    }
}
if (-not $source) {
    Write-Host ""
    Write-Host "No $Bits-bit libpq.dll found automatically."
    Write-Host "Get one from PostgreSQL's official Windows download (postgresql.org > Download > Windows > 'zip archive' of the binaries,"
    Write-Host "or the installer with only 'Command Line Tools' ticked), unpack it, then run this again with  -From <that pgsql\bin folder>."
    exit 1
}

$files = @()
$dllsInFolder = Get-ChildItem -LiteralPath $source -Filter *.dll -File   # (not "$all": PowerShell names are not case-sensitive, so that would clash with the -All switch)
if ($All) { $files = $dllsInFolder }
else {
    $patterns = @('libpq.dll', 'libssl-*.dll', 'libcrypto-*.dll', 'libintl-*.dll', 'libiconv-*.dll', 'zlib*.dll',
                  'libwinpthread-*.dll', 'comerr*.dll', 'gssapi*.dll', 'k5sprt*.dll', 'krb5_*.dll')
    foreach ($f in $dllsInFolder) { foreach ($p in $patterns) { if ($f.Name -like $p) { $files += $f; break } } }
}
$files = $files | Where-Object { (Get-DllBits $_.FullName) -eq $Bits }
if (-not ($files | Where-Object { $_.Name -eq 'libpq.dll' })) { throw "libpq.dll in $source is not $Bits-bit." }

Write-Host ""
Write-Host "Copy from : $source"
Write-Host "Copy to   : $AppFolder"
Write-Host "Files     : $($files.Count)"
$files | ForEach-Object { Write-Host ("   {0}  ({1:N0} KB)" -f $_.Name, ($_.Length / 1KB)) }
$ver = (Get-Item (Join-Path $source 'libpq.dll')).VersionInfo.FileVersion
Write-Host "libpq.dll version: $ver"
Write-Host ""
$ans = Read-Host "Copy these files now? (type YES)"
if ($ans -ne 'YES') { Write-Host "Nothing copied."; exit 0 }

foreach ($f in $files) { Copy-Item -LiteralPath $f.FullName -Destination $AppFolder -Force }
Write-Host "Done. Restart the app, then Tools > Settings > Data & about > Test database connection."
Write-Host "These files are ignored by git (.gitignore) and are never part of the repo or the zip."
