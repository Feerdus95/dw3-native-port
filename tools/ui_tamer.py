"""The Tamer's screen (theme screen "field_tamer") for the two shipped themes, out of the skill tree (include/native_tamer_tree.h) and
its look (include/native_tamer_look.h): assets/ui/classic-edit (16:9 and 4:3) and assets/ui/classic, the original interface (4:3, in the
flat panels of the game's Digilog). Run it after changing either header:

    python native/tools/ui_tamer.py

A branch's skills and the lines between them go where platform/ui_field_tamer.c says, by the headers; this stops if the cursor would cover a
rank bar. The texts and numbers are bindings too. The skills' icons are the frames of frames/tamer_icons.png, in the order of NTI_*."""
import json
import os
import re
from pathlib import Path

NATIVE = Path(__file__).resolve().parents[1]
UI = NATIVE / "assets/ui"
TIER_COLOUR, LINE_LIT, LINE_DIM = "#1c2684", "#00c5ff", "#343c88"
CROSS, SQUARE, TRIANGLE = chr(0xE01B), chr(0xE032), chr(0xE034)  # the font's icons, drawn as the keys or pad in use


def skills():
    tree = (NATIVE / "include/native_tamer_tree.h").read_text(encoding="utf-8")
    look = (NATIVE / "include/native_tamer_look.h").read_text(encoding="utf-8")
    rows = re.findall(r"^ +S\((\w+), (\w+), (\d), (\d), \d+, (\w+), \d, (\w+), \d\)", tree, re.M)
    looks = {m[0]: (int(m[1]), m[2]) for m in re.findall(r"^ +L\((\w+), (\d+), \w+, (\w+)\)", look, re.M)}
    order = re.search(r"enum \{ (NTB_COMBAT.*?), NTB_COUNT", tree)[1].replace("NTB_", "").split(", ")
    assert len(rows) == len(looks) and [r[0] for r in rows] == list(looks), "the two headers' skills differ"
    branches = [[] for _ in order]
    for name, branch, tier, ranks, need1, need2 in rows:
        row, icon = looks[name]
        branches[order.index(branch)].append(dict(id=name, tier=int(tier), ranks=int(ranks), row=row / 4, icon=icon, needs=[need1, need2]))
    return branches


def icons():
    """The port's own icons, in the order of their strip's frames"""
    look = (NATIVE / "include/native_tamer_look.h").read_text(encoding="utf-8")
    return re.findall(r"NTI_(\w+)(?=[, ])(?! =)", look[look.index("enum {\n    NTI_"):look.index("NTI_g37")])


class Screen:
    """Elements for one layout. style: "edit" (the theme's frames) or "classic" (flat panels)"""

    def __init__(self, style, wide):
        self.style, self.wide, self.w, self.n = style, wide, 426 if wide else 320, 0
        self.out = []

    def add(self, kind, **k):
        self.n += 1
        self.out.append({"type": kind, "id": "%s%d" % (kind[0], self.n), **{a: b for a, b in k.items() if b is not None}})

    def group(self, id, body, **k):
        outer, self.out = self.out, []
        body()
        inner, self.out = self.out, outer
        self.out.append({"type": "group", "id": id, "x": 0, "y": 0, "w": self.w, "h": 240, **k, "children": inner})

    def nine(self, src, x, y, w, h, c=10, **k):
        self.add("nine", src=src, x=x, y=y, w=w, h=h, slice=[c] * 4, filter="nearest", **k)

    def rect(self, x, y, w, h, fill, **k):
        self.add("rect", x=x, y=y, w=w, h=h, fill=fill, **k)

    def image(self, src, x, y, w, h, **k):
        self.add("image", src=src, x=x, y=y, w=w, h=h, filter="nearest", **k)

    def text(self, text, x, y, w, align=None, font="f1", color="$ink", h=14, **k):
        self.add("text", text=text, x=x, y=y, w=w, h=h, font=font, size=12, color=color, align=align, **k)

    # --- the parts that differ between the two ---
    def panel(self, x, y, w, h, band=False):
        if self.style == "edit":
            self.nine("frames/band.png" if band else "frames/fm_list_items.png", x, y, w, h)
        else:
            self.rect(x, y, w, h, "#000021", border=[1, "#6b6bd6"])

    def rule(self, x, y, w, **k):
        if self.style == "edit":
            self.image("frames/rule.png", x, y, w, 2, **k)
        else:
            self.rect(x, y, w, 1, "#32328b", **k)

    def chip(self, x, y, w, on, visible):
        if self.style == "edit":
            self.nine("frames/dl_chip_%s.png" % ("done" if on else "side"), x, y, w, 14, 4, visible=visible)
        else:
            self.rect(x, y, w, 14, "#10342f" if on else "#10132e", border=[1, "#568f80" if on else "#353767"], visible=visible)

    def bar(self, x, y, w, visible):
        if self.style == "edit":
            self.nine("frames/sel_bar.png", x, y, w, 15, 4, visible=visible)
        else:
            self.rect(x, y, w, 15, "#143b65", visible=visible)

    def tick(self, x, y, **k):
        self.image("frames/dl_tick.png" if self.style == "edit" else "frames/tamer_tick.png", x, y, 10, 8, **k)

    def shoulder(self, key, x, y):
        self.add("image", bind="prompt.%s_img" % key, x=x, y=y, w=12, h=12, fit="contain", filter="linear", visible="prompt.has_%s_img == 1" % key)
        self.text("{prompt.%s}" % key, x - 6, y + 2, 24, "center", "f3", "#ffffff", visible="prompt.has_%s_img == 0" % key)


