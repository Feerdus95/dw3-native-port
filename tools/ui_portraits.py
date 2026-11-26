"""The battle HUD's portraits for classic-edit, cut from Digimon World DS sprite sheets (the main sprite's upper part,
its background removed), one cell per nameId of the game, all facing left. The pictures are not the port's to ship: they go into
assets/ui/classic-edit/local/ (ignored by git, left out of packages). Needs Pillow.

    python native/tools/ui_portraits.py "path/to/NDS Sprites"
"""
import sys
from collections import deque
from pathlib import Path

from PIL import Image

OUT = Path(__file__).resolve().parents[1] / "assets/ui/classic-edit/local"
UNIT, W, H, CUT = 4, 32, 38, 8  # texels an interface unit; the portrait's inside in units, its cut corners
# the portrait's view of a sprite: this share of its height from the top, at least this share of its width, centred on its
# top HEAD share; MARGIN texels over the head
TOP, WIDE, HEAD, MARGIN = 0.62, 0.65, 0.4, 4
# where the head isn't up there: the view's centre and its share of the height, as fractions of the sprite
FACE = {"039_PicoDevimon": (0.42, 0.6, 0.7), "077_Kunemon": (0.3, 0.55, 0.7), "089_Airdramon": (0.28, 0.64, 0.62),
        "209_Tylomon": (0.28, 0.72, 0.58), "263_Jureimon": (0.5, 0.64, 0.7)}
