"""A shipped exe made a release's: its debug info and symbol table out (llvm-strip) and the PE checksum its header
should carry (Windows' own MapFileAndCheckSumW). Antivirus heuristics read a zero checksum and an exe full of debug
sections as signs of a hand-made or tampered binary (#28). Only the copies in dist/ are changed: build/'s exe keeps
its symbols, and the addresses in a crash.txt are the same in both (stripping moves no section in memory, so the
.fill's addresses hold too). python tools/pe_release.py <exe>..."""
import ctypes
import os
import re
import shutil
import struct
import subprocess
import sys
from pathlib import Path


def llvm_strip():
    if os.environ.get("LLVM_MINGW"):
        return str(Path(os.environ["LLVM_MINGW"]) / "bin/llvm-strip.exe")
    found = shutil.which("llvm-strip")
    if not found:
        sys.exit("no llvm-strip: set LLVM_MINGW to llvm-mingw's folder, or put its bin/ on the PATH")
    return found


def version_defines(native, rc=False):
    """windres's -D (or rc.exe's /D) for version.rc, from the last tag (vX.Y.Z); none without one, so it reads dev"""
    tag = subprocess.run(["git", "describe", "--tags", "--abbrev=0"], cwd=native, capture_output=True, text=True).stdout.strip()
    m = re.fullmatch(r"v(\d+)\.(\d+)\.(\d+)", tag)
    if not m:
        return []
    if rc:
        return [f"/DVER_MAJOR={m[1]}", f"/DVER_MINOR={m[2]}", f"/DVER_PATCH={m[3]}", f'/DVER_TEXT="{tag[1:]}"']  # subprocess quotes it for rc.exe
    return [f"-DVER_MAJOR={m[1]}", f"-DVER_MINOR={m[2]}", f"-DVER_PATCH={m[3]}", f'-DVER_TEXT=\\"{tag[1:]}\\"']  # windres reads -D as a shell would


def finish(exe):
    subprocess.run([llvm_strip(), "--strip-all", str(exe)], check=True)
    header, computed = ctypes.c_ulong(), ctypes.c_ulong()
    if ctypes.windll.imagehlp.MapFileAndCheckSumW(str(exe), ctypes.byref(header), ctypes.byref(computed)) != 0:
        sys.exit(f"can't checksum {exe}")
    with open(exe, "r+b") as f:
        f.seek(0x3C)
        pe = struct.unpack("<I", f.read(4))[0]
        f.seek(pe + 24 + 64)  # OptionalHeader.CheckSum, the same place in PE32 and PE32+
        f.write(struct.pack("<I", computed.value))


if __name__ == "__main__":
    for p in sys.argv[1:]:
        finish(p)
