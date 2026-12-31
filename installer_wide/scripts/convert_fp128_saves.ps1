param(
    [string]$SavesDir = '',
    [string]$OutDir   = ''
)

$ErrorActionPreference = 'Stop'

# Pure PowerShell (no Python required) converter:
# Wizardry 8 Fan-Patch 1.28 (.SAV, magic 'WIZ8') -> Official Vanilla 1.2.4 (.SAV, magic 'RIFF')
#
# Verified binary conversion:
#   1. Header magic: 'WIZ8' -> 'RIFF' (body_size and chunk_count recalculated)
#   2. Remove 'FPAT' chunk
#   3. Downgrade 'GVER': (1, 2, 8) -> (1, 2, 4)
#   4. Rewrite 'NPCT': restore partner_index (+0x30->+0x2C), name_style (+0x34->+0x2E),
#      inline item_ids[40] (+0x30) and item_weights[40] (+0x115) from trailing (item_cnt * 3) bytes
#   5. Strict safety validation: rejects 'WiZ8' expanded saves (7 mercenaries / Parallel World mods),
#      non-vanilla GSTA/NPCF/FATA/W8Character sizes, or truncated chunks.

$W8_NPC_STATE_SIZE           = 0x13D
$W8_NPC_CHAR_PTR_OFFSET      = 0x27
$W8_NPC_PARTNER_INDEX_OFFSET = 0x2C
$W8_NPC_NAME_STYLE_OFFSET    = 0x2E
$W8_NPC_ITEM_IDS_OFFSET      = 0x30
$W8_FP128_PARTNER_OFFSET     = 0x30
$W8_FP128_NAME_STYLE_OFFSET  = 0x34
$W8_FP128_ITEM_COUNT_OFFSET  = 0x38
$W8_NPC_ITEM_WEIGHTS_OFFSET  = 0x115
$W8_VANILLA_CHAR_SIZE        = 0x1862
$W8_VANILLA_GSTA_SIZE        = 70982
$W8_VANILLA_NPCF_SIZE        = 1000
$W8_VANILLA_FATA_SIZE        = 735
$W8_NPC_ITEM_ENTRY_SIZE      = 0x14

