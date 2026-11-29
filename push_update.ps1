# push_update.ps1 - stage, commit, and push the current version.
# The version comes from version.h and the commit message from the newest
# CHANGELOG.md entry, so this script never needs editing per release
# (v0.10.9: before this it carried a hard-coded message and printed the
# wrong version after v0.10.8 - the pushed code was right, the label wasn't).
#
# Run from the repo root with:
#   powershell -ExecutionPolicy Bypass -File .\push_update.ps1
#
# Ordinary commit-and-push script - no history rewriting here. See
# DevelopmentWorkflow.md's "Git" section for why this script is written the
# way it is (commit message via a temp file + `git commit -F`, never `-m`
# with a large/multi-line string - a literal `&` in a message broke
# PowerShell's argument-passing to git.exe on 2026-09-05 and silently
# committed nothing while the script kept going anyway; checking
# $LASTEXITCODE after every git call now prevents that).

$ErrorActionPreference = "Stop"

function Test-LastExit($stepName) {
    if ($LASTEXITCODE -ne 0) {
        Write-Host "FAILED at step: $stepName (exit code $LASTEXITCODE)" -ForegroundColor Red
        exit 1
    }
}

# 1. Verify a remote is actually configured before doing anything else.
$remotes = git remote 2>&1
Test-LastExit "git remote"
if ([string]::IsNullOrWhiteSpace($remotes)) {
    Write-Host "FAILED: no git remote configured in this repo." -ForegroundColor Red
    exit 1
}

# 2. Never let business data or secrets reach GitHub. Patterns checked against
#    (a) files git already tracks, BEFORE staging, and (b) files staged by
#    `git add -A`, BEFORE committing. Any match stops the script. This is a second
#    line of defence behind .gitignore (a file that is already tracked, or added with
#    `git add -f`, ignores .gitignore). A real saved sheet (15-10-26.fbd) once got
#    into public history this way; it was removed 2026-11-25.
$blocked = '^(data|private)/|(^|/)(history|backups)/|\.fbd$|(^|/)(names|settings|recent|emails)\.txt$|(^|/)portable\.txt$|client_secret.*\.json$|gmail_refresh\.bin$|\.pfx$|\.tmp$|(^|/)\.xdp-|(^|/)(bin|obj)/|(^|/)ui_dump\.txt$'

function Test-Blocked($files) {
    $hits = @($files | Where-Object { $_ -and ($_ -match $blocked) })
    if ($hits.Count -gt 0) {
        Write-Host "STOPPING: these files are business data or secrets and must never go to GitHub:" -ForegroundColor Red
        $hits | ForEach-Object { Write-Host "  $_" -ForegroundColor Red }
        return $true
    }
    return $false
}

$tracked = git ls-files 2>&1
Test-LastExit "git ls-files"
if (Test-Blocked $tracked) {
    Write-Host "They are already tracked. Remove them from tracking with:  git rm --cached <file>" -ForegroundColor Yellow
    Write-Host "and ask for help if they were already pushed (history has to be rewritten)." -ForegroundColor Yellow
    exit 1
}

# 3. Stage everything, then check what was staged.
git add -A
Test-LastExit "git add -A"

$staged = git diff --cached --name-only --diff-filter=ACMR 2>&1
Test-LastExit "git diff --cached"
if (Test-Blocked $staged) {
    git reset | Out-Null
    Write-Host "Nothing was committed (staging undone). Move or delete the file(s), or add them to .gitignore, then run again." -ForegroundColor Yellow
    exit 1
}

# 4. Write the commit message to a temp file rather than passing it as a
#    -m argument (see the header comment above for exactly why).
$msgFile = [System.IO.Path]::GetTempFileName()

# Version from version.h (#define APP_VERSION L"x.y.z").
$verLine = Select-String -Path (Join-Path $PSScriptRoot "version.h") -Pattern 'APP_VERSION\s+L"([^"]+)"' | Select-Object -First 1
if (-not $verLine) {
    Write-Host "FAILED: could not read APP_VERSION from version.h" -ForegroundColor Red
    exit 1
}
$version = $verLine.Matches[0].Groups[1].Value

# Newest CHANGELOG.md entry: "## [x.y.z] - title" and the lines under it.
$clLines = Get-Content -Path (Join-Path $PSScriptRoot "CHANGELOG.md") -Encoding UTF8
$start = -1
for ($i = 0; $i -lt $clLines.Count; $i++) {
    if ($clLines[$i] -match '^## \[\d+\.\d+\.\d+\]') { $start = $i; break }
}
if ($start -lt 0) {
    Write-Host "FAILED: no '## [x.y.z]' entry found in CHANGELOG.md" -ForegroundColor Red
    exit 1
}
if ($clLines[$start] -notmatch ('^## \[' + [regex]::Escape($version) + '\](?: - (.*))?$')) {
    Write-Host "FAILED: newest CHANGELOG.md entry is not [$version] (version.h says $version)." -ForegroundColor Red
    Write-Host "Newest entry is: $($clLines[$start])" -ForegroundColor Red
    exit 1
}
$title = $Matches[1]
$end = $clLines.Count
for ($j = $start + 1; $j -lt $clLines.Count; $j++) {
    if ($clLines[$j] -match '^## ') { $end = $j; break }
}
$body = ($clLines[($start + 1)..($end - 1)] -join "`n").Trim()
$subject = if ($title) { "v${version}: $title" } else { "v$version" }
$message = $subject + "`n`n" + $body + "`n"
# UTF-8 WITHOUT a byte-order mark (Out-File -Encoding utf8 adds one in Windows PowerShell 5.1).
[System.IO.File]::WriteAllText($msgFile, $message, (New-Object System.Text.UTF8Encoding($false)))

git commit -F $msgFile
Test-LastExit "git commit"
Remove-Item $msgFile -ErrorAction SilentlyContinue

# 5. Push.
git push
Test-LastExit "git push"

Write-Host "Done: v$version committed and pushed." -ForegroundColor Green
