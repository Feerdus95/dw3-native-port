"""The options menu's button icons (platform/controls.c) from Xelu's free
prompts pack (CC0: https://github.com/haaldor/Xelu_prompts_SVG, its
exported_images_100.zip unpacked), scaled to 48 px into native/assets/prompts/:
<ps3|ps4|ps5|xbox360|xboxone|xboxseries|switch>_<SDL's name of the button>.png and key_<SDL scancode>.png.
The shoulders, the triggers and the dark pads' d-pad, start and back are drawn here instead: the pack's are dark grey with a
small grey letter, lost at the menus' 12 units. Light, with the pad's own shape and a letter as big as the button.
python native/tools/prompts.py [unpacked folder]      (no folder: only the drawn ones)"""
import sys
from pathlib import Path

from PIL import Image, ImageDraw

NATIVE = Path(__file__).resolve().parents[1]
OUT = NATIVE / "assets/prompts"
SIZE = 48

# SDL's gamepad buttons go by place (a the bottom one): each pad's own label there
PS = {"a": "Cross", "b": "Circle", "x": "Square", "y": "Triangle", "leftshoulder": "L1", "rightshoulder": "R1",
      "lefttrigger": "L2", "righttrigger": "R2"}
XBOX = {"a": "A", "b": "B", "x": "X", "y": "Y", "leftshoulder": "LB", "rightshoulder": "RB", "lefttrigger": "LT",
        "righttrigger": "RT"}
PADS = {
    "ps3": ("Others/PS3", "PS3_", {**PS, "back": "Select", "start": "Start"}),
    "ps4": ("Others/PS4", "PS4_", {**PS, "back": "Share", "start": "Options"}),
    "ps5": ("PS5", "PS5_", {**PS, "back": "Share", "start": "Options"}),
    "xbox360": ("Others/Xbox 360", "360_", {**XBOX, "back": "Back", "start": "Start"}),
    "xboxone": ("Others/Xbox One", "XboxOne_", {**XBOX, "back": "Windows", "start": "Menu"}),
    "xboxseries": ("Xbox Series", "XboxSeriesX_", {**XBOX, "back": "View", "start": "Menu"}),
    "switch": ("Switch", "Switch_", {"a": "B", "b": "A", "x": "Y", "y": "X", "back": "Minus", "start": "Plus",
                                     "leftshoulder": "LB", "rightshoulder": "RB", "lefttrigger": "LT",
                                     "righttrigger": "RT"}),
}
COMMON = {"leftstick": "Left_Stick_Click", "rightstick": "Right_Stick_Click", "dpup": "Dpad_Up",
          "dpdown": "Dpad_Down", "dpleft": "Dpad_Left", "dpright": "Dpad_Right", "dpad": "Dpad"}

# Xelu's key names to SDL scancodes (the USB ones), both sides' for Ctrl, Shift, Alt, Win
KEYS = {"Arrow_Up": [82], "Arrow_Down": [81], "Arrow_Left": [80], "Arrow_Right": [79], "Space": [44],
        "Enter": [40, 88], "Esc": [41], "Backspace": [42], "Tab": [43], "Minus": [45, 86], "Plus": [87],
        "Bracket_Left": [47], "Bracket_Right": [48], "Semicolon": [51], "Quote": [52], "Tilda": [53],
        "Mark_Left": [54], "Mark_Right": [55], "Slash": [56], "Asterisk": [85], "Caps_Lock": [57],
        "Print_Screen": [70], "Insert": [73], "Home": [74], "Page_Up": [75], "Del": [76], "End": [77],
        "Page_Down": [78], "Num_Lock": [83], "Ctrl": [224, 228], "Shift": [225, 229], "Alt": [226, 230],
        "Win": [227, 231]}
KEYS.update({chr(c): [4 + c - ord("A")] for c in range(ord("A"), ord("Z") + 1)})
KEYS.update({str(d): [30 + (d - 1) % 10] for d in range(10)})
KEYS.update({f"F{n}": [57 + n] for n in range(1, 13)})


def save(src, name):
    Image.open(src).convert("RGBA").resize((SIZE, SIZE), Image.LANCZOS).save(OUT / name, optimize=True)


