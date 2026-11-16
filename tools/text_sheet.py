"""The game's texts in a spreadsheet, Japanese beside Spanish, for a retranslation into Latin American
Spanish, and the corrected Spanish back into the game as data/retrad/NNNN.bin: the RETRAD row of the language
screen (Mexico's flag) reads them before the disc's (platform/files.c); plain Spanish stays as it is.

    python tools/text_sheet.py export [xlsx]   the texts into a workbook (default data/retrad/retrad-es.xlsx); on one
                                               that exists, only the sheets it lacks are added (the others are your work)
    python tools/text_sheet.py check [xlsx]    checks the "Corrected" column, writes nothing
    python tools/text_sheet.py build [xlsx]    checks it and writes the corrected files to data/retrad
    python tools/text_sheet.py restore         removes those files (RETRAD is plain Spanish again)
    python tools/text_sheet.py codepoints      writes data/retrad/codepoints.txt, the table the menu editor encodes its texts with
    python tools/text_sheet.py edits [xlsx]    puts the texts the menu editor saved (data/retrad/text-edits.txt) into the "Corrected" column, builds
                                               and empties that file

The files are dw3_decomp's TEXT_* (include/engine/file.h, the EU numbers: TEXT_FILE() is LANGUAGE + it - 1).
The text encoding is ddw3's codepoint table (https://github.com/markisha64/ddw3,
tools/ddw3-lang-file/src/codepoint.rs, read from --ddw3, default the folder beside native/); its
unlang-file decodes nothing (string.rs loops "while bytes.is_empty()"), so the files are read here.
A text file: a count, each string's offset, the strings (each 4-aligned, null-ended). The event
texts (DMG*) are packs of them: offsets (0 for an empty entry) then the entries, 4-aligned.
The widths are the font's (the exe's FONT_GLYPHS_1/FONT_ICONS_1, measureText's sum of advance + dx);
a line wider, or a page with more lines, than any in the same file's Spanish is a warning.
The sheet and the files hold the disc's text: they stay in data/ (not in the repository).
"""
import re
import struct
import sys
from pathlib import Path

NATIVE = Path(__file__).resolve().parents[1]
DATA = NATIVE / "data"
MODS = DATA / "mods"
OUT = DATA / "retrad"  # RETRAD's files (platform/files.c)
DEFAULT_XLSX = DATA / "retrad" / "retrad-es.xlsx"
JPN, ENG, SPN = 0, 2, 6  # LANGUAGE: copy 0 Japanese, 2 English, 6 Spanish (platform/packs.c)
HEADERS = ["ID", "File", "Entry", "Line", "Japanese", "Spanish (current)", "Corrected", "Notes", "Status"]
STATUSES = ["pending", "translated", "reviewed"]
# The Brazilian Portuguese sheet, translated from the Japanese with the English beside it; it is only handed to
# a translator (the game has no Portuguese copy to build into), so check and build leave it alone
PT, PT_GUIDE = "PT-BR", "PT-BR guia"
PT_HEADERS = ["ID", "Group", "File", "Entry", "Line", "Japanese", "English (reference)", "Português (BR)", "Notes", "Status"]
PT_STATUSES = ["pendente", "traduzido", "revisado"]
PT_GUIDE_TEXT = [
    "Como traduzir (folha PT-BR)",
    "",
    "Traduza a coluna \"Português (BR)\" a partir do japonês; o inglês é só referência. O que ficar vazio não muda.",
    "Não mude as colunas ID, Group, File, Entry e Line: dizem ao jogo onde vai cada linha.",
    "Uma quebra de linha dentro da célula (Alt+Enter) é uma quebra de linha no jogo. As caixas de diálogo têm até 3 linhas por página.",
    "Uma linha não deve ficar muito mais longa que as do inglês: a caixa tem largura fixa.",
    "Mantenha as tags como estão, na mesma quantidade:",
    "    [pause]  espera o botão        [clear]  limpa a caixa (nova página)",
    "    [name]Nome.[name]  quem fala (traduza o nome se for o caso, mantendo as duas tags)",
    "    [player_name], [player_name2]...  o nome do jogador        {1} {2} {3}  valores do jogo (números, nomes)",
    "Acentos: ã õ ç â ê ô á é í ó ú à funcionam. Evite aspas curvas (“ ”), travessão (—) e €.",
    "Linhas amarelas existem em um só idioma: \"Japanese only\" o jogo nunca mostra.",
    "Use Status (pendente / traduzido / revisado) e Notes para dúvidas ou contexto.",
]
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
    """(name, Japanese fid, Spanish fid) of each text file, from dw3_decomp's TEXT_* (include/engine/file.h): the
    USA block's comments name them (the disc's US<name>.BIN), the EU numbers are the shared ones and the EU block's"""
    names, eu, branch = {}, {}, "all"
    for line in (DECOMP / "include/engine/file.h").read_text(encoding="utf-8").splitlines():
        if line.startswith("#if"):
            branch = "eu" if "VERSION_EU" in line else "other"
        elif line.startswith("#elif"):
            branch = "eu" if "VERSION_EU" in line else "other"
        elif line.startswith("#endif"):
            branch = "all"
        m = re.match(r"#define (TEXT_\w+) (0x[0-9A-Fa-f]+)(?: /\* ([A-Z0-9]+))?", line)
        if m:
            names.setdefault(m[1], m[3])
            if branch in ("all", "eu"):
                eu[m[1]] = int(m[2], 16)
    # SYSTEM: on the disc between STNAME and TALK00 (US 0xBF, EU too: the TALK files move only after it), with no
    # TEXT_* as no code of dw3_decomp names it
    files = sorted([(eu[k], names[k]) for k in eu] + [(eu["TEXT_STAGE_NAMES"] + 7, "SYSTEM")])
    if len(files) != 50 or not all(n for _, n in files):
        sys.exit(f"{DECOMP}: include/engine/file.h's TEXT_* are not the 50 named text files")
    return [(n, v + JPN - 1, v + SPN - 1) for v, n in files]


