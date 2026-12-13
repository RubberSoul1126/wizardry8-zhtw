$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$PkgRoot   = Split-Path -Parent $ScriptDir
$FilesDir  = Join-Path $PkgRoot 'files'

Write-Host '============================================================' -ForegroundColor Cyan
Write-Host '  《巫術 8》（Wizardry 8）繁體中文補丁 一鍵安裝程式' -ForegroundColor Cyan
Write-Host '  適用版本：Wizardry 8 + Fan-Patch 1.28 (build 6735)' -ForegroundColor Cyan
Write-Host '============================================================' -ForegroundColor Cyan
Write-Host ''

if (-not (Test-Path (Join-Path $FilesDir 'cfagent1.28.dll'))) {
    Write-Host '[錯誤] 找不到補丁檔案資料夾 files\cfagent1.28.dll！' -ForegroundColor Red
    Write-Host '請確認你是先「完整解壓縮」整個 ZIP 後，再執行 install_zhtw.bat（不要直接在壓縮檔視窗裡點開）。' -ForegroundColor Yellow
    exit 1
}

# 檢查遊戲是否正在執行
$running = Get-Process -Name 'Wiz8*' -ErrorAction SilentlyContinue
if ($running) {
    Write-Host '[警告] 偵測到 Wizardry 8 正在執行中，請先關閉遊戲再重新執行本安裝程式！' -ForegroundColor Red
    exit 1
}

function Test-Wiz8Dir([string]$Dir) {
    if ([string]::IsNullOrWhiteSpace($Dir)) { return $false }
    return (Test-Path (Join-Path $Dir 'Data\DATA.SLF'))
}

function Select-GameFolderDialog([string]$InitialDir) {
    try {
        Add-Type -AssemblyName System.Windows.Forms | Out-Null
        $dlg = New-Object System.Windows.Forms.FolderBrowserDialog
        $dlg.Description = '請選擇你的 Wizardry 8 遊戲安裝資料夾（內含 Wiz8_v128.exe 與 Data 資料夾）'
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

# 1. 自動偵測常見安裝位置（含解壓縮所在目錄與上一層）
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
        Write-Host "自動偵測到 Wizardry 8 遊戲資料夾：" -ForegroundColor Green
        Write-Host "  $c" -ForegroundColor White
        $ans = Read-Host '請問要安裝到這個資料夾嗎？[Y=確認 / N=自行挑選其他資料夾] (預設 Y)'
        if ([string]::IsNullOrWhiteSpace($ans) -or $ans -match '^[Yy]') {
            $GameDir = $c
        }
        break
    }
}

if (-not $GameDir) {
    Write-Host '請在接下來跳出的視窗中，點選你的 Wizardry 8 遊戲資料夾...' -ForegroundColor Yellow
    $GameDir = Select-GameFolderDialog $parentOfPkg
    if (-not $GameDir) {
        Write-Host '已取消安裝。' -ForegroundColor Yellow
        exit 0
    }
}

if (-not (Test-Wiz8Dir $GameDir)) {
    Write-Host "[錯誤] 選擇的資料夾找不到 Data\DATA.SLF：$GameDir" -ForegroundColor Red
    Write-Host '請確認選擇的是 Wizardry 8 主資料夾（裡面應該看得到 Wiz8.exe、Wiz8_v128.exe 與 Data 資料夾）。' -ForegroundColor Yellow
    exit 1
}

if (-not (Test-Path (Join-Path $GameDir 'Wiz8_v128.exe'))) {
    Write-Host '[錯誤] 這個資料夾裡找不到 Wiz8_v128.exe！' -ForegroundColor Red
    Write-Host '本繁體中文補丁需要先安裝「Wizardry 8 Fan-Patch 1.28 (build 6735)」。' -ForegroundColor Yellow
    Write-Host '請先將 Fan-Patch 1.28 解壓縮覆蓋到遊戲資料夾後，再執行本安裝程式。' -ForegroundColor Yellow
    exit 1
}

