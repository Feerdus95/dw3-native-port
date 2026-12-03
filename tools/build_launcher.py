"""Builds the launcher into build/, next to the game and its SDL3.dll (--x64: a 64-bit one into build-x64/;
--msvc: the MSVC ABI's, into build-msvc/, next to build.py --msvc's game).
Run from anywhere: python tools/build_launcher.py"""
import os
import shutil
import subprocess
import sys
from pathlib import Path

NATIVE = Path(__file__).resolve().parents[1]
X64 = "--x64" in sys.argv  # next to build.py --x64's game: its SDL3.dll is 64-bit too
MSVC = "--msvc" in sys.argv
ARCH = "x86_64" if X64 else "i686"
OUT = NATIVE / ("build-msvc" if MSVC else "build-x64" if X64 else "build")
SDL = NATIVE / ("third_party/sdl3-vc/SDL3-3.4.16" if MSVC else f"third_party/SDL3-3.4.16/{ARCH}-w64-mingw32")
SDL_LIB = SDL / ("lib/x86" if MSVC else "lib")
SDL_DLL = SDL_LIB / "SDL3.dll" if MSVC else SDL / "bin/SDL3.dll"


def compiler():
    if os.environ.get("LLVM_MINGW"):
        return str(Path(os.environ["LLVM_MINGW"]) / f"bin/{ARCH}-w64-mingw32-clang.exe")
    found = shutil.which(f"{ARCH}-w64-mingw32-clang")
    if not found:
        sys.exit("no llvm-mingw: set LLVM_MINGW to its folder, or put its bin/ on the PATH")
    return found


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    exe = OUT / "dw3launcher.exe"
    sources = [*sorted((NATIVE / "launcher").glob("*.c")), NATIVE / "platform/extract.c"]
    tag = subprocess.run(["git", "describe", "--tags", "--abbrev=0"], cwd=NATIVE, capture_output=True, text=True).stdout.strip()
    res = OUT / "launcher_res.o"
    sys.path.insert(0, str(NATIVE / "tools"))
    import pe_release  # platform/version.rc's numbers
    CFLAGS = ["-std=c11", "-O2", "-Wall", "-Wextra", "-Wno-missing-field-initializers",
              f"-I{SDL / 'include'}", f"-I{NATIVE / 'platform'}", f'-DLAUNCHER_VERSION="{tag or "dev"}"']
    if MSVC:
        sys.path.insert(0, str(NATIVE))
        import build  # the same flags in argv: its --msvc detection (CC, MSVC_SYSINC, MSVC_LIBS, LINK, RC) is this one's
        subprocess.run([str(build.RC), "/nologo", *pe_release.version_defines(NATIVE, rc=True), "/fo", str(res),
                        str(NATIVE / "launcher/launcher.rc")], check=True)
        objs = []
        for src in sources:
            # -static: the C runtime inside the exe, so that only SDL3.dll sits next to it
            obj = OUT / f"launcher_{src.stem}.obj"
            subprocess.run([*map(str, [*build.CC, *build.MSVC_SYSINC, *CFLAGS, "-static", "-c", src, "-o", obj])], check=True)
            objs.append(obj)
        subprocess.run([str(build.LINK), "/NOLOGO", *map(str, [*objs, res]), f"/OUT:{exe}", "/SUBSYSTEM:WINDOWS",
                        "/ENTRY:mainCRTStartup", *[f"/LIBPATH:{p}" for p in (SDL_LIB, *build.MSVC_LIBS)],
                        "SDL3.lib", "winhttp.lib", "bcrypt.lib", "libcmt.lib", "libucrt.lib", "kernel32.lib"], check=True)
    else:
        subprocess.run([Path(compiler()).with_name(f"{ARCH}-w64-mingw32-windres.exe"), *pe_release.version_defines(NATIVE), "-O", "coff", "-i", str(NATIVE / "launcher/launcher.rc"), "-o", str(res)], check=True)
        # -static: the C runtime inside the exe, so that only SDL3.dll sits next to it
        subprocess.run([compiler(), *CFLAGS,
                        *map(str, sources), str(res), str(SDL / "lib/libSDL3.dll.a"), "-lwinhttp", "-lbcrypt", "-static", "-mwindows", "-o", str(exe)], check=True)
    if not (OUT / "SDL3.dll").exists():
        shutil.copy2(SDL_DLL, OUT / "SDL3.dll")
    print(f"OK {exe} ({exe.stat().st_size // 1024} KB)")


if __name__ == "__main__":
    main()
