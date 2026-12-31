#!/usr/bin/env python3
"""
Convert Wizardry 8 Fan-Patch 1.28 save files (.SAV, magic 'WIZ8') back to
vanilla 1.2.4 format (magic 'RIFF') so players migrating from Fan-Patch 1.28
to vanilla 1.2.4 / wiz8-widescreen can keep their progress.

Verified binary differences between Fan-Patch 1.28 (build 6735/6850) and
vanilla 1.2.4 (GOG/Steam):
  1. File header magic: 'WIZ8' -> 'RIFF' (body size + chunk count updated).
  2. Extra 'FPAT' chunk (13-byte payload): removed.
  3. 'GVER' chunk: (1, 2, 8) -> (1, 2, 4) so OptionsScreen allows loading
     (vanilla checks major + minor*0.1f + patch*0.01f <= 1.24f).
  4. 'NPCT' chunk: Fan-Patch replaces W8NpcState inline arrays
     item_ids[40] (+0x30) and item_weights[40] (+0x115) with a dynamic count
     at +0x38 and appends (count * 3) bytes right after each 0x13d-byte
     W8NpcState (int16 item_id + uint8 item_weight). Restoring those arrays
     and removing the trailing (count * 3) bytes recovers vanilla layout
     to the exact byte.

Usage:
  python tools/convert_fp128_save.py "path/to/MySave.SAV"
  python tools/convert_fp128_save.py "path/to/Saves" --out-dir "path/to/VanillaSaves"
  python tools/convert_fp128_save.py "path/to/MySave.SAV" --inspect
"""

from __future__ import annotations

import argparse
import os
import struct
import sys
from pathlib import Path

W8_NPC_STATE_SIZE = 0x13D
W8_NPC_CHAR_PTR_OFFSET = 0x27
W8_NPC_PARTNER_INDEX_OFFSET = 0x2C
W8_NPC_NAME_STYLE_OFFSET = 0x2E
W8_NPC_ITEM_IDS_OFFSET = 0x30
W8_FP128_PARTNER_INDEX_OFFSET = 0x30
W8_FP128_NAME_STYLE_OFFSET = 0x34
W8_FP128_ITEM_COUNT_OFFSET = 0x38
W8_NPC_ITEM_WEIGHTS_OFFSET = 0x115
W8_VANILLA_CHAR_SIZE = 0x1862
W8_VANILLA_GSTA_SIZE = 70982
W8_VANILLA_NPCF_SIZE = 1000
W8_VANILLA_FATA_SIZE = 735
W8_NPC_ITEM_ENTRY_SIZE = 0x14


class SaveFormatError(RuntimeError):
    """Raised when a save file does not match the expected binary layout."""


def parse_top_chunks(data: bytes) -> tuple[bytes, int, list[tuple[bytes, int, bytes]]]:
    if len(data) < 14:
        raise SaveFormatError(f"File too short ({len(data)} bytes)")
    magic = data[:4]
    ver = struct.unpack_from("<H", data, 4)[0]
    declared_body_size = struct.unpack_from("<I", data, 6)[0]
    n_chunks = struct.unpack_from("<I", data, 10)[0]
    if declared_body_size + 10 > len(data):
        raise SaveFormatError(
            f"Size mismatch: header declares {declared_body_size + 10} bytes, "
            f"actual file is only {len(data)} bytes"
        )
    # Some in-place overwrites (e.g. AutoSaveBattle.SAV) leave stale trailing bytes
    # past the declared RIFF/WIZ8 extent; slice to the declared extent.
    logical_end = declared_body_size + 10

    pos = 14
    chunks: list[tuple[bytes, int, bytes]] = []
    for idx in range(n_chunks):
        if pos + 10 > logical_end:
            raise SaveFormatError(f"Truncated chunk header at index {idx} (offset {pos})")
        cm = data[pos : pos + 4]
        cv = struct.unpack_from("<H", data, pos + 4)[0]
        cs = struct.unpack_from("<I", data, pos + 6)[0]
        end = pos + 10 + cs
        if end > logical_end:
            raise SaveFormatError(
                f"Chunk {cm!r} at index {idx} extends past declared end ({end} > {logical_end})"
            )
        chunks.append((cm, cv, data[pos + 10 : end]))
        pos = end

    if pos != logical_end:
        raise SaveFormatError(f"Chunk layout mismatch: ended at {pos}, expected {logical_end}")
    return magic, ver, chunks