def head(s):
    x0 = 8 if s.wide else 4
    tx = x0 + 66
    tw = (270 if s.wide else 200) - tx
    s.panel(x0, 4, 64, 24, True)
    s.text("{tamer.title}", x0 + 6, 10, 52, "center")
    s.panel(tx, 4, tw, 24, True)
    s.shoulder("l1", tx + 9, 10)
    s.shoulder("r1", tx + tw - 21, 10)
    s.text("{tamer.page_name} {tamer.page_points}" if s.wide else "{tamer.page_name}", tx + 23, 10, tw - 46, "center")


def points(s):
    px, pw = (272, 146) if s.wide else (202, 114)
    s.panel(px, 4, pw, 24, True)
    s.text("{tamer.points_label}", px + 11, 10, pw - 46, color="$tag")
    s.text("{tamer.points}", px + pw - 41, 10, 30, "right", visible="tamer.points > 0")
    s.text("{tamer.points}", px + pw - 41, 10, 30, "right", "f1_grey", visible="tamer.points == 0")


def foot(s):
    x, w = (8, 410) if s.wide else (4, 312)
    s.panel(x, 185, w, 52, True)
    room = w - 22
    s.text("{tamer.help}", x + 11, 188, room, h=28, valign="center", overflow="wrap", visible="tamer.ask == 0")
    s.text("{tamer.help}", x + 11, 188, room - 84, h=28, valign="center", overflow="wrap", visible="tamer.ask == 1")
    s.rule(x + 10, 218, w - 20)
    n = "" if s.wide else "n"
    s.text("{tamer.arrows}", x + 11, 220, 70)
    s.text("{tamer.hint_move}", x + 11, 220, 80, color="$tag", visible="tamer.has_move%s == 1" % n, x_bind="tamer.move_x")
    s.text(CROSS, x + 11, 220, 14, visible="tamer.can_upgrade == 1", x_bind="tamer.upgrade_x" + n)
    s.text("{tamer.hint_upgrade}", x + 26, 220, 110, color="$tag", visible="tamer.can_upgrade == 1", x_bind="tamer.upgrade_x" + n)
    s.text(SQUARE, x + 11, 220, 14, visible="tamer.can_respec == 1", x_bind="tamer.respec_x" + n)
    s.text("{tamer.hint_respec}", x + 26, 220, 110, color="$tag", visible="tamer.can_respec == 1", x_bind="tamer.respec_x" + n)
    s.text(TRIANGLE + " {tamer.hint_back}", x + w - 111, 220, 100, "right", color="$tag")

    def answers():
        ox = x + w - 88
        for i, name in enumerate(("yes", "no")):
            s.bar(ox, 189 + i * 14, 78, "tamer.answer == %d" % i)
            s.image("disc:cursor/ball", ox + 3, 190.5 + i * 14, 12, 12, frames={"grid": [12, 1]}, frame_anim=[12, 30], visible="tamer.answer == %d" % i)
            s.text("{tamer.%s}" % name, ox + 18, 190 + i * 14, 56)
    s.group("answers", answers, visible="tamer.ask == 1")


