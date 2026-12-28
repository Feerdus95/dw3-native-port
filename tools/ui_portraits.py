"""The battle HUD's portraits for classic-edit: cuts the main sprite out of Digimon World DS sprite sheets (its background
removed) into assets/ui/classic-edit/local/sprites/, lists every battle Digimon with a first framing (its upper part) in
portraits.json, and has the UI Studio compose portraits/portraits0-3.uit from it. portraits.json is then edited by hand in the
UI Studio (Battle portraits): entries already there are kept (--reset starts over). The pictures are not the port's to
ship: local/ (the sprites) is ignored by git and left out of packages; portraits/ (the composed pages, 256 colours each) is the theme's.
Needs Pillow and the built UI Studio. --pack composes the pages again, after a change of portraits.json or of a sprite by other means.

    python native/tools/ui_portraits.py "path/to/NDS Sprites" [--reset]
    python native/tools/ui_portraits.py --pack
"""
import json
import subprocess
import sys
from collections import deque
from pathlib import Path

from PIL import Image

NATIVE = Path(__file__).resolve().parents[1]
THEME = NATIVE / "assets/ui/classic-edit"
OUT = THEME / "local/sprites"
CW, CH = 128, 152  # the portrait's cell in texels, as the UI Studio composes it
# the portrait's view of a sprite: this share of its height from the top, at least this share of its width, centred on its
# top HEAD share; MARGIN texels over the head
TOP, WIDE, HEAD, MARGIN = 0.62, 0.65, 0.4, 4
# where the head isn't up there: the view's centre and its share of the height, as fractions of the sprite
FACE = {"039_PicoDevimon": (0.42, 0.6, 0.7), "077_Kunemon": (0.3, 0.55, 0.7), "089_Airdramon": (0.28, 0.64, 0.62),
        "209_Tylomon": (0.28, 0.72, 0.58), "263_Jureimon": (0.5, 0.64, 0.7)}
