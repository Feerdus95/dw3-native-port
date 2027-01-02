"""Builds and runs the unit tests that need neither the game's data nor its code:

    python native/tools/run_tests.py [--x64] [name ...]      (no names: all; --x64: as 64-bit programs)

Each test is compiled with llvm-mingw (build.toolchain) and SDL (third_party), into a scratch folder with SDL3.dll beside it, and
run there, so nothing of the tree or of the player's is touched. The exit code is the number of tests that failed (CI runs this).
"sources" is no program: the platform layer (and --x64's Direct3D 12 renderer) goes through the compiler, warnings as errors,
as the whole build needs dw3_decomp. The tests that read the disc or the exe (test_movies, test_extract) and the ones that need the game's code
are run by hand, as their own headers say; "renderers" (OpenGL against Direct3D 12) runs with --x64, except in CI."""
import os
import re
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

NATIVE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(NATIVE))
argv = [a for a in sys.argv[1:] if a != "--x64"]
sys.argv = sys.argv[:1] + [a for a in sys.argv[1:] if a == "--x64"]  # build.py reads sys.argv for its own flags: only --x64 is for it
import build  # noqa: E402

# name: (the sources, with -lSDL3 when it needs it). Each is a tools/test_<name>.c
TESTS = {
    "json": ["platform/json.c"],
    "mods": ["platform/digimon_mods.c", "platform/digimon_mods_check.c", "platform/digimon_mods_fields.c", "platform/digimon_mods_fusion.c", "platform/digimon_mods_lookup.c", "platform/json.c"],
    "effect_stages": ["platform/effects.c", "platform/fxrecipe.c", "platform/clips.c", "platform/soundlib.c", "platform/scriptmod.c", "platform/json.c", "platform/mod_say.c"],
    "fxrecipe": ["platform/fxrecipe.c", "platform/json.c"],
    "scriptmod": ["platform/scriptmod.c", "platform/json.c"],
    "species": ["platform/ui_digimon.c", "platform/json.c"],
    "battles": [],  # the test includes platform/battles.c
    "equipment": ["platform/equipment.c", "platform/json.c"],
    "rebalance": ["platform/rebalance.c", "platform/elements.c", "platform/options.c"],
    "elements": ["platform/elements.c", "platform/ui_digimon.c", "platform/json.c"],
    "dcb_attacks": [],  # the test includes platform/dcb_attacks.c
    "forms": ["platform/forms.c"],
    "card_rivals": [],  # the test includes platform/card_rivals.c
    "card_ranks": [],  # the test includes platform/card_ranks.c
    "layout": ["platform/layout.c"],
    "ui": ["platform/ui_disc.c", "platform/ui_status.c", "platform/ui_doc.c", "platform/ui_doc_node.c", "platform/ui_doc_props.c", "platform/ui_doc_state.c", "platform/ui_doc_tex.c", "platform/ui_doc_value.c", "platform/ui_expr.c", "platform/ui_geom.c", "platform/ui_text.c", "platform/ui_frame.c", "platform/ui_frame_anim.c", "platform/ui_frame_bar.c", "platform/ui_frame_draw.c", "platform/ui_frame_layout.c", "platform/ui_frame_text.c", "platform/ui_theme.c", "platform/ui_battle.c", "platform/json.c", "platform/ui_cards_data.c", "platform/ui_cards_deck_disc.c", "platform/ui_cards_shop_disc.c", "platform/ui_cards_duel_disc.c", "platform/card_back.c"],
    "menuedit": [],  # the test includes platform/menuedit.c, to reach its static snap
    "memcard_forms": ["platform/memcard.c", "platform/forms.c"],
    "dw3x": ["platform/forms.c"],
    "filekeep": [],  # the test includes platform/files.c
    "readahead": [],  # and this one platform/readahead.c
    "gte": [],
    "ff": [],  # the test includes platform/etc.c
    "tween": [],  # the test includes platform/tween.c, on a clock of its own
    "perf": ["platform/crash.c"],  # the test includes platform/perf.c
    "softvram": ["platform/gpu_draw.c", "platform/gpu_raster.c", "platform/gpu_cells.c", "platform/gpu_queue.c", "platform/gpu_card.c", "platform/gpu_hires.c", "platform/gpu_prims.c", "platform/gpu_packets.c", "platform/gpu_wide.c", "platform/gpu.c", "platform/card_back.c"],
    "technique_visuals": ["platform/technique_visuals.c"],
    "stagefx": ["platform/stagefx.c", "platform/json.c", "platform/mod_say.c"],
    "propcache": ["platform/json.c", "platform/mod_say.c"],  # the test includes platform/stagefx.c
    "spu": [],  # the test includes platform/spu.c; the reverb's part needs the disc's exe, and is run by hand
    "snd": [],  # the test includes platform/snd.c
    "options": ["platform/options.c"],
    "rando_battle": [],  # these include their platform/rando_*.c, over made-up tables
    "rando_party": [],
    "rando_economy": [],
    "rando_chests": [],
    "sources": None,
    "mods_doc": None,  # tools/test_mods_doc.py: the examples of docs/mods.md, by the built game when it is there
    "scene": ["platform/scene_lamp.c"],  # the test includes platform/scene.c
    "model_pics": ["platform/scene_pic.c", "platform/json.c"],  # the test includes platform/model_pics.c
    "renderers": ["platform/ui_gl.c", "platform/field_tiles.c", "platform/scene.c", "platform/scene_lamp.c", "platform/scene_pic.c", "platform/scene_shader.c"] + [f"platform/{d}/{p.name}" for d in ("gl", "d3d12") for p in sorted((NATIVE / "platform" / d).glob("*.c"))],
    "turns": ["platform/turns.c"],
    "hits": ["platform/hits.c"],
    "tamer": [],
    "tamer_screen": [],  # the test includes platform/ui_field_tamer.c, on a clock of its own
    "launch_slots": [],  # the test includes platform/launch_slots.c, to reach its static editor
}
# "renderers" is the one test that draws: needs a graphics card and --x64, so CI (which has none) leaves it out
BY_HAND = set() if build.X64 and not os.environ.get("CI") else {"renderers"}


