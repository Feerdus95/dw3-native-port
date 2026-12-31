"""Runs the same input on two builds and says where they first differ, in the game's state or in its picture:

    python tools/replay.py INPUT A [B] [--ini FILE] [--card FILE] [--set KEY=VALUE] [--set-b KEY=VALUE] [--out DIR] [-- game arguments]

INPUT is a DW3_RECORD file, or the buttons as text: "-*600 cross*4 -*60 right+cross*120 cross~16*300" (frames after the *; ~16: pressed
4 vsyncs of every 16). A and B are dw2003.exe files, or traces (.txt) kept from an earlier run; with A alone, its trace is kept in
--out. B's trace can be of the same exe with another option (--set-b).
The runs use a card of their own (a copy of --card, or none) and options of their own (--ini, or the game's defaults), unwatched, as
fast as they go. The pictures are the 1x ones the CPU draws, so the renderer and its settings don't count. When they differ, both
runs' VRAM at that vsync is saved in --out. The exit code is 1 then."""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

BUTTONS = ["select", "l3", "r3", "start", "up", "right", "down", "left", "l2", "r2", "l1", "r1", "triangle", "circle", "cross", "square"]
CARD = "replay-tool"
UNWATCHED = {"vsync": 0, "display_fps": 0, "vrr": 0, "fullscreen": 0, "scale": 1, "render_scale": 1, "inactive_window": 0, "perf": 0, "smaa": 0, "fsr": 0}


def recording(text):
    """The text's input as a DW3_RECORD file: buttons (2 bytes) and centred sticks (4), a vsync each."""
    out = bytearray()
    for part in text.split():
        names, _, frames = part.partition("*")
        names, _, every = names.partition("~")
        bits = sum(1 << BUTTONS.index(n) for n in names.split("+") if n != "-")
        for i in range(int(frames)):
            held = bits if not every or i % int(every) < 4 else 0
            out += held.to_bytes(2, "little") + b"\x80" * 4
    return bytes(out)


def ini_text(base, sets):
    lines = base.read_text("utf-8", "replace").splitlines() if base else []
    sets = {**UNWATCHED, **sets}
    kept = [s for s in lines if s.split("=")[0].strip().lower() not in sets]
    return "\n".join(kept + [f"{k} = {v}" for k, v in sets.items()]) + "\n"


def run(exe, rec, sets, a, work, dump=None):
    """One run: its trace's lines. DUMP, a vsync: the VRAM there is saved as a picture in WORK."""
    exe = exe.resolve()
    data = Path(os.environ.get("DW3_DATA") or (exe.parent.parent / "data" if (exe.parent.parent / "data/SLES_039.36").exists() else exe.parent / "data"))
    saves = data.parent / "saves"
    ours = lambda: [p for p in saves.glob(CARD + "*")]
    for p in ours():
        p.unlink()
    saves.mkdir(exist_ok=True)
    if a.card:
        shutil.copy2(a.card, saves / f"{CARD}.mcd")
    work.mkdir(parents=True, exist_ok=True)
    (work / "input.rec").write_bytes(rec)
    (work / "native.ini").write_text(ini_text(a.ini, sets), "utf-8")
    trace = work / "trace.txt"
    env = dict(os.environ, DW3_DATA=str(data), DW3_REPLAY=str(work / "input.rec"), DW3_TRACE=str(trace), DW3_INI=str(work / "native.ini"), DW3_CARD=CARD,
               DW3_EXIT=str(len(rec) // 6), DW3_SYNC_READS="1", DW3_FROM_LAUNCHER="1", SDL_AUDIO_DRIVER="dummy")
    if dump:
        env["DW3_DUMP"] = f"1:{dump}:{dump}"
    try:
        with open(work / "log.txt", "w") as log:
            code = subprocess.run([str(exe), *a.args], cwd=work, env=env, stdout=log, stderr=log, timeout=a.timeout).returncode
    finally:
        for p in ours():
            p.unlink()
    lines = trace.read_text().splitlines() if trace.exists() else []
    if code != 0 or not lines:
        sys.exit(f"{exe} ended with code {code} after {len(lines)} frames: see {work / 'log.txt'}")
    return lines


def main():
    argv = sys.argv[1:]
    game = argv[argv.index("--") + 1:] if "--" in argv else []
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("input")
    p.add_argument("a", type=Path)
    p.add_argument("b", type=Path, nargs="?")
    p.add_argument("--ini", type=Path)
    p.add_argument("--card", type=Path)
    p.add_argument("--set", action="append", default=[])
    p.add_argument("--set-b", action="append", default=[])
    p.add_argument("--out", type=Path, default=Path(tempfile.gettempdir()) / "dw3-replay")
    p.add_argument("--timeout", type=int, default=900)
    a = p.parse_args(argv[:argv.index("--")] if "--" in argv else argv)
    a.args = game
    rec = Path(a.input).read_bytes() if "*" not in a.input else recording(a.input)
    both = dict(s.split("=", 1) for s in a.set)
    sets = [both, {**both, **dict(s.split("=", 1) for s in a.set_b)}]
    a.out = a.out.resolve()
    shutil.rmtree(a.out / "runs", ignore_errors=True)
    traces = []
    for name, exe, s in zip("ab", [a.a] + ([a.b] if a.b else []), sets):
        traces.append(exe.read_text().splitlines() if exe.suffix == ".txt" else run(exe, rec, s, a, a.out / "runs" / name))
        print(f"{name}: {exe}, {len(traces[-1])} frames, modes {' '.join(dict.fromkeys(t.split()[1] for t in traces[-1]))}")
    if not a.b:
        print(f"kept: {a.out / 'runs/a/trace.txt'}")
        return 0
    first = {}
    for x, y in zip(*traces):
        x, y = x.split(), y.split()
        for what, k in (("vsync", 0), ("mode", 1), ("random numbers", 2), ("state", 3), ("picture", 4)):
            if x[k] != y[k]:
                first.setdefault(what, (int(x[0]), x[k], y[k]))
    if len(traces[0]) != len(traces[1]):
        first.setdefault("length", (min(len(t) for t in traces), len(traces[0]), len(traces[1])))
    if not first:
        print(f"OK: the same in all {len(traces[0])} frames")
        return 0
    for what, (at, x, y) in first.items():
        print(f"DIFFERENT {what}, first at vsync {at}: {x} / {y}")
    at = min(v[0] for v in first.values())
    for name, exe, s in zip("ab", (a.a, a.b), sets):
        if exe.suffix != ".txt":
            run(exe, rec, s, a, a.out / "runs" / f"{name}-picture", dump=at)
            print(f"{name}'s picture: {a.out / 'runs' / f'{name}-picture'}")
    return 1


if __name__ == "__main__":
    sys.exit(main())
