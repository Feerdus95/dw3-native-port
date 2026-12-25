"""The pixel-art frames of classic-edit's battle screens (one texel an original pixel, drawn with "filter": "nearest"):
stair-stepped cut corners at 45 degrees, never antialiased; panels outlined in bands like the original message box's inner bar.
Every PNG of assets/ui/classic-edit/frames is made here but chevron.png (drawn by hand); the cursor is the game's own,
"disc:cursor/ball", read from the player's disc.

    python native/tools/ui_frames.py [out_dir]

The pieces, each writing <name> and giving back its rows (lists of RGBA tuples):
  panel(name, w, h, cut)            the HUD's panel, w x h, and its shadow 2 down and right (the image is w+2 x h+2)
  panel_hole(name, w, h, cut, hole) a panel with a transparent window hole = (x, y, w, h, cut), an EDGE_IN lip round it
  ring(name, hw, hh, t, hcut)       a frame t thick on all four sides round a hw x hh window (the camera's)
  bar(name, w, h, cut, top, bot, rim) a row's highlight: a 1-pixel rim and a top-to-bottom fill, for a "nine" (slice cut+1)
  rule(name, w, colors)             a divider, a row per colour; stretched in x
  strip(name, frames)               frames of one size side by side ("frames": {"grid": [N, 1]})
  digilog()                         the Digilog's badges, tag, boxes, picture frame and tick
  blast()                           the blast gauge's sparks and bolts, and its button's
  minimap()                         the field map's frames, panels and signs (the original theme's signs too)
"""
import math
import random
import struct
import sys
import zlib
from pathlib import Path

OUT = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[1] / "assets/ui/classic-edit/frames"
PANEL_TOP, PANEL_BOT, EDGE_IN, EDGE_HI = 0x10106A, 0x080841, 0x0008AC, 0x00C5FF
# from the middle row out, as a share of the half height (sampled from battle_message's frame, disc:battle/49)
BANDS = [(0.18, 0x00E6FF), (0.35, 0x209CDE), (0.53, 0x007BBD), (0.71, 0x005283), (2.0, 0x00395A)]
SHADOW = (0, 0, 0, 0xA0)
CLEAR = (0, 0, 0, 0)
# a selected row (tokens.json sel_top, sel_bot, sel_rim), a disabled one selected (sel_off_*), the divider (rule_*)
SEL_TOP, SEL_BOT, SEL_RIM = 0x2030D0, 0x0008AC, 0x00C5FF
OFF_TOP, OFF_BOT, OFF_RIM = 0x3A3E58, 0x22243A, 0x8890A8
RULE_DARK, RULE_HI = 0x000029, 0x2A3CB8
DONE_RIM, DONE_RIM_HI = 0x34F0A8, 0x34F0A8 # the Digilog's done entries


def rgba(c):
    return (c >> 16, c >> 8 & 255, c & 255, 255)


def mix(a, b, t):
    return tuple(round(x + (y - x) * t) for x, y in zip(rgba(a), rgba(b)))


def lerp(c, d, t):
    return tuple(round(a + (b - a) * t) for a, b in zip(c, d))


def inside(x, y, w, h, cut):
    """in the w x h box whose corners are cut by a 45-degree stair of cut pixels"""
    return 0 <= x < w and 0 <= y < h and min(x, w - 1 - x) + min(y, h - 1 - y) >= cut


def edge(x, y, w, h, cut):
    return inside(x, y, w, h, cut) and not all(inside(x + i, y + j, w, h, cut) for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1)))


def png(name, rows):
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))

    head = struct.pack(">IIBBBBB", len(rows[0]), len(rows), 8, 6, 0, 0, 0)
    body = zlib.compress(b"".join(b"\0" + bytes(v for p in row for v in p) for row in rows), 9)
    (OUT / name).write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", head) + chunk(b"IDAT", body) + chunk(b"IEND", b""))
    return rows


def band(y, h):
    """the outline's colour at row y: bright in the middle, dark at the top and bottom (the original message box)"""
    u = abs(y + 0.5 - h / 2) / (h / 2)
    return rgba(next(c for lim, c in BANDS if u < lim))


