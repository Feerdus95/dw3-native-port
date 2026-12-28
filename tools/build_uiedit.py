"""Builds the UI Studio (uiedit/) into build-uiedit/ (--x64: build-uiedit-x64/): dw3uiedit.exe + SDL3.dll.
It compiles the game's own UI runtime (platform/ui*.c) unchanged, so a theme draws the same in both.
Run from anywhere: python tools/build_uiedit.py [--x64]"""
import os
import shutil
import subprocess
import sys
from pathlib import Path

NATIVE = Path(__file__).resolve().parents[1]
X64 = "--x64" in sys.argv
ARCH = "x86_64" if X64 else "i686"
OUT = NATIVE / ("build-uiedit-x64" if X64 else "build-uiedit")
OBJ = OUT / "obj"
SDL = NATIVE / f"third_party/SDL3-3.4.16/{ARCH}-w64-mingw32"
IMGUI = NATIVE / "uiedit/vendor/imgui"
RUNTIME = ["ui_disc", "ui_cards_data", "ui_cards_deck_disc", "ui_cards_shop_disc", "ui_cards_duel_disc", "card_back", "ui_status", "ui_doc", "ui_doc_node", "ui_doc_props", "ui_doc_state", "ui_doc_tex", "ui_doc_value", "ui_expr", "ui_geom", "ui_text", "ui_frame", "ui_frame_anim", "ui_frame_bar", "ui_frame_draw", "ui_frame_layout", "ui_frame_text", "ui_theme", "ui_gl", "json"]


def tool(name):
    root = os.environ.get("LLVM_MINGW")
    found = str(Path(root) / "bin" / f"{ARCH}-w64-mingw32-{name}.exe") if root else shutil.which(f"{ARCH}-w64-mingw32-{name}")
    if not found:
        sys.exit("no llvm-mingw: set LLVM_MINGW to its folder, or put its bin/ on the PATH")
    return found


def deps(dep):
    text = dep.read_text().replace("\\\n", " ")
    return [Path(n) for n in text.split()[1:] if n != "\\"]


def compile_one(cc, flags, src, obj):
    dep = obj.with_suffix(".d")
    if obj.exists() and dep.exists():
        newest = max((d.stat().st_mtime if d.exists() else float("inf")) for d in [src, *deps(dep)])
        if obj.stat().st_mtime > newest:
            return
    print("compile", src.name)
    if subprocess.run([cc, *flags, "-MMD", "-MF", str(dep), "-c", str(src), "-o", str(obj)]).returncode:
        sys.exit(1)


def main():
    OBJ.mkdir(parents=True, exist_ok=True)
    cc, cxx = tool("clang"), tool("clang++")
    inc = [f"-I{SDL / 'include'}", f"-I{IMGUI}", f"-I{NATIVE / 'uiedit'}", f"-I{NATIVE / 'platform'}"]
    cflags = ["-std=c11", "-O2", "-Wall", "-Wno-unused-function", *inc]
    cxxflags = ["-std=c++17", "-O2", "-Wall", "-Wno-unused-function", "-Wno-missing-field-initializers", *inc]
    objs = []
    for n in RUNTIME:
        o = OBJ / f"rt_{n}.o"
        compile_one(cc, cflags, NATIVE / f"platform/{n}.c", o)
        objs.append(o)
    o = OBJ / "stb_impl.o"
    compile_one(cc, cflags, NATIVE / "uiedit/stb_impl.c", o)
    objs.append(o)
    srcs = sorted((NATIVE / "uiedit").glob("*.cpp")) + [IMGUI / f for f in ("imgui.cpp", "imgui_draw.cpp", "imgui_tables.cpp", "imgui_widgets.cpp", "backends/imgui_impl_sdl3.cpp", "backends/imgui_impl_opengl3.cpp")]
    for s in srcs:
        o = OBJ / (s.stem + ".o")
        compile_one(cxx, cxxflags, s, o)
        objs.append(o)
    exe = OUT / "dw3uiedit.exe"
    if subprocess.run([cxx, *map(str, objs), "-o", str(exe), str(SDL / "lib/libSDL3.dll.a"), "-static", "-mwindows"]).returncode:
        sys.exit(1)
    dll = OUT / "SDL3.dll"
    if not dll.exists() or dll.read_bytes() != (SDL / "bin/SDL3.dll").read_bytes():
        shutil.copy2(SDL / "bin/SDL3.dll", dll)
    print(f"OK {exe} ({exe.stat().st_size // 1024} KB)")


if __name__ == "__main__":
    main()
