"""Official artwork -> portrait sprite in the DS look (64x76, ~20 colours, hard edges, 1 px outline).

    python tools/art2sprite.py Tuskmon.png [Quetzalmon.webp ...] [folder] [--bake]

The file name (without extension) is the Digimon's name as it is in portraits.json; every id with that
name gets the sprite (variants share it). Needs a cut-out (alpha) or a flat background (white, grey,
any colour touching the border): that one is removed by flood fill.
Options: --top F   share of the artwork's height kept from the top (default 0.55: head and chest;
                   1 = whole body)
         --roi x,y,w,h   crop box in the source (overrides --top)
         --colors N  palette size (default 20)      --flip   mirror the sprite (the game wants them facing left)
         --tol N     background tolerance (default 40)    --dry  write nothing    --preview DIR  4x PNGs
         --bake      bake the pages with the UI Studio CLI and re-index them (needs build-uiedit)
The sprites live in assets/ui/classic-edit/local/sprites (git-ignored); the pages are what ships.
"""
import json
import subprocess
import sys
from collections import deque
from pathlib import Path

from PIL import Image, ImageEnhance, ImageFilter

sys.path.insert(0, str(Path(__file__).resolve().parent))
import ui_portraits as U  # noqa: E402

W, H = 64, 76
EXT = {".png", ".webp", ".jpg", ".jpeg", ".jfif", ".bmp"}


def opt(name, default, cast=float):
    return cast(sys.argv[sys.argv.index(name) + 1]) if name in sys.argv else default


