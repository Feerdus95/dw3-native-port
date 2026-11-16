"""The game's texts in a spreadsheet, Japanese beside Spanish, for a retranslation into Latin American
Spanish, and the corrected Spanish back into the game as data/mods/NNNN.bin (platform/files.c: a mod's
file wins over the disc's).

    python tools/text_sheet.py export [xlsx]   the texts into a new sheet (default data/retrad/retrad-es.xlsx)
    python tools/text_sheet.py check [xlsx]    checks the "Corrected" column, writes nothing
    python tools/text_sheet.py build [xlsx]    checks it and writes the corrected files to data/mods
    python tools/text_sheet.py restore         removes those files, putting back any mod they replaced

The text encoding is ddw3's codepoint table (https://github.com/markisha64/ddw3,
tools/ddw3-lang-file/src/codepoint.rs, read from --ddw3, default the folder beside native/); its
unlang-file decodes nothing (string.rs loops "while bytes.is_empty()"), so the files are read here.
A text file: a count, each string's offset, the strings (each 4-aligned, null-ended). The event
texts (DMG*) are packs of them: offsets (0 for an empty entry) then the entries, 4-aligned.
The widths are the font's (the exe's FONT_GLYPHS_1/FONT_ICONS_1, measureText's sum of advance + dx);
a line wider, or a page with more lines, than any in the same file's Spanish is a warning.
The sheet and the files hold the disc's text: they stay in data/ (not in the repository).
"""
import json
import re
import shutil
import struct
import sys
from pathlib import Path

NATIVE = Path(__file__).resolve().parents[1]
DATA = NATIVE / "data"
MODS = DATA / "mods"
MANIFEST = MODS / "retrad-es.json"
DEFAULT_XLSX = DATA / "retrad" / "retrad-es.xlsx"
JPN, SPN = 0, 6  # LANGUAGE: copy 0 Japanese, 6 Spanish (platform/packs.c)
HEADERS = ["ID", "File", "Entry", "Line", "Japanese", "Spanish (current)", "Corrected", "Notes", "Status"]
STATUSES = ["pending", "translated", "reviewed"]
SHEETS = [("Events", ("DMG",)), ("Talks", ("TALK",)), ("Cards", ("CARD", "CRD")),
          ("Data", ("DIG", "ITM", "SKL", "HTLNAM", "SHPNAM", "STAREA", "STNAME", "AMTMAP", "ASKMAP")),
          ("Menus", ("",))]
GLYPHS_1, ICONS_1, GLYPH_COUNT, ICON_COUNT = 0x8004E5A4, 0x8004EF88, 234, 114  # dw3_decomp config/eu/symbols.txt, font.c
CODE_LENGTHS = [1, 2, 3, 2, 5, 3, 3, 2, 3, 2, 0]  # font.c FONT_CODE_LENGTHS


# --- the encoding (ddw3's table, in its order: decode and parse take the first match, as its macro does)

def rust_str(s):
    out, i = [], 0
    while i < len(s):
        if s[i] == "\\":
            c = s[i + 1]
            if c == "u":
                j = s.index("}", i)
                out.append(chr(int(s[i + 3:j], 16)))
                i = j + 1
                continue
            out.append({"n": "\n", "t": "\t", "0": "\0", "\\": "\\", '"': '"', "'": "'"}[c])
            i += 2
        else:
            out.append(s[i])
            i += 1
    return "".join(out)


def load_table(ddw3):
    src = (ddw3 / "tools/ddw3-lang-file/src/codepoint.rs").read_text(encoding="utf-8")
    src = src[src.index("decl_codepoints! {"):]
    rx = re.compile(r'^\s*((?:0x[0-9a-fA-F]+\s*,\s*)*0x[0-9a-fA-F]+)\s*=>\s*\w+\s*,\s*"(?:[^"\\]|\\.)*"\s*,\s*"((?:[^"\\]|\\.)*)"\s*;', re.M)
    table = [(bytes(int(b, 16) for b in m[1].split(",")), rust_str(m[2])) for m in rx.finditer(src)]
    if len(table) < 300:
        sys.exit(f"{ddw3}: codepoint.rs has {len(table)} codepoints, not ddw3's table")
    return table


def decode(table, b):
    out, i = [], 0
    while i < len(b):
        for raw, rep in table:
            if b.startswith(raw, i):
                out.append(rep)
                i += len(raw)
                break
        else:  # a control code with its arguments, all as bytes
            n = CODE_LENGTHS[b[i + 1]] if b[i] == 2 and i + 1 < len(b) and b[i + 1] < len(CODE_LENGTHS) else 1
            out.append("".join(f"\\x{c:02x}" for c in b[i:i + max(n, 1)]))
            i += max(n, 1)
    return "".join(out)