Write-Host ''
Write-Host "開始安裝到：$GameDir" -ForegroundColor Cyan

# 2. 備份原版 Fan-Patch 的 cfagent1.28.dll -> cfagent1.28_orig.dll
$dstDll  = Join-Path $GameDir 'cfagent1.28.dll'
$origDll = Join-Path $GameDir 'cfagent1.28_orig.dll'

if (-not (Test-Path $origDll)) {
    if (Test-Path $dstDll) {
        $dllBytes = [System.IO.File]::ReadAllBytes($dstDll)
        $marker   = [System.Text.Encoding]::ASCII.GetBytes('wiz8_zh_tw.log')
        $isOurs   = $false
        for ($i = 0; $i -le $dllBytes.Length - $marker.Length; $i++) {
            $match = $true
            for ($j = 0; $j -lt $marker.Length; $j++) {
                if ($dllBytes[$i + $j] -ne $marker[$j]) { $match = $false; break }
            }
            if ($match) { $isOurs = $true; break }
        }
        if (-not $isOurs) {
            Copy-Item -LiteralPath $dstDll -Destination $origDll -Force
            Write-Host '[備份] 已將原本的 cfagent1.28.dll 備份為 cfagent1.28_orig.dll' -ForegroundColor Green
        } else {
            Write-Host '[提醒] 偵測到 cfagent1.28.dll 已經是繁中版 DLL，略過備份。' -ForegroundColor Yellow
        }
    } else {
        Write-Host '[提醒] 遊戲資料夾原本沒有 cfagent1.28.dll，將直接安裝繁中掛鉤 DLL。' -ForegroundColor Yellow
    }
} else {
    Write-Host '[備份] 已存在 cfagent1.28_orig.dll，保留原始備份不動。' -ForegroundColor DarkGray
}

# 3. 複製 cfagent1.28.dll 與 wiz8_zh_tw.ini
Copy-Item -LiteralPath (Join-Path $FilesDir 'cfagent1.28.dll') -Destination $dstDll -Force
Write-Host '[安裝] 已更新 cfagent1.28.dll（繁中字型渲染＋斷行＋滑鼠縮放＋退出音效修正）' -ForegroundColor Green

$srcIni = Join-Path $FilesDir 'wiz8_zh_tw.ini'
$dstIni = Join-Path $GameDir 'wiz8_zh_tw.ini'
if (Test-Path $dstIni) {
    $ow = Read-Host '偵測到資料夾內已有 wiz8_zh_tw.ini，是否覆蓋為預設設定？[y/N] (預設保留原設定 N)'
    if ($ow -match '^[Yy]') {
        Copy-Item -LiteralPath $srcIni -Destination $dstIni -Force
        Write-Host '[安裝] 已覆蓋 wiz8_zh_tw.ini' -ForegroundColor Green
    } else {
        Write-Host '[保留] 保留你原本的 wiz8_zh_tw.ini 設定檔。' -ForegroundColor DarkGray
    }
} else {
    Copy-Item -LiteralPath $srcIni -Destination $dstIni -Force
    Write-Host '[安裝] 已建立預設設定檔 wiz8_zh_tw.ini' -ForegroundColor Green
}

# 4. 複製全部 Data\ 下的繁中鬆散覆寫檔並記錄清單（供一鍵還原使用）
$srcData = Join-Path $FilesDir 'Data'
$manifest = New-Object System.Collections.Generic.List[string]
$allFiles = Get-ChildItem -LiteralPath $srcData -Recurse -File
$count = 0