def cut_out(im, tol):
    """alpha as is when the artwork has one; otherwise the border colour is flooded away"""
    a = im.getchannel("A")
    if a.getextrema()[0] < 250:
        return im
    px, (w, h) = im.load(), im.size
    border = [px[x, y][:3] for x in range(w) for y in (0, h - 1)] + [px[x, y][:3] for y in range(h) for x in (0, w - 1)]
    bg = tuple(sorted(c[i] for c in border)[len(border) // 2] for i in range(3))
    near = lambda p: sum(abs(p[i] - bg[i]) for i in range(3)) <= tol * 3 // 2
    seen, todo = bytearray(w * h), deque((x, y) for x in range(w) for y in (0, h - 1))
    todo.extend((x, y) for y in range(h) for x in (0, w - 1))
    while todo:
        x, y = todo.popleft()
        if 0 <= x < w and 0 <= y < h and not seen[y * w + x] and near(px[x, y]):
            seen[y * w + x] = 1
            todo.extend(((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)))
    a = Image.frombytes("L", (w, h), bytes(0 if s else 255 for s in seen)).filter(ImageFilter.MinFilter(3))
    im = im.copy()
    im.putalpha(a)
    return im


def region(im, top):
    """the crop box: the artwork's upper part (or all of it), in the portrait's proportions"""
    mask = im.getchannel("A").point(lambda v: 255 if v >= 128 else 0)
    l, t, r, b = mask.getbbox()
    if top >= 1:
        w, h = max(r - l, (b - t) * W / H), max(b - t, (r - l) * H / W)
        cx, y0 = (l + r) / 2, (t + b) / 2 - h / 2
    else:
        h = (b - t) * top
        w, y0 = h * W / H, t
        head = mask.crop((l, t, r, t + max(1, int(h * 0.4)))).resize((r - l, 1), Image.Resampling.BOX).tobytes()  # centre on the head
        xs = [x for x, v in enumerate(head) if v]
        cx = l + (sum(xs) / len(xs) if xs and w < 0.7 * (r - l) else (r - l) / 2)  # a box that near the width: centre on the creature
    return (round(cx - w / 2), round(y0), round(cx + w / 2), round(y0 + h))


def pixelate(im, colors, box):
    inner = (W - 2, H - 2)  # the outline takes the last pixel on every side
    pad = Image.new("RGBA", (box[2] - box[0], box[3] - box[1]), (0, 0, 0, 0))
    pad.paste(im, (-box[0], -box[1]))
    r, g, b, a = pad.split()
    pre = Image.merge("RGBA", (*(Image.composite(c, Image.new("L", c.size, 0), a) for c in (r, g, b)), a))
    small = pre.resize(inner, Image.Resampling.BOX)
    r, g, b, a = small.split()
    a = a.point(lambda v: 255 if v >= 110 else 0)
    px, ap = small.load(), a.load()
    rgb = Image.new("RGB", inner)
    out = rgb.load()
    for y in range(inner[1]):
        for x in range(inner[0]):
            k = px[x, y][3] or 1  # un-premultiply
            out[x, y] = tuple(min(255, v * 255 // k) for v in px[x, y][:3])
    rgb = ImageEnhance.Contrast(ImageEnhance.Color(rgb).enhance(1.25)).enhance(1.1)
    q = rgb.quantize(colors, Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).convert("RGB")
    sprite = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    sprite.paste(Image.merge("RGBA", (*q.split(), a)), (1, 1))
    sp = sprite.load()
    ring = []
    for y in range(H):
        for x in range(W):
            if sp[x, y][3] == 0:
                near = [sp[x + dx, y + dy] for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)) if 0 <= x + dx < W and 0 <= y + dy < H and sp[x + dx, y + dy][3]]
                if near:
                    ring.append((x, y, tuple(sum(n[i] for n in near) // len(near) // 4 for i in range(3))))
    for x, y, c in ring:  # outline: the neighbours' colour, darkened
        sp[x, y] = (*c, 255)
    return sprite


def main():
    args = [a for i, a in enumerate(sys.argv[1:], 1) if not a.startswith("--") and not sys.argv[i - 1] in ("--top", "--roi", "--colors", "--tol", "--preview")]
    listing = U.THEME / "portraits.json"
    data = json.loads(listing.read_text(encoding="utf-8"))
    names = {e["name"].lower().replace(" ", ""): n for n, e in data["portraits"].items() for e in [e]}
    files = [f for a in args for f in (sorted(Path(a).iterdir()) if Path(a).is_dir() else [Path(a)]) if f.suffix.lower() in EXT]
    dry, flip = "--dry" in sys.argv, "--flip" in sys.argv
    for f in files:
        key = f.stem.lower().replace(" ", "")
        ids = [n for n, e in data["portraits"].items() if e["name"].lower().replace(" ", "") == key]
        if not ids:
            print(f"{f.name}: no Digimon called '{f.stem}' in portraits.json, skipped")
            continue
        im = cut_out(Image.open(f).convert("RGBA"), opt("--tol", 40))
        roi = opt("--roi", None, lambda s: tuple(int(v) for v in s.split(",")))
        box = (roi[0], roi[1], roi[0] + roi[2], roi[1] + roi[3]) if roi else region(im, opt("--top", 0.55))
        sprite = pixelate(im, opt("--colors", 20, int), box)
        if flip:
            sprite = sprite.transpose(Image.FLIP_LEFT_RIGHT)
        name = f"{int(ids[0]):03d}_{data['portraits'][ids[0]]['name'].replace(' ', '')}.png"
        print(f"{f.name}: ids {','.join(ids)} -> {name}, crop {box}")
        if "--preview" in sys.argv:
            d = Path(opt("--preview", "", str))
            d.mkdir(parents=True, exist_ok=True)
            sprite.resize((W * 4, H * 4), Image.Resampling.NEAREST).save(d / name)
        if dry:
            continue
        U.OUT.mkdir(parents=True, exist_ok=True)
        sprite.save(U.OUT / name)
        for n in ids:
            data["portraits"][n].update(src=name, x=0, y=0, zoom=2.0, flip=False)
    if not dry:
        tmp = listing.with_suffix(".tmp")
        tmp.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8", newline="\n")
        tmp.replace(listing)
        editor = U.NATIVE / "build-uiedit/dw3uiedit.exe"
        if "--bake" in sys.argv:
            subprocess.run([str(editor), "--bake-portraits", str(U.THEME)], check=True)
            U.pack()


if __name__ == "__main__":
    main()
