"""How a DW3 rig's bones are turned against their Digital Card Battle twins', found from the two meshes.

The two games model one Digimon with the same parts, but a part's own axes need not agree (Phoenixmon's wings lie along x in DW3 and along -y in DCB,
its tail feathers carry their fan in the mesh in DCB and in the bone in DW3), and the vertices come in another order and, for some parts, remade.
bind() gives, for each DW3 bone, the rotation A with  DW3 vertex ~ size * A * DCB vertex + offset : a pose goes over as  A(parent) * R * A(bone)^T
(dcbattacks.transfer). Standard library only, as the rest of the installer."""
import itertools, math


def mul(A, B): return [[sum(A[i][k] * B[k][j] for k in range(3)) for j in range(3)] for i in range(3)]


def tr(A): return [[A[j][i] for j in range(3)] for i in range(3)]


def angle(R): return math.degrees(math.acos(max(-1.0, min(1.0, (R[0][0] + R[1][1] + R[2][2] - 1) / 2))))


def eigen(a):
    """a symmetric matrix's eigenvalues and eigenvectors (the columns), by Jacobi's rotations"""
    n = len(a); a = [r[:] for r in a]; v = [[float(i == j) for j in range(n)] for i in range(n)]
    for _ in range(60):
        if sum(a[i][j] ** 2 for i in range(n) for j in range(n) if i != j) < 1e-18 * max(sum(a[i][i] ** 2 for i in range(n)), 1e-300): break
        for p in range(n):
            for q in range(p + 1, n):
                if abs(a[p][q]) < 1e-300: continue
                th = (a[q][q] - a[p][p]) / (2 * a[p][q]); t = (1 if th >= 0 else -1) / (abs(th) + math.sqrt(th * th + 1)); c = 1 / math.sqrt(t * t + 1); s = t * c
                for k in range(n): a[k][p], a[k][q] = c * a[k][p] - s * a[k][q], s * a[k][p] + c * a[k][q]
                for k in range(n): a[p][k], a[q][k] = c * a[p][k] - s * a[q][k], s * a[p][k] + c * a[q][k]
                for k in range(n): v[k][p], v[k][q] = c * v[k][p] - s * v[k][q], s * v[k][p] + c * v[k][q]
    return [a[i][i] for i in range(n)], v


def horn(P, Q):
    """the rotation R and the move t that put the points P on their pairs Q (Q ~ R P + t), least squares: Horn's quaternion"""
    n = len(P); pc = [sum(p[a] for p in P) / n for a in range(3)]; qc = [sum(q[a] for q in Q) / n for a in range(3)]
    S = [[sum((p[i] - pc[i]) * (q[j] - qc[j]) for p, q in zip(P, Q)) for j in range(3)] for i in range(3)]
    N = [[S[0][0] + S[1][1] + S[2][2], S[1][2] - S[2][1], S[2][0] - S[0][2], S[0][1] - S[1][0]],
         [0, S[0][0] - S[1][1] - S[2][2], S[0][1] + S[1][0], S[2][0] + S[0][2]],
         [0, 0, -S[0][0] + S[1][1] - S[2][2], S[1][2] + S[2][1]],
         [0, 0, 0, -S[0][0] - S[1][1] + S[2][2]]]
    for i in range(4):
        for j in range(i): N[i][j] = N[j][i]
    w, v = eigen(N); m = max(range(4), key=lambda i: w[i]); c, x, y, z = (v[i][m] for i in range(4))
    R = [[1 - 2 * (y * y + z * z), 2 * (x * y - z * c), 2 * (x * z + y * c)], [2 * (x * y + z * c), 1 - 2 * (x * x + z * z), 2 * (y * z - x * c)],
         [2 * (x * z - y * c), 2 * (y * z + x * c), 1 - 2 * (x * x + y * y)]]
    return R, [qc[i] - sum(R[i][j] * pc[j] for j in range(3)) for i in range(3)]