def lang_fid(jfid, language):
    return jfid - JPN + language


def base_file(fid):
    """The Spanish file the corrections go over: a mod of the user's (RETRAD has it too), or the disc's"""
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

def export(xlsx):
    from openpyxl import Workbook, load_workbook
    from openpyxl.styles import Alignment, Font, PatternFill
    from openpyxl.worksheet.datavalidation import DataValidation

    wb = load_workbook(xlsx) if xlsx.exists() else Workbook()
    fresh = not xlsx.exists()
    if fresh:
        wb.remove(wb.active)
    titles = [t for t, _ in SHEETS] + [PT, PT_GUIDE]
    new = [t for t in titles if t not in wb.sheetnames]
    if not new:
        sys.exit(f"{xlsx} has every sheet already: nothing to add")
    wrap = Alignment(wrap_text=True, vertical="top")
    only = PatternFill("solid", fgColor="FFF2CC")

    def sheet(title, headers, widths, statuses):
        ws = wb.create_sheet(title)
        ws.append(headers)
        for c in ws[1]:
            c.font = Font(bold=True)
        ws.freeze_panes = f"{chr(65 + headers.index('Japanese'))}2"  # not ws.cell(), which would make row 2
        for i, w in enumerate(widths):
            ws.column_dimensions[chr(65 + i)].width = w
        dv = DataValidation(type="list", formula1='"' + ",".join(statuses) + '"', allow_blank=True)
        ws.add_data_validation(dv)
        last = chr(64 + len(headers))
        dv.add(f"{last}2:{last}1048576")
        ws.column_dimensions["A"].hidden = True
        ws.auto_filter.ref = f"A1:{last}1"
        return ws

    def add(ws, row, texts, flagged):
        ws.append(row)
        for c in ws[ws.max_row][texts[0]:texts[1]]:
            c.alignment = wrap
        if flagged:
            for c in ws[ws.max_row]:
                c.fill = only

    sheets = {t: sheet(t, HEADERS, (11, 9, 6, 6, 42, 42, 42, 24, 11), STATUSES) for t, _ in SHEETS if t in new}
    pt = sheet(PT, PT_HEADERS, (11, 8, 9, 6, 6, 42, 42, 42, 24, 11), PT_STATUSES) if PT in new else None
    counts = {}
    for name, jfid, sfid in text_files():
        group = next(t for t, prefixes in SHEETS if name.startswith(prefixes))
        jp = dict(entries(name, (DATA / "files" / f"{jfid:04d}.bin").read_bytes()))
        targets = []
        if group in sheets:
            targets.append((sheets[group], dict(entries(name, base_file(sfid))), "Spanish"))
        if pt is not None:
            targets.append((pt, dict(entries(name, base_file(lang_fid(jfid, ENG)))), "English"))
        for ws, other, lang in targets:
            for entry in sorted(set(jp) | set(other), key=lambda e: (e == "-", int(e) if e != "-" else 0)):
                ja, ot = jp.get(entry, []), other.get(entry, [])
                for line in range(max(len(ot), len(ja))):
                    j = decode(TABLE, ja[line]) if line < len(ja) else None
                    o = decode(TABLE, ot[line]) if line < len(ot) else None
                    if not j and not o:
                        continue
                    note = None if j is not None and o is not None else \
                        (f"{lang} only" if j is None else "Japanese only: the game never shows it")
                    if ws is pt:
                        add(ws, [f"{jfid}:{entry}:{line}", group, name, entry, line, j or "", o or "", None, note, "pendente"], (5, 9), note)
                    else:
                        add(ws, [f"{sfid}:{entry}:{line}", name, entry, line, j or "", o or "", None, note, "pending"], (4, 8), note)
                    counts[ws.title] = counts.get(ws.title, 0) + 1
    if PT_GUIDE in new:
        ws = wb.create_sheet(PT_GUIDE)
        ws.column_dimensions["A"].width = 130
        for line in PT_GUIDE_TEXT:
            ws.append([line])
        ws["A1"].font = Font(bold=True, size=13)
    xlsx.parent.mkdir(parents=True, exist_ok=True)
    wb.save(xlsx)
    print(f"{xlsx}: {'new' if fresh else 'added'} " + ", ".join(f"{t} {n} rows" for t, n in counts.items()) +
          (f", {PT_GUIDE}" if PT_GUIDE in new else ""))


