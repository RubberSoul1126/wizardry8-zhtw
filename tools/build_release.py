"""Build and install Wizardry 8 (Fan-Patch 1.28 build 6735) Traditional Chinese patch.

Subcommands:
  install  Compile (unless --skip-build) and install the patch directly into a
           Wizardry 8 Fan-Patch 1.28 directory without modifying DATA.SLF or ENG.SLF.
  pack     Repack all loose translation files into the target game directory.

Examples:
  python tools/build_release.py install --game-dir "C:\\GOG Games\\Wizardry 8"
  python tools/build_release.py install --game-dir "C:\\GOG Games\\Wizardry 8" --fix-win11-popup
  python tools/build_release.py pack --game-dir "C:\\GOG Games\\Wizardry 8"
"""
import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def run_step(cmd: list[str], env: dict[str, str], desc: str) -> None:
    print(f"\n==> {desc}")
    res = subprocess.run(cmd, cwd=str(ROOT), env=env)
    if res.returncode != 0:
        raise SystemExit(f"Step failed ({res.returncode}): {desc}")


def build_dll(env: dict[str, str]) -> Path:
    build_bat = ROOT / "src" / "build.bat"
    run_step(["cmd", "/c", str(build_bat)], env, "Compiling cfagent1.28.dll (MSVC x86)")
    dll_path = ROOT / "build" / "cfagent1.28.dll"
    if not dll_path.exists():
        raise SystemExit(f"Expected built DLL not found: {dll_path}")
    return dll_path


def pack_all_translations(game_dir: Path, env: dict[str, str]) -> None:
    py = sys.executable
    steps = [
        ([py, str(ROOT / "tools" / "stringdata_tool.py"), "pack"], "Packing STRINGS\\STRINGDATA.DAT"),
        ([py, str(ROOT / "tools" / "dbs_tool.py"), "pack"], "Packing DATABASES\\*.DBS"),
        ([py, str(ROOT / "tools" / "msg_tool.py"), "pack"], "Packing MESSAGES\\*.MSG"),
        ([py, str(ROOT / "tools" / "nsf_tool.py"), "pack"], "Packing NPC SCRIPTS\\*.NSF (165 files)"),
        ([py, str(ROOT / "tools" / "keywords_tool.py")], "Generating STRINGS\\keywords_zh_tw.txt"),
    ]
    for cmd, desc in steps:
        run_step(cmd, env, desc)


def install_patch(game_dir: Path, skip_build: bool, fix_win11_popup: bool, overwrite_ini: bool) -> None:
    data_slf = game_dir / "Data" / "DATA.SLF"
    if not data_slf.exists():
        raise SystemExit(f"DATA.SLF not found under game directory: {data_slf}")

    env = os.environ.copy()
    env["WIZ8_GAME_DIR"] = str(game_dir)

    dll_src = ROOT / "build" / "cfagent1.28.dll"
    if not skip_build or not dll_src.exists():
        dll_src = build_dll(env)

    # Chain-load safety: back up original Fan-Patch cfagent1.28.dll -> cfagent1.28_orig.dll once
    target_dll = game_dir / "cfagent1.28.dll"
    orig_backup = game_dir / "cfagent1.28_orig.dll"
    if target_dll.exists() and not orig_backup.exists():
        shutil.copy2(target_dll, orig_backup)
        print(f"Backed up original CFAgent DLL to: {orig_backup}")
    elif not orig_backup.exists():
        print("WARNING: cfagent1.28_orig.dll not found; make sure Fan-Patch 1.28 is installed first.")

    shutil.copy2(dll_src, target_dll)
    print(f"Installed hook DLL: {target_dll}")

    ini_dst = game_dir / "wiz8_zh_tw.ini"
    ini_src = ROOT / "config" / "wiz8_zh_tw.ini"
    if overwrite_ini or not ini_dst.exists():
        shutil.copy2(ini_src, ini_dst)
        print(f"Installed config: {ini_dst}")
    else:
        print(f"Kept existing config: {ini_dst} (use --overwrite-ini to replace)")

    if fix_win11_popup:
        wiz8_dll = game_dir / "Wiz8.dll"
        if wiz8_dll.exists():
            run_step(
                [sys.executable, str(ROOT / "tools" / "fix_wiz8dll_win11_popup.py"), str(wiz8_dll)],
                env,
                "Patching Wiz8.dll for Windows 11 CreateThread false-positive popup",
            )

    pack_all_translations(game_dir, env)
    print("\nAll done! Launch Wiz8_v128.exe to play in Traditional Chinese.")


def main() -> None:
    parser = argparse.ArgumentParser(description="Build & install Wizardry 8 Traditional Chinese patch.")
    sub = parser.add_subparsers(dest="command", required=True)

    default_game = Path(os.environ.get("WIZ8_GAME_DIR", str(ROOT / "game" / "Wizardry8")))

    p_inst = sub.add_parser("install", help="Compile DLL and install full patch into game directory")
    p_inst.add_argument("--game-dir", type=Path, default=default_game, help="Path to Wizardry 8 directory")
    p_inst.add_argument("--skip-build", action="store_true", help="Reuse existing build/cfagent1.28.dll")
    p_inst.add_argument("--fix-win11-popup", action="store_true", help="Also apply Win11 Wiz8.dll startup popup fix")
    p_inst.add_argument("--overwrite-ini", action="store_true", help="Overwrite existing wiz8_zh_tw.ini")

    p_pack = sub.add_parser("pack", help="Pack all loose translation files into game directory")
    p_pack.add_argument("--game-dir", type=Path, default=default_game, help="Path to Wizardry 8 directory")

    args = parser.parse_args()
    game_dir = args.game_dir.resolve()

    if args.command == "install":
        install_patch(game_dir, args.skip_build, args.fix_win11_popup, args.overwrite_ini)
    elif args.command == "pack":
        env = os.environ.copy()
        env["WIZ8_GAME_DIR"] = str(game_dir)
        pack_all_translations(game_dir, env)


if __name__ == "__main__":
    main()