def fill(x, w):
    return mix(PANEL_TOP, PANEL_BOT, 1 - (x + 0.5) / w)


def panel_rows(w, h, cut):
    """w x h, with its shadow 2 pixels down and right: banded outline, a pixel of fill, an EDGE_IN line, a left-to-right fill"""
    def at(x, y):
        if edge(x, y, w, h, cut):
            return band(y, h)
        if inside(x, y, w, h, cut):
            if edge(x - 2, y - 2, w - 4, h - 4, cut - 1):
                return rgba(EDGE_IN)
            return fill(x, w)
        return SHADOW if inside(x - 2, y - 2, w, h, cut) else CLEAR

    return [[at(x, y) for x in range(w + 2)] for y in range(h + 2)]


def panel(name, w, h, cut):
    return png(name, panel_rows(w, h, cut))


def panel_hole(name, w, h, cut, hole):
    """a panel with a transparent window; no shadow falls into it (it would make the top and left lips look thicker)"""
    hx, hy, hw, hh, hc = hole

    def at(x, y):
        if inside(x - hx, y - hy, hw, hh, hc):
            return CLEAR
        if edge(x, y, w, h, cut):
            return band(y, h)
        if inside(x, y, w, h, cut):
            if inside(x - hx + 1, y - hy + 1, hw + 2, hh + 2, hc + 1) or edge(x - 2, y - 2, w - 4, h - 4, cut - 1):
                return rgba(EDGE_IN)
            return fill(x, w)
        return SHADOW if inside(x - 2, y - 2, w, h, cut) else CLEAR

    return png(name, [[at(x, y) for x in range(w + 2)] for y in range(h + 2)])


def ring(name, hw, hh, t=4, hcut=3):
    """the window sits at (t, t); outline, fill and the window's EDGE_IN lip. The outer cut is t + hcut so the stairs run
    parallel. The image is hw + 2t + 2 by hh + 2t + 2 (the shadow)"""
    w, h, cut = hw + 2 * t, hh + 2 * t, hcut + t

    def layer(x, y):  # 0 the outline, t-1 the lip, t the window
        k = 0
        while k < t and inside(x - k - 1, y - k - 1, w - 2 * k - 2, h - 2 * k - 2, cut - k - 1):
            k += 1
        return k

    def at(x, y):
        if not inside(x, y, w, h, cut):
            return SHADOW if inside(x - 2, y - 2, w, h, cut) and not inside(x - 2 - t, y - 2 - t, hw, hh, hcut) else CLEAR
        k = layer(x, y)
        if k >= t:
            return CLEAR
        if k == 0:
            return band(y, h)
        if k == t - 1:
            return rgba(EDGE_IN)
        return fill(x, w)

    return png(name, [[at(x, y) for x in range(w + 2)] for y in range(h + 2)])


def bar(name, w, h, cut, top=SEL_TOP, bot=SEL_BOT, rim=SEL_RIM):
    return png(name, [[rgba(rim) if edge(x, y, w, h, cut) else mix(top, bot, (y - 1) / max(1, h - 3)) if inside(x, y, w, h, cut) else CLEAR
                       for x in range(w)] for y in range(h)])


def rule(name, w, colors=(RULE_DARK, RULE_HI)):
    return png(name, [[rgba(c)] * w for c in colors])


def strip(name, frames):
    h = len(frames[0])
    assert all(len(f) == h and len(f[0]) == len(frames[0][0]) for f in frames), "frames of different sizes"
    return png(name, [sum((f[y] for f in frames), []) for y in range(h)])


def badge(name, w, h, cut):
    png(name, [[rgba(EDGE_HI) if edge(x, y, w, h, cut) else rgba(PANEL_BOT) if inside(x, y, w, h, cut) else CLEAR
                for x in range(w)] for y in range(h)])


def triangle(name, left, right, down):
    rows = [[mix(left, right, x / 6) if 3 - n <= x <= 3 + n else CLEAR for x in range(7)] for n in range(4)]
    png(name, rows[::-1] if down else rows)