SCREEN_W = 318


TAG = re.compile(r"\[[a-z_0-9]+\]|\{\d\}")


def check(xlsx, write):
    from openpyxl import load_workbook

    wb = load_workbook(xlsx, read_only=True)
    widths = font_widths()
    files = {name: (sfid, base_file(sfid)) for name, _, sfid in text_files()}
    by_fid = {}
    errors, warnings, done = [], [], 0
    for ws in wb.worksheets:
        if ws.title not in [t for t, _ in SHEETS]:
            continue  # PT-BR: handed to a translator, not built
        rows = ws.iter_rows(values_only=True)
        if list(next(rows, ()))[:len(HEADERS)] != HEADERS:
            errors.append(f"{ws.title}: not the sheet's columns ({', '.join(HEADERS)})")
            continue
        for r in rows:
            key, name, _, _, japanese, current, fixed = (list(r) + [None] * 9)[:7]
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
            if sorted(TAG.findall(fixed)) != sorted(TAG.findall(now)) and sorted(TAG.findall(fixed)) != sorted(TAG.findall(str(japanese or ""))):  # the disc's Spanish has some broken tags: the Japanese's are right too
                errors.append(f"{where}: tags {sorted(TAG.findall(fixed))} instead of the original's {sorted(TAG.findall(now))}")
                continue
            if widths:
                pages, missing = measure(raw, widths)
                if missing:
                    errors.append(f"{where}: the font has no glyph for {', '.join(decode(TABLE, m) for m in missing)}")
                    continue
                limit_w, limit_l = file_limits(name_, b, widths)
                jfid = next(j for n, j, s in text_files() if n == name_)
                limit_l = max(limit_l, file_limits(name_, (DATA / "files" / f"{jfid:04d}.bin").read_bytes(), widths, name_ + "/ja")[1])  # the Japanese pages show the window's height too
                wide = max(max(p) for p in pages)
                tall = max(len(p) for p in pages)
                limit_l = max(limit_l, LINES_OK.get(name_, 0))
                # RETRAD condenses a line to the screen's right edge (text_window.c), so only one that cannot fit the 320 px screen is a problem
                if wide > SCREEN_W:
                    warnings.append(f"{where}: a line {wide} px wide, wider than the {SCREEN_W} px screen: break it in two")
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
# lines a page may have where the Spanish retranslation goes past the original's (checked in game: the window has the room)
LINES_OK = {"DIGINF": 2, "SKLINF": 2}


