"""Build a standalone player-ready one-click release ZIP for GitHub Releases.

Generates:
  dist/Wizardry8-zhtw-v<VERSION>.zip

Contains:
  Wizardry8-zhtw-v<VERSION>/
    install_zhtw.bat
    uninstall_zhtw.bat
    使用說明.txt
    scripts/
      install_zhtw.ps1
      uninstall_zhtw.ps1
    files/
      cfagent1.28.dll
      wiz8_zh_tw.ini
      Data/
        STRINGS/     (STRINGDATA.DAT, keywords_zh_tw.txt)
        DATABASES/   (6 *.DBS)
        MESSAGES/    (15 *.MSG)
        QUOTES/      (36 *.MSG)
        NPC SCRIPTS/ (165 *.NSF)

Usage:
  python tools/make_release_zip.py --version 1.0
  python tools/make_release_zip.py --version 1.0 --game-dir "D:\\Games\\Wizardry8"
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
    """Return the exact list of relative paths under Data/ produced by our tools."""
    rels: list[Path] = [
        Path("STRINGS") / "STRINGDATA.DAT",
        Path("STRINGS") / "keywords_zh_tw.txt",
    ]
    for name in EXPECTED_DBS:
        rels.append(Path("DATABASES") / name)

    msg_data = json.loads((ROOT / "translations" / "messages.json").read_text(encoding="utf-8"))
    msg_files = sorted({e["file"] for e in msg_data["entries"]})
    for rel_key in msg_files:
        rels.append(Path(*rel_key.replace("\\", "/").split("/")))

    nsf_data = json.loads((ROOT / "translations" / "npc_scripts.json").read_text(encoding="utf-8"))
    nsf_files = sorted({e["file"] for e in nsf_data["entries"]})
    for fname in nsf_files:
        rels.append(Path("NPC SCRIPTS") / fname)

    return rels


def main() -> None:
    parser = argparse.ArgumentParser(description="Package Wizardry 8 Traditional Chinese release ZIP.")
    parser.add_argument("--version", default="1.0", help="Release version string (default: 1.0)")
    parser.add_argument(
        "--game-dir",
        type=Path,
        default=Path(os.environ.get("WIZ8_GAME_DIR", str(ROOT / "game" / "Wizardry8"))),
        help="Wizardry 8 Fan-Patch 1.28 game directory containing DATA.SLF and ENG.SLF",
    )
    parser.add_argument("--skip-build", action="store_true", help="Reuse existing build/cfagent1.28.dll")
    parser.add_argument("--skip-pack", action="store_true", help="Reuse already-packed loose Data files")
    args = parser.parse_args()

    game_dir = args.game_dir.resolve()
    data_dir = game_dir / "Data"
    if not (data_dir / "DATA.SLF").exists():
        raise SystemExit(f"DATA.SLF not found at: {data_dir / 'DATA.SLF'}")

    env = os.environ.copy()
    env["WIZ8_GAME_DIR"] = str(game_dir)

    dll_path = ROOT / "build" / "cfagent1.28.dll"
    if not args.skip_build or not dll_path.exists():
        run_step(["cmd", "/c", str(ROOT / "src" / "build.bat")], env, "Compiling cfagent1.28.dll")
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
    pkg_name = f"Wizardry8-zhtw-v{args.version}"
    zip_path = dist_dir / f"{pkg_name}.zip"

    installer_dir = ROOT / "installer"
    installer_files = [
        ("install_zhtw.bat", installer_dir / "install_zhtw.bat"),
        ("uninstall_zhtw.bat", installer_dir / "uninstall_zhtw.bat"),
        ("使用說明.txt", installer_dir / "使用說明.txt"),
        ("scripts/install_zhtw.ps1", installer_dir / "scripts" / "install_zhtw.ps1"),
        ("scripts/uninstall_zhtw.ps1", installer_dir / "scripts" / "uninstall_zhtw.ps1"),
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

        zf.write(dll_path, f"{pkg_name}/files/cfagent1.28.dll")
        zf.write(ini_path, f"{pkg_name}/files/wiz8_zh_tw.ini")
        file_count += 2

        for rel in expected_data:
            src = data_dir / rel
            arc = f"{pkg_name}/files/Data/{rel.as_posix()}"
            zf.write(src, arc)
            file_count += 1

    size_mb = zip_path.stat().st_size / (1024 * 1024)
    print(f"\nRelease ZIP created successfully!")
    print(f"  Path : {zip_path}")
    print(f"  Files: {file_count} ({len(expected_data)} Data files + DLL + INI + installer scripts)")
    print(f"  Size : {size_mb:.2f} MB")


if __name__ == "__main__":
    main()