function Convert-NpctChunk([byte[]]$payload) {
    if ($payload.Length -lt 5) { throw 'NPCT chunk too short' }
    $ver   = $payload[0]
    $count = [BitConverter]::ToUInt32($payload, 1)
    $p     = 5

    $ms = New-Object System.IO.MemoryStream
    $ms.WriteByte($ver)
    $ms.Write([BitConverter]::GetBytes([uint32]$count), 0, 4)

    $rpcCount      = 0
    $maxItems      = 0
    $truncatedNpcs = 0

    for ($i = 0; $i -lt $count; $i++) {
        if ($p + $W8_NPC_STATE_SIZE -gt $payload.Length) {
            throw "NPCT truncated at NPC $i/$count"
        }
        $st = New-Object byte[] $W8_NPC_STATE_SIZE
        [Array]::Copy($payload, $p, $st, 0, $W8_NPC_STATE_SIZE)
        $p += $W8_NPC_STATE_SIZE

        $charPtr    = [BitConverter]::ToUInt32($st, $W8_NPC_CHAR_PTR_OFFSET)
        $partnerIdx = [BitConverter]::ToUInt32($st, $W8_FP128_PARTNER_OFFSET)
        $nameStyle  = [BitConverter]::ToUInt32($st, $W8_FP128_NAME_STYLE_OFFSET)
        $itemCnt    = [BitConverter]::ToUInt32($st, $W8_FP128_ITEM_COUNT_OFFSET)

        if ($partnerIdx -gt 255 -or $nameStyle -gt 255) {
            throw "NPC $i has partner_index=$partnerIdx, name_style=$nameStyle (>255); cannot fit in vanilla 8-bit NPC IDs"
        }
        if ($itemCnt -gt 1000) {
            throw "NPC $i has implausible item_cnt=$itemCnt; unsupported Fan-Patch/mod layout"
        }
        $itemsBytesLen = [int]($itemCnt * 3)
        if ($p + $itemsBytesLen -gt $payload.Length) {
            throw "NPCT truncated reading $itemCnt items for NPC $i"
        }

        $st[$W8_NPC_PARTNER_INDEX_OFFSET] = [byte]$partnerIdx
        $st[$W8_NPC_NAME_STYLE_OFFSET]    = [byte]$nameStyle

        if ($itemCnt -gt $maxItems) { $maxItems = [int]$itemCnt }
        if ($itemCnt -gt 40) { $truncatedNpcs++ }

        # Initialize item_ids[40] = -1 (0xFFFF) and item_weights[40] = 0
        for ($k = 0; $k -lt 40; $k++) {
            $idOff = $W8_NPC_ITEM_IDS_OFFSET + ($k * 2)
            $st[$idOff]     = 0xFF
            $st[$idOff + 1] = 0xFF
            $st[$W8_NPC_ITEM_WEIGHTS_OFFSET + $k] = 0
        }

        $copyCount = [Math]::Min([int]$itemCnt, 40)
        for ($k = 0; $k -lt $copyCount; $k++) {
            $srcOff = $p + ($k * 3)
            $idOff  = $W8_NPC_ITEM_IDS_OFFSET + ($k * 2)
            $st[$idOff]                           = $payload[$srcOff]
            $st[$idOff + 1]                       = $payload[$srcOff + 1]
            $st[$W8_NPC_ITEM_WEIGHTS_OFFSET + $k] = $payload[$srcOff + 2]
        }
        $p += $itemsBytesLen

        $ms.Write($st, 0, $W8_NPC_STATE_SIZE)

        if ($charPtr -ne 0) {
            if ($ver -lt 3) { throw "Unsupported legacy NPCT version $ver" }
            if ($p + 4 -gt $payload.Length) { throw "NPCT truncated reading W8Character size for NPC $i" }
            $csz = [BitConverter]::ToUInt32($payload, $p)
            if ($csz -ne $W8_VANILLA_CHAR_SIZE) {
                throw ("NPC $i has W8Character size 0x{0:X} (expected 0x1862); expanded mod saves cannot be converted" -f $csz)
            }
            $totalChar = 4 + [int]$csz
            if ($p + $totalChar -gt $payload.Length) { throw "NPCT truncated reading W8Character for NPC $i" }
            $ms.Write($payload, $p, $totalChar)
            $p += $totalChar
            $rpcCount++
        }
    }

    $tailStart = $p
    if ($ver -gt 1) {
        for ($i = 0; $i -lt $count; $i++) {
            if ($p + 4 -gt $payload.Length) { throw "NPCT stock list truncated at NPC $i/$count" }
            $icnt = [BitConverter]::ToUInt32($payload, $p)
            $p += 4 + ([int]$icnt * $W8_NPC_ITEM_ENTRY_SIZE)
            if ($p -gt $payload.Length) { throw "NPCT stock list overflow at NPC $i/$count" }
        }
    }
    if ($p -ne $payload.Length) {
        throw "NPCT end offset mismatch: parsed $p vs $($payload.Length) bytes"
    }

    $ms.Write($payload, $tailStart, $payload.Length - $tailStart)
    return @{
        Bytes         = $ms.ToArray()
        NpcCount      = [int]$count
        RpcCount      = $rpcCount
        MaxItems      = $maxItems
        TruncatedNpcs = $truncatedNpcs
    }
}

