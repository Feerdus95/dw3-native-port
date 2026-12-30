"""Opens a test battle: a Digimon (or a team) at level 99 against a sturdy enemy that barely hits, on a fresh game (the save is untouched).

    python tools/testfight.py [--digimon ID] [--enemy FIGHTER] [--hp N] [--strength N] [--ini FILE] [--no-build]

The ids are the game's (213 WarGreymon, the default; enemy 358); 386+388,214,144 is a team of three, the first one with
another Digimon to change into. The strength is the enemy's, in 16ths (1: it barely hits). Builds build-test/ first (build.py --x64 --testfight) and takes
build-x64's native.ini, or --ini's. The window doesn't come to the front by itself; build-test/testfight.log says which files it loaded."""
import argparse
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

NATIVE = Path(__file__).resolve().parents[1]
OUT = NATIVE / "build-test"


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--digimon", default="213")
    p.add_argument("--enemy", type=int, default=358)
    p.add_argument("--hp", type=int, default=30000)
    p.add_argument("--strength", type=int, default=1)
    p.add_argument("--ini", type=Path, default=NATIVE / "build-x64" / "native.ini")
    p.add_argument("--no-build", action="store_true")
    a = p.parse_args()
    if not a.no_build and subprocess.run([sys.executable, str(NATIVE / "build.py"), "--x64", "--testfight"]).returncode:
        sys.exit("the build failed (is a test battle still open?)")
    if a.ini.exists():
        shutil.copy2(a.ini, OUT / "native.ini")
    env = dict(os.environ, DW3_TESTFIGHT="1", DW3_FROM_LAUNCHER="1", DW3_TEST_DIGIMON=a.digimon,
               DW3_TEST_ENEMY=str(a.enemy), DW3_TEST_HP=str(a.hp), DW3_TEST_STRENGTH=str(a.strength))
    with open(OUT / "testfight.log", "w") as log:
        game = subprocess.Popen([str(OUT / "dw2003.exe"), "--field", "1536"], cwd=OUT, env=env, stdout=log, stderr=log,
                                creationflags=subprocess.DETACHED_PROCESS | subprocess.CREATE_NEW_PROCESS_GROUP)
    time.sleep(20)
    opened = [line for line in (OUT / "testfight.log").read_text(errors="replace").splitlines() if "custom" in line or "testfight" in line]
    print("\n".join(sorted(set(opened))) or "nothing from data/custom loaded")
    if game.poll() is not None:
        sys.exit(f"the game ended with code {game.returncode}")


if __name__ == "__main__":
    main()