def convert_npct_fp128_to_vanilla(payload: bytes) -> tuple[bytes, dict[str, int]]:
    if len(payload) < 5:
        raise SaveFormatError("NPCT chunk too short")
    ver = payload[0]
    count = struct.unpack_from("<I", payload, 1)[0]
    p = 5
    out = bytearray()
    out.append(ver)
    out += struct.pack("<I", count)

    rpc_count = 0
    max_items = 0
    truncated_npcs = 0

    for i in range(count):
        if p + W8_NPC_STATE_SIZE > len(payload):
            raise SaveFormatError(f"NPCT truncated at NPC {i}/{count}")
        st = bytearray(payload[p : p + W8_NPC_STATE_SIZE])
        p += W8_NPC_STATE_SIZE

        char_ptr = struct.unpack_from("<I", st, W8_NPC_CHAR_PTR_OFFSET)[0]
        partner_idx = struct.unpack_from("<I", st, W8_FP128_PARTNER_INDEX_OFFSET)[0]
        name_style = struct.unpack_from("<I", st, W8_FP128_NAME_STYLE_OFFSET)[0]
        item_cnt = struct.unpack_from("<I", st, W8_FP128_ITEM_COUNT_OFFSET)[0]
        if partner_idx > 0xFF or name_style > 0xFF:
            raise SaveFormatError(
                f"NPCT NPC {i} has partner_index={partner_idx}, name_style={name_style} (>255); "
                "cannot fit in vanilla 8-bit NPC IDs"
            )
        if item_cnt > 1000:
            raise SaveFormatError(
                f"NPCT NPC {i} has implausible item_cnt={item_cnt}; "
                "file may use an unsupported Fan-Patch/mod layout"
            )
        if p + item_cnt * 3 > len(payload):
            raise SaveFormatError(f"NPCT truncated reading {item_cnt} items for NPC {i}")
        items_raw = payload[p : p + item_cnt * 3]
        p += item_cnt * 3

        # Restore 8-bit partner_index (+0x2c) and name_style (+0x2e) that Fan-Patch
        # widened to uint32 at +0x30 and +0x34.
        st[W8_NPC_PARTNER_INDEX_OFFSET] = partner_idx
        st[W8_NPC_NAME_STYLE_OFFSET] = name_style

        if item_cnt > max_items:
            max_items = item_cnt
        ids = [-1] * 40
        wts = [0] * 40
        if item_cnt > 40:
            truncated_npcs += 1
        for k in range(min(item_cnt, 40)):
            iid, wt = struct.unpack_from("<hB", items_raw, k * 3)
            ids[k] = iid
            wts[k] = wt

        struct.pack_into("<40h", st, W8_NPC_ITEM_IDS_OFFSET, *ids)
        struct.pack_into("<40B", st, W8_NPC_ITEM_WEIGHTS_OFFSET, *wts)
        out += st

        if char_ptr != 0:
            if ver < 3:
                raise SaveFormatError(f"Unsupported legacy NPCT version {ver} in Fan-Patch save")
            if p + 4 > len(payload):
                raise SaveFormatError(f"NPCT truncated reading W8Character size for NPC {i}")
            csz = struct.unpack_from("<I", payload, p)[0]
            if csz != W8_VANILLA_CHAR_SIZE:
                raise SaveFormatError(
                    f"NPC {i} has W8Character size {csz:#x} (expected {W8_VANILLA_CHAR_SIZE:#x}); "
                    "expanded mod/character saves cannot be converted to vanilla"
                )
            if p + 4 + csz > len(payload):
                raise SaveFormatError(f"NPCT truncated reading W8Character for NPC {i}")
            out += payload[p : p + 4 + csz]
            p += 4 + csz
            rpc_count += 1

    # Verify trailing stock item lists (LoadNpcItemLists) to the exact byte
    tail_start = p
    if ver > 1:
        for i in range(count):
            if p + 4 > len(payload):
                raise SaveFormatError(f"NPCT stock list truncated at NPC {i}/{count}")
            icnt = struct.unpack_from("<I", payload, p)[0]
            p += 4 + icnt * W8_NPC_ITEM_ENTRY_SIZE
            if p > len(payload):
                raise SaveFormatError(f"NPCT stock list overflow at NPC {i}/{count} (icnt={icnt})")

    if p != len(payload):
        raise SaveFormatError(
            f"NPCT end offset mismatch: parsed {p} bytes vs {len(payload)} bytes"
        )

    out += payload[tail_start:]
    stats = {
        "npc_count": count,
        "rpc_count": rpc_count,
        "max_items": max_items,
        "truncated_npcs": truncated_npcs,
    }
    return bytes(out), stats