LIGHT, SHADE, DARK = (236, 239, 247, 255), (190, 196, 214, 255), (20, 22, 34, 255)
EDGE, K = 2.5, 8  # the outline, in icon pixels; drawn K times bigger and scaled down
# the drawn letters, strokes in a box 1 wide and 1 high
LETTERS = {"L": [[(0, 0), (0, 1), (1, 1)]], "T": [[(0, 0), (1, 0)], [(.5, 0), (.5, 1)]], "Z": [[(0, 0), (1, 0), (0, 1), (1, 1)]],
           "1": [[(.1, .22), (.55, 0), (.55, 1)], [(.1, 1), (1, 1)]],
           "2": [[(0, .2), (.2, 0), (.8, 0), (1, .2), (1, .4), (0, 1), (1, 1)]],
           "R": [[(0, 1), (0, 0), (.75, 0), (1, .18), (1, .38), (.75, .55), (0, .55)], [(.5, .55), (1, 1)]],
           "B": [[(0, 0), (.72, 0), (.94, .14), (.94, .34), (.72, .47), (1, .62), (1, .86), (.76, 1), (0, 1), (0, 0)], [(0, .47), (.72, .47)]]}
# each pad's words (left shoulder, left trigger) and shapes: the box and the radii of its corners, from the top left round to the
# bottom left; the right ones are mirrored
SIDES = {"ps3": ("L1", "L2", (1, 10, 47, 38), (5, 5, 5, 5), (3, 2, 45, 46), (6, 6, 6, 6)),
         "ps4": ("L1", "L2", (1, 10, 47, 38), (15, 12, 4, 4), (3, 2, 45, 46), (6, 8, 15, 12)),
         "ps5": ("L1", "L2", (1, 10, 47, 38), (7, 7, 14, 14), (3, 2, 45, 46), (6, 8, 15, 12)),
         "xbox360": ("LB", "LT", (1, 10, 47, 38), (14, 4, 4, 8), (3, 2, 45, 46), (5, 7, 17, 8)),
         "xboxone": ("LB", "LT", (1, 10, 47, 38), (14, 4, 4, 8), (3, 2, 45, 46), (5, 7, 17, 8)),
         "xboxseries": ("LB", "LT", (1, 10, 47, 38), (14, 4, 4, 8), (3, 2, 45, 46), (17, 7, 5, 5)),
         "switch": ("L", "ZL", (1, 10, 47, 38), (20, 5, 5, 5), (3, 2, 45, 46), (16, 5, 5, 12))}


class Icon:
    def __init__(self):
        self.im = Image.new("RGBA", (SIZE * K, SIZE * K))
        self.d = ImageDraw.Draw(self.im)

    def shape(self, draw, shade=4):
        """draw(d, grow, colour): its outline, its lower edge in shade, its face"""
        low = Image.new("L", self.im.size)
        draw(ImageDraw.Draw(low), -EDGE, 255)
        draw(self.d, 0, DARK)
        draw(self.d, -EDGE, SHADE)
        up = Image.new("L", self.im.size)
        up.paste(low, (0, -int(shade * K)))
        self.im.paste(LIGHT, (0, 0), Image.composite(up, Image.new("L", up.size), low))

    def line(self, pts, w, col=DARK):
        p = [(x * K, y * K) for x, y in pts]
        self.d.line(p, col, int(w * K), joint="curve")
        for x, y in p:
            self.d.ellipse((x - w * K / 2, y - w * K / 2, x + w * K / 2, y + w * K / 2), col)

    def word(self, text, cx, cy, h, w=4.2):
        n, lw, gap = len(text), 11.5 if len(text) > 1 else 14, 7
        for i, c in enumerate(text):
            x = cx - (n * lw + (n - 1) * gap) / 2 + i * (lw + gap)
            for s in LETTERS[c]:
                self.line([(x + u * lw, cy - h / 2 + v * h) for u, v in s], w)

    def save(self, name):
        self.im.resize((SIZE, SIZE), Image.LANCZOS).save(OUT / name, optimize=True)


def corners(box, radii):
    def draw(d, grow, col):
        x0, y0, x1, y1 = ((box[0] - grow) * K, (box[1] - grow) * K, (box[2] + grow) * K, (box[3] + grow) * K)
        r = [max(q + grow, 1) * K for q in radii]
        d.polygon([(x0 + r[0], y0), (x1 - r[1], y0), (x1, y0 + r[1]), (x1, y1 - r[2]), (x1 - r[2], y1), (x0 + r[3], y1), (x0, y1 - r[3]),
                   (x0, y0 + r[0])], col)
        for q, cx, cy, a in ((r[0], x0 + r[0], y0 + r[0], 180), (r[1], x1 - r[1], y0 + r[1], 270), (r[2], x1 - r[2], y1 - r[2], 0),
                             (r[3], x0 + r[3], y1 - r[3], 90)):
            d.pieslice((cx - q, cy - q, cx + q, cy + q), a, a + 90, col)
    return draw


def several(*draws):
    def draw(d, grow, col):
        for f in draws:
            f(d, grow, col)
    return draw