# --- the HUD ---
def hud():
    panel("enemy_body.png", 124, 44, 7)
    panel("player_body.png", 124, 52, 7)
    panel("enemy_portrait.png", 38, 44, 10)
    panel("player_portrait.png", 38, 44, 10)
    badge("matchup.png", 52, 11, 5)
    triangle("up.png", 0x007128, 0x00C83E, False)
    triangle("down.png", 0xB33716, 0xFF370D, True)


# --- turn_order: the four turns, a foot under the camera's frame, a slot a turn and the pointer from one to the next ---
def turns():
    w, h = 114, 30  # 116 x 32 with the shadow, at x202 y141 (tr)

    def at(x, y):
        for inset, cut, c in ((3, 4, 0x0E0E5C), (2, 5, EDGE_IN), (1, 5, PANEL_BOT), (0, 6, RULE_DARK)):
            if inside(x - inset, y - inset, w - 2 * inset, h - 2 * inset, cut):
                return rgba(EDGE_HI if x in (0, w - 1) and 9 <= y <= h - 10 else c)
        return (0, 0, 20, 150) if inside(x - 2, y - 2, w, h, 6) else CLEAR

    png("turns_body.png", [[at(x, y) for x in range(w + 2)] for y in range(h + 2)])
    for name, s, rim, back in (("now", 22, 0xFFD65A, 0x060A48), ("me", 18, 0x40D8FF, 0x060A48), ("foe", 18, 0xFF6048, 0x3C0814)):
        png(f"turns_{name}.png", [[rgba(back) if inside(x - 1, y - 1, s - 2, s - 2, 1) else rgba(rim) if inside(x, y, s, s, 2) else CLEAR
                                   for x in range(s)] for y in range(s)])
    png("turns_next.png", [[rgba(0xBDD8FF) if x == min(y, 6 - y) else CLEAR for x in range(4)] for y in range(7)])


# --- shared by every menu: the camera, the bottom band, the selection, the divider ---
def kit():
    ring("view.png", 100, 60, t=4, hcut=3)  # 110 x 70 at x204 y72 (tr): window x208 y76 100x60
    ring("view_glass.png", 100, 60, t=6, hcut=2)  # 114 x 74 at x202 y70 over the game's own view sprite (104 x 64 at x206 y74): its cut corners still cover the sprite's square ones
    panel("band.png", 298, 38, 7)  # 300 x 40 at x11 y190 (tc): message, description
    panel("band_help.png", 298, 20, 5)  # 300 x 22 at x11 y208 (tc): the commands' help
    bar("sel_bar.png", 32, 14, 3)
    bar("sel_bar_off.png", 32, 14, 3, OFF_TOP, OFF_BOT, OFF_RIM)
    rule("rule.png", 8)


# --- the command and confused menus: 80 wide, 6 and 7 rows ---
def commands():
    for n in (6, 7):
        panel(f"g1_cmd{n}.png", 80, 15 * n + 13, 7)


# --- techniques and items: rows sunk into the panel ---
def lists():
    def wells(name, y0, n, w=160, h=120):
        rows = panel_rows(w, h, 6)
        for i in range(n):
            top = y0 + 14 * i
            for y in range(top, top + 14):
                for x in range(7, 7 + 146):
                    if min(x - 7, 7 + 145 - x) + min(y - top, top + 13 - y) < 2:
                        continue
                    r, g, b, a = rows[y][x]
                    rows[y][x] = (round(r * .72), round(g * .72), round(b * .80), a)
        png(name, rows)

    wells("g2_list_techs.png", 15, 6)
    wells("g2_list_items.png", 5, 7)


# --- the partners: the switch menu's cards, the right column's lists, the pair panel, the partner info, the 9x9 icons ---
CARD_W, CARD_H, CARD_CUT = 172, 46, 7
PORT_X, PORT_Y, PORT_W, PORT_H, PORT_CUT = 3, 3, 34, 40, 6
DARK = 0x000029