RIGHT = {"077_Kunemon", "086_Greymon", "195_MetalGreymon"}  # drawn facing right: mirrored to match the rest
# the game's nameId: the sheet (the game's names apart for partners, 1-55, and enemies; 251 the Flamedramon mod)
# the names the game shows, by nameId
NAMED = """
1:Kotemon 2:Kumamon 4:Agumon 5:Veemon 6:Guilmon 7:Renamon 8:Patamon 9:Dinohumon 10:Hookmon 11:Grizzmon 12:Greymon
13:ExVeemon 14:Growlmon 15:Kyubimon 16:Angemon 17:Devimon 18:Stingmon 19:Angewomon 20:Kyukimon 22:GrapLeomon
23:MetalGreymon 24:SkullGreymon 25:Paildramon 26:WarGrowlmon 27:Taomon 28:MagnaAngemon 29:Myotismon 30:MetalMamemon
32:Digitamamon 33:GuardiAngemon 34:Cannondramon 36:WarGreymon 37:Imperialdramon 38:Gallantmon 39:Sakuyamon
41:MetalGarurumon 43:BK_WarGreymon 44:Imperialdramon-F 45:MaloMyotismon 46:MegaGargomon 47:GranKuwagamon 48:Phoenixmon
49:Omnimon 50:Imperialdramon-P 51:Beelzemon 52:Diaboromon 53:Agunimon 55:AncientGreymon 58:Kunemon 59:Tapirmon
60:Crabmon 61:Gizamon 62:DemiDevimon 63:Betamon 64:Vegiemon 65:Kuwagamon 66:Yanmamon 67:Kiwimon 68:Dokugumon
69:Goburimon 71:Minotarumon 72:Flymon 73:Woodmon 74:Tyrannomon 75:Triceramon 76:Airdramon 77:Gekomon 78:Coelamon
79:Bakemon 80:Phantomon 81:Kokatorimon 82:Apemon 83:Shellmon 84:Tortomon 85:Dolphmon 87:Octomon 88:Divermon
89:ShogunGekomon 90:Seadramon 92:Etemon 93:Ogremon 95:Rockmon 97:Vademon 99:Mamemon 100:Guardromon 101:Thundermon
102:Hagurumon 103:Clockmon 104:Andromon 105:Numemon 106:Sukamon 107:Garbagemon 108:Roachmon 109:Raremon 111:Megadramon
112:Monzaemon 113:Tankmon 114:Nanimon 115:Musyamon 116:Kurisarimon 117:Snimon 118:Blossomon 119:Cherrymon 121:Mummymon
122:Arukenimon 123:Okuwamon 124:MetalTyrannomon 127:MarineDevimon 128:Dragomon 129:MegaSeadramon 130:Ebidramon
131:Vilemon 133:Brachiomon 134:Drimogemon 135:Flarerizamon 137:Mojyamon 138:Frigimon 139:Icemon 140:Giromon
141:Vikemon 142:Lynxmon 144:Devidramon 145:Kimeramon 146:Pukumon 147:MetalSeadramon 148:Tylomon 149:Scorpiomon
150:Antylamon 151:H-Kabuterimon 152:Puppetmon 153:SkullMammothmon 154:Valkyrimon 155:LadyDevimon 156:MetalEtemon
158:Gryphonmon 159:Infermon 160:Shadramon 161:Boltmon 162:Piedmon 163:Machinedramon 164:VenomMyotismon 165:Apokarimon
166:Ghoulmon 167:Creepymon 168:Armageddemon 169:RedVegiemon 170:Kuwagamon 171:Yanmamon 172:Dokugumon 173:Goburimon
174:Minotarumon 175:Flymon 176:Woodmon 177:Triceramon 178:Airdramon 179:Phantomon 180:Kokatorimon 181:Tortomon
182:ShogunGekomon 183:Seadramon 185:Fugamon 186:Vademon 188:Guardromon 189:Numemon 190:Numemon 191:Numemon 192:Numemon
193:Numemon 194:Raremon 196:Tankmon 197:Musyamon 198:Kurisarimon 199:Snimon 200:Blossomon 201:Cherrymon
203:MegaSeadramon 204:Ebidramon 205:Vilemon 206:Drimogemon 207:BlueMeramon 208:Vikemon 209:MetalSeadramon
210:Scorpiomon 211:Antylamon 212:Pharaohmon 214:Zanbamon 215:HiAndromon 217:Datamon 218:Knightmon 220:Persiamon
226:BK_WarGreymon 228:BK_MegaGargomon 229:BK_Imperialdramon 230:BK_WarGrowlmon 232:MetalGreymon 233:Paildramon
234:WarGrowlmon 235:MagnaAngemon 236:Taomon 237:Kyukimon 239:GrapLeomon 251:Fladramon
"""
NAMES = {n: s.replace("_", " ") for n, s in (e.split(":") for e in NAMED.split())}
# the battle Digimon without a sheet there: a picture is chosen for them in the UI Studio
MISSING = """
3:Monmon 21:Armormon 31:Kabuterimon 35:Marsmon 40:Seraphimon 42:Rosemon 54:BladeGarurumon 238:Armormon 70:Baronmon 231:BK_KingNumemon 227:BK_Seraphimon 219:Bulbmon 240:Cardmon 241:Cardmon 242:Cardmon 243:Cardmon 244:Cardmon 245:Cardmon 246:Cardmon 247:Cardmon 110:Cyclonemon 195:Cyclonemon 125:Deltamon 222:Fujinmon 225:Galacticmon 249:Galacticmon 250:Galacticmon 120:Gargoylemon 86:Gesomon 157:KingEtemon 98:Maildramon 187:Maildramon 91:Mammothmon 184:Mammothmon 213:MasterTyrannomon 136:Meramon 96:Quetzalmon 221:Raidenmon 224:Raijinmon 143:SkullMeramon 132:SkullSatamon 223:Suijinmon 94:Tuskmon 248:Vemmon 216:WaruMonzaemon 126:Whamon 202:Whamon
"""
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


# Where the sheet's background is a colour of the Digimon too, and went with it: the colour to put back, the box of the cut sprite
# whose enclosed gaps it fills, and a point in each gap there that is one. MetalSeadramon's outlines are the black of its sheet:
# only what is wide enough is a gap
MEND = {"313_Omegamon": ((255, 255, 255), (0, 0, 114, 154), ((35, 31), (78, 30), (80, 31))),
        "332_Armagemon": ((255, 255, 255), (24, 92, 56, 128), ((35, 115),)),
        "315_ImperialdramonFighter": ((240, 248, 248), (33, 58, 48, 76), ()),
        "359_MetalSeadramon": ((0, 0, 0), None, ())}