function Convert-SaveBytes([byte[]]$data) {
    if ($data.Length -lt 14) { throw "File too short ($($data.Length) bytes)" }
    $magic = [System.Text.Encoding]::ASCII.GetString($data, 0, 4)
    if ($magic -eq 'RIFF') { return @{ Status = 'SKIP' } }
    if ($magic -ceq 'WiZ8') {
        throw "Expanded Fan-Patch save ('WiZ8', e.g. 7 mercenaries or Parallel World mod) cannot be converted to Vanilla 1.2.4"
    }
    if ($magic -cne 'WIZ8') {
        throw "Unknown save magic '$magic' (expected 'WIZ8')"
    }

    $ver        = [BitConverter]::ToUInt16($data, 4)
    $declBody   = [BitConverter]::ToUInt32($data, 6)
    $nChunks    = [BitConverter]::ToUInt32($data, 10)
    $logicalEnd = [int]($declBody + 10)
    if ($logicalEnd -gt $data.Length) {
        throw "Size mismatch: header declares $logicalEnd bytes, actual file is $($data.Length) bytes"
    }

    $pos       = 14
    $keptList  = New-Object System.Collections.Generic.List[byte[]]
    $warnings  = New-Object System.Collections.Generic.List[string]
    $npctInfo  = $null

    for ($idx = 0; $idx -lt $nChunks; $idx++) {
        if ($pos + 10 -gt $logicalEnd) { throw "Truncated chunk header at index $idx" }
        $cm = [System.Text.Encoding]::ASCII.GetString($data, $pos, 4)
        $cv = [BitConverter]::ToUInt16($data, $pos + 4)
        $cs = [int][BitConverter]::ToUInt32($data, $pos + 6)
        $end = $pos + 10 + $cs
        if ($end -gt $logicalEnd) { throw "Chunk '$cm' extends past logical end" }

        if ($cm -eq 'FPAT') {
            $pos = $end
            continue
        }

        $payload = New-Object byte[] $cs
        [Array]::Copy($data, $pos + 10, $payload, 0, $cs)

        if ($cm -eq 'GSTA' -and $cs -ne $W8_VANILLA_GSTA_SIZE) {
            throw "GSTA size is $cs bytes (vanilla is $W8_VANILLA_GSTA_SIZE); non-vanilla party/mod extensions"
        }
        if ($cm -eq 'NPCF' -and $cs -ne $W8_VANILLA_NPCF_SIZE) {
            throw "NPCF size is $cs bytes (vanilla is $W8_VANILLA_NPCF_SIZE); expanded Fact table"
        }
        if ($cm -eq 'FATA' -and $cs -ne $W8_VANILLA_FATA_SIZE) {
            throw "FATA size is $cs bytes (vanilla is $W8_VANILLA_FATA_SIZE); expanded Faction table"
        }

        if ($cm -eq 'GVER' -and $cs -eq 12) {
            $payload = New-Object byte[] 12
            [Array]::Copy([BitConverter]::GetBytes([uint32]1), 0, $payload, 0, 4)
            [Array]::Copy([BitConverter]::GetBytes([uint32]2), 0, $payload, 4, 4)
            [Array]::Copy([BitConverter]::GetBytes([uint32]4), 0, $payload, 8, 4)
        } elseif ($cm -eq 'NPCT') {
            $npctInfo = Convert-NpctChunk $payload
            $payload  = $npctInfo.Bytes
            if ($npctInfo.TruncatedNpcs -gt 0) {
                $warnings.Add("$($npctInfo.TruncatedNpcs) NPC(s) had >40 item entries (max=$($npctInfo.MaxItems)); trimmed to 40")
            }
        }

        $chunkOut = New-Object byte[] (10 + $payload.Length)
        [Array]::Copy($data, $pos, $chunkOut, 0, 4)
        [Array]::Copy([BitConverter]::GetBytes([uint16]$cv), 0, $chunkOut, 4, 2)
        [Array]::Copy([BitConverter]::GetBytes([uint32]$payload.Length), 0, $chunkOut, 6, 4)
        [Array]::Copy($payload, 0, $chunkOut, 10, $payload.Length)
        $keptList.Add($chunkOut)

        $pos = $end
    }

    if ($pos -ne $logicalEnd) {
        throw "Chunk layout mismatch: ended at $pos, expected $logicalEnd"
    }

    $bodyLen = 4
    foreach ($c in $keptList) { $bodyLen += $c.Length }

    $out = New-Object byte[] (10 + $bodyLen)
    [Array]::Copy([System.Text.Encoding]::ASCII.GetBytes('RIFF'), 0, $out, 0, 4)
    [Array]::Copy([BitConverter]::GetBytes([uint16]$ver), 0, $out, 4, 2)
    [Array]::Copy([BitConverter]::GetBytes([uint32]$bodyLen), 0, $out, 6, 4)
    [Array]::Copy([BitConverter]::GetBytes([uint32]$keptList.Count), 0, $out, 10, 4)
    $wp = 14
    foreach ($c in $keptList) {
        [Array]::Copy($c, 0, $out, $wp, $c.Length)
        $wp += $c.Length
    }

    return @{
        Status   = 'OK'
        Bytes    = $out
        NpctInfo = $npctInfo
        Warnings = $warnings
    }
}

function Select-SavesFolderDialog([string]$InitialDir) {
    try {
        Add-Type -AssemblyName System.Windows.Forms | Out-Null
        $dlg = New-Object System.Windows.Forms.FolderBrowserDialog
        $dlg.Description = 'Select your Wizardry 8 folder (or its Saves subfolder) containing Fan-Patch 1.28 .SAV files'
        $dlg.ShowNewFolderButton = $false
        if ($InitialDir -and (Test-Path $InitialDir)) { $dlg.SelectedPath = $InitialDir }
        $res = $dlg.ShowDialog()
        if ($res -eq [System.Windows.Forms.DialogResult]::OK) { return $dlg.SelectedPath }
        return $null
    } catch {
        $manual = Read-Host 'Paste the full path to your Wizardry 8 Saves folder'
        return $manual.Trim('" ')
    }
}

