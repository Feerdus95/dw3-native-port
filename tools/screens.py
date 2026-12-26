#!/usr/bin/env python3
"""Every screen reachable by a script, captured into one sheet: build/screens/sheet.png.

    python tools/screens.py [name ...] [--aspect 4:3] [--theme classic-edit] [--list]

Runs build/dw2003.exe hidden from the sound card, --dev-party filling the party, at most 4 at a time. A screen is a
row of SCREENS: the mode, the buttons to get there and the vsyncs to capture. Needs Pillow and the extracted data/."""
import argparse
import glob
import os
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "build", "screens")


def press(*steps):
    """"cross" or ("cross", gap): one button after another, the first at vsync 320, 130 apart"""
    at, out = 320, []
    for step in steps:
        button, gap = step if isinstance(step, tuple) else (step, 130)
        out.append("%d:%s" % (at, button))
        at += gap
    return ",".join(out), at


MENU = ["triangle", ("down", 30), ("down", 30), ("down", 30), ("down", 60)]  # the field menu, on STATUS

def field_menu(row, *then):
    """the field menu's row (0 ITEMS, 1 SORT, 2 MAP, 3 TECHNIQUES, 4 STATUS, 5 CARD FOLDERS, 6 QUIT) chosen"""
    return press("triangle", *[("down", 30)] * row, "cross", *then)


# name: mode, (DW3_PRESS, the vsync after the last one), captures before it
SCREENS = {
    "sort": (0x1000, field_menu(1), 1),
    "sort_pick": (0x1000, field_menu(1, "cross"), 1),
    "map": (0x1000, field_menu(2), 1),
    "techs": (0x1000, field_menu(3, "cross"), 1),
    "techs_list": (0x1000, field_menu(3, "cross", "cross"), 1),
    "equip": (0x1000, field_menu(4, "cross", ("down", 60), "cross", "cross"), 2),
    "card_folders": (0x1000, field_menu(5), 1),
    "item_weapons": (0x1000, press(("down", 40), "cross"), 1),
    "lab_type": (0xD00, press("down", "cross", "cross", "cross", "cross"), 2),
    "lab_details": (0xD00, press("cross", "circle"), 2),
    "shop_sell": (0xF00, press(("down", 40), "cross", "cross"), 2),
    "card_booster": (0x1300, press(("down", 40), "cross", "cross"), 2),
    "card_edit": (0x1300, press(("down", 40), ("down", 40), "cross", "cross"), 2),
    "deck_cards": (0x400, press("cross", "cross", "cross"), 3),
    "album_card": (0x1200, press("cross", "cross"), 1),
    "gym_menu": (0xA00, press("cross", "cross", "cross"), 3),
    "naming_keyboard": (0xB00, press("cross", "cross"), 1),
    "name_choice": (0x500, press(*["cross"] * 12, ("start", 60), "cross", "cross", "cross"), 3),
    "load_files": (0xC00, press("cross", "cross"), 2),
    "title": (0xE00, press(), 1),
    "items": (0x1000, press(), 1),
    "item_list": (0x1000, press("cross"), 1),
    "menu": (0x1000, press("triangle"), 1),
    "status": (0x1000, press(*MENU, "cross", "cross"), 1),
    "digivolve": (0x1000, press(*MENU, "cross", "cross", "cross"), 1),
    "digivolve_entry": (0x1000, press(*MENU, "cross", "cross", "cross", "right", "cross"), 1),
    "digivolve_techs": (0x1000, press(*MENU, "cross", "cross", "cross", "right", "cross", ("down", 60), "cross"), 1),
    "lab": (0xD00, press(), 1),
    "lab_switch": (0xD00, press("cross", "cross"), 2),
    "lab_digivolve": (0xD00, press("down", "cross", "cross"), 1),
    "lab_load": (0xD00, press("down", "cross", "cross", "down", "cross", "cross"), 3),
    "lab_chart": (0xD00, press("down", ("down", 60), "cross", "cross"), 1),
    "shop": (0xF00, press(), 1),
    "shop_buy": (0xF00, press("cross", "cross"), 2),
    "name": (0x500, press(), 1),
    "name_keyboard": (0x500, press(*["cross"] * 12), 1),
    "naming": (0xB00, press(), 1),
    "gym": (0xA00, press(), 1),
    "load": (0xC00, press(), 1),
    "deck": (0x400, press(), 1),
    "album": (0x1200, press(), 1),
    "card_shop": (0x1300, press(), 1),
    "card_shop_buy": (0x1300, press("cross", "cross"), 2),
}
# no script gets there yet: listed on the sheet so they never pass as looked at
UNCOVERED = "battle and its menus, battle report, card battle, field dialogs and stage menus, inn, battle transition"


