"""Build a standalone player-ready release ZIP for the Widescreen Edition
(Official Vanilla 1.2.4 + abr17/wiz8-widescreen).

Generates:
  dist/Wizardry8-zhtw-wide-v<VERSION>.zip

Contains:
  Wizardry8-zhtw-wide-v<VERSION>/
    Install_ZhTW.bat
    Uninstall_ZhTW.bat
    Convert_FP128_Saves.bat
    README.txt
    scripts/
      install_zhtw.ps1
      uninstall_zhtw.ps1
      convert_fp128_saves.ps1
    files/
      winmm.dll
      wiz8_zh_tw.ini
      Data/
        STRINGS/     (STRINGDATA.DAT, keywords_zh_tw.txt)
        DATABASES/   (6 *.DBS)
        MESSAGES/    (15 *.MSG)
        QUOTES/      (36 *.MSG)
        NPC SCRIPTS/ (165 *.NSF)

Usage:
  python tools/make_wide_release_zip.py --version 1.0.0
  python tools/make_wide_release_zip.py --version 1.0.0 --skip-pack
"""
import argparse
import json
import os
import subprocess
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

EXPECTED_DBS = [
    "FACT.DBS",
    "ITEMDESC.DBS",
    "ITEMS.DBS",
    "MONSTERS.DBS",
    "SPELLDESC.DBS",
    "SPELLTABLES.DBS",
]


def run_step(cmd: list[str], env: dict[str, str], desc: str) -> None:
    print(f"==> {desc}")
    res = subprocess.run(cmd, cwd=str(ROOT), env=env)
    if res.returncode != 0:
        raise SystemExit(f"Step failed ({res.returncode}): {desc}")


def collect_expected_data_relpaths() -> list[Path]:
    rels: list[Path] = [
        Path("STRINGS") / "STRINGDATA.DAT",
        Path("STRINGS") / "keywords_zh_tw.txt",
    ]
    for name in EXPECTED_DBS:
        rels.append(Path("DATABASES") / name)

    msg_data = json.loads((ROOT / "translations" / "messages.json").read_text(encoding="utf-8"))
    for rel_key in sorted({e["file"] for e in msg_data["entries"]}):
        rels.append(Path(*rel_key.replace("\\", "/").split("/")))

    nsf_data = json.loads((ROOT / "translations" / "npc_scripts.json").read_text(encoding="utf-8"))
    for fname in sorted({e["file"] for e in nsf_data["entries"]}):
        rels.append(Path("NPC SCRIPTS") / fname)

    return rels


def main() -> None:
    parser = argparse.ArgumentParser(description="Package Wizardry 8 Traditional Chinese Widescreen Edition ZIP.")
    parser.add_argument("--version", default="1.0.0", help="Widescreen track version string (default: 1.0.0)")
    parser.add_argument(
        "--game-dir",
        type=Path,
        default=Path(os.environ.get("WIZ8_WIDE_GAME_DIR", str(ROOT / "game" / "Wizardry8_Wide"))),
        help="Wizardry 8 Widescreen game directory containing Data\\DATA.SLF and packed Data files",
    )
    parser.add_argument("--skip-build", action="store_true", help="Reuse existing build/winmm.dll")
    parser.add_argument("--skip-pack", action="store_true", help="Reuse already-packed loose Data files")
    args = parser.parse_args()

    game_dir = args.game_dir.resolve()
    data_dir = game_dir / "Data"
    if not (data_dir / "DATA.SLF").exists():
        raise SystemExit(f"DATA.SLF not found at: {data_dir / 'DATA.SLF'}")

    env = os.environ.copy()
    env["WIZ8_GAME_DIR"] = str(game_dir)

    dll_path = ROOT / "build" / "winmm.dll"
    if not args.skip_build or not dll_path.exists():
        run_step(["cmd", "/c", str(ROOT / "src" / "build_wide.bat")], env, "Compiling build/winmm.dll")
    if not dll_path.exists():
        raise SystemExit(f"Missing compiled DLL: {dll_path}")

    if not args.skip_pack:
        py = sys.executable
        run_step([py, str(ROOT / "tools" / "stringdata_tool.py"), "pack"], env, "Packing STRINGDATA.DAT")
        run_step([py, str(ROOT / "tools" / "dbs_tool.py"), "pack"], env, "Packing DATABASES/*.DBS")
        run_step([py, str(ROOT / "tools" / "msg_tool.py"), "pack"], env, "Packing MESSAGES & QUOTES/*.MSG")
        run_step([py, str(ROOT / "tools" / "nsf_tool.py"), "pack"], env, "Packing NPC SCRIPTS/*.NSF")
        run_step([py, str(ROOT / "tools" / "keywords_tool.py")], env, "Generating keywords_zh_tw.txt")

    expected_data = collect_expected_data_relpaths()
    missing = [str(rel) for rel in expected_data if not (data_dir / rel).exists()]
    if missing:
        raise SystemExit(f"Missing {len(missing)} packed Data file(s), first 5: {missing[:5]}")

    dist_dir = ROOT / "dist"
    dist_dir.mkdir(parents=True, exist_ok=True)
    pkg_name = f"Wizardry8-zhtw-wide-v{args.version}"
    zip_path = dist_dir / f"{pkg_name}.zip"

    inst_dir = ROOT / "installer_wide"
    installer_files = [
        ("Install_ZhTW.bat", inst_dir / "Install_ZhTW.bat"),
        ("Uninstall_ZhTW.bat", inst_dir / "Uninstall_ZhTW.bat"),
        ("Convert_FP128_Saves.bat", inst_dir / "Convert_FP128_Saves.bat"),
        ("README.txt", inst_dir / "README.txt"),
        ("scripts/install_zhtw.ps1", inst_dir / "scripts" / "install_zhtw.ps1"),
        ("scripts/uninstall_zhtw.ps1", inst_dir / "scripts" / "uninstall_zhtw.ps1"),
        ("scripts/convert_fp128_saves.ps1", inst_dir / "scripts" / "convert_fp128_saves.ps1"),
    ]
    for _, src in installer_files:
        if not src.exists():
            raise SystemExit(f"Missing installer asset: {src}")

    ini_path = ROOT / "config" / "wiz8_zh_tw.ini"
    if not ini_path.exists():
        raise SystemExit(f"Missing config template: {ini_path}")

    file_count = 0
    with zipfile.ZipFile(zip_path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for arc_rel, src in installer_files:
            zf.write(src, f"{pkg_name}/{arc_rel}")
            file_count += 1

        zf.write(dll_path, f"{pkg_name}/files/winmm.dll")
        zf.write(ini_path, f"{pkg_name}/files/wiz8_zh_tw.ini")
        file_count += 2

        for rel in expected_data:
            src = data_dir / rel
            arc = f"{pkg_name}/files/Data/{rel.as_posix()}"
            zf.write(src, arc)
            file_count += 1

    size_mb = zip_path.stat().st_size / (1024 * 1024)
    print("\nWidescreen Release ZIP created successfully!")
    print(f"  Path : {zip_path}")
    print(f"  Files: {file_count} ({len(expected_data)} Data files + winmm.dll + INI + installer/converter scripts)")
    print(f"  Size : {size_mb:.2f} MB")


if __name__ == "__main__":
    main()