$interactive = [string]::IsNullOrWhiteSpace($SavesDir)

if ($interactive) {
    Write-Host '============================================================' -ForegroundColor Cyan
    Write-Host '  Wizardry 8 Fan-Patch 1.28 Save Converter -> Vanilla 1.2.4' -ForegroundColor Cyan
    Write-Host '  Originals are backed up into Saves\backup_fp128\' -ForegroundColor Cyan
    Write-Host '  Filenames are preserved unchanged (no suffix added).' -ForegroundColor Cyan
    Write-Host '============================================================' -ForegroundColor Cyan
    Write-Host ''

    Write-Host 'Please select your Wizardry 8 folder (or Saves subfolder)...' -ForegroundColor Yellow
    $picked = Select-SavesFolderDialog (Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path))
    if (-not $picked) {
        Write-Host 'Cancelled.' -ForegroundColor Yellow
        exit 0
    }
    if (Test-Path (Join-Path $picked 'Saves')) {
        $SavesDir = Join-Path $picked 'Saves'
    } else {
        $SavesDir = $picked
    }
}

if (-not (Test-Path -LiteralPath $SavesDir)) {
    Write-Host "[ERROR] Folder not found: $SavesDir" -ForegroundColor Red
    exit 1
}

$savFiles = @(Get-ChildItem -LiteralPath $SavesDir -Filter '*.SAV' -File | Where-Object { $_.Name -ine 'CurrentGame.SAV' } | Sort-Object Name)
if ($savFiles.Count -eq 0) {
    Write-Host "[INFO] No .SAV files found in: $SavesDir" -ForegroundColor Yellow
    exit 0
}

$inPlace = [string]::IsNullOrWhiteSpace($OutDir)
if (-not $inPlace) {
    if (-not (Test-Path -LiteralPath $OutDir)) {
        New-Item -ItemType Directory -Path $OutDir -Force | Out-Null
    }
}

Write-Host "Scanning $($savFiles.Count) save file(s) in: $SavesDir" -ForegroundColor Cyan
Write-Host ''

$converted = 0
$skipped   = 0
$failed    = 0

foreach ($f in $savFiles) {
    $raw = [System.IO.File]::ReadAllBytes($f.FullName)
    try {
        $res = Convert-SaveBytes $raw
    } catch {
        Write-Host "[FAIL] $($f.Name): $($_.Exception.Message)" -ForegroundColor Red
        $failed++
        continue
    }

    if ($res.Status -eq 'SKIP') {
        Write-Host "[SKIP] $($f.Name): already Vanilla 1.2.4 (RIFF)" -ForegroundColor DarkGray
        $skipped++
        continue
    }

    if ($inPlace) {
        $backupDir = Join-Path $SavesDir 'backup_fp128'
        if (-not (Test-Path -LiteralPath $backupDir)) {
            New-Item -ItemType Directory -Path $backupDir -Force | Out-Null
        }
        $backupPath = Join-Path $backupDir $f.Name
        if (-not (Test-Path -LiteralPath $backupPath)) {
            [System.IO.File]::WriteAllBytes($backupPath, $raw)
        }
        $dstPath = $f.FullName
    } else {
        $dstPath = Join-Path $OutDir $f.Name
    }

    [System.IO.File]::WriteAllBytes($dstPath, $res.Bytes)
    $ni = $res.NpctInfo
    Write-Host "[OK]   $($f.Name) (NPCs=$($ni.NpcCount), RPCs=$($ni.RpcCount), $($raw.Length) -> $($res.Bytes.Length) bytes)" -ForegroundColor Green
    foreach ($w in $res.Warnings) {
        Write-Host "       WARNING: $w" -ForegroundColor Yellow
    }
    $converted++
}

Write-Host ''
Write-Host '============================================================' -ForegroundColor Cyan
Write-Host "  Summary: converted=$converted, skipped=$skipped, failed=$failed" -ForegroundColor White
if ($inPlace -and $converted -gt 0) {
    Write-Host "  Originals backed up to: $(Join-Path $SavesDir 'backup_fp128')" -ForegroundColor Green
}
Write-Host '============================================================' -ForegroundColor Cyan
if ($failed -gt 0) { exit 1 }