def run(name, exe, args):
    mode, (buttons, end), shots = SCREENS[name]
    where = os.path.join(OUT, name)
    shutil.rmtree(where, ignore_errors=True)
    os.makedirs(where)
    frames = [end + 100 - 100 * i for i in range(shots)]
    env = dict(os.environ, DW3_DATA=os.path.join(ROOT, "data"), DW3_UI_THEME=args.theme, DW3_PRESS=buttons,
               DW3_DUMP="100:%d:%d" % (min(frames) // 100 * 100, end + 100), DW3_EXIT=str(end + 101),
               SDL_AUDIODRIVER="dummy", SDL_AUDIO_DRIVER="dummy")
    with open(os.path.join(where, "log.txt"), "w") as log:
        try:
            subprocess.run([exe, "--field", str(mode), "--dev-party"], cwd=where, env=env, stdout=log, stderr=log,
                           timeout=240)
        except subprocess.TimeoutExpired:
            pass
    for vram in glob.glob(os.path.join(where, "vram_*.bmp")):
        os.remove(vram)
    return name, sorted(glob.glob(os.path.join(where, "window_*.bmp")))[-shots:]


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("names", nargs="*")
    ap.add_argument("--theme", default="classic")
    ap.add_argument("--aspect", default="16:9", choices=["16:9", "4:3"])
    ap.add_argument("--list", action="store_true")
    args = ap.parse_args()
    if args.list:
        print(" ".join(SCREENS), "\nwithout a route:", UNCOVERED)
        return 0
    names = args.names or list(SCREENS)
    if set(names) - set(SCREENS):
        sys.exit("unknown screen: " + " ".join(set(names) - set(SCREENS)))
    # a copy of the exe with its own native.ini, so the player's is never touched
    exe_dir = os.path.join(OUT, "exe")
    os.makedirs(exe_dir, exist_ok=True)
    for path in glob.glob(os.path.join(ROOT, "build", "*")):
        if path.endswith((".exe", ".dll", ".fill")):
            shutil.copy2(path, exe_dir)
    with open(os.path.join(exe_dir, "native.ini"), "w") as ini:
        ini.write("widescreen = %d\nfullscreen = 0\nscale = 2\n" % (args.aspect == "16:9"))
    exe = os.path.join(exe_dir, "dw2003.exe")
    with ThreadPoolExecutor(4) as pool:
        results = list(pool.map(lambda n: run(n, exe, args), names))
    tiles = []
    for name, shots in results:
        for path in shots or [None]:
            tile = Image.new("RGB", (432, 256), (255, 0, 255))
            if path:
                picture = Image.open(path).convert("RGB")
                picture.thumbnail((428, 240))
                tile.paste(picture, (2, 14))
            ImageDraw.Draw(tile).text((4, 1), name if path else name + ": NO CAPTURE", fill=(0, 0, 0))
            tiles.append(tile)
    sheet = Image.new("RGB", (432 * 4, 256 * ((len(tiles) + 3) // 4) + 14), (40, 40, 40))
    for i, tile in enumerate(tiles):
        sheet.paste(tile, (432 * (i % 4), 256 * (i // 4)))
    ImageDraw.Draw(sheet).text((4, sheet.height - 13), "without a route: " + UNCOVERED, fill=(255, 255, 0))
    sheet.save(os.path.join(OUT, "sheet.png"))
    print(os.path.join(OUT, "sheet.png"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
