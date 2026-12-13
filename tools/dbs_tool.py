"""Extract and repack Wizardry 8 .DBS databases to/from JSON.

Supported databases (all extracted cleanly from Data\\DATA.SLF without touching DATA.SLF,
and packed as loose override files under Data\\Databases\\):
  - ITEMS.DBS        (819 records, stride 269, display_name[30] UTF-16LE @ +0x000)
  - ITEMDESC.DBS     (GetStringFromStringDatabase UTF-16LE, obf=0)
  - SPELLTABLES.DBS  (150 records, hdr 8, stride 704, display_name[64] UTF-16LE @ +0x19C)
  - SPELLDESC.DBS    (GetStringFromStringDatabase UTF-16LE, obf=0)
  - FACT.DBS         (807 records, stride 472, alt_desc[100] @ +0x038, desc[108] @ +0x100)
  - MONSTERS.DBS     (595 records, stride 663, name0..3[24] @ +0x000/+0x030/+0x060/+0x090)

Usage:
  python tools/dbs_tool.py extract
  python tools/dbs_tool.py pack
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
OUT_DBS_DIR = GAME_DIR / "Data" / "DATABASES"
TRANS_DIR = ROOT / "translations" / "dbs"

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


def read_wstr(buf: bytes, off: int, max_wchars: int) -> str:
    raw = buf[off : off + max_wchars * 2]
    return raw.decode("utf-16le", errors="replace").split("\x00")[0]


def write_wstr(buf: bytearray, off: int, max_wchars: int, text: str, label: str) -> None:
    # Reserve 1 wchar for NUL terminator
    if len(text) >= max_wchars:
        raise ValueError(
            f"{label}: string too long ({len(text)} >= max {max_wchars - 1}): {text!r}"
        )
    encoded = text.encode("utf-16le")
    padded = encoded + b"\x00" * (max_wchars * 2 - len(encoded))
    buf[off : off + max_wchars * 2] = padded


# ---------------------------------------------------------------------------
# StringDatabase format (.MSG / ITEMDESC.DBS / SPELLDESC.DBS)
# ---------------------------------------------------------------------------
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
                "zh": "",
            }
        )
    return header, obf, rows, tail4


def build_string_db(header: bytes, obf: int, rows: list[dict], tail4: bytes) -> bytes:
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
            raise ValueError(f"StringDB id={r['id']} exceeds 2000 wchar limit ({len(payload)})")
        if obf:
            vals = [(~(ord(ch) - 0x9697)) & 0xFFFF for ch in payload]
        else:
            vals = [ord(ch) for ch in payload]
        out += struct.pack("<III", r["m0"], r["m1"], len(vals))
        out += struct.pack(f"<{len(vals)}H", *vals)
    for off in offsets:
        out += struct.pack("<I", off)
    out += struct.pack("<I", len(rows))
    out += tail4
    return bytes(out)


def load_existing_zh(json_path: Path) -> dict:
    if not json_path.exists():
        return {}
    prev = json.loads(json_path.read_text(encoding="utf-8"))
    out = {}
    for e in prev.get("entries", []):
        out[e["id"]] = e
    return out


# ---------------------------------------------------------------------------
# Extract
# ---------------------------------------------------------------------------
def cmd_extract() -> None:
    TRANS_DIR.mkdir(parents=True, exist_ok=True)

    # 1. ITEMS.DBS
    raw = extract_from_slf(DATA_SLF, "DATABASES\\ITEMS.DBS")
    cnt = struct.unpack_from("<I", raw, 0)[0]
    assert len(raw) == 4 + cnt * 269
    prev = load_existing_zh(TRANS_DIR / "items.json")
    entries = []
    for i in range(cnt):
        name = read_wstr(raw, 4 + i * 269, 30)
        if name:
            entries.append(
                {"id": i, "max_len": 29, "en": name, "zh": prev.get(i, {}).get("zh", "")}
            )
    (TRANS_DIR / "items.json").write_text(
        json.dumps({"file": "ITEMS.DBS", "count": cnt, "entries": entries}, ensure_ascii=False, indent=2),
        encoding="utf-8",
    )
    print(f"ITEMS.DBS: {len(entries)} non-empty / {cnt} records")

    # 2. ITEMDESC.DBS
    raw = extract_from_slf(DATA_SLF, "DATABASES\\ITEMDESC.DBS")
    _, obf, rows, _ = parse_string_db(raw)
    prev = load_existing_zh(TRANS_DIR / "itemdesc.json")
    entries = []
    for r in rows:
        if r["en"]:
            entries.append(
                {"id": r["id"], "en": r["en"], "zh": prev.get(r["id"], {}).get("zh", "")}
            )
    (TRANS_DIR / "itemdesc.json").write_text(
        json.dumps({"file": "ITEMDESC.DBS", "count": len(rows), "entries": entries}, ensure_ascii=False, indent=2),
        encoding="utf-8",
    )
    print(f"ITEMDESC.DBS: {len(entries)} non-empty / {len(rows)} slots")

    # 3. SPELLTABLES.DBS
    raw = extract_from_slf(DATA_SLF, "DATABASES\\SPELLTABLES.DBS")
    cnt, ver = struct.unpack_from("<II", raw, 0)
    assert len(raw) == 8 + cnt * 704
    prev = load_existing_zh(TRANS_DIR / "spells.json")
    entries = []
    for i in range(cnt):
        base = 8 + i * 704
        disp = read_wstr(raw, base + 0x19C, 64)
        if disp:
            entries.append(
                {"id": i, "max_len": 63, "en": disp, "zh": prev.get(i, {}).get("zh", "")}
            )
    (TRANS_DIR / "spells.json").write_text(
        json.dumps({"file": "SPELLTABLES.DBS", "count": cnt, "entries": entries}, ensure_ascii=False, indent=2),
        encoding="utf-8",
    )
    print(f"SPELLTABLES.DBS: {len(entries)} non-empty / {cnt} records")

    # 4. SPELLDESC.DBS
    raw = extract_from_slf(DATA_SLF, "DATABASES\\SPELLDESC.DBS")
    _, obf, rows, _ = parse_string_db(raw)
    prev = load_existing_zh(TRANS_DIR / "spelldesc.json")
    entries = []
    for r in rows:
        if r["en"]:
            entries.append(
                {"id": r["id"], "en": r["en"], "zh": prev.get(r["id"], {}).get("zh", "")}
            )
    (TRANS_DIR / "spelldesc.json").write_text(
        json.dumps({"file": "SPELLDESC.DBS", "count": len(rows), "entries": entries}, ensure_ascii=False, indent=2),
        encoding="utf-8",
    )
    print(f"SPELLDESC.DBS: {len(entries)} non-empty / {len(rows)} slots")

    # 5. FACT.DBS (Journal entries)
    raw = extract_from_slf(DATA_SLF, "DATABASES\\FACT.DBS")
    cnt = struct.unpack_from("<I", raw, 0)[0]
    assert len(raw) == 4 + cnt * 0x1D8
    prev = load_existing_zh(TRANS_DIR / "fact.json")
    entries = []
    for i in range(cnt):
        base = 4 + i * 0x1D8
        sym = raw[base + 4 : base + 4 + 0x32].split(b"\x00")[0].decode("latin1", errors="ignore")
        alt = read_wstr(raw, base + 0x38, 0x64)
        desc = read_wstr(raw, base + 0x100, 0x6C)
        if alt or desc:
            p_item = prev.get(i, {})
            entries.append(
                {
                    "id": i,
                    "sym": sym,
                    "alt_en": alt,
                    "alt_zh": p_item.get("alt_zh", ""),
                    "alt_max": 99,
                    "desc_en": desc,
                    "desc_zh": p_item.get("desc_zh", ""),
                    "desc_max": 107,
                }
            )
    (TRANS_DIR / "fact.json").write_text(
        json.dumps({"file": "FACT.DBS", "count": cnt, "entries": entries}, ensure_ascii=False, indent=2),
        encoding="utf-8",
    )
    print(f"FACT.DBS: {len(entries)} records with journal text / {cnt} total")

    # 6. MONSTERS.DBS
    raw = extract_from_slf(DATA_SLF, "DATABASES\\MONSTERS.DBS")
    cnt = struct.unpack_from("<I", raw, 0)[0]
    assert len(raw) == 4 + cnt * 0x297
    prev = load_existing_zh(TRANS_DIR / "monsters.json")
    entries = []
    for i in range(cnt):
        base = 4 + i * 0x297
        # Strip editor-only '#...' suffix (same as StripMonsterNameSuffix at load time)
        names = [read_wstr(raw, base + k * 48, 24).split("#")[0].strip() for k in range(4)]
        if any(names):
            p_item = prev.get(i, {})
            entries.append(
                {
                    "id": i,
                    "max_len": 23,
                    "en": names,
                    "zh": p_item.get("zh", ["", "", "", ""]),
                }
            )
    (TRANS_DIR / "monsters.json").write_text(
        json.dumps({"file": "MONSTERS.DBS", "count": cnt, "entries": entries}, ensure_ascii=False, indent=2),
        encoding="utf-8",
    )
    print(f"MONSTERS.DBS: {len(entries)} non-empty / {cnt} records")


# ---------------------------------------------------------------------------
# Pack
# ---------------------------------------------------------------------------
def cmd_pack() -> None:
    OUT_DBS_DIR.mkdir(parents=True, exist_ok=True)

    # 1. ITEMS.DBS
    raw = bytearray(extract_from_slf(DATA_SLF, "DATABASES\\ITEMS.DBS"))
    doc = json.loads((TRANS_DIR / "items.json").read_text(encoding="utf-8"))
    n_tr = 0
    for e in doc["entries"]:
        zh = e.get("zh", "").strip()
        if zh:
            write_wstr(raw, 4 + e["id"] * 269, 30, zh, f"ITEMS[{e['id']}]")
            n_tr += 1
    (OUT_DBS_DIR / "ITEMS.DBS").write_bytes(raw)
    print(f"Packed ITEMS.DBS ({n_tr} translated)")

    # 2. ITEMDESC.DBS
    raw = extract_from_slf(DATA_SLF, "DATABASES\\ITEMDESC.DBS")
    header, obf, rows, tail4 = parse_string_db(raw)
    doc = json.loads((TRANS_DIR / "itemdesc.json").read_text(encoding="utf-8"))
    zh_map = {e["id"]: e.get("zh", "").strip() for e in doc["entries"]}
    n_tr = 0
    for r in rows:
        zh = zh_map.get(r["id"], "")
        if zh:
            if FMT_RE.findall(r["en"]) != FMT_RE.findall(zh):
                raise ValueError(f"ITEMDESC[{r['id']}] format mismatch")
            r["zh"] = zh
            n_tr += 1
    (OUT_DBS_DIR / "ITEMDESC.DBS").write_bytes(build_string_db(header, obf, rows, tail4))
    print(f"Packed ITEMDESC.DBS ({n_tr} translated)")

    # 3. SPELLTABLES.DBS
    raw = bytearray(extract_from_slf(DATA_SLF, "DATABASES\\SPELLTABLES.DBS"))
    doc = json.loads((TRANS_DIR / "spells.json").read_text(encoding="utf-8"))
    n_tr = 0
    for e in doc["entries"]:
        zh = e.get("zh", "").strip()
        if zh:
            write_wstr(raw, 8 + e["id"] * 704 + 0x19C, 64, zh, f"SPELLTABLES[{e['id']}]")
            n_tr += 1
    (OUT_DBS_DIR / "SPELLTABLES.DBS").write_bytes(raw)
    print(f"Packed SPELLTABLES.DBS ({n_tr} translated)")

    # 4. SPELLDESC.DBS
    raw = extract_from_slf(DATA_SLF, "DATABASES\\SPELLDESC.DBS")
    header, obf, rows, tail4 = parse_string_db(raw)
    doc = json.loads((TRANS_DIR / "spelldesc.json").read_text(encoding="utf-8"))
    zh_map = {e["id"]: e.get("zh", "").strip() for e in doc["entries"]}
    n_tr = 0
    for r in rows:
        zh = zh_map.get(r["id"], "")
        if zh:
            if FMT_RE.findall(r["en"]) != FMT_RE.findall(zh):
                raise ValueError(f"SPELLDESC[{r['id']}] format mismatch")
            r["zh"] = zh
            n_tr += 1
    (OUT_DBS_DIR / "SPELLDESC.DBS").write_bytes(build_string_db(header, obf, rows, tail4))
    print(f"Packed SPELLDESC.DBS ({n_tr} translated)")

    # 5. FACT.DBS
    raw = bytearray(extract_from_slf(DATA_SLF, "DATABASES\\FACT.DBS"))
    doc = json.loads((TRANS_DIR / "fact.json").read_text(encoding="utf-8"))
    n_tr = 0
    for e in doc["entries"]:
        base = 4 + e["id"] * 0x1D8
        alt_zh = e.get("alt_zh", "").strip()
        desc_zh = e.get("desc_zh", "").strip()
        if alt_zh:
            write_wstr(raw, base + 0x38, 0x64, alt_zh, f"FACT[{e['id']}].alt")
            n_tr += 1
        if desc_zh:
            write_wstr(raw, base + 0x100, 0x6C, desc_zh, f"FACT[{e['id']}].desc")
            n_tr += 1
    (OUT_DBS_DIR / "FACT.DBS").write_bytes(raw)
    print(f"Packed FACT.DBS ({n_tr} journal fields translated)")

    # 6. MONSTERS.DBS
    raw = bytearray(extract_from_slf(DATA_SLF, "DATABASES\\MONSTERS.DBS"))
    doc = json.loads((TRANS_DIR / "monsters.json").read_text(encoding="utf-8"))
    n_tr = 0
    for e in doc["entries"]:
        base = 4 + e["id"] * 0x297
        zhs = e.get("zh", ["", "", "", ""])
        any_tr = False
        for k in range(4):
            z = (zhs[k] if k < len(zhs) else "").strip()
            if z:
                write_wstr(raw, base + k * 48, 24, z, f"MONSTERS[{e['id']}].name{k}")
                any_tr = True
        if any_tr:
            n_tr += 1
    (OUT_DBS_DIR / "MONSTERS.DBS").write_bytes(raw)
    print(f"Packed MONSTERS.DBS ({n_tr} monster records translated)")


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("cmd", choices=["extract", "pack"])
    args = ap.parse_args()
    if args.cmd == "extract":
        cmd_extract()
    else:
        cmd_pack()
