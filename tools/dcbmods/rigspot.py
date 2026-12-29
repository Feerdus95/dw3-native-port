"""Where a spot of Digital Card Battle's fighter is on Digimon World 2003's own model of it, for the rigs that are not DCB's bone for bone.

rigfit.bind gives each DW3 bone's turn against its DCB twin; with the two meshes' middles and sizes that is the whole fit, DW3 vertex ~ size * A *
(DCB vertex - DCB's middle) + DW3's middle. A pose goes over with the turns alone (dcbattacks.transfer), so a part that is longer, shorter or
somewhere else on DW3's body (an arm on a smaller trunk, a shorter cannon) leaves what DCB's effect scripts put by it, in DCB's own numbers, off
the model: the cannon's shot beside its mouth. These take a point across the fit instead: one of the part itself, as the fit says nothing of
what is away from it (what is by a part goes as the part's nearest vertex does). Standard library only, as the rest of the installer."""
import math
import rigfit


def parts(model, dcb, twin, A):
    """-> {DCB bone: (its DW3 twin, DCB's middle, DW3's middle, DW3's size over DCB's, the twin's A)}, as dcbattacks.body_of pairs them"""
    out = {}
    for w, d in sorted(twin.items(), reverse=True):
        if not dcb['bones'][d]['verts'] or not model['bones'][w]['verts']: continue
        (cd, sd), (cw, sw) = rigfit.spread(dcb['bones'][d]['verts']), rigfit.spread(model['bones'][w]['verts'])
        out[d] = (w, cd, cw, sw / sd, A[w])
    return out


def across(part, q):
    """a point of a DCB bone's own space -> the same spot in its DW3 twin's"""
    _, cd, cw, size, A = part
    return [cw[i] + size * sum(A[i][j] * (q[j] - cd[j]) for j in range(3)) for i in range(3)]


def hung(part, q, k):
    """what hangs from a DCB bone at Q (DCB's units) -> where it hangs to be at the same spot of DW3's part: dcbattacks.body_of has the bone at
    DW3's joint with DCB's axes, and what hangs K times its own numbers from there (the DW3 bone's own turn is DCB's with A undone)"""
    p = across(part, q); A = part[4]
    return [sum(A[j][i] * p[j] for j in range(3)) / k for i in range(3)]


def nearest(dcb, M, p, among, gone=()):
    """-> (distance, bone, where) of the vertex nearest the point P of DCB's world under the pose's matrices M, of the bones AMONG less those GONE"""
    best = (math.inf, None, None)
    for d in among:
        if d in gone: continue
        for v in dcb['bones'][d]['verts']:
            at = [sum(M[d][i][j] * v[j] for j in range(3)) + M[d][i][3] for i in range(3)]; x = math.dist(p, at)
            if x < best[0]: best = (x, d, at)
    return best


def moved(part, p, Md, Ww, k, shift):
    """the point P of DCB's world, by a bone whose matrix there is MD -> where that spot of DW3's twin (matrix WW in DW3's world: K times DCB's,
    plus SHIFT) is, back in DCB's units"""
    size = [sum(Md[j][i] ** 2 for j in range(3)) or 1.0 for i in range(3)]
    q = across(part, [sum(Md[j][i] * (p[j] - Md[j][3]) for j in range(3)) / size[i] for i in range(3)])
    return [(sum(Ww[i][j] * q[j] for j in range(3)) + Ww[i][3] - shift[i]) / k for i in range(3)]