def check_sources(work):
    """Every file of the platform layer through the compiler, as build.py compiles it."""
    dirs = ("", "gl", "d3d12") if build.X64 else ("", "gl")
    srcs = [p for d in dirs for p in sorted((NATIVE / "platform" / d).glob("*.c"))]
    flags = [f for f in build.PLATFORM_CFLAGS if f != "-c"]
    with ThreadPoolExecutor(4) as ex:
        out = list(ex.map(lambda s: build.run([*build.CC, *flags, "-Werror", "-fsyntax-only", "-I", work, s]), srcs))
    bad = [f"{s.relative_to(NATIVE)}\n{r.stderr[-800:]}" for s, r in zip(srcs, out) if r.returncode]
    return not bad, "\n".join(bad)


def idle_skills():
    """The skills of the Tamer's tree that no code asks for."""
    names = re.findall(r"^    S\((\w+),", (NATIVE / "include/native_tamer_tree.h").read_text("utf-8"), re.M)
    code = (NATIVE / "include/native.h").read_text("utf-8") + "".join(p.read_text("utf-8", "replace") for p in (NATIVE / "patches").rglob("*.patch"))
    return [n for n in names if not re.search(rf"\bNTS_{n}\b", code)] if names else ["the tree isn't read"]


def run_one(name, work):
    exe = work / f"test_{name}.exe"
    if name == "tamer" and idle_skills():
        return False, "skills without an effect: " + ", ".join(idle_skills())
    if name in ("launch_slots", "sources"):  # the manifest the build makes, found by the -I work below
        r = build.run([sys.executable, NATIVE / "tools/generate_launch_manifest.py", work / "launch_manifest.h"])
        if r.returncode != 0:
            return False, "no manifest:\n" +r.stderr[-1500:]
    if name == "sources":
        return check_sources(work)
    if name == "mods_doc":
        r = build.run([sys.executable, NATIVE / "tools/test_mods_doc.py"])
        return r.returncode == 0, "" if r.returncode == 0 else (r.stdout + r.stderr)[-1500:]
    cmd = [*build.CC, "-std=gnu11", "-Wno-everything", "-I", NATIVE / "platform", "-I", NATIVE / "include", f'-DNATIVE_DIR="{NATIVE.as_posix()}"', "-I", build.SDL / "include",
           "-include", "stdint.h", "-I", work, NATIVE / f"tools/test_{name}.c", *(NATIVE / s for s in TESTS[name]),
           f"-L{build.SDL / 'lib'}", "-lSDL3", "-lbcrypt", *(["-ldxguid"] if build.X64 else []), "-o", exe]
    r = build.run(cmd)
    if r.returncode != 0:
        return False, "does not build:\n" + r.stderr[-1500:]
    r = subprocess.run([str(exe)], cwd=work, capture_output=True, text=True, timeout=300)
    out = (r.stdout + r.stderr).strip().splitlines()
    return r.returncode == 0, "\n".join(out[-12:]) if r.returncode or os.environ.get("VERBOSE") else ""


def main():
    names = argv or [n for n in TESTS if n not in BY_HAND]
    for n in names:
        if n not in TESTS:
            sys.exit(f"no test {n}; they are: {', '.join(TESTS)}")
    failed = 0
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        shutil.copy2(build.SDL / "bin/SDL3.dll", work)
        shutil.copy2(NATIVE / "config/technique_visuals.ini", work / "shipped_technique_visuals.ini")
        shutil.copy2(NATIVE / "assets/stages.ini", work)
        shutil.copytree(NATIVE / "assets/effects", work / "effects")
        for n in names:
            ok, what = run_one(n, work)
            failed += not ok
            print(f"{'ok  ' if ok else 'FAIL'} {n}" + (f": {what}" if what else ""))
    print(f"{len(names) - failed}/{len(names)} passed")
    sys.exit(failed)


if __name__ == "__main__":
    main()
