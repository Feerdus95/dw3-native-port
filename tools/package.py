"""Packs the port for players into native/dist/dw2003-native/ and a zip next to
it: the exe and its .fill, SDL3.dll, the README, credits and license, an
example native.ini, the technique visuals map, the menu's button icons. The exes are made a release's
(tools/pe_release.py: no debug info, a true checksum). Nothing from the game: it refuses to finish if anything of
the disc or a save got in, or if the exe has any of the game's bytes
(asset_scan.py). Run from anywhere: python native/tools/package.py
(--x64: build-x64/'s exe, launcher and SDL3.dll into dist/dw2003-native-x64 and its zip;
the vendors' DLLs the launcher downloads next to them are never taken). The UI Studio (dw3uiedit.exe,
tools/build_uiedit.py) is not in the zip: --studio [--x64] makes its own, dist/dw2003-studio[-x64].zip.
--version vX.Y.Z puts it in the zip's name (tools/release.py)."""
import shutil
import subprocess
import sys
from pathlib import Path

import pe_release

NATIVE = Path(__file__).resolve().parents[1]
DIST = NATIVE / "dist"
X64 = "--x64" in sys.argv
SUFFIX = "-" + sys.argv[sys.argv.index("--version") + 1] if "--version" in sys.argv else ""  # of the zip's name
BUILD = NATIVE / ("build-x64" if X64 else "build")
OUT = DIST / ("dw2003-native-x64" if X64 else "dw2003-native")
FILES = {
    "dw2003.exe": BUILD / "dw2003.exe",
    "SDL3.dll": BUILD / "SDL3.dll",
    "dw2003.fill": BUILD / "dw2003.fill",
    "dw3launcher.exe": BUILD / "dw3launcher.exe",
    "licenses/PixelDigivolve-License.txt": NATIVE / "launcher/PixelDigivolve-License.txt",
    "licenses/dmw3-randomizer-License.md": NATIVE / "platform/dmw3-randomizer-LICENSE.md",
    "README.md": NATIVE / "README.md",
    "CREDITS.md": NATIVE / "CREDITS.md",
    "CHANGELOG.md": NATIVE / "CHANGELOG.md",
    "native.ini.example": NATIVE / "native.ini.example",
    "technique_visuals.ini": NATIVE / "config/technique_visuals.ini",
    "LICENSE": NATIVE / "LICENSE",
}
# the converter the launcher runs for the mods made from the player's other discs
FILES.update({f"converter/{p.name}": p for p in sorted((NATIVE / "tools/dcbmods").glob("*.py"))})
# what the disc or a player brings, never ours to ship
FORBIDDEN_SUFFIXES = {".bin", ".str", ".cue", ".iso", ".mcd", ".36", ".state"}
FORBIDDEN_DIRS = {"data", "saves"}
# the one thing of data/ that is ours: the species mod (tools/ui_digimon.py), shipped from assets/mods/species
SHIPPED_MODS = "data/mods/species/"
# NVIDIA's, AMD's and Microsoft's DLLs: the launcher downloads them, their licences are not ours to ship under
VENDOR_DLLS = ("sl.", "nvngx", "amd_fidelityfx", "dstorage")


def check(root):
    """Paths in root that come from the game, a player or a vendor"""
    bad = []
    for p in root.rglob("*"):
        rel = p.relative_to(root)
        if p.is_dir() or (rel.as_posix().startswith(SHIPPED_MODS) and p.name == "species.json"):
            continue  # a folder is judged by what is in it
        if (rel.parts[0] in FORBIDDEN_DIRS or p.suffix.lower() in FORBIDDEN_SUFFIXES or
                (p.suffix.lower() == ".dll" and p.name.lower().startswith(VENDOR_DLLS))):
            bad.append(rel.as_posix())
    return bad


