"""A Digital Card Battle pose on a DW3 rig whose bones hang another way than their twins' (dcbattacks.transfer does the rigs that hang alike).

DW3's Seraphimon hangs four wings of a side from the fifth where DCB hangs the five from the body, has one piece of shoulder where DCB has two,
and its legs are roots of their own (the bone list gives them no parent) where DCB's hang from the hips. So a bone takes its twin's turn in the
world, and its own turn is that against its DW3 parent's: with the same tree on both sides it is dcbattacks.transfer's A(parent) * R * A(bone)^T.
A root that is not the body's (a leg) stays where the idle has it in the body, turned with it; a bone hung another way keeps DW3's own offset;
a rig's STILL bones (the ones with no twin) keep the idle's pose. With the rig's FEET (DW3's bones, DCB's) the soles are as high as DCB's."""
import contextlib
import dcb2dw3 as D, todcbm, rigfit, dcbattacks
from fximpact import swapped

EYE = [[1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, 1.0]]


def turn_of(M):
    """a bone's world (D.fk's rows) -> its rotation alone: the columns without their size"""
    n = [sum(M[r][c] ** 2 for r in range(3)) ** 0.5 or 1.0 for c in range(3)]
    return [[M[r][c] / n[c] for c in range(3)] for r in range(3)]


def transfer_of(rig):
    """-> transfer(model, idle, dcb, A, twin, frame, k, shift), as dcbattacks.transfer's, for RIG's tree"""
    still = set(getattr(rig, 'STILL', ())); feet = getattr(rig, 'FEET', None)

    def transfer(model, idle, dcb, A, twin, frame, k, shift):
        M = D.fk(dcb, frame); world = []; row = []; first = next(w for w, b in enumerate(model['bones']) if b['parent'] < 0)
        for w, bone in enumerate(model['bones']):
            d = twin[w]; par = bone['parent']; up = world[par] if par >= 0 else EYE
            if w in still:
                row.append(tuple(tuple(int(round(c)) for c in t) for t in idle[w])); world.append(rigfit.mul(up, D.mat_zyx(idle[w][1]))); continue
            R = turn_of(M[d]); mine = rigfit.mul(R, rigfit.tr(A[w])); world.append(mine)
            rot = todcbm.euler_zyx(rigfit.mul(rigfit.tr(up), mine))
            if w == first: pos = [k * frame[d][0][a] + shift[a] for a in range(3)]
            elif par < 0:      # hung from the body as the idle has it: DW3's legs are longer than DCB's, their hips stay in the pelvis
                off = [idle[w][0][a] - idle[first][0][a] for a in range(3)]; was = D.mat_zyx(idle[first][1])
                own = [sum(was[j][a] * off[j] for j in range(3)) for a in range(3)]
                pos = [row[first][0][a] + sum(world[first][a][j] * own[j] for j in range(3)) for a in range(3)]
            elif dcb['bones'][d]['parent'] == twin[par] and par not in still:
                Ap = A[par]; moved = [frame[d][0][a] - dcb['bones'][d]['pos'][a] for a in range(3)]
                pos = [idle[w][0][a] + k * sum(Ap[a][j] * moved[j] for j in range(3)) for a in range(3)]
            else: pos = idle[w][0]
            row.append((tuple(int(round(c)) for c in pos), rot, tuple(int(round(sum(A[w][a][j] ** 2 * frame[d][2][j] for j in range(3)))) for a in range(3))))
        if feet:      # legs that are not DCB's leave the feet higher or lower: the roots go to where the soles are as high as DCB's, K times
            sole = lambda m, W, bones: max(sum(W[b][1][j] * v[j] for j in range(3)) + W[b][1][3] for b in bones for v in m['bones'][b]['verts'])
            down = int(round(k * sole(dcb, M, feet[1]) - sole(model, D.fk(model, row), feet[0])))
            row = [((p[0], p[1] + down, p[2]), r, s) if model['bones'][w]['parent'] < 0 else (p, r, s) for w, (p, r, s) in enumerate(row)]
        return row
    return transfer


@contextlib.contextmanager
def fitted(rig):
    """the block's dcbattacks.build takes the pose across RIG's tree; its FIT, when it has one, is the misfit up to which a mesh says how its bone is
    turned (rigfit.GOOD: DW3 drew this Digimon anew, no part is DCB's point for point) and its SIZE is DW3's size over DCB's"""
    bind = rigfit.bind

    def sized(model, dcb, twin):
        A, report, k = bind(model, dcb, twin)
        return A, report, getattr(rig, 'SIZE', None) or k
    with swapped(rigfit, GOOD=getattr(rig, 'FIT', rigfit.GOOD), bind=sized), swapped(dcbattacks, transfer=transfer_of(rig)): yield