RIGHT = {"077_Kunemon", "086_Greymon", "195_MetalGreymon"}  # drawn facing right: mirrored to match the rest
# the game's nameId: the sheet (the game's names apart for partners, 1-55, and enemies; 251 the Flamedramon mod)
SHEETS = """
1:055_Kotemon 2:054_Bearmon 4:025_Agumon 5:026_V-mon 6:027_Guilmon 7:048_Renamon 8:031_Patamon 9:120_Dinohumon
10:121_Hookmon 11:122_Grizmon 12:086_Greymon 13:108_XV-mon 14:113_Growlmon 15:114_Kyubimon 16:094_Angemon
17:088_Devimon 18:109_Stingmon 19:208_Angewomon 20:238_Kyukimon 22:277_GrappLeomon 23:195_MetalGreymon
24:197_SkullGreymon 25:224_Paildramon 26:229_MegaloGrowlmon 27:231_Taomon 28:223_HolyAngemon 29:215_Vamdemon
30:198_MetalMamemon 32:203_Digitamamon 33:345_SlashAngemon 34:344_Cannondramon-1 36:309_WarGreymon
37:314_ImperialdramonDragon 38:323_Dukemon 39:326_Sakuyamon 41:310_MetalGarurumon 43:363_BlackWarGreymon
44:315_ImperialdramonFighter 45:333_BelialVamdemon 46:325_SaintGalgomon 47:365_GranKuwagamon 48:306_Hououmon
49:313_Omegamon 50:316_ImperaildramonPaladin 51:Beelzebumon 52:327_Diablomon 53:Agnimon 55:AncientGreymon
58:077_Kunemon 59:038_Bakumon 60:062_Ganimon 61:064_Gizamon 62:039_PicoDevimon 63:029_Betamon 64:095_Veggiemon
65:101_Kuwagamon 66:169_Yanmamon 67:128_Kiwimon 68:187_Dokugamon 69:053_Goblimon 71:135_Minotarumon
72:168_Flymon 73:166_Woodmon 74:087_Tyrannomon 75:244_Triceramon 76:089_Airdramon 77:103_Gekomon 78:157_Coelamon
79:097_Bakemon 80:274_Phantomon 81:099_Kokatorimon 82:125_Hanumon 83:158_Shellmon 84:153_Tortomon 85:164_Rukamon
87:155_Octomon 88:242_Hangyomon 89:207_TonosamaGekomon 90:090_Seadramon 92:200_Etemon 93:096_Ogremon
95:180_Golemon 97:268_Vademon 99:251_Mamemon 100:107_Guardromon 101:177_Thundermon 102:041_Hagurumon
103:176_Clockmon 104:199_Andromon 105:091_Numemon 106:098_Sukamon 107:264_Garbamon 108:119_Gokimon
109:102_Raremon 111:201_Megadramon 112:196_Monzaemon 113:178_Tankmon 114:179_Nanimon 115:189_Musyamon
116:115_Chrysalimon 117:167_Snimon 118:218_Blossomon 119:263_Jureimon 121:228_Mummymon 122:227_Archnemon
123:206_Ookuwamon 124:269_MetalTyranomon 127:236_MarineDevimon 128:212_Dagomon 129:211_MegaSeadramon
130:154_Ebidramon 131:117_Evilmon 133:279_Brachimon 134:147_Drimogemon 135:138_FlareLizamon 137:182_Mojyamon
138:159_Yukidarumon 139:136_Icemon 140:267_Giromon 141:362_Vikemon 142:281_Lynxmon 144:186_Devidramon
145:243_Chimeramon 146:329_Pukumon 147:359_MetalSeadramon 148:209_Tylomon 149:210_Anomalocarimon
150:226_Antiramon 151:299_HerculesKabuterimon 152:307_Pinnochimon 153:364_SkullMammon 154:360_Valkyrimon
155:216_LadyDevimon 156:301_MetalEtemon 158:330_Gryphomon 159:233_Infermon 160:260_Shadramon 161:335_Boltmon
162:304_Piemon 163:311_Mugendramon 164:312_VenomVamdemon 165:351_Apocalymon 166:317_Deathmon 167:305_Demon 168:332_Armagemon
169:171_RedVegiemon 170:101_Kuwagamon 171:169_Yanmamon 172:187_Dokugamon 173:053_Goblimon 174:135_Minotarumon
175:168_Flymon 176:166_Woodmon 177:244_Triceramon 178:089_Airdramon 179:274_Phantomon 180:099_Kokatorimon
181:153_Tortomon 182:207_TonosamaGekomon 183:090_Seadramon 185:151_Fugamon 186:268_Vademon 188:107_Guardromon
189:091_Numemon 190:091_Numemon 191:091_Numemon 192:091_Numemon 193:091_Numemon 194:102_Raremon 196:178_Tankmon
197:189_Musyamon 198:115_Chrysalimon 199:167_Snimon 200:218_Blossomon 201:263_Jureimon 203:211_MegaSeadramon
204:154_Ebidramon 205:117_Evilmon 206:147_Drimogemon 207:BlueMeramon 208:362_Vikemon 209:359_MetalSeadramon
210:210_Anomalocarimon 211:226_Antiramon 212:366_Pharaohmon 214:338_Zanbamon 215:319_HiAndromon
218:278_Knightmon 220:Bastemon 226:363_BlackWarGreymon 228:339_BlackSaintGalgomon
229:334_ImperialdramonDragonBlack 230:248_BlackMegaloGrowlmon 232:195_MetalGreymon 233:224_Paildramon
234:229_MegaloGrowlmon 235:223_HolyAngemon 236:231_Taomon 237:238_Kyukimon 239:277_GrappLeomon 251:288_Fladramon 217:221_Nanomon
"""


