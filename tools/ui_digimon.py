"""The species mod's data, data/mods/species/00-base/species.json: each Digimon's attribute, element and weaknesses by the game's
nameId, for the interface theme's battle HUD and Scan panel (platform/ui_digimon.c reads it; without it they show none). It is written to
assets/mods/species/00-base/ (what the zips ship as data/mods/species/00-base/) and, when native/data is there, to its data/mods too.
From, each later one winning by nameId:

  - the enemies' workbook, sheet "Digimon enemigos": column A name, C attribute, E element, I the nameId, L the weaknesses
    ("Fuego / Agua", anything not an element ignored); "Planta" is Naturaleza, an attribute not one of the five (Unknown) is none;
  - the playable Digimon's workbook, its first sheet: columns B name, D attribute, F element, G weaknesses, J the nameId (a row
    without attribute and element takes those of a filled row of the same name, else it is left out);
  - tools/ui_digimon_overrides.json when it is there: {"<Species>": {"nameIds": [..], "attribute": ".." | null, "element": ".." | null}}.

An element still outside the ten (Veneno) is none, with a warning:

    python native/tools/ui_digimon.py path/to/digimon_jugables.xlsx path/to/enemigos.xlsx
"""
import json
import os
import re
import sys
import zipfile
import xml.etree.ElementTree as ET
from pathlib import Path

NATIVE = Path(__file__).resolve().parents[1]
FOLDER = "mods/species/00-base"
OVERRIDES = NATIVE / "tools/ui_digimon_overrides.json"
NS = "{http://schemas.openxmlformats.org/spreadsheetml/2006/main}"
RNS = "{http://schemas.openxmlformats.org/officeDocument/2006/relationships}"
# the order of the port's strings (tools/packs_text): attributes from 222, elements from 227; platform/ui_digimon.c knows them by name
ATTRIBUTES = ["Vaccine", "Data", "Virus", "Free", "Variable"]
ELEMENTS = ["Fuego", "Agua", "Hielo", "Viento", "Trueno", "Máquina", "Oscuridad", "Tierra", "Luz", "Naturaleza"]
ALIASES = {"Planta": "Naturaleza"}


def column(ref):
    """A cell's column from 0 (A1 -> 0, L7 -> 11)"""
    n = 0
    for ch in re.sub(r"\d", "", ref):
        n = n * 26 + ord(ch) - 64
    return n - 1


def rows(path, sheet):
    """Each row of SHEET (its number from 1, or its name) as {column from 0: text}"""
    z = zipfile.ZipFile(path)
    shared = []
    if "xl/sharedStrings.xml" in z.namelist():
        shared = ["".join(t.text or "" for t in si.iter(NS + "t")) for si in ET.fromstring(z.read("xl/sharedStrings.xml"))]
    if isinstance(sheet, int):
        name = f"xl/worksheets/sheet{sheet}.xml"
    else:
        targets = {r.get("Id"): r.get("Target") for r in ET.fromstring(z.read("xl/_rels/workbook.xml.rels"))}
        found = [targets[s.get(RNS + "id")] for s in ET.fromstring(z.read("xl/workbook.xml")).iter(NS + "sheet") if s.get("name") == sheet]
        if not found:
            sys.exit(f"{path}: no sheet named {sheet!r}")
        name = found[0].lstrip("/")
        name = name if name.startswith("xl/") else "xl/" + name
    if name not in z.namelist():
        return
    for row in ET.fromstring(z.read(name)).iter(NS + "row"):
        cells = {}
        for c in row.findall(NS + "c"):
            v = c.find(NS + "v")
            if c.get("t") == "s" and v is not None:
                s = shared[int(v.text)]
            elif c.get("t") == "inlineStr":
                s = "".join(t.text or "" for t in c.iter(NS + "t"))
            else:
                s = v.text if v is not None else ""
            cells[column(c.get("r"))] = (s or "").strip()
        yield cells


