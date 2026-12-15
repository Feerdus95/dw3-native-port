"""The card folders' / deck editor's / album's own pixel-art frames for classic-edit (assets/ui/classic-edit/frames/cd_*.png), drawn
with tools/ui_frames.py's pieces: the selection rings round a card (blue, orange once picked, grey when frozen), the list's scroll track and
thumb, the name entry's keys and its name field.

    python native/tools/ui_frames_cards_deck.py [out_dir]
"""
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import ui_frames as U  # noqa: E402

if len(sys.argv) > 1:
    U.OUT = Path(sys.argv[1])
CL = U.CLEAR


def box(name, w, h, cut, fill, edge):
    """a w x h box with stair corners: a 1-pixel edge round fill(x, y)"""
    return U.png(name, [[(U.rgba(edge) if U.edge(x, y, w, h, cut) else fill(x, y)) if U.inside(x, y, w, h, cut) else CL
                         for x in range(w)] for y in range(h)])


def ring(name, w, h, cut, rim, glow, t=2):
    """a frame t thick in rim with a 1-pixel glow inside it, the middle clear (a "nine", slice 6)"""
    def px(x, y):
        if not U.inside(x, y, w, h, cut):
            return CL
        if not U.inside(x - t, y - t, w - 2 * t, h - 2 * t, max(cut - t, 0)):
            return U.rgba(rim)
        if not U.inside(x - t - 1, y - t - 1, w - 2 * t - 2, h - 2 * t - 2, max(cut - t - 1, 0)):
            return U.rgba(glow)
        return CL
    return U.png(name, [[px(x, y) for x in range(w)] for y in range(h)])


ring("cd_ring.png", 16, 16, 4, U.SEL_RIM, U.SEL_TOP)
ring("cd_ring_o.png", 16, 16, 4, 0xFFAE2B, 0xA85800)
ring("cd_ring_g.png", 16, 16, 4, U.OFF_RIM, U.OFF_TOP)
box("cd_track.png", 6, 12, 1, lambda x, y: U.rgba(U.RULE_DARK), U.RULE_HI)
U.bar("cd_thumb.png", 6, 12, 1)
box("cd_key.png", 16, 16, 2, lambda x, y: U.mix(U.PANEL_TOP, U.PANEL_BOT, y / 15), U.RULE_HI)
box("cd_field.png", 12, 16, 2, lambda x, y: U.rgba(U.RULE_DARK), U.RULE_HI)