def studio():
    """The UI Studio on its own: dw3uiedit.exe for the zip of the same bits, to unzip next to the launcher (it uses that
    zip's SDL3.dll and ui/). No asset scan: it links the port's interface runtime and no decomp, and the 7 runs the scan
    finds in it are stb_image's zlib tables (constants that match the disc by chance)"""
    exe = NATIVE / ("build-uiedit-x64" if X64 else "build-uiedit") / "dw3uiedit.exe"
    if not exe.exists():
        sys.exit("missing: dw3uiedit.exe (python tools/build_uiedit.py" + (" --x64" if X64 else "") + ")")
    out = DIST / ("dw2003-studio-x64" if X64 else "dw2003-studio")
    if out.exists():
        shutil.rmtree(out)
    (out / "licenses").mkdir(parents=True)
    shutil.copy2(exe, out / "dw3uiedit.exe")
    pe_release.finish(out / "dw3uiedit.exe")
    shutil.copyfile(NATIVE / "uiedit/vendor/imgui/LICENSE.txt", out / "licenses/ImGui-License.txt")
    shutil.copyfile(NATIVE / "LICENSE", out / "LICENSE")
    (out / "README.txt").write_text(f"UI Studio for the Digimon World 2003 native port ({'64' if X64 else '32'}-bit).\n"
                                    "Unzip it next to dw3launcher.exe, from the zip of the same bits (it uses that zip's SDL3.dll and its ui/ folder).\n"
                                    "The launcher's UI Studio button, or ui_live in native.ini, opens it. Credits: CREDITS.md.\n", encoding="utf-8")
    print(f"OK {out} and {shutil.make_archive(str(out) + SUFFIX, 'zip', out)}")


def main():
    if "--studio" in sys.argv:
        return studio()
    missing = [name for name, src in FILES.items() if not src.exists()]
    if missing:
        sys.exit(f"missing: {', '.join(missing)} (build first)")
    for exe in "dw2003.exe", "dw3launcher.exe":
        if subprocess.run([sys.executable, NATIVE / "tools/asset_scan.py", FILES[exe]]).returncode != 0:
            sys.exit(f"refused: {exe} has the game's bytes")
    if OUT.exists():
        shutil.rmtree(OUT)
    for name, src in FILES.items():
        dst = OUT / name
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dst)
    for exe in "dw2003.exe", "dw3launcher.exe":
        pe_release.finish(OUT / exe)  # no debug info, a true checksum (#28)
    shutil.copytree(NATIVE / "assets/prompts", OUT / "prompts")  # the menu's button icons (CC0)
    shutil.copytree(NATIVE / "assets/ui", OUT / "ui", ignore=shutil.ignore_patterns("local"))  # the shipped classic-edit theme
    shutil.copytree(NATIVE / "assets/effects", OUT / "effects")  # the impacts made by recipe
    shutil.copyfile(NATIVE / "assets/stages.ini", OUT / "stages.ini")  # the battle sky and fog's stage profiles
    for src in sorted((NATIVE / "assets/mods/species").glob("*/species.json")):  # the species mod, never a player's data/mods
        dst = OUT / SHIPPED_MODS / src.parent.name / "species.json"
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(src, dst)
    bad = check(OUT)
    if bad:
        shutil.rmtree(OUT)
        sys.exit(f"refused, game or player files: {bad}")
    zip_path = shutil.make_archive(str(OUT) + SUFFIX, "zip", OUT)
    print(f"OK {OUT} and {zip_path}")


if __name__ == "__main__":
    if "--selftest" in sys.argv:
        import tempfile
        t = Path(tempfile.mkdtemp())
        (t / "data").mkdir()
        (t / "data/SLES_039.36").write_bytes(b"x")
        (t / "dw2003.exe").write_bytes(b"x")
        (t / "SDL3.dll").write_bytes(b"x")
        (t / "sl.interposer.dll").write_bytes(b"x")
        (t / "data/mods/species/00-base").mkdir(parents=True)
        (t / "data/mods/species/00-base/species.json").write_text("{}")
        (t / "data/mods/species/00-base/7120.bin").write_bytes(b"x")
        (t / "data/mods/digimon/x").mkdir(parents=True)
        (t / "data/mods/digimon/x/digimon.json").write_text("{}")
        assert sorted(check(t)) == ["data/SLES_039.36", "data/mods/digimon/x/digimon.json", "data/mods/species/00-base/7120.bin", "sl.interposer.dll"], check(t)
        print("selftest OK")
    else:
        main()
