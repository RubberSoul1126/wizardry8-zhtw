"""Fix false-positive CreateThread(DialogLanguageBox2) error popup in Fan-Patch 1.28 build 6735 Wiz8.dll.

Root cause:
  At RVA 0xE243 (raw 0xD443) and RVA 0xE49F (raw 0xD69F), Wiz8.dll calls CreateThread()
  and immediately calls GetLastError() without checking whether CreateThread() returned NULL.
  On Windows 11 (e.g. build 26300), CreateThread() succeeds with a valid handle while leaving
  stale LastError=2 (ERROR_FILE_NOT_FOUND), triggering a false garbled Russian error popup.

Fix:
  Check `test eax, eax; jnz ok_path` on the returned hThread BEFORE calling the GetLastError helper.
  Same 9-byte footprint, zero relocations affected.
"""
from pathlib import Path
import os
import shutil
import struct
import sys

PATCHES = [
    # (name, raw_offset, expected_bytes, patched_bytes)
    (
        "site1_rva_0xe243",
        0xD443,
        bytes.fromhex("e8aefb010085c0740c"),
        bytes.fromhex("85c07511e8aafb0100"),
    ),
    (
        "site2_rva_0xe49f",
        0xD69F,
        bytes.fromhex("e852f9010085c0740c"),
        bytes.fromhex("85c07511e84ef90100"),
    ),
]


def patch_wiz8_dll(dll_path: Path) -> None:
    data = bytearray(dll_path.read_bytes())

    already_patched = all(
        data[off : off + len(new)] == new for _, off, _, new in PATCHES
    )
    if already_patched:
        print(f"Already patched: {dll_path}")
        return

    for name, off, old, _ in PATCHES:
        actual = bytes(data[off : off + len(old)])
        if actual != old:
            raise RuntimeError(
                f"{name} mismatch at 0x{off:x}: expected {old.hex()}, got {actual.hex()}"
            )

    backup = dll_path.with_suffix(".dll.orig")
    if not backup.exists():
        shutil.copy2(dll_path, backup)
        print(f"Backup saved to: {backup}")

    for name, off, _, new in PATCHES:
        data[off : off + len(new)] = new
        print(f"Patched {name} at 0x{off:x}")

    dll_path.write_bytes(data)
    print(f"Successfully patched: {dll_path}")


if __name__ == "__main__":
    root = Path(__file__).resolve().parent.parent
    default_game = Path(os.environ.get("WIZ8_GAME_DIR", str(root / "game" / "Wizardry8")))
    target = Path(sys.argv[1]) if len(sys.argv) > 1 else (default_game / "Wiz8.dll")
    patch_wiz8_dll(target)
