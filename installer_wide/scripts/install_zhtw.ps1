$ErrorActionPreference = 'Stop'

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$PkgRoot   = Split-Path -Parent $ScriptDir
$FilesDir  = Join-Path $PkgRoot 'files'

Write-Host '============================================================' -ForegroundColor Cyan
Write-Host '  Wizardry 8 Traditional Chinese Patch (Widescreen Edition)' -ForegroundColor Cyan
Write-Host '  Target: Official Vanilla 1.2.4 (Steam/GOG) + wiz8-widescreen' -ForegroundColor Cyan
Write-Host '============================================================' -ForegroundColor Cyan
Write-Host ''

if (-not (Test-Path (Join-Path $FilesDir 'winmm.dll'))) {
    Write-Host '[ERROR] Missing files\winmm.dll!' -ForegroundColor Red
    Write-Host 'Please extract the entire ZIP archive first before running Install_ZhTW.bat.' -ForegroundColor Yellow
    exit 1
}

$running = Get-Process -Name 'Wiz8*' -ErrorAction SilentlyContinue
if ($running) {
    Write-Host '[WARNING] Wizardry 8 is currently running. Please close the game first.' -ForegroundColor Red
    exit 1
}

function Test-Wiz8Dir([string]$Dir) {
    if ([string]::IsNullOrWhiteSpace($Dir)) { return $false }
    return (Test-Path (Join-Path $Dir 'Data\DATA.SLF')) -and (Test-Path (Join-Path $Dir 'Wiz8.exe'))
}

function Select-GameFolderDialog([string]$InitialDir) {
    try {
        Add-Type -AssemblyName System.Windows.Forms | Out-Null
        $dlg = New-Object System.Windows.Forms.FolderBrowserDialog
        $dlg.Description = 'Select your Wizardry 8 folder (containing Wiz8.exe and Data\DATA.SLF)'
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
    if (Test-Wiz8Dir $c) {
        Write-Host 'Detected Wizardry 8 folder:' -ForegroundColor Green
        Write-Host "  $c" -ForegroundColor White
        $ans = Read-Host 'Install into this folder? [Y=Yes / N=Choose another] (default Y)'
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
        Write-Host 'Installation cancelled.' -ForegroundColor Yellow
        exit 0
    }
}

if (-not (Test-Wiz8Dir $GameDir)) {
    Write-Host "[ERROR] Wiz8.exe or Data\DATA.SLF not found in: $GameDir" -ForegroundColor Red
    Write-Host 'Please select the main Wizardry 8 folder.' -ForegroundColor Yellow
    exit 1
}

# Safety check: refuse installing onto a Fan-Patch 1.28 folder by mistake
if (Test-Path (Join-Path $GameDir 'Wiz8_v128.exe')) {
    Write-Host '[ERROR] Fan-Patch 1.28 (Wiz8_v128.exe) detected in this folder!' -ForegroundColor Red
    Write-Host 'This Widescreen Edition is for official Vanilla 1.2.4 + wiz8-widescreen.' -ForegroundColor Yellow
    Write-Host ' - For Fan-Patch 1.28, please download v1.0.5 instead.' -ForegroundColor Yellow
    Write-Host ' - To switch to Widescreen Edition, use a clean Steam/GOG 1.2.4 folder.' -ForegroundColor Yellow
    exit 1
}

# Verify Wiz8.exe SHA-256 matches official 1.2.4
$expectedHash = '18A74FF61C65B8A2D4CFA11FFCE82AD7FEF022A94EAF0C2F217E479E981420D2'
$actualHash   = (Get-FileHash (Join-Path $GameDir 'Wiz8.exe') -Algorithm SHA256).Hash
if ($actualHash -ne $expectedHash) {
    Write-Host '[WARNING] Wiz8.exe hash does not match official Steam/GOG 1.2.4!' -ForegroundColor Yellow
    Write-Host "  Found   : $actualHash" -ForegroundColor DarkGray
    Write-Host "  Expected: $expectedHash" -ForegroundColor DarkGray
    $cont = Read-Host 'Continue anyway? [y/N]'
    if ($cont -notmatch '^[Yy]') {
        Write-Host 'Installation cancelled.' -ForegroundColor Yellow
        exit 0
    }
}

# Check if wiz8-widescreen is installed
$hasWide = (Test-Path (Join-Path $GameDir 'wiz8hy.dll')) -or (Test-Path (Join-Path $GameDir 'Dll\srDD_D3D11.dll'))
if (-not $hasWide) {
    Write-Host ''
    Write-Host '[NOTICE] wiz8-widescreen does not appear to be installed yet in this folder.' -ForegroundColor Yellow
    Write-Host '  Recommended: Download and run Wiz8WideSetup.exe from:' -ForegroundColor Yellow
    Write-Host '  https://github.com/abr17/wiz8-widescreen/releases/latest' -ForegroundColor White
    Write-Host '  (You can install it before or after this patch.)' -ForegroundColor DarkGray
}

Write-Host ''
Write-Host "Installing to: $GameDir" -ForegroundColor Cyan

# Copy winmm.dll
$dstDll = Join-Path $GameDir 'winmm.dll'
Copy-Item -LiteralPath (Join-Path $FilesDir 'winmm.dll') -Destination $dstDll -Force
Write-Host '[OK] Installed winmm.dll (Traditional Chinese font & CJK wrap hook)' -ForegroundColor Green

# Copy wiz8_zh_tw.ini (preserve existing user config if present)
$srcIni = Join-Path $FilesDir 'wiz8_zh_tw.ini'
$dstIni = Join-Path $GameDir 'wiz8_zh_tw.ini'
if (Test-Path $dstIni) {
    Write-Host '[KEEP] Existing wiz8_zh_tw.ini kept (not overwritten).' -ForegroundColor DarkGray
} else {
    Copy-Item -LiteralPath $srcIni -Destination $dstIni -Force
    Write-Host '[OK] Installed wiz8_zh_tw.ini' -ForegroundColor Green
}

# Copy all Data files and record manifest for clean uninstall
$srcData  = Join-Path $FilesDir 'Data'
$manifest = New-Object System.Collections.Generic.List[string]
$manifest.Add('winmm.dll')

$dataFiles = Get-ChildItem -LiteralPath $srcData -Recurse -File
$count = 0
foreach ($f in $dataFiles) {
    $rel    = $f.FullName.Substring($FilesDir.Length).TrimStart('\')
    $dst    = Join-Path $GameDir $rel
    $dstDir = Split-Path -Parent $dst
    if (-not (Test-Path $dstDir)) {
        New-Item -ItemType Directory -Path $dstDir -Force | Out-Null
    }
    Copy-Item -LiteralPath $f.FullName -Destination $dst -Force
    $manifest.Add($rel)
    $count++
}

$manifestPath = Join-Path $GameDir 'wiz8_zhtw_wide_manifest.txt'
[System.IO.File]::WriteAllLines($manifestPath, $manifest, [System.Text.Encoding]::UTF8)

Write-Host "[OK] Installed $count localized Data files." -ForegroundColor Green
Write-Host ''
Write-Host '============================================================' -ForegroundColor Green
Write-Host '  Installation complete!' -ForegroundColor Green
Write-Host '  Launch Wiz8.exe (or click Play in Steam) to start.' -ForegroundColor White
Write-Host '============================================================' -ForegroundColor Green
