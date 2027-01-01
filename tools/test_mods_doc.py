"""The examples of docs/mods.md, read by the game itself: each is put where its comment says, with made-up pictures, sounds and models beside it, and
--check-mods has to take them all without a word. Needs the disc's data/ and a build; without them only the JSON is looked at.
python tools/test_mods_doc.py [exe]"""
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import wave
import zlib
from pathlib import Path

NATIVE = Path(__file__).resolve().parent.parent
DATA = NATIVE / "data"


def examples():
    text = (NATIVE / "docs/mods.md").read_text("utf-8")
    found = re.findall(r"<!-- (mods/\S+) -->\n```json\n(.*?)```", text, re.S)
    if len(found) != text.count("```json"):
        sys.exit("an example of docs/mods.md doesn't say which file it is")
    for name, body in found:
        try:
            json.loads(body)
        except ValueError as e:
            sys.exit(f"{name}: {e}")
    return found


def png(path, w, h):
    chunk = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) +
                     chunk(b"IDAT", zlib.compress((b"\0" + b"\x80\x80\xff\xff" * w) * h)) + chunk(b"IEND", b""))


def main():
    found = examples()
    exe = Path(sys.argv[1]) if len(sys.argv) > 1 else next((p for p in (NATIVE / "build-x64/dw2003.exe", NATIVE / "build/dw2003.exe") if p.exists()), None)
    if exe is None or not (DATA / "SLES_039.36").exists():
        print(f"{len(found)} examples are JSON (no build or no data/: the game didn't read them)")
        return
    with tempfile.TemporaryDirectory() as tmp:
        data = Path(tmp) / "data"
        data.mkdir()
        shutil.copy2(DATA / "SLES_039.36", data)
        subprocess.run(["cmd", "/c", "mklink", "/J", str(data / "files"), str(DATA / "files")], check=True, capture_output=True)
        try:
            for name, body in found:
                at = data / name
                at.parent.mkdir(parents=True, exist_ok=True)
                at.write_text(body, "utf-8")
                for f in re.findall(r'"([\w.]+\.(?:png|wav|obj))"', body):
                    if f.endswith(".png"):
                        png(at.parent / f, *((512, 512) if "/models/" in name else (32, 24)))
                    elif f.endswith(".wav"):
                        with wave.open(str(at.parent / f), "wb") as w:
                            w.setnchannels(1), w.setsampwidth(2), w.setframerate(22050), w.writeframes(bytes(4000))
                    else:
                        (at.parent / f).write_text("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n")
            fid = json.loads(dict(found)["mods/digimon/example/digimon.json"])["fid"]
            shutil.copy2(DATA / "files/0506.bin", data / f"mods/{fid}.bin")  # a fighter's file of the disc as its model
            out = subprocess.run([str(exe), "--check-mods"], env=dict(os.environ, DW3_DATA=str(data)), capture_output=True, text=True, encoding="utf-8", timeout=120)
        finally:
            os.rmdir(data / "files")  # the junction alone
    print(out.stdout)
    if out.returncode or re.search(r"REJECTED|skipped|why:|warning:", out.stdout):
        sys.exit("an example of docs/mods.md isn't taken as it is")


if __name__ == "__main__":
    main()