foreach ($f in $allFiles) {
    $rel = $f.FullName.Substring($FilesDir.Length).TrimStart('\', '/')
    $targetPath = Join-Path $GameDir $rel
    $targetParent = Split-Path -Parent $targetPath
    if (-not (Test-Path $targetParent)) {
        New-Item -ItemType Directory -Path $targetParent -Force | Out-Null
    }
    Copy-Item -LiteralPath $f.FullName -Destination $targetPath -Force
    $manifest.Add($rel)
    $count++
}

$manifestPath = Join-Path $GameDir 'wiz8_zhtw_manifest.txt'
[System.IO.File]::WriteAllLines($manifestPath, $manifest, [System.Text.UTF8Encoding]::new($false))
Write-Host "[安裝] 已複製 $count 個繁體中文化資料檔到 Data\ 目錄（未更動原版 DATA.SLF / ENG.SLF）" -ForegroundColor Green

# 5. 偵測並詢問是否套用 Windows 11 的 Wiz8.dll 亂碼彈窗修正
$wiz8Dll = Join-Path $GameDir 'Wiz8.dll'
if (Test-Path $wiz8Dll) {
    $wBytes = [System.IO.File]::ReadAllBytes($wiz8Dll)
    if ($wBytes.Length -eq 354304) {
        $p1Off = 0xD443; $p2Off = 0xD69F
        $orig1 = [byte[]](0xe8,0xae,0xfb,0x01,0x00,0x85,0xc0,0x74,0x0c)
        $new1  = [byte[]](0x85,0xc0,0x75,0x11,0xe8,0xaa,0xfb,0x01,0x00)
        $orig2 = [byte[]](0xe8,0x52,0xf9,0x01,0x00,0x85,0xc0,0x74,0x0c)
        $new2  = [byte[]](0x85,0xc0,0x75,0x11,0xe8,0x4e,0xf9,0x01,0x00)

        function Match-Bytes([byte[]]$buf, [int]$off, [byte[]]$pat) {
            for ($k = 0; $k -lt $pat.Length; $k++) {
                if ($buf[$off + $k] -ne $pat[$k]) { return $false }
            }
            return $true
        }

        $isPatched = (Match-Bytes $wBytes $p1Off $new1) -and (Match-Bytes $wBytes $p2Off $new2)
        $isOrig    = (Match-Bytes $wBytes $p1Off $orig1) -and (Match-Bytes $wBytes $p2Off $orig2)

        if ($isPatched) {
            Write-Host '[檢測] Wiz8.dll 已套用過 Windows 11 啟動亂碼彈窗修正。' -ForegroundColor DarkGray
        } elseif ($isOrig) {
            Write-Host ''
            Write-Host '偵測到未修補的 Fan-Patch 1.28 (build 6735) Wiz8.dll。' -ForegroundColor Yellow
            Write-Host '在 Windows 11 下啟動遊戲可能會跳出一次俄文亂碼錯誤視窗。' -ForegroundColor Yellow
            $fixAns = Read-Host '請問要順便一鍵修正這個 Windows 11 彈窗問題嗎？（會備份 Wiz8.dll.orig）[Y/n] (預設 Y)'
            if ([string]::IsNullOrWhiteSpace($fixAns) -or $fixAns -match '^[Yy]') {
                $wBackup = Join-Path $GameDir 'Wiz8.dll.orig'
                if (-not (Test-Path $wBackup)) {
                    Copy-Item -LiteralPath $wiz8Dll -Destination $wBackup -Force
                }
                [Array]::Copy($new1, 0, $wBytes, $p1Off, $new1.Length)
                [Array]::Copy($new2, 0, $wBytes, $p2Off, $new2.Length)
                [System.IO.File]::WriteAllBytes($wiz8Dll, $wBytes)
                Write-Host '[修正] 已套用 Windows 11 彈窗修正並備份 Wiz8.dll.orig！' -ForegroundColor Green
            }
        }
    }
}

Write-Host ''
Write-Host '============================================================' -ForegroundColor Green
Write-Host '  繁體中文補丁安裝完成！' -ForegroundColor Green
Write-Host '  請執行遊戲資料夾內的「Wiz8_v128.exe」，' -ForegroundColor White
Write-Host '  選好全螢幕或視窗模式後按 Play 即可開始遊玩！' -ForegroundColor White
Write-Host '============================================================' -ForegroundColor Green