def tree(s, branches):
    """A branch's page: its skills by tier (across) and row (down), one group a skill moved to its place"""
    px, pw, x0, step = (8, 262, 14, 62.5) if s.wide else (4, 196, 8, 47)
    s.panel(px, 31, pw, 150)
    # no cursor may touch any skill's rank bars, its own or a neighbour's
    for nodes in branches:
        for a in nodes:
            for b in nodes:
                across, down = abs(a["tier"] - b["tier"]) * step, a["row"] * 30 - b["row"] * 30
                assert not (across < 13 + b["ranks"] * 3 and down - 13 < 17 and 14 < down + 13), ("cursor over the bars", a["id"], b["id"])
    for t in range(4):
        x = x0 + step * t
        name = "{tamer.tier[%d].name}" % t
        s.text(name, x - 2, 36, step + 4, "center", color="$tag", visible="tamer.tiers > %d" % t)
        s.text(name, x - 2 + (7 if s.wide else 0), 36, step + 4, "center", "f1_grey", visible="tamer.tiers <= %d" % t)
        if t:
            if s.wide:
                s.image("frames/tamer_lock.png", x + 1, 36.5, 13, 13, visible="tamer.tiers <= %d" % t)
            s.rect(x - 0.5, 50, 1, 124, TIER_COLOUR)
    cx, cy = x0 + step / 2, 65  # the first tier's top row: a skill's group is moved from there
    count = max(len(nodes) for nodes in branches)
    move = lambda i: dict(x_bind="(tamer.node[%d].tier - 1) * %g" % (i, step), y_bind="tamer.node[%d].row * 7.5" % i)

    def line(i, k, colour):
        tiers, rows = "tamer.node[%d].tiers%d" % (i, k), "tamer.node[%d].from%d" % (i, k)
        xm = cx - 20  # where it turns, by the skill
        s.rect(xm - 1, cy - 1, 10, 2, colour)
        s.add("bar", x=xm - 1, y=cy - 1, w=2, h=122, bind=rows + " * 7.5 + 2", max=122, dir="ttb", fill=colour, visible=rows + " > 0")
        s.add("bar", x=xm - 1, y=cy - 121, w=2, h=122, bind="2 - " + rows + " * 7.5", max=122, dir="btt", fill=colour, visible=rows + " < 0")
        s.add("bar", x=xm + 1 - 3 * step, y=cy - 1, w=3 * step, h=2, bind="%s * %g - 30" % (tiers, step), max=3 * step, dir="rtl", fill=colour, y_bind=rows + " * 7.5")

    for lit in (0, 1):  # the lit lines over the dim ones
        for i in range(count):
            for k in (1, 2):
                on = " && tamer.node[%d].lit%d == 1" % (i, k) if lit else ""
                s.group("line%d_%d_%d" % (lit, i, k), lambda: line(i, k, LINE_LIT if lit else LINE_DIM),
                        visible="tamer.node > %d && tamer.node[%d].tiers%d > 0%s" % (i, i, k, on), **move(i))
    x4 = cx + 3 * step  # one or the other
    s.add("bar", x=x4 - 1, y=cy + 20, w=2, h=90, bind="tamer.choice_rows * 7.5 - 36", max=90, dir="ttb", fill=LINE_DIM, y_bind="tamer.choice_row * 7.5")
    s.rect(x4 - 3, cy - 1, 6, 2, LINE_DIM, y_bind="tamer.choice_row * 7.5 + tamer.choice_rows * 3.75")

    def skill(i):
        x, y, n = cx - 11, cy - 11, "tamer.node[%d]" % i
        for k, box in enumerate(("lock", "need", "open", "have", "max")):
            s.image("frames/tamer_n_%s.png" % box, x, y, 22, 22, visible="%s.state == %d" % (n, k))
        dim = [{"when": n + ".state == 0", "set": {"opacity": 0.35}}, {"when": n + ".state == 1", "set": {"opacity": 0.6}}]
        s.image("frames/tamer_icons.png", x + 5, y + 5, 13, 13, frames={"grid": [len(icons()), 1]}, frame=n + ".icon", states=dim, visible=n + ".icon >= 0")
        for a, b in ((37, 50), (72, 99)):  # the game's own that the skills use
            s.image("disc:menu/%d-%d" % (a, b), x + 5, y + 5, 12, 12, frames={"grid": [b - a + 1, 1]}, frame="-%d - %s.icon" % (a, n), states=dim,
                    visible="%s.icon <= -%d && %s.icon >= -%d" % (n, a, n, b))
        for r in range(3):
            at = dict(x_bind=n + ".ranks * -3")
            bx, there = cx + 0.5 + r * 6, "%s.ranks > %d" % (n, r)
            s.rect(bx, y + 25, 5, 3, "#000018", visible=there, **at)
            s.rect(bx + 0.5, y + 25.5, 4, 2, "#2c3478", visible="%s && %s.rank <= %d" % (there, n, r), **at)
            s.rect(bx + 0.5, y + 25.5, 4, 2, "#34f0a8", visible="%s.rank > %d && %s.state != 4" % (n, r, n), **at)
            s.rect(bx + 0.5, y + 25.5, 4, 2, "#ffd84a", visible="%s && %s.state == 4" % (there, n), **at)
        s.image("frames/tamer_n_sel.png", x - 2, y - 2, 26, 26, visible="tamer.sel == %d" % i)

    for i in range(count):
        s.group("node%d" % i, lambda: skill(i), visible="tamer.node > %d" % i, **move(i))