def convert_save_bytes(data: bytes) -> tuple[bytes, dict[str, object]]:
    magic, ver, chunks = parse_top_chunks(data)
    if magic == b"RIFF":
        raise SaveFormatError("Already a vanilla 'RIFF' save file")
    if magic == b"WiZ8":
        raise SaveFormatError(
            "Save uses Fan-Patch expanded format ('WiZ8', e.g. 7 mercenaries / Parallel World mod) "
            "and cannot be converted to vanilla 1.2.4"
        )
    if magic != b"WIZ8":
        raise SaveFormatError(f"Unknown save magic {magic!r} (expected b'WIZ8')")

    kept_raw: list[bytes] = []
    warnings: list[str] = []
    npct_stats: dict[str, int] = {}
    orig_gver: tuple[int, int, int] | None = None
    removed_fpat = False

    for cm, cv, payload in chunks:
        if cm == b"FPAT":
            removed_fpat = True
            continue
        if cm == b"GSTA" and len(payload) != W8_VANILLA_GSTA_SIZE:
            raise SaveFormatError(
                f"GSTA size is {len(payload)} bytes (vanilla is {W8_VANILLA_GSTA_SIZE}); "
                "save contains non-vanilla party/mod extensions"
            )
        if cm == b"NPCF" and len(payload) != W8_VANILLA_NPCF_SIZE:
            raise SaveFormatError(
                f"NPCF size is {len(payload)} bytes (vanilla is {W8_VANILLA_NPCF_SIZE}); "
                "save uses expanded Fact table"
            )
        if cm == b"FATA" and len(payload) != W8_VANILLA_FATA_SIZE:
            raise SaveFormatError(
                f"FATA size is {len(payload)} bytes (vanilla is {W8_VANILLA_FATA_SIZE}); "
                "save uses expanded Faction table"
            )
        if cm == b"GVER" and len(payload) == 12:
            orig_gver = struct.unpack("<III", payload)
            payload = struct.pack("<III", 1, 2, 4)
        elif cm == b"NPCT":
            payload, npct_stats = convert_npct_fp128_to_vanilla(payload)
            if npct_stats["truncated_npcs"] > 0:
                warnings.append(
                    f"{npct_stats['truncated_npcs']} NPC(s) had >40 item table entries "
                    f"(max={npct_stats['max_items']}); extra entries trimmed to 40"
                )
        kept_raw.append(cm + struct.pack("<HI", cv, len(payload)) + payload)

    body = struct.pack("<I", len(kept_raw)) + b"".join(kept_raw)
    out = b"RIFF" + struct.pack("<HI", ver, len(body)) + body
    info = {
        "orig_size": len(data),
        "new_size": len(out),
        "orig_chunks": len(chunks),
        "new_chunks": len(kept_raw),
        "orig_gver": orig_gver,
        "removed_fpat": removed_fpat,
        "npct": npct_stats,
        "warnings": warnings,
    }
    return out, info


