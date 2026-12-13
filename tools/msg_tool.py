"""Extract and repack all Wizardry 8 MESSAGES\\*.MSG files to/from JSON.

Uses the exact Wizardry 8 + Fan-Patch 1.28 StringDatabase (.MSG) format:
  - 5-byte header (header[4] == obfuscation flag: 1 -> ~c + 0x9697, 0 -> plain UTF-16LE)
  - entries: uint32 meta0, uint32 meta1, uint32 wchar_count, wchar_t[wchar_count]
  - sentinel: uint32 0xFFFFFFFF at table_offset (checked by Fan-Patch Wiz8.dll+0x2035C)
  - tail: uint32 offsets[count], uint32 count, uint32 table_offset

Usage:
  python tools/msg_tool.py extract
  python tools/msg_tool.py pack
"""
import argparse
import json
import os
import re
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GAME_DIR = Path(os.environ.get("WIZ8_GAME_DIR", str(ROOT / "game" / "Wizardry8")))
DATA_SLF = GAME_DIR / "Data" / "DATA.SLF"
OUT_DATA_DIR = GAME_DIR / "Data"
JSON_PATH = ROOT / "translations" / "messages.json"

FMT_RE = re.compile(r"%(?:[-+0#]?\d*(?:\.\d+)?(?:[hlL]?[diuoxXeEfFgGcCsSp%]))")


def list_and_extract_msgs(slf_path: Path) -> dict[str, bytes]:
    res = {}
    with slf_path.open("rb") as f:
        hdr = f.read(532)
        num_entries = struct.unpack_from("<i", hdr, 512)[0]
        f.seek(-num_entries * 280, os.SEEK_END)
        entries = []
        for _ in range(num_entries):
            e = f.read(280)
            name = e[0:256].split(b"\x00")[0].decode("latin1", errors="ignore")
            offset, length, state = struct.unpack_from("<IIB", e, 256)
            if state == 0 and name.upper().endswith(".MSG"):
                entries.append((name, offset, length))
        for name, off, ln in sorted(entries):
            f.seek(off)
            res[name] = f.read(ln)
    return res


def parse_string_db(raw: bytes) -> tuple[bytes, int, list[dict], bytes]:
    header = raw[:5]
    obf = header[4]
    count = struct.unpack_from("<I", raw, len(raw) - 8)[0]
    tail4 = raw[len(raw) - 4 :]
    offs = struct.unpack_from(f"<{count}I", raw, len(raw) - 8 - count * 4)
    rows = []
    for i, off in enumerate(offs):
        m0, m1, wlen = struct.unpack_from("<III", raw, off)
        vals = struct.unpack_from(f"<{wlen}H", raw, off + 12)
        if obf:
            s = "".join(chr((~c + 0x9697) & 0xFFFF) for c in vals)
        else:
            s = "".join(chr(c) for c in vals)
        stripped = s.rstrip("\x00")
        rows.append(
            {
                "id": i,
                "m0": m0,
                "m1": m1,
                "has_null": s.endswith("\x00"),
                "en": stripped,
            }
        )
    return header, obf, rows, tail4


def build_string_db(header: bytes, obf: int, rows: list[dict], _tail4: bytes = b"") -> bytes:
    out = bytearray(header)
    offsets = []
    for r in rows:
        offsets.append(len(out))
        text = r["zh"] if r.get("zh") else r["en"]
        if r.get("has_null", True) and (text or r["en"]):
            payload = text + "\x00"
        elif not text and r.get("has_null", False):
            payload = "\x00"
        else:
            payload = text
        if len(payload) > 0x7D0:
            raise ValueError(f"MSG id={r['id']} exceeds 2000 wchar limit ({len(payload)})")
        if obf:
            vals = [(~(ord(ch) - 0x9697)) & 0xFFFF for ch in payload]
        else:
            vals = [ord(ch) for ch in payload]
        out += struct.pack("<III", r["m0"], r["m1"], len(vals))
        out += struct.pack(f"<{len(vals)}H", *vals)
    table_offset = len(out)
    out += struct.pack("<I", 0xFFFFFFFF)
    for off in offsets:
        out += struct.pack("<I", off)
    out += struct.pack("<I", len(rows))
    out += struct.pack("<I", table_offset)
    return bytes(out)


def cmd_extract() -> None:
    msgs = list_and_extract_msgs(DATA_SLF)
    existing = {}
    if JSON_PATH.exists():
        prev = json.loads(JSON_PATH.read_text(encoding="utf-8"))
        for item in prev.get("entries", []):
            if item.get("zh"):
                existing[(item["file"], item["id"])] = item["zh"]

    all_entries = []
    total_chars = 0
    file_stats = []
    for name, raw in msgs.items():
        rel = name.replace("/", "\\")
        _, obf, rows, _ = parse_string_db(raw)
        non_empty = 0
        for r in rows:
            if r["en"]:
                non_empty += 1
                total_chars += len(r["en"])
                all_entries.append(
                    {
                        "key": f"{rel}:{r['id']}",
                        "file": rel,
                        "id": r["id"],
                        "en": r["en"],
                        "zh": existing.get((rel, r["id"]), ""),
                    }
                )
        file_stats.append((rel, len(rows), non_empty, obf))

    JSON_PATH.parent.mkdir(parents=True, exist_ok=True)
    JSON_PATH.write_text(
        json.dumps(
            {
                "file_count": len(msgs),
                "total_strings": len(all_entries),
                "total_en_chars": total_chars,
                "entries": all_entries,
            },
            ensure_ascii=False,
            indent=2,
        ),
        encoding="utf-8",
    )
    print(f"Extracted {len(msgs)} .MSG files, {len(all_entries)} non-empty strings, {total_chars} EN chars -> {JSON_PATH}")
    for fname, tot, ne, obf in file_stats[:15]:
        print(f"  {fname:28s}: {ne:4d}/{tot:4d} (obf={obf})")
    if len(file_stats) > 15:
        print(f"  ... and {len(file_stats) - 15} more .MSG files")


def cmd_pack() -> None:
    msgs = list_and_extract_msgs(DATA_SLF)
    doc = json.loads(JSON_PATH.read_text(encoding="utf-8"))
    zh_map = {(e["file"], e["id"]): e.get("zh", "").strip() for e in doc["entries"]}

    total_tr = 0
    files_written = 0
    for name, raw in msgs.items():
        rel = name.replace("/", "\\")
        header, obf, rows, tail4 = parse_string_db(raw)
        file_tr = 0
        for r in rows:
            zh = zh_map.get((rel, r["id"]), "")
            if zh:
                if FMT_RE.findall(r["en"]) != FMT_RE.findall(zh):
                    raise ValueError(f"{rel}:{r['id']} format mismatch: {FMT_RE.findall(r['en'])} vs {FMT_RE.findall(zh)}")
                r["zh"] = zh
                file_tr += 1
        if file_tr > 0:
            out_path = OUT_DATA_DIR / Path(*rel.split("\\"))
            out_path.parent.mkdir(parents=True, exist_ok=True)
            out_path.write_bytes(build_string_db(header, obf, rows, tail4))
            files_written += 1
            total_tr += file_tr
    print(f"Packed {files_written} .MSG files ({total_tr} strings translated) -> {OUT_DATA_DIR}")


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("cmd", choices=["extract", "pack"])
    args = ap.parse_args()
    if args.cmd == "extract":
        cmd_extract()
    else:
        cmd_pack()
