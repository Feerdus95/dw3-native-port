r"""Measures the game's battle rules in the test battle: runs it by itself, as many times as asked, and gathers what its code logged.

    python tools/testmeasure.py --out DIR --tech fight --turns 200 --seed 1 --repeat 4 --p spd=300,lvl=40 --e spd=150,lvl=40
    python tools/testmeasure.py --out DIR --matrix runs.json

Needs the test build (python build.py --x64 --testfight, which this doesn't run). Each run is a game started on the test battle of
tools/testfight.py with DW3_MEASURE and the DW3_M_* of platform/testmeasure.c: the partner uses one technique every turn, both
fighters are healed at each turn, and the game ends by itself after --turns turns. One game at a time, each stopped at --timeout.

A matrix is {"defaults": {...}, "runs": [{"name": "spd2x", ...}, ...]}, each run with the options below by name (p, e and ini
as "spd=300,lvl=40" or {"spd": 300, "lvl": 40}; eq a list of six item ids; repeat N runs it N times, with seeds seed, seed + 1, ...).
The game runs with the original's rules: the port's options that change them are off in the run's native.ini unless "ini" names them
("fix_original_bugs=1"). Without a seed the random numbers run on as in the game, the same every time; with one, each turn starts
at an entry of the game's table drawn from it.

DIR/<name>.jsonl holds a run's lines, a JSON object each. {"ev": "run", ...} opens each repeat with its options; the game's follow,
each with n (its number), t (the battle's clock: the delays of the events taken so far, added), vs (the vsync) and ev:
    first   the roll for the first turn: chance in 128 that the enemy starts, the roll (which the game takes next), both speeds
    pop     the battle takes an event: type (2 the partner's turn, 3 the enemy's, 10-12 a status' end, 18 blast, 19 its end), the
            time it was at, the turns left in the queue (pturn, eturn; -1 none), HP, status flags, the blast gauge
    push    an event is queued, with its delay; delay: FIGHTSTG_getEventDelay's answer (kind 0 a turn, 3-10 a blast's end, 9-11
            a status' end), before (raw) and after its limits, with the speeds and spirit it read
    hit, mhit, crit, mcrit, poison, paralysis, confusion, knockout, sleep, tpar, tconf
            a roll in 128: side (0 the partner), tech, ri (the entry of the game's random table before it: the roll is
            RANDOM_TABLE[(ri + 1) & 4095] & 127), chance, res (roll < chance), the technique's numbers (t...) and the stats of
            the one that rolls (a...) and of the other (d...)
    pdmg, mdmg   a physical or magic damage worked out: what went in, the damage before (pre) and after (post) the critical hit
            (its factor is the random number after the critical roll's), and the result
    act     the action as the battle plays it: its damage in all, each hit's (per), the hits rolled and landed, the target's HP
    eact    the enemy's choice: its battle table's row and the action taken
    gauge   the blast gauge before a hit on the partner and what the hit adds; blast: the partner, its level, tier and forms
    end     the run's last line: the turns played
--summary prints, a run's name a line, its events' counts and each kind of roll's hits over its tries by side."""
import argparse
import json
import os
import subprocess
import sys
import time
from collections import Counter
from pathlib import Path

NATIVE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(Path(__file__).resolve().parent))
from testshots import prepare  # noqa: E402  the folder a test game runs from

DEFAULTS = {"digimon": 213, "enemy": 358, "hp": 30000, "tech": "fight", "turns": 40, "seed": None, "seedonce": 0, "speed": 200,
            "refill": 1, "p": "", "e": "", "partner": None, "plevel": None, "php": None, "eq": None, "gauge": None, "elevel": None,
            "estr": None, "emp": None, "eact": None, "repeat": 1, "timeout": 300, "name": "run", "ini": ""}
# the run's own native.ini: the original's rules, whatever the player's file says ("ini" turns an option on for a run)
RULES = {"tamer_level": 0, "fix_original_bugs": 0, "fix_equip_stacking": 0, "blast_per_turn": 0, "blast_manual": 0, "proxy_percent": 0,
         "steal_pity": 0, "randomizer": 0, "heal_on_levelup": 0, "turn_order": 0, "scan_enemy": 0, "scale": 1, "vsync": 0, "fps": 60}
ROLLS = ("hit", "mhit", "crit", "mcrit", "poison", "paralysis", "confusion", "knockout", "sleep", "tpar", "tconf")


def stats(value):
    return ",".join(f"{k}={v}" for k, v in value.items()) if isinstance(value, dict) else str(value or "")


def pairs(value):
    """{"a": 1} of "a=1,b=2" or of a dict"""
    return dict(value) if isinstance(value, dict) else dict(s.split("=") for s in str(value or "").split(",") if s)


def write_ini(build, base, c):
    own = {**RULES, **pairs(c["ini"])}
    lines = [s for s in base if s.split("=")[0].strip() not in own]
    (build / "native.ini").write_text("\n".join(lines + [f"{k} = {v}" for k, v in own.items()]) + "\n")