def file_limits(name, b, widths, key=None):
    key = key or name
    if key not in LIMITS:
        pages = [p for _, ss in entries(name, b) for s in ss for p in measure(s, widths)[0]]
        LIMITS[key] = (max((max(p) for p in pages), default=0), max((len(p) for p in pages), default=0))
    return LIMITS[key]


def build(files, by_fid):
    OUT.mkdir(parents=True, exist_ok=True)
    made = []
    for name, (sfid, b) in files.items():
        changes = by_fid.get(sfid)
        out = OUT / f"{sfid:04d}.bin"
        if not changes:  # none (left) in the sheet: RETRAD reads the plain Spanish
            out.unlink(missing_ok=True)
            continue
        ents = []
        for entry, strings in entries(name, b):
            strings = [changes.get((entry, i), s) if changes else s for i, s in enumerate(strings)]
            ents.append(write_lang(strings) if strings or entry == "-" else b"")
        out.write_bytes(write_pack(ents) if name.startswith("DMG") else ents[0])
        made.append(name)
    print(f"data/retrad: {len(made)} text files ({', '.join(sorted(made))})" if made else "data/retrad: no text files")


def restore():
    gone = 0
    for _, _, sfid in text_files():
        out = OUT / f"{sfid:04d}.bin"
        if out.exists():
            out.unlink()
            gone += 1
    print(f"{gone} text files removed from data/retrad")


def codepoints():
    """The table for the menu editor's C code: the bytes in hex, a tab, the text (\\ and a new line escaped), in the table's order"""
    OUT.mkdir(parents=True, exist_ok=True)
    esc = lambda s: s.replace("\\", "\\\\").replace("\n", "\\n").replace("\t", "\\t")
    (OUT / "codepoints.txt").write_bytes("".join(f"{raw.hex()}\t{esc(rep)}\n" for raw, rep in TABLE).encode("utf-8"))  # bytes: no \r\n
    print(f"{OUT / 'codepoints.txt'}: {len(TABLE)} codepoints")


def edits(xlsx):
    """The menu editor's texts (fid, string, text) into the sheet's "Corrected" column, then the usual check and build"""
    from openpyxl import load_workbook

    path = OUT / "text-edits.txt"
    if not path.exists() or not path.read_text(encoding="utf-8").strip():
        sys.exit(f"{path}: no edits")
    todo = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        fid, idx, txt = line.split("\t", 2)
        todo[f"{fid}:-:{idx}"] = txt.replace("\\n", "\n")
    wb = load_workbook(xlsx)
    left = dict(todo)
    for ws in wb.worksheets:
        if ws.title not in [t for t, _ in SHEETS]:
            continue
        for row in ws.iter_rows(min_row=2):
            key = row[0].value
            if key in left:
                row[HEADERS.index("Corrected")].value = left.pop(key)
    if left:
        sys.exit(f"not in the sheet (nothing written): {', '.join(left)}")
    wb.save(xlsx)
    print(f"{len(todo)} texts into {xlsx}")
    if check(xlsx, True):
        path.write_text("", encoding="utf-8")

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
    DECOMP = NATIVE.parent / "dw3_decomp"
    TABLE = load_table(ddw3)
    cmd = args[0] if args else ""
    xlsx = Path(args[1]) if len(args) > 1 else DEFAULT_XLSX
    if cmd == "export":
        export(xlsx)
    elif cmd in ("check", "build"):
        sys.exit(0 if check(xlsx, cmd == "build") else 1)
    elif cmd == "codepoints":
        codepoints()
    elif cmd == "edits":
        edits(xlsx)
    elif cmd == "restore":
        restore()
    elif cmd == "selftest":
        sys.exit(0 if selftest() else 1)
    else:
        sys.exit(__doc__)
