"""Digital Card Battle's sprite sheets (PAK chunk 3) for wg_fx: the sheet a sprite effect names among a pak's several, its mirrored frames and
its loop (dcb_decomp sug_sprite.c: SUG_drawSprite, SpriteSheet), and a second try with smaller sprites when the effect's one page is full."""
import struct
import pak


def chunk(b, sub=None):
    """the pak's sprite sheet SUB, else its first"""
    sheets = [c for c in pak.chunks(b) if c[0] == 3]
    return next((c for c in sheets if c[1] == sub), sheets[0])


def corners(u, v, w, h, flip_x=False, flip_y=False):
    """a frame's four texels in strip order; DCB mirrors a frame by swapping its ends"""
    us = (u + w - 1, u) if flip_x else (u, u + w - 1); vs = (v + h - 1, v) if flip_y else (v, v + h - 1)
    return [[us[0], vs[0]], [us[1], vs[0]], [us[0], vs[1]], [us[1], vs[1]]]


def loop(pak_path, sub=None):
    """the frame the sheet goes on from after its last, negative: it hides"""
    b = open(pak_path, 'rb').read(); c = chunk(b, sub)
    return struct.unpack_from('<b', b, c[2] + 0x18)[0]


def wrap(age, durations, back):
    """the tick of the sheet's first run that shows at AGE, with the frames from BACK played over and over"""
    total = sum(durations); start = sum(durations[:back]) if back >= 0 else total
    return age if age < total or total <= start else start + (age - total) % (total - start)


def fit(make, sizes=(0, 1)):
    """MAKE(small) with the first of SIZES whose textures fit the page"""
    for small in sizes:
        try: return make(small)
        except AssertionError as e:
            if 'page is full' not in str(e) or small == sizes[-1]: raise