def main_sprite(path):
    """The top left of the large frames, with whatever detached pieces lie within its box"""
    im = Image.open(path).convert("RGBA")
    w, h = im.size
    px = im.load()
    bg = px[0, 0]
    if bg[3]:
        for y in range(h):
            for x in range(w):
                if sum(abs(px[x, y][i] - bg[i]) for i in range(3)) < 12:
                    px[x, y] = (0, 0, 0, 0)
    seen, parts = set(), []
    for y in range(h):
        for x in range(w):
            if px[x, y][3] < 128 or (x, y) in seen:
                continue
            seen.add((x, y))
            queue, points = deque([(x, y)]), []
            while queue:
                a, b = queue.popleft()
                points.append((a, b))
                for c in (a - 1, a, a + 1):
                    for d in (b - 1, b, b + 1):
                        if 0 <= c < w and 0 <= d < h and (c, d) not in seen and px[c, d][3] >= 128:
                            seen.add((c, d))
                            queue.append((c, d))
            xs, ys = [p[0] for p in points], [p[1] for p in points]
            box = (min(xs), min(ys), max(xs) + 1, max(ys) + 1)
            bw, bh = box[2] - box[0], box[3] - box[1]
            if not (bh <= 20 and bw >= 2.5 * bh):  # the name badges some sheets carry
                parts.append((points, box))
    big = max(len(p) for p, _ in parts)
    large = [part for part in parts if len(part[0]) >= 0.45 * big]
    top = min(box[1] for _, box in large)
    points, (x0, y0, x1, y1) = min((p for p in large if p[1][1] < top + 0.5 * (p[1][3] - p[1][1])), key=lambda p: p[1][0])
    keep = list(points)
    for other, (a, b, c, d) in parts:
        if len(other) >= 4 and len(other) < 0.45 * big and a >= x0 - 3 and b >= y0 - 3 and c <= x1 + 3 and d <= y1 + 3:
            keep += other
    out = Image.new("RGBA", im.size)
    dst = out.load()
    for p in keep:
        dst[p] = px[p]
    return out.crop(out.getbbox())


def cell(sprite, face=None):
    """The sprite's upper part, filling the portrait: from the top down, centred on what is up there (the head, as a
    rule); cut to the frame's stair-stepped corners"""
    cw, ch = W * UNIT, H * UNIT
    w, h = sprite.size
    k = ch / (h * face[2]) if face else cw / max(h * TOP * cw / ch, w * WIDE)
    alpha = sprite.getchannel("A").crop((0, 0, w, max(1, round(h * HEAD))))
    columns = [x for y in range(alpha.height) for x in range(w) if alpha.getpixel((x, y)) >= 128]
    middle = sum(columns) / len(columns) * k
    sw, sh = round(w * k), round(h * k)
    # enlarged in whole texels first, then brought to size: even pixels without blur
    n = int(k) + 1
    sprite = sprite.resize((w * n, h * n), Image.NEAREST).resize((sw, sh), Image.BOX)
    x = (cw - sw) // 2 if sw <= cw else -round(min(max(middle - cw / 2, 0), sw - cw))
    y = (ch - sh) // 2 if sh <= ch - MARGIN else MARGIN
    if face:
        x, y = round(cw / 2 - face[0] * sw), round(ch / 2 - face[1] * sh)
    out = Image.new("RGBA", (cw, ch))
    out.paste(sprite, (x, y))
    for uy in range(H):
        for ux in range(W):
            if min(ux, W - 1 - ux) + min(uy, H - 1 - uy) < CUT:
                out.paste((0, 0, 0, 0), (ux * UNIT, uy * UNIT, (ux + 1) * UNIT, (uy + 1) * UNIT))
    return out


def main():
    source = Path(sys.argv[1])
    pages = [Image.new("RGBA", (8 * W * UNIT, 8 * H * UNIT)) for _ in range(4)]
    cut, missing = {}, []
    entries = [e.split(":") for e in SHEETS.split()]
    for number, name in entries:
        if not (source / f"{name}.png").exists():
            missing.append(name)
            continue
        if name not in cut:
            sprite = main_sprite(source / f"{name}.png")
            cut[name] = cell(sprite.transpose(Image.FLIP_LEFT_RIGHT) if name in RIGHT else sprite, FACE.get(name))
        n = int(number)
        pages[n // 64].paste(cut[name], (n % 8 * W * UNIT, n % 64 // 8 * H * UNIT))
    OUT.mkdir(exist_ok=True)
    for i, page in enumerate(pages):
        page.save(OUT / f"portraits{i}.png")
    print(f"{OUT}: {len(entries) - len(missing)} portraits from {len(cut)} sheets")
    if missing:
        sys.exit(f"missing sheets: {', '.join(sorted(set(missing)))}")


if __name__ == "__main__":
    main()