def own():
    plus = several(corners((16, 2, 32, 46), (4,) * 4), corners((2, 16, 46, 32), (4,) * 4))
    for fam, (shoulder, trigger, sbox, sr, tbox, tr) in SIDES.items():
        for right in (0, 1):
            side = "right" if right else "left"
            for part, word, box, r, h in (("shoulder", shoulder, sbox, sr, 14), ("trigger", trigger, tbox, tr, 18)):
                i = Icon()
                i.shape(corners(box, (r[1], r[0], r[3], r[2]) if right else r))
                i.word(word.replace("L", "R", 1) if right else word, 24, (box[1] + box[3]) / 2 - 1, h)
                i.save(f"{fam}_{side}{part}.png")
    for fam in ("ps3", "ps4"):  # four separate arms, pointed to the middle
        def arms(d, grow, col):
            for turn in range(4):
                pts = [(16 - grow, 2 - grow), (32 + grow, 2 - grow), (32 + grow, 14 + grow * .4), (24, 22 + grow * 1.4), (16 - grow, 14 + grow * .4)]
                for _ in range(turn):
                    pts = [(48 - y, x) for x, y in pts]
                d.polygon([(x * K, y * K) for x, y in pts], col)
        i = Icon()
        i.shape(arms, 2)
        i.save(f"{fam}_dpad.png")
    for fam in ("switch", "xboxone", "xboxseries"):
        i = Icon()
        if fam == "xboxseries":
            i.d.ellipse((0, 0, SIZE * K - 1, SIZE * K - 1), DARK)
        i.shape(plus if fam != "xboxseries" else several(corners((17, 4, 31, 44), (4,) * 4), corners((4, 17, 44, 31), (4,) * 4)), 3)
        if fam == "switch":
            for turn in range(4):
                pts = [(24, 6), (28.5, 12), (19.5, 12)]
                for _ in range(turn):
                    pts = [(48 - y, x) for x, y in pts]
                i.d.polygon([(x * K, y * K) for x, y in pts], DARK)
        i.save(f"{fam}_dpad.png")

    def play(d, grow, col):
        d.polygon([(x * K, y * K) for x, y in ((8 - grow, 8 - grow * 1.6), (44 + grow * 2.2, 24), (8 - grow, 40 + grow * 1.6))], col)
    rays = [[(24, 2.5), (24, 8)], [(13.5, 4), (16.5, 9)], [(34.5, 4), (31.5, 9)]]
    bars = [[(14, y), (34, y)] for y in (3, 8.5)]
    for name, shape, lines in (("ps3_start", play, []), ("ps3_back", corners((3, 13, 45, 35), (3,) * 4), []),
                               ("ps4_start", corners((15, 13, 33, 47), (9,) * 4), bars), ("ps4_back", corners((15, 13, 33, 47), (9,) * 4), rays),
                               ("switch_start", several(corners((17, 3, 31, 45), (2,) * 4), corners((3, 17, 45, 31), (2,) * 4)), []),
                               ("switch_back", corners((3, 17, 45, 31), (2,) * 4), [])):
        i = Icon()
        i.shape(shape, 3)
        for s in lines:
            i.line(s, 5, DARK)
        for s in lines:
            i.line(s, 2.8, LIGHT)
        i.save(f"{name}.png")
    for fam in ("xboxone", "xboxseries"):
        i = Icon()
        i.shape(corners((2, 2, 46, 46), (22,) * 4))
        for y in (15, 23.5, 32):
            i.line([(14, y), (34, y)], 4)
        i.save(f"{fam}_start.png")
        i = Icon()
        i.shape(corners((2, 2, 46, 46), (22,) * 4))
        i.line([(19, 28), (12, 28), (12, 14), (29, 14), (29, 18)], 3.6)
        i.line([(19, 20.5), (36, 20.5), (36, 34), (19, 34), (19, 20.5)], 3.6)
        i.save(f"{fam}_back.png")


def main(pack):
    OUT.mkdir(parents=True, exist_ok=True)
    for fam, (folder, prefix, own) in PADS.items():
        for sdl, xelu in {**own, **COMMON}.items():
            save(pack / folder / f"{prefix}{xelu}.png", f"{fam}_{sdl}.png")
    for xelu, codes in KEYS.items():
        for code in codes:
            save(pack / "Keyboard & Mouse/Dark" / f"{xelu}_Key_Dark.png", f"key_{code}.png")
    own()
    print(f"OK {len(list(OUT.glob('*.png')))} icons in {OUT}")


if __name__ == "__main__":
    assert KEYS["A"] == [4] and KEYS["Z"] == [29] and KEYS["1"] == [30] and KEYS["0"] == [39] and KEYS["F12"] == [69]
    if len(sys.argv) > 2:
        sys.exit(__doc__)
    main(Path(sys.argv[1])) if len(sys.argv) == 2 else own()
