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
    "gym_train": (0xA00, press("cross", "cross", "cross", "cross", ("cross", 200)), 3),
    "naming_keyboard": (0xB00, press("cross", "cross"), 1),
    "name_choice": (0x500, press(*["cross"] * 12, ("start", 60), "cross", "cross", "cross"), 3),
    "load_files": (0xC00, press("cross", "cross"), 2),
    "load_move": (0xC00, press("cross", ("left", 60), ("left", 60), ("right", 60), ("right", 60)), 3),
    "save_move": (0xC00, press("cross", ("left", 60), ("left", 60)), 3, ["--arg", "-2147483648"]),
    # the save screen's pages; the card's last save is in the first page's third slot
    "save_next": (0xC00, press("cross", ("right", 60)), 1, ["--arg", "-2147483648"]),
    "save_wrap": (0xC00, press("cross", ("left", 60), ("left", 60), ("left", 60)), 1, ["--arg", "-2147483648"]),
    "save_slot2": (0xC00, press(("down", 60), "cross"), 1, ["--arg", "-2147483648"]),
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
    "lab_entries": (0xD00, press("down", "cross", "cross", "cross", "cross"), 2),
    "lab_chart_pick": (0xD00, press("down", ("down", 60), "cross", "cross", ("r1", 60), ("r1", 60), ("left", 60), "cross"), 1),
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
# the stages' own menus and questions: the mode of each stage, the event that opens it
STAGE_MENUS = {515: (8, 9, 1510), 518: (1512, 1514, 1516), 529: (1518, 1520), 531: (1522,), 629: (1602, 1604), 640: (1616, 1618)}
for mode, events in STAGE_MENUS.items():
    for event in events:
        SCREENS["event_%d" % event] = (mode, press(), 1, ["--event", str(event)])
        SCREENS["event_%d_next" % event] = (mode, press("cross", "cross"), 1, ["--event", str(event)])
SCREENS["map_edge"] = (0x1000, field_menu(2, *[("right", 8)] * 40, *[("up", 8)] * 30), 1)
SCREENS["lobby_status"] = (515, press(*[("down", 30)] * 6, "cross"), 1, ["--event", "8"])
SCREENS["card_rename"] = (0x1300, press(("down", 40), ("down", 40), "cross", "cross", ("down", 40), "cross"), 1)
SCREENS["digilog"] = (0x1000, field_menu(6), 1)
SCREENS["digilog_entry"] = (0x1000, field_menu(6, "cross"), 1)
# Sewers, West Sector: Lisa calls for help, in the scene message box
SCREENS["sewers_lisa"] = (596, press(("down", 1200), ("cross", 200), ("down", 200)), 5, ["--event", "530"])

UNCOVERED = "battle and its menus, battle report, card battle, field dialogs, inn, battle transition"


def run(name, exe, args):
    mode, (buttons, end), shots, *extra = SCREENS[name]
    where = os.path.join(OUT, name)
    shutil.rmtree(where, ignore_errors=True)
    os.makedirs(where)
    frames = [end + 100 - args.every * i for i in range(shots * (100 // args.every) if args.every < 100 else shots)]
    env = dict(os.environ, DW3_DATA=os.path.join(ROOT, "data"), DW3_UI_THEME=args.theme, DW3_PRESS=buttons,
               DW3_DUMP="%d:%d:%d" % (args.every, min(frames) // args.every * args.every, end + 100), DW3_EXIT=str(end + 101),
               SDL_AUDIODRIVER="dummy", SDL_AUDIO_DRIVER="dummy")
    with open(os.path.join(where, "log.txt"), "w") as log:
        try:
            subprocess.run([exe, "--field", str(mode), "--dev-party", *(extra[0] if extra else [])], cwd=where, env=env, stdout=log, stderr=log,
                           timeout=240)
        except subprocess.TimeoutExpired:
            pass
    for vram in glob.glob(os.path.join(where, "vram_*.bmp")):
        os.remove(vram)
    return name, sorted(glob.glob(os.path.join(where, "window_*.bmp")))[-len(frames):]


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("names", nargs="*")
    ap.add_argument("--theme", default="classic")
    ap.add_argument("--aspect", default="16:9", choices=["16:9", "4:3"])
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--out", help="the captures' folder, for two runs at once (build/screens)")
    ap.add_argument("--every", type=int, default=100, help="vsyncs between a screen's captures; below 100, proportionally more of them")
    ap.add_argument("--x64", action="store_true", help="the exe of build-x64")
    args = ap.parse_args()
    global OUT
    OUT = os.path.abspath(args.out) if args.out else OUT
    if args.list:
        print(" ".join(SCREENS), "\nwithout a route:", UNCOVERED)
        return 0
    names = args.names or list(SCREENS)
    if set(names) - set(SCREENS):
        sys.exit("unknown screen: " + " ".join(set(names) - set(SCREENS)))
    # a copy of the exe with its own native.ini, so the player's is never touched
    exe_dir = os.path.join(OUT, "exe")
    os.makedirs(exe_dir, exist_ok=True)
    for path in glob.glob(os.path.join(ROOT, "build-x64" if args.x64 else "build", "*")):
        if path.endswith((".exe", ".dll", ".fill")):
            shutil.copy2(path, exe_dir)
    with open(os.path.join(exe_dir, "native.ini"), "w") as ini:
        ini.write("widescreen = %d\nfullscreen = 0\nscale = 2\njournal = 1\n" % (args.aspect == "16:9"))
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