def partners():
    def card(name, top, bot, line, ptop, pbot, pline):
        """body and portrait in one frame: the selection lights both (fill, inner line and the window's rim)"""
        def at(x, y):
            if edge(x, y, CARD_W, CARD_H, CARD_CUT):
                return band(y, CARD_H)
            if inside(x, y, CARD_W, CARD_H, CARD_CUT):
                if edge(x - PORT_X, y - PORT_Y, PORT_W, PORT_H, PORT_CUT):
                    return rgba(pline)
                if inside(x - PORT_X, y - PORT_Y, PORT_W, PORT_H, PORT_CUT):
                    return mix(ptop, pbot, (y - PORT_Y) / (PORT_H - 1))
                if edge(x - 2, y - 2, CARD_W - 4, CARD_H - 4, CARD_CUT - 1):
                    return rgba(line)
                if top is None:
                    return fill(x, CARD_W)
                return mix(top, bot, (y - 1) / (CARD_H - 3))
            return SHADOW if inside(x - 2, y - 2, CARD_W, CARD_H, CARD_CUT) else CLEAR

        png(name, [[at(x, y) for x in range(CARD_W + 2)] for y in range(CARD_H + 2)])

    def box(fill_c, hi, mark=()):
        f = [[CLEAR] * 9 for _ in range(9)]
        for y in range(1, 8):
            for x in range(9):
                if inside(x, y - 1, 9, 7, 1):
                    f[y][x] = rgba(DARK) if edge(x, y - 1, 9, 7, 1) else rgba(hi) if y == 2 else rgba(fill_c)
        for x, y, c in mark:
            f[y][x] = rgba(c)
        return f

    card("g3_card.png", None, None, EDGE_IN, 0x0C0C50, 0x05052E, EDGE_IN)
    card("g3_card_sel.png", SEL_TOP, SEL_BOT, SEL_RIM, 0x2A3CE0, 0x10189C, SEL_RIM)
    card("g3_card_off.png", OFF_TOP, OFF_BOT, OFF_RIM, 0x464A66, 0x2A2C44, OFF_RIM)
    for n in range(1, 5):
        panel(f"g3_list_{n}.png", 166, 15 * n + 13, 6)  # the right column: rows of 152 at +7
    panel("g3_pair_1.png", 166, 43, 6)
    panel("g3_pair_2.png", 166, 72, 6)
    panel("g3_info.png", 142, 155, 7)
    # 0 well, 1 hurt, 2 down, 3 with a status, 4 a pair technique, 5 switch; all on one baseline, no shadow
    well = box(0x00B8E0, 0xC8F8FF)
    hurt = box(0xD8C020, 0xFFF4A0)
    down = box(0x585868, 0x9898A8, [(x, y, 0xFF3020) for x, y in ((3, 3), (5, 3), (4, 4), (3, 5), (5, 5))])
    status = box(0x9040D0, 0xE0B0FF, [(4, 3, 0xFFFFFF), (4, 4, 0xFFFFFF), (4, 6, 0xFFFFFF)])
    gem = [[CLEAR] * 9 for _ in range(9)]
    for y in range(9):
        for x in range(9):
            d = abs(x - 4) + abs(y - 4)
            if d == 4:
                gem[y][x] = rgba(DARK)
            elif d < 4:
                gem[y][x] = rgba(0xFFD0E0 if (x < 4 and y < 4 and d == 3) or (x, y) == (3, 3) else 0xF02868 if y < 5 else 0xA01048)
    swap = [[CLEAR] * 9 for _ in range(9)]
    for x, y in ((1, 2), (2, 2), (3, 2), (4, 2), (5, 2), (6, 2), (7, 2), (6, 1), (6, 3), (5, 0), (5, 4),
                 (1, 6), (2, 6), (3, 6), (4, 6), (5, 6), (6, 6), (7, 6), (2, 5), (2, 7), (3, 4), (3, 8)):
        swap[y][x] = rgba(0x80E0FF)
    strip("g3_icons9.png", [well, hurt, down, status, gem, swap])


# --- the report and the Scan panel ---
FLASH_TO = 0x5A8CFF  # the level-up flash: toward a light blue
FLASH = [0, .35, .7, 1, .7, .35, .7, 1, .7, .5, .35]  # per blink step 1..11
# the portrait's well takes the fill of the original's frame (disc:report/31), whose isometric base is drawn in it
WELL, WELL_RIM = 0x080841, 0x0008AC
FOCUS, GLOW = 0x83F6BD, (0x5A, 0x8C, 0xFF, 0x48)  # the selected portrait: the original's target brackets (disc:report/36), a light