def detail(s):
    """The chosen skill: its name (one or two lines), rank, what it gives, what it asks for and its cost"""
    dx, dw = (272, 146) if s.wide else (202, 114)
    x, w = dx + 11, dw - 22
    name_h = "tamer.name_h" if s.wide else "tamer.name_hn"
    s.panel(dx, 31, dw, 150)
    s.text("{tamer.name}", x, 36, w, h=28, overflow="wrap", line_spacing=0.93)

    def values():
        s.text("{tamer.rank_label}", x, 36, w - 30, color="$tag")
        s.text("{tamer.rank}", x, 36, w, "right", visible="tamer.full == 0")
        s.text("{tamer.rank}", x, 36, w, "right", "f1_yellow", visible="tamer.full == 1")
        s.rule(x - 1, 51, w + 2)
        s.text("{tamer.now_label}", x, 55, w - 40, color="$tag", visible="tamer.has_now == 1")
        s.text("{tamer.now}", x, 55, w, "right", visible="tamer.has_now == 1")
        s.text("{tamer.next_label}", x, 55, w - 40, color="$tag", visible="tamer.has_next == 1", y_bind="14 * tamer.has_now")
        s.text("{tamer.next}", x, 55, w, "right", "f1_green", visible="tamer.has_next == 1", y_bind="14 * tamer.has_now")

    def needs():
        s.rule(x - 1, 56, w + 2)
        s.text("{tamer.full_label}", x, 60, w, font="f1_yellow", visible="tamer.full == 1")
        for i in range(4):
            there, ok = "tamer.need > %d" % i, "tamer.need[%d].ok" % i
            text = "{tamer.need[%d].%s}" % (i, "text" if s.wide else "short")
            y = dict(y_bind="tamer.need[%d].%s" % (i, "y" if s.wide else "yn"))
            s.tick(x, 63, visible="%s && %s == 1" % (there, ok), **y)
            s.image("frames/tamer_no.png", x + 1, 63, 8, 8, visible="%s && %s == 0" % (there, ok), **y)
            s.text(text, x + 13, 60, w - 13, h=28, overflow="wrap", line_spacing=0.93, visible="%s && %s == 1" % (there, ok), **y)
            s.text(text, x + 13, 60, w - 13, h=28, font="f1_grey", overflow="wrap", line_spacing=0.93, visible="%s && %s == 0" % (there, ok), **y)

    s.group("values", values, y_bind=name_h)
    s.group("needs", needs, y_bind=name_h + " + tamer.values_h")

    def cost():
        s.rule(x - 1, 158, w + 2)
        s.text("{tamer.cost_label}", x, 161, w - 20, color="$tag")
        s.text("{tamer.cost}", x, 161, w, "right", visible="tamer.can_pay == 1")
        s.text("{tamer.cost}", x, 161, w, "right", "f1_purple", visible="tamer.can_pay == 0")
    s.group("cost", cost, visible="tamer.cost > 0")


