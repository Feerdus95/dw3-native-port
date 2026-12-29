"""Builds and runs tools/test_rebalance_game.c against the last build's objects (python build.py, or --x64, first):

    python native/tools/test_rebalance_game.py [--x64]

By hand, not in run_tests.py: it needs the game's code (dw3_decomp)."""
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import build  # noqa: E402

here = Path(__file__).resolve().parent
obj, exe = build.OUT / "test_rebalance_game.o", build.OUT / "test_rebalance_game.exe"
for cmd in ([*build.CC, *build.GAME_CFLAGS, "-I", here, "-c", here / "test_rebalance_game.c", "-o", obj],
            [*build.CC, obj, f"@{build.OUT / 'objs.rsp'}", "-o", exe, *(f for f in build.LDFLAGS if f != "-mwindows")]):
    r = build.run(cmd)
    if r.returncode:
        sys.exit(r.stderr[-3000:])
r = subprocess.run([str(exe)], cwd=build.OUT, capture_output=True, text=True, timeout=60)
print(r.stdout + r.stderr, end="")
for f in (obj, exe):
    f.unlink()
sys.exit(r.returncode)