def report_scan():
    def flash_panel(name, w, h, cut, well=None, lip=True):
        """panel() in 12 frames: 0 plain, 1..11 the level-up flash; well = (x, y, w, h, cut), a dark inset (the portrait);
        lip=False leaves out the EDGE_IN line, for a row whose text needs the height"""
        def at(x, y, k):
            f = 0 if k == 0 else FLASH[k - 1]
            if edge(x, y, w, h, cut):
                return lerp(band(y, h), rgba(0xFFFFFF), f * 0.8)
            if inside(x, y, w, h, cut):
                if well:
                    wx, wy, ww, wh, wc = well
                    if edge(x - wx, y - wy, ww, wh, wc):
                        return rgba(WELL_RIM)
                    if inside(x - wx, y - wy, ww, wh, wc):
                        return rgba(WELL)
                if lip and edge(x - 2, y - 2, w - 4, h - 4, cut - 1):
                    return lerp(rgba(EDGE_IN), rgba(FLASH_TO), f)
                return lerp(fill(x, w), rgba(FLASH_TO), f * 0.6)
            return SHADOW if inside(x - 2, y - 2, w, h, cut) else CLEAR

        strip(name, [[[at(x, y, k) for x in range(w + 2)] for y in range(h + 2)] for k in range(12)])

    def cursor_ring(c, w=24, cut=7):
        """the report's slot cursor, a frame of it: a ring and a fainter one inside"""
        return [[rgba(c) if edge(x, y, w, w, cut) else (*rgba(c)[:3], 144) if edge(x - 1, y - 1, w - 2, w - 2, cut - 1) else CLEAR
                 for x in range(w)] for y in range(w)]

    def well_in(x, y, ww, wh, wc):
        """in the well's inside (its rim left out), the well being ww x wh with cut wc and x, y from its inside's corner"""
        return inside(x + 1, y + 1, ww, wh, wc) and not edge(x + 1, y + 1, ww, wh, wc)

    def brackets(w, h, d):
        """the original's double corner brackets, d pixels in from a w x h box: an L 7 long and one 4 long 3 inside it"""
        def on(x, y):
            x, y = min(x, w - 1 - x) - d, min(y, h - 1 - y) - d
            return (x == 0 and 0 <= y < 7) or (y == 0 and 0 <= x < 7) or (x == 3 and 3 <= y < 7) or (y == 3 and 3 <= x < 7)
        return [[rgba(FOCUS) if on(x, y) else CLEAR for x in range(w)] for y in range(h)]

    flash_panel("g4_rp_card.png", 123, 47, 7, well=(3, 3, 38, 41, 3))
    flash_panel("g4_rp_slot.png", 171, 15, 4, lip=False)
    png("g4_rp_glow.png", [[GLOW if well_in(x, y, 38, 41, 3) else CLEAR for x in range(36)] for y in range(39)])
    strip("g4_rp_focus.png", [brackets(36, 39, d) for d in (1, 2, 3, 2)])
    strip("g4_rp_cursor.png", [cursor_ring(c) for c in (0xFFFFFF, 0xBDF4FF, 0x00E6FF, 0xBDF4FF)])
    # the slot's: a pixel round the row (cut 4), so its stairs run parallel to the row's
    strip("g4_rp_rowcur.png", [cursor_ring(c, 16, 5) for c in (0xFFFFFF, 0xBDF4FF, 0x00E6FF, 0xBDF4FF)])
    panel("g4_scan_body.png", 166, 137, 7)
    panel("g4_scan_body_c.png", 166, 110, 7)
    panel("g4_scan_body_c2.png", 166, 124, 7)  # with the steal row
    panel("g4_rp_header.png", 126, 21, 5)
    panel("g4_rp_header_one.png", 94, 21, 5)
    panel("g4_rp_header_solo.png", 58, 21, 5)