def encode(table, s):
    out, i = bytearray(), 0
    while i < len(s):
        for raw, rep in table:
            if rep and s.startswith(rep, i):
                out += raw
                i += len(rep)
                break
        else:
            m = re.match(r"\\x([0-9a-fA-F]{2})", s[i:])
            if not m:
                raise ValueError(f"no glyph for {s[i]!r} (at {i + 1})")
            out.append(int(m[1], 16))
            i += 4
    return bytes(out)


# --- text files and packs

def read_lang(b):
    n = struct.unpack_from("<I", b)[0]
    offs = struct.unpack_from(f"<{n}I", b, 4)
    return [b[o:b.index(0, o)] for o in offs]


def write_lang(strings):
    out = bytearray(4 + 4 * len(strings))
    offs = []
    for s in strings:
        out += bytes(-len(out) % 4)
        offs.append(len(out))
        out += s + b"\0"
    struct.pack_into(f"<I{len(offs)}I", out, 0, len(offs), *offs)
    return bytes(out)


def read_pack(b):
    first = next(o for o in struct.unpack_from(f"<{len(b) // 4}I", b) if o)
    offs = struct.unpack_from(f"<{first // 4}I", b)
    ends = [next((o for o in offs[i + 1:] if o), len(b)) for i in range(len(offs))]
    return [b[o:e] if o else b"" for o, e in zip(offs, ends)]


def write_pack(entries):
    out = bytearray(4 * len(entries))
    offs = []
    for e in entries:
        if not e:
            offs.append(0)
            continue
        out += bytes(-len(out) % 4)
        offs.append(len(out))
        out += e
    if all(offs):
        out += bytes(-len(out) % 4)
    struct.pack_into(f"<{len(offs)}I", out, 0, *offs)
    return bytes(out)


def text_files():
    """(name, Japanese fid, Spanish fid) of each text file: lbas.toml's order is the files' numbers"""
    names = re.findall(r'"([^"]+)"', (DDW3 / "iso/dw2003-bootstrap/lbas.toml").read_text(encoding="utf-8"))
    return [(n[2:-4], i, i + SPN - JPN) for i, n in enumerate(names) if n.startswith("MS") and n.endswith("_BIN")]


def base_file(fid):
    """The Spanish file the corrections go over: a mod of the user's (kept aside while ours is in), or the disc's"""
    ours = json.loads(MANIFEST.read_text()) if MANIFEST.exists() else {}
    if str(fid) in ours:
        kept = MODS / f"{fid:04d}.bin.pre-retrad"
        return (kept if kept.exists() else DATA / "files" / f"{fid:04d}.bin").read_bytes()
    mod = MODS / f"{fid:04d}.bin"
    return (mod if mod.exists() else DATA / "files" / f"{fid:04d}.bin").read_bytes()


def entries(name, b):
    """(entry, strings) of a file: the pack's entries, or "-" and the file's own"""
    if name.startswith("DMG"):
        return [(str(i), read_lang(e) if e else []) for i, e in enumerate(read_pack(b))]
    return [("-", read_lang(b))]


# --- the font's widths

def font_widths():
    exe = next(DATA.glob("SLES_*"), None)
    if exe is None:
        return None
    b = exe.read_bytes()
    t_addr = struct.unpack_from("<I", b, 0x18)[0]
    glyph = lambda a, i: b[a - t_addr + 0x800 + 11 * i: a - t_addr + 0x800 + 11 * i + 11]
    adv = lambda g: None if g[0] == 0xFF else g[9] + struct.unpack("b", g[7:8])[0]
    return ([adv(glyph(GLYPHS_1, i)) for i in range(GLYPH_COUNT - 4)], [adv(glyph(ICONS_1, i)) for i in range(ICON_COUNT)])


def measure(raw, widths):
    """Each page's lines' widths (measureText's sums), the speaker's name ([name]...[name]) left out,
    and the characters the font has no glyph for"""
    glyphs, icons = widths
    pages, lines, w, missing, in_name, i = [], [], 0, [], False, 0
    while i < len(raw):
        c = raw[i]
        if c == 2 and i + 1 < len(raw):
            op = raw[i + 1]
            if op == 7:
                in_name = not in_name
            elif op in (1, 3) and not in_name:
                lines.append(w)
                w = 0
                if op == 3:
                    pages.append(lines)
                    lines = []
            elif op in (8, 9):
                w += 8 * 11  # the player's name: 8 wide characters
            i += max(CODE_LENGTHS[op] if op < len(CODE_LENGTHS) else 2, 1)
            continue
        if c == 1 and i + 1 < len(raw):
            n = raw[i + 1]
            a = icons[n - 1] if 0 < n <= ICON_COUNT else None
            i += 2
        elif 4 <= c < GLYPH_COUNT:
            a = glyphs[c - 4]
            i += 1
        else:
            i += 1
            if c < 4:  # 0 and 3: no glyph of their own (measureText's case 3 is glyph 0's width)
                continue
            a = None
        if a is None:
            missing.append(raw[i - 2:i] if c == 1 else raw[i - 1:i])
        elif not in_name:
            w += a
    lines.append(w)
    pages.append(lines)
    return pages, missing


