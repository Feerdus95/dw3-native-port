"""Builds and runs tools/test_elements_damage.c against the last build's objects (python build.py, or --x64, first):

    python native/tools/test_elements_damage.py [--x64] [--golden]

--golden prints the numbers of tools/test_elements_damage.inc instead: run it in a tree from before extra_elements (it builds
with -DELEMENTS_OLD, which leaves the option's own names out). By hand, not in run_tests.py: it needs the game's code (dw3_decomp)."""
import subprocess
import sys
from pathlib import Path

golden = "--golden" in sys.argv
sys.argv = [a for a in sys.argv if a != "--golden"]
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import build  # noqa: E402

here = Path(__file__).resolve().parent
obj, exe = build.OUT / "test_elements_damage.o", build.OUT / "test_elements_damage.exe"
for cmd in ([*build.CC, *build.GAME_CFLAGS, *(["-DELEMENTS_OLD"] if golden else []), "-I", here, "-c", here / "test_elements_damage.c", "-o", obj],
            [*build.CC, obj, f"@{build.OUT / 'objs.rsp'}", "-o", exe, *(f for f in build.LDFLAGS if f != "-mwindows")]):
    r = build.run(cmd)
    if r.returncode:
        sys.exit(r.stderr[-3000:])
r = subprocess.run([str(exe)], cwd=build.OUT, capture_output=True, text=True, timeout=60)
print(r.stdout + r.stderr, end="")
for f in (obj, exe):
    f.unlink()
sys.exit(r.returncode)
