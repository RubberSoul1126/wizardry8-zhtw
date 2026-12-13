"""Extract and repack Wizardry 8 STRINGS\\STRINGDATA.DAT to/from JSON.

Usage:
  python tools/stringdata_tool.py extract
  python tools/stringdata_tool.py pack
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
JSON_PATH = ROOT / "translations" / "stringdata.json"
OUT_DAT = GAME_DIR / "Data" / "STRINGS" / "STRINGDATA.DAT"

FMT_RE = re.compile(r"%(?:[-+0#]?\d*(?:\.\d+)?(?:[hlL]?[diuoxXeEfFgGcCsSp%]))")


def extract_from_slf(slf_path: Path, entry_name: str) -> bytes:
    with slf_path.open("rb") as f:
        hdr = f.read(532)
        num_entries = struct.unpack_from("<i", hdr, 512)[0]
        f.seek(-num_entries * 280, os.SEEK_END)
        for _ in range(num_entries):
            e = f.read(280)
            name = e[0:256].split(b"\x00")[0].decode("latin1", errors="ignore")
            offset, length, state = struct.unpack_from("<IIB", e, 256)
            if state == 0 and name.upper() == entry_name.upper():
                f.seek(offset)
                return f.read(length)
    raise FileNotFoundError(f"{entry_name} not found in {slf_path}")


def decode_entry(raw: bytes) -> str:
    n = len(raw) // 2
    vals = struct.unpack(f"<{n}H", raw)
    return "".join(chr((~c + 0x9697) & 0xFFFF) for c in vals)


def encode_entry(text: str, trailing_nulls: int = 1) -> bytes:
    payload = text + ("\x00" * max(1, trailing_nulls))
    vals = [(~(ord(ch) - 0x9697)) & 0xFFFF for ch in payload]
    return struct.pack(f"<{len(vals)}H", *vals)


def cmd_extract() -> None:
    raw = extract_from_slf(DATA_SLF, "STRINGS\\STRINGDATA.DAT")
    count = struct.unpack_from("<I", raw, 0)[0]
    pos = 4

    existing = {}
    if JSON_PATH.exists():
        prev = json.loads(JSON_PATH.read_text(encoding="utf-8"))
        for item in prev.get("entries", []):
            if item.get("zh"):
                existing[item["id"]] = item["zh"]

    entries = []
    non_empty = 0
    for idx in range(count):
        blen = struct.unpack_from("<I", raw, pos)[0]
        pos += 4
        entry_raw = raw[pos : pos + blen]
        pos += blen
        dec = decode_entry(entry_raw)
        stripped = dec.rstrip("\x00")
        trailing_nulls = len(dec) - len(stripped)
        if stripped:
            non_empty += 1
        entries.append(
            {
                "id": idx,
                "en": stripped,
                "zh": existing.get(idx, ""),
                "nulls": trailing_nulls,
            }
        )

    JSON_PATH.parent.mkdir(parents=True, exist_ok=True)
    JSON_PATH.write_text(
        json.dumps(
            {
                "source": "DATA.SLF::STRINGS\\STRINGDATA.DAT",
                "count": count,
                "non_empty": non_empty,
                "entries": entries,
            },
            ensure_ascii=False,
            indent=2,
        ),
        encoding="utf-8",
    )
    print(f"Extracted {count} entries ({non_empty} non-empty) -> {JSON_PATH}")


def cmd_pack() -> None:
    doc = json.loads(JSON_PATH.read_text(encoding="utf-8"))
    entries = doc["entries"]
    out = bytearray(struct.pack("<I", len(entries)))
    translated = 0
    warnings = 0

    for item in entries:
        en = item["en"]
        zh = item.get("zh", "")
        nulls = item.get("nulls", 1)

        if zh:
            # Guard printf format specifiers so we never crash vswprintf!
            en_fmts = FMT_RE.findall(en)
            zh_fmts = FMT_RE.findall(zh)
            if en_fmts != zh_fmts:
                print(
                    f"WARNING id={item['id']}: format mismatch en={en_fmts} vs zh={zh_fmts}; keeping English"
                )
                warnings += 1
                text = en
            else:
                text = zh
                translated += 1
        else:
            text = en

        encoded = encode_entry(text, nulls)
        out += struct.pack("<I", len(encoded))
        out += encoded

    OUT_DAT.parent.mkdir(parents=True, exist_ok=True)
    OUT_DAT.write_bytes(out)
    print(
        f"Packed {len(entries)} entries ({translated} translated, {warnings} warnings) -> {OUT_DAT}"
    )


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("cmd", choices=["extract", "pack"])
    args = ap.parse_args()
    if args.cmd == "extract":
        cmd_extract()
    else:
        cmd_pack()