def turns():
    """the 24 rotations that take the axes to the axes: where the search starts from"""
    out = []
    for p in itertools.permutations(range(3)):
        for s in itertools.product((1, -1), repeat=3):
            R = [[float(s[i] * (p[i] == j)) for j in range(3)] for i in range(3)]
            if R[0][0] * (R[1][1] * R[2][2] - R[1][2] * R[2][1]) - R[0][1] * (R[1][0] * R[2][2] - R[1][2] * R[2][0]) + R[0][2] * (R[1][0] * R[2][1] - R[1][1] * R[2][0]) > 0:
                out.append(R)
    return out


def spread(P):
    c = [sum(p[a] for p in P) / len(P) for a in range(3)]
    return c, math.sqrt(sum((p[a] - c[a]) ** 2 for p in P for a in range(3)) / len(P)) or 1.0


def match(P, Q, rounds=12):
    """-> [(A, misfit)] best first, and Q's size over P's: every rotation that sits the shape P on the shape Q (points in no order, each paired with
    its nearest and fitted again, from each of the 24 starts), the misfit being the points' mean distance over Q's size"""
    pc, ps = spread(P); qc, qs = spread(Q)
    P = [[(p[a] - pc[a]) * qs / ps for a in range(3)] for p in P]; Q = [[q[a] - qc[a] for a in range(3)] for q in Q]
    near = lambda x, S: min(S, key=lambda y: (x[0] - y[0]) ** 2 + (x[1] - y[1]) ** 2 + (x[2] - y[2]) ** 2)
    put = lambda R, t: [[sum(R[i][j] * p[j] for j in range(3)) + t[i] for i in range(3)] for p in P]
    found = []
    for R in turns():
        t = [0.0, 0.0, 0.0]
        for _ in range(rounds):
            M = put(R, t); pairs = [(p, near(m, Q)) for p, m in zip(P, M)] + [(P[M.index(near(q, M))], q) for q in Q]
            R, t = horn([a for a, _ in pairs], [b for _, b in pairs])
        M = put(R, t)
        e = math.sqrt((sum(math.dist(m, near(m, Q)) ** 2 for m in M) + sum(math.dist(q, near(q, M)) ** 2 for q in Q)) / (len(P) + len(Q))) / qs
        same = [n for n, (F, _) in enumerate(found) if angle(mul(R, tr(F))) < 3]
        if not same: found.append((R, e))
        elif e < found[same[0]][1]: found[same[0]] = (R, e)
    return sorted(found, key=lambda x: x[1]), qs / ps


GOOD, TIE = 0.05, 0.02      # a misfit over GOOD is a part remade; fits within TIE of the best are the same shape seen another way (a flat feather)


def bind(model, dcb, twin):
    """-> each DW3 bone's A, the fits' report [(bone, twin, misfit, size, degrees, taken from the mesh)] and DW3's size over DCB's.
    Of the fits that tie, the smallest turn (a flat part fits turned over as well); a remade part takes its parent's A: its own rotation as it is"""
    eye = [[1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, 1.0]]; A = [eye] * len(model['bones']); report = []; sizes = []
    for w, bone in enumerate(model['bones']):      # parents come first in DW3's list
        if w not in twin:      # a part DCB's rig doesn't have (dcbattacks.transfer leaves it as its idle has it): its parent's A, for what hangs from it
            A[w] = A[bone['parent']] if bone['parent'] >= 0 else eye; report.append((w, None, None, None, round(angle(A[w]), 1), False)); continue
        fits, size = match(dcb['bones'][twin[w]]['verts'], bone['verts']); best = fits[0][1]; own = best <= GOOD
        if own: A[w] = min((f for f in fits if f[1] <= best + TIE), key=lambda f: angle(f[0]))[0]; sizes.append(size)
        elif bone['parent'] >= 0: A[w] = A[bone['parent']]
        report.append((w, twin[w], round(best, 4), round(size, 3), round(angle(A[w]), 1), own))
    sizes.sort()
    return A, report, sizes[len(sizes) // 2]
