$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$PkgRoot   = Split-Path -Parent $ScriptDir

Write-Host '============================================================' -ForegroundColor Cyan
Write-Host '  《巫術 8》（Wizardry 8）繁體中文補丁 一鍵還原工具' -ForegroundColor Cyan
Write-Host '============================================================' -ForegroundColor Cyan
Write-Host ''

$running = Get-Process -Name 'Wiz8*' -ErrorAction SilentlyContinue
if ($running) {
    Write-Host '[警告] 偵測到 Wizardry 8 正在執行中，請先關閉遊戲再還原！' -ForegroundColor Red
    exit 1
}

function Test-InstalledDir([string]$Dir) {
    if ([string]::IsNullOrWhiteSpace($Dir)) { return $false }
    return (Test-Path (Join-Path $Dir 'wiz8_zhtw_manifest.txt')) -or (Test-Path (Join-Path $Dir 'cfagent1.28_orig.dll'))
}

function Select-GameFolderDialog([string]$InitialDir) {
    try {
        Add-Type -AssemblyName System.Windows.Forms | Out-Null
        $dlg = New-Object System.Windows.Forms.FolderBrowserDialog
        $dlg.Description = '請選擇要還原英文原版的 Wizardry 8 遊戲資料夾'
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
        $manual = Read-Host '請直接貼上 Wizardry 8 遊戲資料夾完整路徑'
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
        Write-Host "偵測到已安裝繁中補丁的遊戲資料夾：" -ForegroundColor Green
        Write-Host "  $c" -ForegroundColor White
        $ans = Read-Host '請問要還原這個資料夾嗎？[Y=確認 / N=挑選其他資料夾] (預設 Y)'
        if ([string]::IsNullOrWhiteSpace($ans) -or $ans -match '^[Yy]') {
            $GameDir = $c
        }
        break
    }
}

if (-not $GameDir) {
    Write-Host '請在跳出的視窗中，點選你要還原的 Wizardry 8 遊戲資料夾...' -ForegroundColor Yellow
    $GameDir = Select-GameFolderDialog $parentOfPkg
    if (-not $GameDir) {
        Write-Host '已取消還原。' -ForegroundColor Yellow
        exit 0
    }
}

if (-not (Test-Path (Join-Path $GameDir 'Data\DATA.SLF'))) {
    Write-Host "[錯誤] 找不到 Data\DATA.SLF：$GameDir" -ForegroundColor Red
    exit 1
}

# 1. 移除由安裝程式複製進 Data\ 的繁中檔案
$manifestPath = Join-Path $GameDir 'wiz8_zhtw_manifest.txt'
$removed = 0
if (Test-Path $manifestPath) {
    $lines = [System.IO.File]::ReadAllLines($manifestPath, [System.Text.Encoding]::UTF8)
    foreach ($rel in $lines) {
        if ([string]::IsNullOrWhiteSpace($rel)) { continue }
        $p = Join-Path $GameDir $rel
        if (Test-Path -LiteralPath $p) {
            Remove-Item -LiteralPath $p -Force
            $removed++
        }
    }
    Remove-Item -LiteralPath $manifestPath -Force
    Write-Host "[還原] 已移除 $removed 個繁體中文覆寫檔。" -ForegroundColor Green
} else {
    Write-Host '[提醒] 找不到安裝紀錄 wiz8_zhtw_manifest.txt，略過 Data 檔案清理。' -ForegroundColor Yellow
}

# 2. 還原 cfagent1.28_orig.dll -> cfagent1.28.dll
$origDll = Join-Path $GameDir 'cfagent1.28_orig.dll'
$dstDll  = Join-Path $GameDir 'cfagent1.28.dll'
if (Test-Path $origDll) {
    Move-Item -LiteralPath $origDll -Destination $dstDll -Force
    Write-Host '[還原] 已還原原本的 cfagent1.28.dll。' -ForegroundColor Green
}

foreach ($extra in @('wiz8_zh_tw.ini', 'wiz8_zh_tw.log', 'wiz8_zh_tw_diag.log')) {
    $ep = Join-Path $GameDir $extra
    if (Test-Path -LiteralPath $ep) {
        Remove-Item -LiteralPath $ep -Force
    }
}

# 3. 詢問是否還原 Wiz8.dll.orig
$wiz8Orig = Join-Path $GameDir 'Wiz8.dll.orig'
$wiz8Dll  = Join-Path $GameDir 'Wiz8.dll'
if (Test-Path $wiz8Orig) {
    $ansW = Read-Host '偵測到 Wiz8.dll.orig（Win11 彈窗修正前的備份），是否一併還原？[y/N] (預設保留修正 N)'
    if ($ansW -match '^[Yy]') {
        Move-Item -LiteralPath $wiz8Orig -Destination $wiz8Dll -Force
        Write-Host '[還原] 已還原原本的 Wiz8.dll。' -ForegroundColor Green
    }
}

Write-Host ''
Write-Host '============================================================' -ForegroundColor Green
Write-Host '  已還原為英文原版（你的遊戲存檔完全未受影響）。' -ForegroundColor Green
Write-Host '============================================================' -ForegroundColor Green