def inspect_file(path: Path) -> None:
    data = path.read_bytes()
    magic, ver, chunks = parse_top_chunks(data)
    gver = None
    gsta_sz = None
    fpat_hex = None
    npct_sz = None
    for cm, _cv, payload in chunks:
        if cm == b"GVER" and len(payload) == 12:
            gver = struct.unpack("<III", payload)
        elif cm == b"GSTA":
            gsta_sz = len(payload)
        elif cm == b"FPAT":
            fpat_hex = payload.hex()
        elif cm == b"NPCT":
            npct_sz = len(payload)
    print(
        f"{path.name}: magic={magic.decode('latin1')} ver={ver:#x} "
        f"chunks={len(chunks)} size={len(data)} GVER={gver} GSTA={gsta_sz} "
        f"NPCT={npct_sz} FPAT={fpat_hex}"
    )


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Convert Wizardry 8 Fan-Patch 1.28 (.SAV) saves to vanilla 1.2.4 format."
    )
    parser.add_argument("target", type=Path, help="A .SAV file or a Saves directory")
    parser.add_argument(
        "--out-dir",
        type=Path,
        default=None,
        help="Output directory (keeps original filenames; never overwrites source if different dir)",
    )
    parser.add_argument(
        "--in-place-backup",
        action="store_true",
        help="Move original Fan-Patch .SAV into <dir>/backup_fp128/ and write converted file with exact original name",
    )
    parser.add_argument(
        "--suffix",
        default="_v",
        help="Short suffix appended before .SAV when writing alongside source without --in-place-backup (default: '_v')",
    )
    parser.add_argument(
        "--inspect",
        action="store_true",
        help="Only inspect save headers/chunks without converting",
    )
    args = parser.parse_args()

    target: Path = args.target
    if not target.exists():
        print(f"Error: path not found: {target}", file=sys.stderr)
        return 1

    if target.is_dir():
        files = sorted(
            p for p in target.glob("*.SAV") if p.name.lower() != "currentgame.sav"
        )
    else:
        files = [target]

    if not files:
        print("No .SAV files found.")
        return 0

    if args.inspect:
        for p in files:
            try:
                inspect_file(p)
            except SaveFormatError as exc:
                print(f"{p.name}: ERROR: {exc}")
        return 0

    if args.out_dir is not None:
        args.out_dir.mkdir(parents=True, exist_ok=True)

    converted = 0
    skipped = 0
    failed = 0

    for src in files:
        raw = src.read_bytes()
        if raw[:4] == b"RIFF":
            print(f"[SKIP] {src.name}: already vanilla (RIFF)")
            skipped += 1
            continue
        try:
            out_bytes, info = convert_save_bytes(raw)
        except SaveFormatError as exc:
            print(f"[FAIL] {src.name}: {exc}", file=sys.stderr)
            failed += 1
            continue

        if args.out_dir is not None:
            dst = args.out_dir / src.name
            if dst.resolve() == src.resolve():
                print(f"[FAIL] {src.name}: refusing to overwrite source without --in-place-backup", file=sys.stderr)
                failed += 1
                continue
        elif args.in_place_backup:
            backup_dir = src.parent / "backup_fp128"
            backup_dir.mkdir(parents=True, exist_ok=True)
            backup_dst = backup_dir / src.name
            if not backup_dst.exists():
                backup_dst.write_bytes(raw)
            dst = src
        else:
            dst = src.with_name(f"{src.stem}{args.suffix}{src.suffix}")
            if len(dst.name.encode("utf-8")) >= 64:
                max_stem = max(1, 63 - len(args.suffix) - len(src.suffix))
                dst = src.with_name(f"{src.stem[:max_stem]}{args.suffix}{src.suffix}")
            if dst.resolve() == src.resolve():
                print(f"[FAIL] {src.name}: refusing to overwrite source in place", file=sys.stderr)
                failed += 1
                continue

        dst.write_bytes(out_bytes)
        npct = info["npct"]
        print(
            f"[OK] {src.name} -> {dst.name} "
            f"(GVER {info['orig_gver']} -> (1, 2, 4), "
            f"NPCs={npct.get('npc_count', '?')}, RPCs={npct.get('rpc_count', '?')}, "
            f"{info['orig_size']} -> {info['new_size']} bytes)"
        )
        for w in info["warnings"]:
            print(f"     WARNING: {w}")
        converted += 1

    print(f"\nSummary: converted={converted}, skipped={skipped}, failed={failed}")
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
