"""Builds and runs tools/test_original_bugs.c, or another test on the game's own code (heap: tools/test_heap.c, limits:
tools/test_limits.c, enemy_ai: tools/test_enemy_ai.c), against the last
build's objects (python build.py, or --x64, first):

    python native/tools/test_original_bugs.py [--x64] [heap | limits | enemy_ai]

By hand, not in run_tests.py: it needs the game's code (dw3_decomp)."""
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import build  # noqa: E402

name = "test_" + next((a for a in sys.argv[1:] if not a.startswith("-")), "original_bugs")
obj, exe = build.OUT / f"{name}.o", build.OUT / f"{name}.exe"
for cmd in ([*build.CC, *build.GAME_CFLAGS, "-c", build.NATIVE / f"tools/{name}.c", "-o", obj],
            [*build.CC, obj, f"@{build.OUT / 'objs.rsp'}", "-o", exe, *(f for f in build.LDFLAGS if f != "-mwindows")]):
    r = build.run(cmd)
    if r.returncode:
        sys.exit(r.stderr[-3000:])
r = subprocess.run([str(exe)], cwd=build.OUT, capture_output=True, text=True, timeout=60)
print(r.stdout + r.stderr, end="")
for f in (obj, exe):
    f.unlink()
sys.exit(r.returncode)