"""Digital Card Battle's frame-by-frame textures (SUG_startTexAnim / SUG_tickTexAnim on a .tam, PAK chunk 4) for an effect model: the sheet's frames
are copied one after another over its first, which is the one the model's faces show. Here the frames become a strip in the sheet's own place in the
effect's page, and two rows of its "SCRL" table roll it a frame at a time (wg_fx.scrolls): DCB's copy over the first frame loses it, so after
the first turn the last frame shows twice. Only what the port's roll can do: frames of one length that loop to the first."""
import struct
import pak


def tam(epak, sub):
    """the pak's TAM SUB -> (cell halfwords, cell rows, [(ticks, halfwords across, rows down)] a frame) or None when there is none or it can't be rolled"""
    b = open(epak, 'rb').read(); c = next((c for c in pak.chunks(b) if c[0] == 4 and c[1] == sub), None)
    if c is None: return None
    count, loop, w, h = struct.unpack_from('<4B', b, c[2]); frames = [struct.unpack_from('<h2B', b, c[2] + 4 + 4 * n) for n in range(count)]
    if count < 2 or loop != 1 or len({f[0] for f in frames}) != 1 or frames[0][0] < 1: return None      # loop: bit 0 copies the frames, the rest is the frame to loop to
    return w, h, frames


def strip(epak, sub, page, faces, at, tim):
    """the model SUB's faces (wg_fx.model_of's, already in PAGE) moved to the first cell of its frames' strip; AT[sub] is where its sheet went, and
    AT['flip', sub] becomes (x in halfwords, y, cells, a cell's halfwords, its rows, a frame's ticks). TIM: wg_fx.tim"""
    if ('flip', sub) in at or sub not in at: return
    at['flip', sub] = None; t = tam(epak, sub)
    if t is None: return
    w, h, frames = t; x, y, half, _ = at[sub]; _, rows, wide = tim(epak, sub); cells = len(frames) + 1
    across = lambda d: (-(-2 * w // d) + 1) // 2 * 2      # a cell's bytes with every D-th texel kept
    div = next((d for d in (1, 2, 4) if cells * across(d) <= wide), None)
    if div is None: return
    cw = across(div); ch = h // half; u0, v0 = 4 * frames[0][1], frames[0][2] // half      # a cell's bytes and rows; the first frame's texels
    inside = lambda u, v: 0 <= u - 4 * x - u0 < 4 * w and 0 <= v - y - v0 < ch
    if not all(inside(u, v) for f, _ in faces for u, v in f['uv']): return      # the model shows more than its first frame
    texel = lambda row, i: row[i // 2] >> (4 * (i % 2)) & 15 if i // 2 < len(row) else 0
    for r in range(len(rows) // half): page.rows[y + r][2 * x:2 * x + wide] = bytes(wide)
    for n, (_, fu, fv) in enumerate(frames + frames[-1:]):
        for r in range(ch):
            row = rows[fv + r * half] if fv + r * half < len(rows) else b''
            page.rows[y + r][2 * x + n * cw:2 * x + (n + 1) * cw] = bytes(texel(row, 4 * fu + 2 * i * div) | texel(row, 4 * fu + (2 * i + 1) * div) << 4 for i in range(cw))
    for f, _ in faces: f['uv'] = [[4 * x + (u - 4 * x - u0) // div, v - v0] for u, v in f['uv']]
    at['flip', sub] = (x, y, cells, cw // 2, ch, frames[0][0])


def rolls(events, ticks, at, rows, clip_at):
    """ROWS (wg_fx.scrolls's) with the strips' rolls: once the whole strip when the first frame is over, then all but its last cell every frame"""
    made = {}
    for t, ev, i, kind, r in events:
        if ev == 'create' and kind == 'model' and r.get('mTexAnim', -1) >= 0 and at.get(('flip', r.get('id'))): made[i] = r['id']
        elif ev == 'on' and i in made:
            x, y, cells, cw, ch, dur = at['flip', made[i]]; a = t + clip_at
            rows.setdefault((x, y, cells * cw, ch), (x, y, cells * cw, ch, -cw, 0, 1, a + dur, a + dur + 1))
            rows.setdefault((x, y, (cells - 1) * cw, ch), (x, y, (cells - 1) * cw, ch, -cw, 0, dur, a + 2 * dur, ticks))
