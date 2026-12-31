$ErrorActionPreference = 'Stop'

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$PkgRoot   = Split-Path -Parent $ScriptDir

Write-Host '============================================================' -ForegroundColor Cyan
Write-Host '  Wizardry 8 Traditional Chinese Patch (Widescreen Edition)' -ForegroundColor Cyan
Write-Host '  Uninstaller (Restores English; keeps wiz8-widescreen & Saves)' -ForegroundColor Cyan
Write-Host '============================================================' -ForegroundColor Cyan
Write-Host ''

$running = Get-Process -Name 'Wiz8*' -ErrorAction SilentlyContinue
if ($running) {
    Write-Host '[WARNING] Wizardry 8 is currently running. Please close the game first.' -ForegroundColor Red
    exit 1
}

function Test-InstalledDir([string]$Dir) {
    if ([string]::IsNullOrWhiteSpace($Dir)) { return $false }
    return (Test-Path (Join-Path $Dir 'wiz8_zhtw_wide_manifest.txt')) -or (Test-Path (Join-Path $Dir 'winmm.dll'))
}

function Select-GameFolderDialog([string]$InitialDir) {
    try {
        Add-Type -AssemblyName System.Windows.Forms | Out-Null
        $dlg = New-Object System.Windows.Forms.FolderBrowserDialog
        $dlg.Description = 'Select your Wizardry 8 folder to uninstall Traditional Chinese patch'
        $dlg.ShowNewFolderButton = $false
        if ($InitialDir -and (Test-Path $InitialDir)) {
            $dlg.SelectedPath = $InitialDir
        }
        $res = $dlg.ShowDialog()
        if ($res -eq [System.Windows.Forms.DialogResult]::OK) {
            return $dlg.SelectedPath
        }
        return $null
    } catch {
        $manual = Read-Host 'Paste the full path to your Wizardry 8 folder'
        return $manual.Trim('" ')
    }
}

$parentOfPkg = Split-Path -Parent $PkgRoot
$candidates = @(
    $PkgRoot,
    $parentOfPkg,
    'C:\GOG Games\Wizardry 8',
    'D:\GOG Games\Wizardry 8',
    'C:\Program Files (x86)\GOG Galaxy\Games\Wizardry 8',
    'C:\Program Files (x86)\Steam\steamapps\common\Wizardry 8',
    'C:\Program Files (x86)\Steam\steamapps\common\Wizardry8',
    'D:\SteamLibrary\steamapps\common\Wizardry 8',
    'D:\SteamLibrary\steamapps\common\Wizardry8',
    'D:\Games\Wizardry 8',
    'D:\Games\Wizardry8'
) | Select-Object -Unique

$GameDir = $null
foreach ($c in $candidates) {
    if (Test-InstalledDir $c) {
        Write-Host 'Detected installed patch in:' -ForegroundColor Green
        Write-Host "  $c" -ForegroundColor White
        $ans = Read-Host 'Uninstall from this folder? [Y=Yes / N=Choose another] (default Y)'
        if ([string]::IsNullOrWhiteSpace($ans) -or $ans -match '^[Yy]') {
            $GameDir = $c
        }
        break
    }
}

if (-not $GameDir) {
    Write-Host 'Please select your Wizardry 8 game folder in the dialog...' -ForegroundColor Yellow
    $GameDir = Select-GameFolderDialog $parentOfPkg
    if (-not $GameDir) {
        Write-Host 'Uninstall cancelled.' -ForegroundColor Yellow
        exit 0
    }
}

if (-not (Test-Path (Join-Path $GameDir 'Data\DATA.SLF'))) {
    Write-Host "[ERROR] Data\DATA.SLF not found in: $GameDir" -ForegroundColor Red
    exit 1
}

$manifestPath = Join-Path $GameDir 'wiz8_zhtw_wide_manifest.txt'
$removed = 0

if (Test-Path $manifestPath) {
    $lines = Get-Content -LiteralPath $manifestPath -Encoding UTF8
    foreach ($rel in $lines) {
        if ([string]::IsNullOrWhiteSpace($rel)) { continue }
        $p = Join-Path $GameDir $rel
        if (Test-Path -LiteralPath $p) {
            Remove-Item -LiteralPath $p -Force
            $removed++
        }
    }
    Remove-Item -LiteralPath $manifestPath -Force
} else {
    $dll = Join-Path $GameDir 'winmm.dll'
    if (Test-Path -LiteralPath $dll) {
        Remove-Item -LiteralPath $dll -Force
        $removed++
    }
    $filesDir = Join-Path $PkgRoot 'files\Data'
    if (Test-Path $filesDir) {
        foreach ($f in (Get-ChildItem -LiteralPath $filesDir -Recurse -File)) {
            $rel = $f.FullName.Substring((Join-Path $PkgRoot 'files').Length).TrimStart('\')
            $p   = Join-Path $GameDir $rel
            if (Test-Path -LiteralPath $p) {
                Remove-Item -LiteralPath $p -Force
                $removed++
            }
        }
    }
}

foreach ($extra in 'wiz8_zh_tw.log', 'wiz8_zh_tw_diag.log') {
    $p = Join-Path $GameDir $extra
    if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Force }
}

$ini = Join-Path $GameDir 'wiz8_zh_tw.ini'
if (Test-Path -LiteralPath $ini) {
    $delIni = Read-Host 'Also remove wiz8_zh_tw.ini? [Y/n] (default Y)'
    if ([string]::IsNullOrWhiteSpace($delIni) -or $delIni -match '^[Yy]') {
        Remove-Item -LiteralPath $ini -Force
    }
}

# Remove empty Data subfolders we created (never touch original folders or DATA.SLF)
foreach ($sub in 'Data\STRINGS', 'Data\DATABASES', 'Data\MESSAGES', 'Data\QUOTES', 'Data\NPC SCRIPTS') {
    $sp = Join-Path $GameDir $sub
    if ((Test-Path -LiteralPath $sp) -and @(Get-ChildItem -LiteralPath $sp -Force).Count -eq 0) {
        Remove-Item -LiteralPath $sp -Force
    }
}

Write-Host ''
Write-Host '============================================================' -ForegroundColor Green
Write-Host "  Uninstall complete! Removed $removed patch files." -ForegroundColor Green
Write-Host '  Wiz8.exe, DATA.SLF, wiz8-widescreen, and Saves are untouched.' -ForegroundColor White
Write-Host '============================================================' -ForegroundColor Green