def weaknesses(text):
    names = [ALIASES.get(w.strip(), w.strip()) for w in text.split("(")[0].split("/")]
    return [e for e in ELEMENTS if e in names]


def number(text):
    try:
        return int(float(text))
    except ValueError:
        return None


def enemies(path, species, odd):
    for r in list(rows(path, "Digimon enemigos"))[1:]:
        name_id = number(r.get(8, ""))
        if name_id is None or not 1 <= name_id <= 255:
            continue
        element = ALIASES.get(r.get(4, ""), r.get(4, ""))
        if element and element not in ELEMENTS:
            odd[name_id] = element
        species[name_id] = {"nameId": name_id, "name": r.get(0, ""), "attribute": r.get(2) if r.get(2) in ATTRIBUTES else None,
                            "element": element if element in ELEMENTS else None, "weak": weaknesses(r.get(11, ""))}


def playables(path, species, odd):
    """The first sheet, as the table the port compiled in before the mod: columns B, D, F, G by J"""
    book = [r for r in list(rows(path, 1))[1:] if r.get(9)]
    filled = {r.get(1, "").lower(): r for r in book if r.get(3) or r.get(5)}
    for r in book:
        name_id = int(r[9])
        if not (r.get(3) or r.get(5)):
            r = filled.get(r.get(1, "").lower())
            if r is None:
                continue
        attribute, element = r.get(3, ""), r.get(5, "")
        if attribute not in ATTRIBUTES or element not in ELEMENTS:
            sys.exit(f"{r.get(1)}: unknown attribute '{attribute}' or element '{element}'")
        odd.pop(name_id, None)
        species[name_id] = {"nameId": name_id, "name": r.get(1), "attribute": attribute, "element": element, "weak": weaknesses(r.get(6, ""))}


def overrides(species, odd):
    if not OVERRIDES.exists():
        return
    for name, o in json.loads(OVERRIDES.read_text(encoding="utf-8")).items():
        for name_id in o.get("nameIds", []):
            e = species.setdefault(name_id, {"nameId": name_id, "name": name, "attribute": None, "element": None, "weak": []})
            if "attribute" in o:
                if o["attribute"] not in ATTRIBUTES + [None]:
                    sys.exit(f"{OVERRIDES.name}: {name}: unknown attribute {o['attribute']!r}")
                e["attribute"] = o["attribute"]
            if "element" in o:
                element = ALIASES.get(o["element"], o["element"])
                if element not in ELEMENTS + [None]:
                    sys.exit(f"{OVERRIDES.name}: {name}: unknown element {o['element']!r}")
                e["element"] = element
                odd.pop(name_id, None)


def write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix(".tmp")
    tmp.write_text(text, encoding="utf-8", newline="\n")
    os.replace(tmp, path)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    species, odd = {}, {}
    enemies(sys.argv[2], species, odd)
    playables(sys.argv[1], species, odd)
    overrides(species, odd)
    for name_id, element in sorted(odd.items()):
        print(f"warning: {species[name_id]['name']} ({name_id}): element {element!r} is not one of the ten, left out")
    entries = [e for _, e in sorted(species.items()) if e["attribute"] or e["element"] or e["weak"]]
    head = {"schema_version": 1, "name": "Digimon World 2003 species", "about": "attribute, element and weaknesses by the game's nameId "
            "(tools/ui_digimon.py); \"enabled\": false turns it off", "enabled": True}
    lines = ",\n".join("    " + json.dumps(e, ensure_ascii=False) for e in entries)
    text = json.dumps(head, ensure_ascii=False, indent=2)[:-2] + ',\n  "species": [\n' + lines + "\n  ]\n}\n"
    write(NATIVE / "assets" / FOLDER / "species.json", text)
    if (NATIVE / "data").is_dir():
        write(NATIVE / "data" / FOLDER / "species.json", text)
    print(f"{FOLDER}/species.json: {len(entries)} species")


if __name__ == "__main__":
    main()
