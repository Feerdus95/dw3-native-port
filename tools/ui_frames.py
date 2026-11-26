"""The pixel-art panel frames of classic-edit's battle HUD (one texel an original pixel, drawn with nearest filtering):
stair-stepped cut corners; the portraits' and bodies' outline banded like the original message box's inner bar.

    python native/tools/ui_frames.py
"""
import struct
import zlib
from pathlib import Path

OUT = Path(__file__).resolve().parents[1] / "assets/ui/classic-edit/frames"
PANEL_TOP, PANEL_BOT, EDGE_IN, EDGE_HI = 0x10106A, 0x080841, 0x0008AC, 0x00C5FF
# from the middle row out, as a share of the half height (sampled from battle_message's frame, disc:battle/49)
BANDS = [(0.18, 0x00E6FF), (0.35, 0x209CDE), (0.53, 0x007BBD), (0.71, 0x005283), (2.0, 0x00395A)]
SHADOW = (0, 0, 0, 0xA0)


def rgba(c):
    return (c >> 16, c >> 8 & 255, c & 255, 255)


def mix(a, b, t):
    return tuple(round(x + (y - x) * t) for x, y in zip(rgba(a), rgba(b)))


def inside(x, y, w, h, cut):
    return 0 <= x < w and 0 <= y < h and min(x, w - 1 - x) + min(y, h - 1 - y) >= cut


def edge(x, y, w, h, cut):
    return inside(x, y, w, h, cut) and not all(inside(x + i, y + j, w, h, cut) for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1)))


def png(name, rows):
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))

    head = struct.pack(">IIBBBBB", len(rows[0]), len(rows), 8, 6, 0, 0, 0)
    body = zlib.compress(b"".join(b"\0" + bytes(v for p in row for v in p) for row in rows), 9)
    (OUT / name).write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", head) + chunk(b"IDAT", body) + chunk(b"IEND", b""))


def panel(name, w, h, cut):
    """w x h, with its shadow 2 pixels down and right"""
    def at(x, y):
        if edge(x, y, w, h, cut):
            u = abs(y + 0.5 - h / 2) / (h / 2)
            return rgba(next(c for lim, c in BANDS if u < lim))
        if inside(x, y, w, h, cut):
            if edge(x - 2, y - 2, w - 4, h - 4, cut - 1):
                return rgba(EDGE_IN)
            return mix(PANEL_TOP, PANEL_BOT, 1 - (x + 0.5) / w)
        return SHADOW if inside(x - 2, y - 2, w, h, cut) else (0, 0, 0, 0)

    png(name, [[at(x, y) for x in range(w + 2)] for y in range(h + 2)])


def badge(name, w, h, cut):
    png(name, [[rgba(EDGE_HI) if edge(x, y, w, h, cut) else rgba(PANEL_BOT) if inside(x, y, w, h, cut) else (0, 0, 0, 0)
                for x in range(w)] for y in range(h)])


def triangle(name, left, right, down):
    rows = [[mix(left, right, x / 6) if 3 - n <= x <= 3 + n else (0, 0, 0, 0) for x in range(7)] for n in range(4)]
    png(name, rows[::-1] if down else rows)


OUT.mkdir(exist_ok=True)
panel("enemy_body.png", 124, 44, 7)
panel("player_body.png", 124, 52, 7)
panel("enemy_portrait.png", 38, 44, 10)
panel("player_portrait.png", 38, 44, 10)
badge("matchup.png", 52, 11, 5)
triangle("up.png", 0x007128, 0x00C83E, False)
triangle("down.png", 0xB33716, 0xFF370D, True)
