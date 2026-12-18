# run_tests.ps1
#
# Compiles and runs the FishBalanceCore.h automated test suite (doctest).
# This is a small, separate console executable (FishBalanceTests.exe) -
# no GUI window ever opens, and it's completely independent of building
# the actual FishBalanceManager.exe app.
#
# Requires cl.exe on PATH - run this from a "Developer PowerShell for VS"
# (Start Menu > Visual Studio > Developer PowerShell for VS), or a regular
# PowerShell session where you've already run vcvarsall.bat / the VS dev
# environment setup.
#
# Usage (from inside this tests/ folder):
#   .\run_tests.ps1
# or from anywhere:
#   powershell -ExecutionPolicy Bypass -File path\to\tests\run_tests.ps1

$ErrorActionPreference = "Stop"
$testDir = $PSScriptRoot
Push-Location $testDir

$sources = @(
    "test_main.cpp",
    "test_parsing.cpp",
    "test_formatting.cpp",
    "test_fbd_loader.cpp",
    "test_aggregation.cpp",
    "test_csv_export.cpp",
    "test_email.cpp",
    "test_sales_rows.cpp",
    "test_ingest_sql.cpp",
    "test_pg_client.cpp",
    "test_db_connection_file.cpp",
    "test_gmail.cpp",
    "test_recovery_and_finalize.cpp",
    "test_phase2_numeric_and_layout.cpp",
    "test_drilldown.cpp",
    "test_name_master.cpp",
    "test_line_type.cpp",
    "test_xlsx_export.cpp",
    "test_email_list.cpp"
)

Write-Host "Compiling FishBalanceTests.exe..." -ForegroundColor Cyan
# Phase 1 (2026-09-30): /WX added so this matches CMakeLists.txt's warning
# gate (see AuditFindings_2026-09-30.md, finding F29) - previously this was
# the only one of the four build paths using /W4 at all, but still without
# /WX, so a new warning here could still slip by unnoticed.
& cl /nologo /EHsc /W4 /WX /std:c++17 /DUNICODE /D_UNICODE $sources /Fe:FishBalanceTests.exe
$buildExitCode = $LASTEXITCODE

# Clean up the .obj files cl.exe drops in this folder by default - keep
# the tests/ folder tidy between runs.
Remove-Item -ErrorAction SilentlyContinue *.obj

if ($buildExitCode -ne 0) {
    Write-Host ""
    Write-Host "BUILD FAILED - see compiler output above." -ForegroundColor Red
    Pop-Location
    exit 1
}

Write-Host ""
Write-Host "Running tests..." -ForegroundColor Cyan
Write-Host ""
& .\FishBalanceTests.exe
$testExitCode = $LASTEXITCODE

Pop-Location

Write-Host ""
if ($testExitCode -eq 0) {
    Write-Host "ALL TESTS PASSED" -ForegroundColor Green
} else {
    Write-Host "TESTS FAILED - see doctest output above for exactly which " -ForegroundColor Red -NoNewline
    Write-Host "test, what was expected, and what was actually returned." -ForegroundColor Red
}
exit $testExitCode
