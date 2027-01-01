r"""Pictures of one technique played in a test battle, and contact sheets of them: to look at an attack frame by frame without playing.

    python tools/testshots.py --digimon 151 --script 19 --every 4 --out DIR

Needs the test build (python build.py --x64 --testfight, which this doesn't run) and nothing but Python. It makes a folder to run the
game from (--run, DIR/run by default: a copy of the exe and its native.ini, the window small, and links to data/ and assets/), starts the
test battle of tools/testfight.py with DW3_TEST_TECH, DW3_TEST_SHOTS and the others of platform/testshots.c, waits
for the game to end by itself (or stops it at --timeout) and leaves in DIR:

    frames/t<tick>.png   the game's picture every --every ticks of the technique's script (one a vsync), from its first one, and for
                         a while after it ends (the target back up). Without the battle's HUD and messages, unless --hud
    sheet_<n>.png        the same in a grid, each with its tick over it ("+" after the script's end), no side over --sheet pixels
    shots.txt            file, tick, vsyncs since the script's start and phase (script / tail), a line a picture
    run.log              what the game said

--script is the action script of one of the Digimon's Digital Card Battle techniques (include/native_dcb.h: 18, 19, 20); --tech ID uses
the game's technique ID instead, whatever its script. A technique that misses isn't taken: the Digimon uses it again the next turn.

From another machine over SSH a sheet comes as bytes on stdout, with a script on stdin:
    echo "import sys; sys.stdout.buffer.write(open(r'DIR\sheet_01.png', 'rb').read())" | ssh pc "python -" > sheet_01.png"""
import argparse
import os
import shutil
import struct
import subprocess
import sys
import time
import zlib
from pathlib import Path

NATIVE = Path(__file__).resolve().parents[1]
LABEL = 16  # the strip over a picture, with its tick
INI = {"scale": "2", "fullscreen": "0", "renderer": "gl", "display_fps": "original", "perf": "0"}  # the run's own native.ini
FONT = {  # 5 x 7
    "0": "01110100011001110101110011000101110", "1": "00100011000010000100001000010001110", "2": "01110100010000100010001000100011111",
    "3": "11110000010000101110000010000111110", "4": "00010001100101010010111110001000010", "5": "11111100001111000001000011000101110",
    "6": "00110010001000011110100011000101110", "7": "11111000010001000100010000100001000", "8": "01110100011000101110100011000101110",
    "9": "01110100011000101111000010001001100", "t": "01000010001110001000010000100100110", "+": "00000001000010011111001000010000000",
}


def read_bmp(path):
    """(width, height, rows of RGB bytes, top first) of a 24 or 32-bit BMP, as SDL_SaveBMP writes them"""
    d = Path(path).read_bytes()
    start, = struct.unpack_from("<I", d, 10)
    w, h = struct.unpack_from("<ii", d, 18)
    bpp, comp = struct.unpack_from("<HI", d, 28)
    if d[:2] != b"BM" or bpp not in (24, 32) or comp not in (0, 3):
        sys.exit(f"{path}: not a 24 or 32-bit BMP")
    step, order = bpp // 8, (2, 1, 0)
    if comp == 3:  # the channels' masks
        at = {0xFF: 0, 0xFF00: 1, 0xFF0000: 2, 0xFF000000: 3}
        order = tuple(at[m] for m in struct.unpack_from("<III", d, 54))
    line = (w * step + 3) & ~3
    rows = []
    for y in range(abs(h)):
        src = d[start + y * line:start + y * line + w * step]
        row = bytearray(3 * w)
        for c in range(3):
            row[c::3] = src[order[c]::step]
        rows.append(bytes(row))
    return w, abs(h), rows[::-1] if h > 0 else rows


def write_png(path, w, h, rows):
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    raw = b"".join(b"\0" + bytes(r) for r in rows)
    tmp = Path(str(path) + ".tmp")
    tmp.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) +
                    chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))
    os.replace(tmp, path)