def environment(c, seed, log):
    """the game's variables for run C (platform/testmeasure.c, testshots.c, state.c)"""
    env = dict(os.environ, DW3_TESTFIGHT="1", DW3_FROM_LAUNCHER="1", DW3_TEST_MUTE="1", SDL_AUDIO_DRIVER="dummy", SDL_AUDIODRIVER="dummy",  # no sound, ever
               DW3_MEASURE=str(log), DW3_TEST_DIGIMON=str(c["digimon"]),
               DW3_TEST_ENEMY=str(c["enemy"]), DW3_TEST_HP=str(c["hp"]), DW3_TEST_TECH=str(c["tech"]), DW3_M_TURNS=str(c["turns"]),
               DW3_M_SPEED=str(c["speed"]), DW3_M_REFILL=str(c["refill"]), DW3_M_SEEDONCE=str(c["seedonce"]),
               DW3_M_P=stats(c["p"]), DW3_M_E=stats(c["e"]))
    for old in [k for k in env if k.startswith("DW3_M_") and env[k] == ""]:
        del env[old]
    if seed is not None:
        env["DW3_M_SEED"] = str(seed)
    for key in ("partner", "plevel", "php", "gauge", "elevel", "estr", "emp", "eact"):
        if c[key] is not None:
            env["DW3_M_" + key.upper()] = str(c[key])
    for i, item in enumerate(c["eq"] or []):
        env[f"DW3_M_EQ{i}"] = str(item)
    return env


def play(build, c, seed, log):
    """one game; returns (its exit code or None at the timeout, seconds, its log's lines)"""
    log.unlink(missing_ok=True)
    began = time.time()
    with open(log.with_suffix(".txt"), "w") as said:
        game = subprocess.Popen([str(build / "dw2003.exe"), "--field", "1536"], cwd=build, env=environment(c, seed, log), stdout=said, stderr=said)
        try:
            code = game.wait(c["timeout"])
        except subprocess.TimeoutExpired:
            code = None
        finally:
            if game.poll() is None:
                game.kill()  # this run's own process, no other
                game.wait()
    if "sound: muted" not in log.with_suffix(".txt").read_text(errors="replace"):
        sys.exit(f"the game didn't say it runs without a sound device (see {log.with_suffix('.txt')}): an old build? Nothing more is started")
    return code, time.time() - began, log.read_text().splitlines() if log.exists() else []


def summary(name, lines):
    events = [json.loads(s) for s in lines]
    kinds = Counter(e["ev"] for e in events)
    rolls = []
    for kind in ROLLS:
        for side in (0, 1):
            got = [e["res"] for e in events if e["ev"] == kind and e["side"] == side]
            if got:
                rolls.append(f"{kind}/{'pe'[side]} {sum(got)}/{len(got)}")
    return f"{name}: {kinds['run']} games, {kinds['pop']} events, {kinds['act']} actions; " + ", ".join(rolls)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--out", type=Path, required=True)
    p.add_argument("--matrix", type=Path, help="a JSON file of runs")
    p.add_argument("--exe", type=Path, default=NATIVE / "build-test" / "dw2003.exe")
    p.add_argument("--data", type=Path, default=NATIVE / "data")
    p.add_argument("--run", type=Path, help="the folder to run from (OUT/run)")
    p.add_argument("--summary", action="store_true", help="only read OUT's files again")
    for key, value in DEFAULTS.items():
        kind = str if key in ("tech", "p", "e", "name", "ini") else int
        p.add_argument("--" + key, type=kind, default=None, **({"nargs": 6} if key == "eq" else {}), help=f"({value})" if value not in (None, "") else None)
    a = p.parse_args()
    out = a.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    if a.summary:
        for path in sorted(out.glob("*.jsonl")):
            print(summary(path.stem, path.read_text().splitlines()))
        return
    if not a.exe.exists():
        sys.exit(f"{a.exe}: build it first (python build.py --x64 --testfight)")
    given = {k: v for k, v in vars(a).items() if k in DEFAULTS and v is not None}
    matrix = json.loads(a.matrix.read_text()) if a.matrix else {"runs": [{}]}
    build = prepare((a.run or out / "run").resolve(), a.exe.resolve(), a.data.resolve(), True)
    base = (build / "native.ini").read_text(errors="replace").splitlines()
    failed = 0
    for run in matrix["runs"]:
        c = {**DEFAULTS, **matrix.get("defaults", {}), **run, **given}
        lines = []
        write_ini(build, base, c)
        for k in range(c["repeat"]):
            seed = None if c["seed"] is None else c["seed"] + k
            code, secs, got = play(build, c, seed, out / "last.log")
            ended = bool(got) and json.loads(got[-1])["ev"] == "end"
            failed += not ended
            head = {"ev": "run", "name": c["name"], "repeat": k, "seed": seed, "exit": code, "secs": round(secs, 1), "complete": ended,
                    "config": {key: (stats(v) if key in ("p", "e", "ini") else v) for key, v in c.items()}}
            lines += [json.dumps(head, separators=(",", ":"))] + got
            if not ended:
                print(f"{c['name']} #{k}: {'stopped at the timeout' if code is None else f'exit {code}'} after {secs:.0f} s, {len(got)} lines (see {out / 'last.txt'})")
        tmp = out / (c["name"] + ".jsonl.tmp")
        tmp.write_text("\n".join(lines) + "\n")
        os.replace(tmp, out / (c["name"] + ".jsonl"))
        print(summary(c["name"], lines), flush=True)
    sys.exit(failed)


if __name__ == "__main__":
    main()