def mend(sprite, name):
    if name not in MEND:
        return sprite
    colour, box, gaps = MEND[name]
    px, (w, h) = sprite.load(), sprite.size
    clear = {(x, y) for y in range(-2, h + 2) for x in range(-2, w + 2) if not (0 <= x < w and 0 <= y < h and px[x, y][3] >= 128)}
    if box is None:
        wide = set()
        for x, y in clear:
            block = {(x + i, y + j) for i in range(3) for j in range(3)}
            if block <= clear:
                wide |= block
        fill = clear - wide
    else:
        fill, seen = set(), set()
        for start in clear:
            if start in seen:
                continue
            seen.add(start)
            region, todo = {start}, [start]
            while todo:
                x, y = todo.pop()
                for p in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                    if p in clear and p not in seen:
                        seen.add(p)
                        region.add(p)
                        todo.append(p)
            if all(box[0] <= x < box[2] and box[1] <= y < box[3] for x, y in region) and not region.intersection(gaps):
                fill |= region
    for x, y in fill:
        if 0 <= x < w and 0 <= y < h:
            px[x, y] = (*colour, 255)
    return sprite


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


def framing(sprite, face=None, mirrored=False):
    """x, y, zoom: the sprite's upper part filling the portrait, centred on what is up there (the head, as a rule)"""
    if mirrored:
        sprite = sprite.transpose(Image.FLIP_LEFT_RIGHT)
    w, h = sprite.size
    k = CH / (h * face[2]) if face else CW / max(h * TOP * CW / CH, w * WIDE)
    alpha = sprite.getchannel("A").crop((0, 0, w, max(1, round(h * HEAD))))
    columns = [x for y in range(alpha.height) for x in range(w) if alpha.getpixel((x, y)) >= 128]
    middle = sum(columns) / len(columns) * k
    sw, sh = w * k, h * k
    x = (CW - sw) / 2 if sw <= CW else -min(max(middle - CW / 2, 0), sw - CW)
    y = (CH - sh) / 2 if sh <= CH - MARGIN else MARGIN
    if face:
        x, y = CW / 2 - face[0] * sw, CH / 2 - face[1] * sh
    return {"x": round(x), "y": round(y), "zoom": round(k, 4), "flip": mirrored}


def pack():
    """the pages composed from portraits.json and local/sprites (the UI Studio writes them as .uit: platform/ui_doc_tex.c)"""
    editor = NATIVE / "build-uiedit/dw3uiedit.exe"
    if not editor.exists():
        sys.exit("build the UI Studio (tools/build_uiedit.py) to make the portraits' pages")
    subprocess.run([str(editor), "--bake-portraits", str(THEME)], check=True)


def main():
    if "--pack" in sys.argv:
        return pack()
    source = Path(sys.argv[1])
    listing = THEME / "portraits.json"
    old = {}
    if listing.exists() and "--reset" not in sys.argv:
        old = json.loads(listing.read_text(encoding="utf-8"))["portraits"]
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT.parent / "source.txt").write_text(str(source.resolve()), encoding="utf-8")
    cut, absent, entries = {}, [], {}
    for number, name in (e.split(":") for e in SHEETS.split()):
        if name not in cut:
            if not (source / f"{name}.png").exists():
                absent.append(name)
                continue
            cut[name] = mend(main_sprite(source / f"{name}.png"), name)
            cut[name].save(OUT / f"{name}.png")
        shown = name.split("_", 1)[-1].replace("-1", "")
        entries[number] = {"name": NAMES.get(number, shown), "src": f"{name}.png", **framing(cut[name], FACE.get(name), name in RIGHT)}
    for number, name in (e.split(":") for e in MISSING.split()):
        entries.setdefault(number, {"name": name.replace("_", " "), "src": ""})
    entries.update(old)
    entries = dict(sorted(entries.items(), key=lambda e: int(e[0])))
    tmp = listing.with_suffix(".tmp")
    tmp.write_text(json.dumps({"portraits": entries}, indent=2) + "\n", encoding="utf-8", newline="\n")
    tmp.replace(listing)
    print(f"{listing}: {len(entries)} Digimon, {len(cut)} sheets cut into {OUT}")
    pack()
    if absent:
        sys.exit(f"missing sheets: {', '.join(sorted(set(absent)))}")


if __name__ == "__main__":
    main()