# --- the sheet

def cell(s):
    return s  # newlines are the game's line ends; the tags ([pause], [clear], [name]...) stay as written


def export(xlsx):
    from openpyxl import Workbook
    from openpyxl.styles import Alignment, Font, PatternFill
    from openpyxl.worksheet.datavalidation import DataValidation

    if xlsx.exists():
        sys.exit(f"{xlsx} exists: the sheet holds your work, so export never overwrites it (move it first)")
    wb = Workbook()
    wb.remove(wb.active)
    sheets = {}
    for title, _ in SHEETS:
        ws = wb.create_sheet(title)
        ws.append(HEADERS)
        for c in ws[1]:
            c.font = Font(bold=True)
        ws.freeze_panes = "E2"
        for col, w in zip("ABCDEFGHI", (11, 9, 6, 6, 42, 42, 42, 24, 11)):
            ws.column_dimensions[col].width = w
        dv = DataValidation(type="list", formula1='"' + ",".join(STATUSES) + '"', allow_blank=True)
        ws.add_data_validation(dv)
        dv.add("I2:I1048576")
        ws.column_dimensions["A"].hidden = True
        sheets[title] = ws
    wrap = Alignment(wrap_text=True, vertical="top")
    only = PatternFill("solid", fgColor="FFF2CC")
    counts = {}
    for name, jfid, sfid in text_files():
        title = next(t for t, prefixes in SHEETS if name.startswith(prefixes))
        ws = sheets[title]
        jp = dict(entries(name, (DATA / "files" / f"{jfid:04d}.bin").read_bytes()))
        for entry, es in entries(name, base_file(sfid)):
            ja = jp.get(entry, [])
            for line in range(max(len(es), len(ja))):
                j = decode(TABLE, ja[line]) if line < len(ja) else None
                e = decode(TABLE, es[line]) if line < len(es) else None
                if not j and not e:
                    continue
                note = "" if j is not None and e is not None else ("Spanish only" if j is None else "Japanese only: the game never shows it")
                ws.append([f"{sfid}:{entry}:{line}", name, entry, line, cell(j or ""), cell(e or ""), None, note or None, "pending"])
                for c in ws[ws.max_row][4:8]:
                    c.alignment = wrap
                if note:
                    for c in ws[ws.max_row]:
                        c.fill = only
                counts[title] = counts.get(title, 0) + 1
    xlsx.parent.mkdir(parents=True, exist_ok=True)
    wb.save(xlsx)
    print(f"{xlsx}: " + ", ".join(f"{t} {n}" for t, n in counts.items()) + " rows")


TAG = re.compile(r"\[[a-z_0-9]+\]|\{\d\}")


def check(xlsx, write):
    from openpyxl import load_workbook

    wb = load_workbook(xlsx, read_only=True)
    widths = font_widths()
    files = {name: (sfid, base_file(sfid)) for name, _, sfid in text_files()}
    by_fid = {}
    errors, warnings, done = [], [], 0
    for ws in wb.worksheets:
        rows = ws.iter_rows(values_only=True)
        if list(next(rows, ()))[:len(HEADERS)] != HEADERS:
            errors.append(f"{ws.title}: not the sheet's columns ({', '.join(HEADERS)})")
            continue
        for r in rows:
            key, name, _, _, _, current, fixed = (list(r) + [None] * 9)[:7]
            if not key or fixed is None or str(fixed).strip() == "":
                continue
            where = f"{ws.title} {name} {key}"
            sfid, entry, line = str(key).split(":")
            sfid, line = int(sfid), int(line)
            name_, (fid_, b) = next((n, v) for n, v in files.items() if v[0] == sfid)
            strings = dict(entries(name_, b)).get(entry)
            if strings is None or line >= len(strings):
                errors.append(f"{where}: the game's file has no such line")
                continue
            now = decode(TABLE, strings[line])
            if (current or "") != now:
                errors.append(f"{where}: its Spanish is no longer the file's (changed since the export): export again")
                continue
            fixed = str(fixed).replace("\r\n", "\n")
            try:
                raw = encode(TABLE, fixed)
            except ValueError as e:
                errors.append(f"{where}: {e}")
                continue
            if sorted(TAG.findall(fixed)) != sorted(TAG.findall(now)):
                errors.append(f"{where}: tags {sorted(TAG.findall(fixed))} instead of the original's {sorted(TAG.findall(now))}")
                continue
            if widths:
                pages, missing = measure(raw, widths)
                if missing:
                    errors.append(f"{where}: the font has no glyph for {', '.join(decode(TABLE, m) for m in missing)}")
                    continue
                limit_w, limit_l = file_limits(name_, b, widths)
                wide = max(max(p) for p in pages)
                tall = max(len(p) for p in pages)
                if wide > limit_w:
                    warnings.append(f"{where}: a line {wide} px wide, the widest in this file's Spanish is {limit_w}")
                if tall > limit_l:
                    warnings.append(f"{where}: a page of {tall} lines, this file's Spanish has at most {limit_l}")
            by_fid.setdefault(sfid, {})[(entry, line)] = raw
            done += 1
    report = [f"{done} corrected lines, {len(errors)} errors (not applied), {len(warnings)} warnings"] + \
             [f"ERROR {e}" for e in errors] + [f"WARNING {w}" for w in warnings]
    out = xlsx.with_name(xlsx.stem + "-report.txt")
    out.write_text("\n".join(report) + "\n", encoding="utf-8")
    print("\n".join(report[:40]) + (f"\n... ({out})" if len(report) > 40 else ""))
    if write:
        build(files, by_fid)
    return not errors