def digilog():
    """the Digilog's pieces: kind badges (24 x 16, slice 5, drawn 12 high), the place's tag (an accent bar at its left), the reward's box (24 x 20), the
    picture's frame and the done tick"""
    def chip(name, w, h, cut, border, top, bot, accent=None):
        def at(x, y):
            if not inside(x, y, w, h, cut):
                return CLEAR
            if edge(x, y, w, h, cut):
                return rgba(border)
            if accent is not None and 2 <= x < 4 and 2 <= y < h - 2:
                return rgba(accent)
            return mix(top, bot, (y - 1) / max(1, h - 3))
        return png(name, [[at(x, y) for x in range(w)] for y in range(h)])

    chip("dl_chip_main.png", 24, 16, 2, EDGE_HI, SEL_TOP, SEL_BOT)
    chip("dl_chip_side.png", 24, 16, 2, OFF_RIM, OFF_TOP, OFF_BOT)
    chip("dl_chip_done.png", 24, 16, 2, DONE_RIM, 0x10523F, 0x08342F)
    chip("dl_tag.png", 24, 16, 2, RULE_HI, RULE_DARK, RULE_DARK, accent=EDGE_HI)
    chip("dl_box.png", 24, 20, 2, RULE_HI, 0x08083A, RULE_DARK)
    chip("dl_box_done.png", 24, 20, 2, 0x568F80, 0x08342F, RULE_DARK)
    # the picture's frame: square, 2 px, all of it outside the picture (nothing of the picture can cross it)
    png("dl_view.png", [[rgba(RULE_HI) if min(x, y, 5 - x, 5 - y) == 0 else rgba(RULE_DARK) if min(x, y, 5 - x, 5 - y) == 1 else CLEAR
                         for x in range(6)] for y in range(6)])
    tick = ["..........", "........g.", ".......gg.", "......gg..", ".g...gg...", ".gg.gg....", "..ggg.....", "...g......"]
    # the picture's place when the field has none yet: the original's corner to corner lines, stretched to the frame
    cw, ch = 64, 50
    png("dl_cross.png", [[rgba(0x32328B) if abs(x * (ch - 1) - y * (cw - 1)) < cw or abs(x * (ch - 1) - (ch - 1 - y) * (cw - 1)) < cw else rgba(0x080841)
                           for x in range(cw)] for y in range(ch)])
    png("dl_tick.png", [[rgba(DONE_RIM_HI) if c == "g" else CLEAR for c in row] for row in tick])