def draw_text(rows, x, y, text, colour=(255, 255, 255)):
    """TEXT into ROWS (bytearrays of RGB) at (X, Y), each of the font's pixels 2 x 2"""
    for i, ch in enumerate(text):
        bits = FONT.get(ch)
        for n in range(35 if bits else 0):
            if bits[n] == "1":
                px, py = x + 12 * i + 2 * (n % 5), y + 2 * (n // 5)
                for dy in (0, 1):
                    rows[py + dy][3 * px:3 * px + 6] = bytes(colour) * 2


def make_sheets(out, shots, w, h, side):
    """sheet_<n>.png of SHOTS (name, tick, phase, rows) in order; returns their paths"""
    cols, lines = max(1, side // w), max(1, side // (h + LABEL))
    paths = []
    for n in range(0, len(shots), cols * lines):
        part = shots[n:n + cols * lines]
        height = -(-len(part) // cols) * (h + LABEL)
        rows = [bytearray(3 * cols * w) for _ in range(height)]
        for i, (name, tick, phase, pic) in enumerate(part):
            x, y = i % cols * w, i // cols * (h + LABEL)
            draw_text(rows, x + 4, y + 1, f"t{tick}" + ("+" if phase == "tail" else ""), (255, 255, 255) if phase == "script" else (255, 208, 64))
            for r in range(h):
                rows[y + LABEL + r][3 * x:3 * (x + w)] = pic[r]
        paths.append(out / f"sheet_{len(paths) + 1:02d}.png")
        write_png(paths[-1], cols * w, height, rows)
    return paths


def link(at, to):
    """a junction AT to folder TO (Windows: no rights needed), unless AT is there"""
    if not at.exists():
        if not to.is_dir():
            sys.exit(f"{to}: no such folder")
        subprocess.run(["cmd", "/c", "mklink", "/J", str(at), str(to)], check=True, capture_output=True)


def prepare(run, exe, data, hud, sets=()):
    """the folder the game runs from: RUN/build with the exe and what is next to it, RUN/data and RUN/assets linked, RUN/saves empty"""
    build = run / "build"
    build.mkdir(parents=True, exist_ok=True)
    (run / "saves").mkdir(exist_ok=True)
    for name in ("dw2003.exe", "dw2003.fill", "technique_visuals.ini"):
        if (exe.parent / name).exists():
            shutil.copy2(exe.parent / name, build / name)
    for dll in [*(NATIVE / "build-x64").glob("*.dll"), *exe.parent.glob("*.dll")]:  # the upscalers' too
        shutil.copy2(dll, build / dll.name)
    link(run / "data", data)
    link(run / "assets", NATIVE / "assets")
    ini = next((p for p in (exe.parent / "native.ini", NATIVE / "build-x64" / "native.ini") if p.exists()), None)
    own = dict(INI) if hud else dict(INI, ui_theme="classic")  # the game's own HUD is the one DW3_TEST_HUD=0 leaves out
    own.update(s.split("=", 1) for s in sets)
    lines = [s for s in (ini.read_text(errors="replace").splitlines() if ini else []) if s.split("=")[0].strip() not in own]
    (build / "native.ini").write_text("\n".join(lines + [f"{k} = {v}" for k, v in own.items()]) + "\n")
    return build


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--digimon", type=int, default=213)
    p.add_argument("--script", type=int, help="the technique's action script (18, 19, 20)")
    p.add_argument("--tech", type=int, help="or the game's technique id")
    p.add_argument("--every", type=int, default=4, help="a picture every so many ticks (4)")
    p.add_argument("--out", type=Path, required=True)
    p.add_argument("--enemy", type=int, default=358)
    p.add_argument("--hp", type=int, default=30000)
    p.add_argument("--width", type=int, default=512, help="the pictures' width (512)")
    p.add_argument("--hud", action="store_true", help="keep the battle's HUD and messages in the pictures")
    p.add_argument("--sheet", type=int, default=1568, help="a sheet's longest side (1568)")
    p.add_argument("--timeout", type=int, default=180, help="seconds (180)")
    p.add_argument("--exe", type=Path, default=NATIVE / "build-test" / "dw2003.exe")
    p.add_argument("--data", type=Path, default=NATIVE / "data")
    p.add_argument("--set", action="append", default=[], metavar="KEY=VALUE", help="an option of native.ini for this run")
    p.add_argument("--run", type=Path, help="the folder to run from (OUT/run)")
    a = p.parse_args()
    if (a.script is None) == (a.tech is None):
        sys.exit("one of --script and --tech")
    if not a.exe.exists():
        sys.exit(f"{a.exe}: build it first (python build.py --x64 --testfight)")
    out = a.out.resolve()
    frames = out / "frames"
    frames.mkdir(parents=True, exist_ok=True)
    for old in [*frames.glob("t*.bmp"), *frames.glob("t*.png"), *out.glob("sheet_*.png"), out / "shots.txt"]:
        old.unlink(missing_ok=True)
    build = prepare((a.run or out / "run").resolve(), a.exe.resolve(), a.data.resolve(), a.hud, a.set)
    env = dict(os.environ, DW3_TESTFIGHT="1", DW3_FROM_LAUNCHER="1", DW3_TEST_DIGIMON=str(a.digimon), DW3_TEST_ENEMY=str(a.enemy),
               DW3_TEST_MUTE="1", SDL_AUDIO_DRIVER="dummy", SDL_AUDIODRIVER="dummy",  # no sound device: a capture must never be heard
               DW3_TEST_HP=str(a.hp), DW3_TEST_TECH=str(a.script) if a.tech is None else f"t{a.tech}", DW3_TEST_SHOTS=str(frames),
               DW3_TEST_EVERY=str(a.every), DW3_TEST_WIDTH=str(a.width), DW3_TEST_HUD=str(int(a.hud)), DW3_EXIT=str(60 * a.timeout))
    began = time.time()
    with open(out / "run.log", "w") as log:
        game = subprocess.Popen([str(build / "dw2003.exe"), "--field", "1536"], cwd=build, env=env, stdout=log, stderr=log)
        try:
            code = game.wait(a.timeout + 15)
        except subprocess.TimeoutExpired:
            code = None
        finally:
            if game.poll() is None:
                game.kill()  # this run's own process, no other
                game.wait()
    said = [s for s in (out / "run.log").read_text(errors="replace").splitlines() if s.startswith("testshots")]
    print("\n".join(said))
    print(f"the game: {'stopped at the timeout' if code is None else f'exit {code}'}, {time.time() - began:.0f} s")
    listed = frames / "shots.txt"
    if not listed.exists():
        sys.exit("no pictures: see run.log")
    shutil.move(listed, out / "shots.txt")
    shots, w, h = [], 0, 0
    lines = (out / "shots.txt").read_text().splitlines()
    for line in lines:
        name, tick, _, phase = line.split()
        w, h, pic = read_bmp(frames / name)
        write_png(frames / (Path(name).stem + ".png"), w, h, pic)
        (frames / name).unlink()
        shots.append((name, int(tick), phase, pic))
    (out / "shots.txt").write_text("\n".join(lines).replace(".bmp", ".png") + "\n")
    sheets = make_sheets(out, shots, w, h, a.sheet)
    ticks = [s[1] for s in shots if s[2] == "script"]
    print(f"{len(shots)} pictures of {w} x {h}, the script's ticks {ticks[0]}-{ticks[-1]}, in {frames}")
    print("\n".join(str(s) for s in sheets))
    if code != 0:
        sys.exit("the game didn't end by itself: the pictures may stop short")


if __name__ == "__main__":
    main()