def summary(s):
    px, pw = (8, 196) if s.wide else (4, 144)
    x, w = px + 11, pw - 22
    s.panel(px, 31, pw, 150)
    s.text("{tamer.rank_name}", x, 36, w - 40, font="f1_yellow")
    s.text("{tamer.level}", x, 36, w, "right")
    s.text("{tamer.next_level_label}", x, 51, w, color="$tag")
    s.text("{tamer.next_level}", x, 54, w, "right", "f3")
    s.rect(x, 66, w, 5, "#000018")
    s.add("bar", x=x + 1, y=67, w=w - 2, h=3, bind="tamer.progress", max=1000, dir="ltr", fill="$blast")
    for i in range(4):
        y = 74 + 13 * i
        s.text("{tamer.count[%d].label}" % i, x, y, w - 30, color="$tag")
        s.text("{tamer.count[%d].value}" % i, x, y, w, "right", "f1_green" if i == 3 else "f1")
    s.rule(x - 1, 127, w + 2)
    per = 4 if s.wide else 2
    cw = (w - (per - 1) * 3) / per
    for i in range(4):
        bx, by, got = x + (i % per) * (cw + 3), 130 + (i // per) * 15, "tamer.badge[%d].got" % i
        s.chip(bx, by, cw, True, got + " == 1")
        s.chip(bx, by, cw, False, got + " == 0")
        s.text("{tamer.badge[%d].name}" % i, bx - 2, by + 0.5, cw + 4, "center", visible=got + " == 1")
        s.text("{tamer.badge[%d].name}" % i, bx - 2, by + 0.5, cw + 4, "center", "f1_grey", visible=got + " == 0")
    y = 160 if s.wide else 163
    s.text("{tamer.prize_label}", x, y, w - 34, color="$tag")
    s.text("{tamer.prize}", x, y, w, "right")
    ax, aw = (206, 212) if s.wide else (150, 166)
    x, w = ax + 11, aw - 22
    s.panel(ax, 31, aw, 150)
    s.text("{tamer.feats_label}", x, 36, w - 40, color="$tag")
    s.text("{tamer.feats}", x, 36, w, "right")
    for i in range(9):
        y, got = 51 + i * 13.6, "tamer.feat[%d].got" % i
        if s.style == "edit":
            s.nine("frames/cd_field.png", x, y + 1.5, 11, 11, 3)
        else:
            s.rect(x, y + 1.5, 11, 11, "#10132e", border=[1, "#353767"])
        s.tick(x + 0.5, y + 3, visible=got + " == 1")
        for on, font in ((1, "f1"), (0, "f1_grey")):
            s.text("{tamer.feat[%d].name}" % i, x + 15, y, w - 15 - 26, font=font, visible="%s == %d" % (got, on))
            s.text("+1", x, y, w - 9, "right", "f1_green" if on else font, visible="%s == %d" % (got, on))
    if s.style == "edit":
        s.nine("frames/cd_track.png", x + w - 5, 52, 6, 120, 2)
        s.nine("frames/cd_thumb.png", x + w - 5, 52, 6, 72, 2, y_bind="8 * tamer.feat_first")
    else:
        s.rect(x + w - 4, 52, 4, 120, "#10132e")
        s.rect(x + w - 4, 52, 4, 72, "#6b6bd6", y_bind="8 * tamer.feat_first")


def layout(style, wide, zones):
    s = Screen(style, wide)

    def middle():
        s.group("summary", lambda: summary(s), visible="tamer.page == 0")
        s.group("branch", lambda: tree(s, skills()), visible="tamer.page > 0")
        s.group("skill", lambda: detail(s), visible="tamer.page > 0")

    if "bg" in zones:
        s.out.append(zones["bg"])
    s.group("z_top", lambda: head(s), **zones["z_top"])
    s.group("z_tab", lambda: points(s), **zones["z_tab"])
    s.group("z_mid", middle, **zones["z_mid"])
    s.group("z_help", lambda: foot(s), **zones["z_help"])
    return s.out


def zones_of(kind):
    """The field menu's backdrop and its panels' opening and closing, as the Digilog's screen has them"""
    d = json.loads((UI / "classic-edit/screens/field_journal.json").read_text(encoding="utf-8"))
    g = next(e for e in d["elements"] if e["id"] == kind)
    z = {e["id"]: {k: v for k, v in e.items() if k in ("pivot", "anim")} for e in g["children"]}
    z["bg"] = next(e for e in g["children"] if e["id"] == "bg")
    return z


def write(theme, elements):
    path = UI / theme / "screens/field_tamer.json"
    tmp = path.with_suffix(".tmp")
    tmp.write_text(json.dumps({"screen": "field_tamer", "elements": elements}, ensure_ascii=False, indent=1) + "\n", encoding="utf-8", newline="\n")
    os.replace(tmp, path)
    print(path.relative_to(NATIVE), path.stat().st_size)


def main():
    def side(kind, visible):
        wide = kind == "wide"
        return {"type": "group", "id": kind, "x": 0, "y": 0, "w": 426 if wide else 320, "h": 240, "anchor": "tc", "visible": visible,
                "children": layout("edit", wide, zones_of(kind))}

    write("classic-edit", [side("wide", "view.wide"), side("narrow", "!view.wide")])
    flat = {k: v for k, v in zones_of("narrow").items() if k != "bg"}  # the game draws the backdrop
    write("classic", [{"type": "group", "id": "narrow", "x": 0, "y": 0, "w": 320, "h": 240, "anchor": "tc", "children": layout("classic", False, flat)}])


if __name__ == "__main__":
    main()