def minimap():
    """the minimap's: its frames (the window is the map: 72 x 54, and the whole map's 214 and 280 x 168), the whole map's panels and the legend's
    signs; the original theme's signs (assets/ui/classic) are the glyphs platform/ui_minimap.c draws on its map"""
    ring("mm_ring.png", 72, 54)
    for name, w in (("mm_full", 214), ("mm_wide", 280)):
        ring(f"{name}_ring.png", w, 168)
        panel(f"{name}_panel.png", w + 20, 224, 7)
        panel(f"{name}_panel2.png", w + 20, 234, 7)  # with the legend in two rows

    def inside(kind, reach, dx, dy):
        if kind == "ladder":  # rails and three rungs
            return abs(dy) <= 2.8 and abs(dx) <= 1.8 and (abs(dx) >= 0.95 or (dy + 2.8) % 1.9 < 0.75)
        return (max(abs(dx) / 0.775, abs(dy), (abs(dx) + abs(dy)) / 1.65) if kind == "card" else
                max(abs(dx) / 0.72, abs(dy)) if kind == "box" else
                abs(dx) + abs(dy) if kind == "diamond" else
                max(-dy / 0.75, abs(dx) * 1.75 + dy) if kind == "down" else
                (dx * dx + dy * dy) ** 0.5) <= reach

    def sign(name, parts, size=8, k=6):
        """parts: (kind, reach in units, colour), one over the other, k pixels a unit, edges smoothed"""
        def at(x, y):
            out, alpha = (0, 0, 0), 0
            for kind, reach, c in parts:
                n = sum(inside(kind, reach, (x + (i + 0.5) / 4) / k - size / 2, (y + (j + 0.5) / 4) / k - size / 2) for j in range(4) for i in range(4))
                if n:
                    out, alpha = (lerp(out, rgba(c)[:3], n / 16) if alpha else rgba(c)[:3]), max(alpha, n * 255 // 16)
            return (*out, alpha)

        png(name, [[at(x, y) for x in range(size * k)] for y in range(size * k)])

    sign("mm_exit.png", [("diamond", 3.5, RULE_DARK), ("diamond", 2.5, 0xFFD84A)])
    sign("mm_person.png", [("disc", 2.2, RULE_DARK), ("disc", 1.5, 0xFFFFFF)])
    sign("mm_goal.png", [("disc", 3.7, RULE_DARK), ("disc", 3, 0xFF7028), ("disc", 1.4, 0xFFFFFF)])
    sign("mm_climb.png", [("box", 3.5, RULE_DARK), ("ladder", 0, 0x40E2C4)])  # as platform/ui_minimap.c's smooth_step
    sign("mm_drop.png", [("down", 3.6, RULE_DARK), ("down", 2.5, 0xBA8CFF)])

    ink = {"k": rgba(0x180839), "y": rgba(0xFFDE00), "r": rgba(0xDE0000), "w": rgba(0xFFFFFF), "b": rgba(0x0094CE), "g": rgba(0x00E6A0), "v": rgba(0xBE78FF), ".": CLEAR}
    for name, rows in (("exit", ["..k..", ".kyk.", "kyyyk", ".kyk.", "..k.."]), ("person", ["kkkk", "kwwk", "kwwk", "kkkk"]),
                       ("goal", ["..kkk..", ".krrrk.", "krwwwrk", "krwwwrk", "krwwwrk", ".krrrk.", "..kkk.."]),
                       ("climb", ["kkkkk", "kgkgk", "kgggk", "kgkgk", "kgggk", "kgkgk", "kkkkk"]), ("drop", ["kkkkk", "kvvvk", ".kvk.", "..k.."])):
        (OUT.parents[1] / "classic/frames").mkdir(parents=True, exist_ok=True)
        png(f"../../classic/frames/mm_{name}.png", [[ink[c] for c in row] for row in rows])

def blast():
    """the blast gauge, after the original's (disc:battle/51-58: sparks while it charges, orange and white bolts once full): a texel a unit,
    each strip a loop. blast_charge.png 8 x (50 x 6), over the bar; blast_bolts.png 16 x (66 x 20), the bar at (8, 8); blast_key.png
    16 x (31 x 23), the button's middle at (17.5, 13.5): its light and the bolt that reaches it from the bar, and blast_key_sparks.png, what goes over it"""
    rnd = random.Random(2003)
    white, pale, orange, dark = 0xFFFFFF, 0xFFE0B0, 0xFFA030, 0x9A4A00
    heat = [white, 0xFFF6A0, 0xFFD040, 0xFF9020, 0xD04800]  # a spark from its birth to its end

    def dot(img, x, y, c, a=255):
        x, y = math.floor(x), math.floor(y)
        if 0 <= y < len(img) and 0 <= x < len(img[0]):
            img[y][x] = (*rgba(c)[:3], a)

    def bolt(img, pts, shade=True):
        """a broken line through pts, its colour changing along it, with a dark pixel under it here and there"""
        n = 0
        for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
            steps = max(1, round(max(abs(x1 - x0), abs(y1 - y0))))
            c = rnd.choice((white, white, pale, orange))
            for i in range(steps):
                x, y = x0 + (x1 - x0) * i / steps, y0 + (y1 - y0) * i / steps
                if shade and n % 3 == 0 and 0 <= round(y) + 1 < len(img) and img[round(y) + 1][round(x)][3] == 0:
                    dot(img, round(x), round(y) + 1, dark)
                dot(img, round(x), round(y), orange if (n // 4) % 4 == 3 else c)
                n += 1

    def sparks(frames, born):
        """born: (frame, x, y, dx, dy, life): they fly, cool down and fall a little; the loop closes on itself"""
        n = len(frames)
        for at, x, y, dx, dy, life in born:
            for i in range(life):
                f, u = frames[(at + i) % n], i / life
                px, py, c = x + dx * i, y + dy * i + 0.02 * i * i, heat[int(u * len(heat))]
                dot(f, px, py, c, 255 if u < 0.7 else 170)
                if i == 1:  # a star as it leaves, as the original's
                    for ex, ey in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                        dot(f, px + ex, py + ey, 0xFFD040)

    def blank(w, h, n):
        return [[[CLEAR] * w for _ in range(h)] for _ in range(n)]

    frames = blank(50, 6, 8)
    for _ in range(26):
        at, x, y, c = rnd.randrange(8), rnd.randrange(1, 46), rnd.randrange(1, 5), rnd.choice((white, 0xFFFFA0, 0xFFFF50))
        star = rnd.random() < 0.35
        for i in range(4):
            f = frames[(at + i) % 8]
            dot(f, x + i, y, c, 255 if i < 3 else 150)
            if star and i in (1, 2):
                for ex, ey in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    dot(f, x + i + ex, y + ey, 0xE0D040)
    strip("blast_charge.png", frames)

    frames = blank(66, 20, 16)
    for k, f in enumerate(frames):
        for s in range(3):
            pts, x = [], 8
            while x < 57:
                swing = math.sin(x / 6.5 + s * 2.1 + k * math.pi / 4) * (2.6 if s < 2 else 1.4)
                pts.append((x, 10.5 + swing + rnd.uniform(-1.2, 1.2)))
                x += rnd.randrange(3, 7)
            pts.append((57, 10.5))
            bolt(f, pts)
        if k % 3 != 2:  # one that leaps out of the bar and back
            x, side = rnd.randrange(10, 44), rnd.choice((-1, 1))
            base, top = 10.5 + 2.5 * side, 10.5 + side * rnd.uniform(5, 6.5)
            bolt(f, [(x, base), (x + 2, (base + top) / 2), (x + 4, top), (x + 8, top - side), (x + 10, base)], shade=False)
    sparks(frames, [(rnd.randrange(16), rnd.uniform(9, 56), 8 if up else 13, rnd.uniform(-0.5, 0.5), rnd.uniform(-0.75, -0.35) if up else rnd.uniform(0.2, 0.45),
                     rnd.randrange(7, 12)) for up in [True] * 20 + [False] * 8])
    strip("blast_bolts.png", frames)

    light, over = blank(31, 23, 16), blank(31, 23, 16)
    for k in range(16):
        beat = 0.5 + 0.5 * math.cos(k * math.pi / 8)
        for y in range(23):
            for x in range(31):
                d = max(abs(x - 17), abs(y - 13)) * 0.6 + math.hypot(x - 17, y - 13) * 0.4
                r = 5.4 + 0.8 * beat
                if d <= r:
                    light[k][y][x] = (*rgba(0xFFF0A0 if d > r - 1 else 0xFF8A10)[:3], 235)
                elif d <= r + 1.2:
                    light[k][y][x] = (*rgba(0xFF6A00)[:3], 110)
        bolt(light[k], [(0, 11), (3, 11 + rnd.uniform(-3, 3)), (7, 12 + rnd.uniform(-3, 3)), (11, 13)])  # from the bar to the button
        if k % 2:
            bolt(light[k], [(0, 12), (5, 12 + rnd.uniform(-3, 3)), (11, 14)])
        a0 = rnd.uniform(0, 6.28)  # bolts round the button's edge
        for part in range(2):
            a = [a0 + part * math.pi + i * 0.42 for i in range(5)]
            bolt(over[k], [(17 + math.cos(v) * rnd.uniform(5.6, 7.4), 13 + math.sin(v) * rnd.uniform(5.4, 6.4)) for v in a], shade=False)
    born = []
    for i in range(30):
        a = rnd.uniform(-0.9, 4.04)  # to the sides and down: the numbers are above
        born.append((rnd.randrange(16), 17 + math.cos(a) * 6, 13 + math.sin(a) * 5, math.cos(a) * 0.65, math.sin(a) * 0.35 - 0.05, rnd.randrange(6, 11)))
    sparks(over, born)
    for f in light + over:
        f[:7] = [[CLEAR] * 31 for _ in range(7)]
    for name, f in (("blast_key", light), ("blast_key_sparks", over)):
        strip(name + ".png", f)
        strip(f"../../classic/frames/{name}.png", f)


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    hud()
    kit()
    turns()
    commands()
    lists()
    partners()
    report_scan()
    digilog()
    minimap()
    blast()