LIMITS = {}


def file_limits(name, b, widths):
    if name not in LIMITS:
        pages = [p for _, ss in entries(name, b) for s in ss for p in measure(s, widths)[0]]
        LIMITS[name] = (max((max(p) for p in pages), default=0), max((len(p) for p in pages), default=0))
    return LIMITS[name]


def build(files, by_fid):
    ours = json.loads(MANIFEST.read_text()) if MANIFEST.exists() else {}
    for name, (sfid, b) in files.items():
        changes = by_fid.get(sfid)
        if not changes and str(sfid) not in ours:
            continue
        ents = []
        for entry, strings in entries(name, b):
            strings = [changes.get((entry, i), s) if changes else s for i, s in enumerate(strings)]
            ents.append(write_lang(strings) if strings or entry == "-" else b"")
        new = write_pack(ents) if name.startswith("DMG") else ents[0]
        mod = MODS / f"{sfid:04d}.bin"
        if str(sfid) not in ours and mod.exists():
            shutil.copy2(mod, mod.with_name(mod.name + ".pre-retrad"))
        if changes:
            mod.write_bytes(new)
            ours[str(sfid)] = name
        else:  # no corrections left in the sheet for it
            restore_one(sfid)
            ours.pop(str(sfid))
    MODS.mkdir(parents=True, exist_ok=True)
    MANIFEST.write_text(json.dumps(ours, indent=1) + "\n")
    print(f"data/mods: {len(ours)} text files ({', '.join(sorted(ours.values()))})" if ours else "data/mods: no text files")


def restore_one(fid):
    mod, kept = MODS / f"{fid:04d}.bin", MODS / f"{fid:04d}.bin.pre-retrad"
    if kept.exists():
        kept.replace(mod)
    elif mod.exists():
        mod.unlink()


def restore():
    ours = json.loads(MANIFEST.read_text()) if MANIFEST.exists() else {}
    for fid in ours:
        restore_one(int(fid))
    MANIFEST.unlink(missing_ok=True)
    print(f"{len(ours)} text files restored")


def selftest():
    """Every text file, Japanese and Spanish, read and written back as the disc has it"""
    bad = 0
    for name, jfid, sfid in text_files():
        for fid in (jfid, sfid):
            b = (DATA / "files" / f"{fid:04d}.bin").read_bytes()
            ents = [(e, [encode(TABLE, decode(TABLE, s)) for s in ss]) for e, ss in entries(name, b)]
            lang = [write_lang(ss) if ss or e == "-" else b"" for e, ss in ents]
            new = write_pack(lang) if name.startswith("DMG") else lang[0]
            if b.rstrip(b"\0") != new.rstrip(b"\0"):
                print(f"{name} {fid}: not the disc's bytes")
                bad += 1
    print(f"{2 * len(text_files())} files, {bad} differ")
    return bad == 0


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    args = sys.argv[1:]
    ddw3 = NATIVE.parent / "ddw3"
    if "--ddw3" in args:
        i = args.index("--ddw3")
        ddw3 = Path(args[i + 1])
        del args[i:i + 2]
    DDW3 = ddw3
    TABLE = load_table(ddw3)
    cmd = args[0] if args else ""
    xlsx = Path(args[1]) if len(args) > 1 else DEFAULT_XLSX
    if cmd == "export":
        export(xlsx)
    elif cmd in ("check", "build"):
        sys.exit(0 if check(xlsx, cmd == "build") else 1)
    elif cmd == "restore":
        restore()
    elif cmd == "selftest":
        sys.exit(0 if selftest() else 1)
    else:
        sys.exit(__doc__)
