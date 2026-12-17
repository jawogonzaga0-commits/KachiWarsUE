# Last stage of kb_weapons.build_clip: both arms of a clip are solved together so that they stay inside what real arms can do and nothing flips.
# Unknowns per frame and arm: fist position, hand rotation, elbow swing. Least squares (Gauss-Newton, numeric derivatives) over the whole clip:
#   hold:   the authored weapon line and fist place (tight at the hit frames), both hands on one handle / barrel, the guard pose at both ends of a section
#   limit:  upper arm twist, forearm + hand twist, wrist bend, arm reach, torso and head clearance, turn per frame
# The weapon may start its strike a frame or two earlier and roll in the fist; hit frames and the body's keys do not move.
import math
import numpy as np
from kb_anim import V, Mtx, FPS, cs

FIST = (0.068, 0.018)
LIM = dict(uarm=70.0, turn=72.0, bend=59.0, speed=42.0)
n3 = lambda v: v / np.maximum(1e-9, np.linalg.norm(v, axis=-1, keepdims=True))
dot = lambda a, b: (a * b).sum(-1)
mv = lambda M, v: np.einsum("...ij,...j->...i", M, v)
mm = lambda A, B: np.einsum("...ij,...jk->...ik", A, B)
mtm = lambda A, B: np.einsum("...ji,...jk->...ik", A, B)


def expm(w):
    t = np.linalg.norm(w, axis=-1); k = w / np.maximum(1e-9, t)[..., None]; K = np.zeros(w.shape + (3,)); x, y, z = k[..., 0], k[..., 1], k[..., 2]
    K[..., 0, 1], K[..., 0, 2], K[..., 1, 0], K[..., 1, 2], K[..., 2, 0], K[..., 2, 1] = -z, y, z, -x, -y, x
    return np.eye(3) + np.sin(t)[..., None, None] * K + (1 - np.cos(t))[..., None, None] * mm(K, K)


def roty(deg):
    a = np.radians(deg); M = np.zeros(a.shape + (3, 3)); M[..., 0, 0] = M[..., 2, 2] = np.cos(a); M[..., 0, 2] = np.sin(a); M[..., 2, 0] = -np.sin(a); M[..., 1, 1] = 1; return M


def twist(rest, par, ch):
    M = mm(np.swapaxes(rest, -1, -2), mtm(par, ch)); return np.degrees(2 * np.arctan2(M[..., 0, 2] - M[..., 2, 0], 1 + np.trace(M, axis1=-2, axis2=-1)))


def wrap(a): return (a + 180) % 360 - 180


def angle(A, B):
    R = mtm(A, B); v = np.stack([R[..., 2, 1] - R[..., 1, 2], R[..., 0, 2] - R[..., 2, 0], R[..., 1, 0] - R[..., 0, 1]], -1)
    return np.degrees(np.arctan2(np.linalg.norm(v, axis=-1) / 2, (np.trace(R, axis1=-2, axis2=-1) - 1) / 2))


over = lambda v, lim, k: np.maximum(0, np.abs(v) - lim) / k


class Problem:
    def __init__(s, rig, frames, hits, pins, mat_of, opts):
        s.rig, s.n, s.o = rig, len(frames), opts; n = s.n; rest = lambda c, p: np.array(rig.rest_anim[p].to_3x3().normalized()).T @ np.array(rig.rest_anim[c].to_3x3().normalized())
        s.a, s.b = (rig.head["lowerarm_r"] - rig.head["upperarm_r"]).length, (rig.head["hand_r"] - rig.head["lowerarm_r"]).length; s.rU, s.rH, s.rL = {}, {}, {}; s.H0 = {}
        for q in "lr": s.rU[q], s.rH[q], s.H0[q] = rest("upperarm_" + q, "clavicle_" + q), rest("hand_" + q, "lowerarm_" + q), np.array(rig.rest_anim["hand_" + q].to_3x3().normalized())
        s.S, s.C, s.Rr, s.p0, s.p1, s.hd, s.Ch = {q: [] for q in "lr"}, {q: [] for q in "lr"}, [], [], [], [], []; s.F, s.R, s.free, s.out = {}, {}, {}, {}
        W = {q: [] for q in "lr"}; T = {q: [] for q in "lr"}; O = {q: [] for q in "lr"}
        for P in frames:
            rig.apply(P); g = lambda b: rig.pb[b].matrix; s.Rr.append(np.array(rig.Rroot)); s.p0.append(np.array(g("pelvis").to_translation())); s.p1.append(np.array(g("spine_05").to_translation())); s.Ch.append(np.array(g("spine_05").to_3x3().normalized())); s.hd.append(np.array((g("head").to_translation() + rig.pb["head"].tail) / 2))
            for q in "lr":
                sh, el, ha = (np.array(g(b + q).to_translation()) for b in ("upperarm_", "lowerarm_", "hand_")); s.S[q].append(sh); s.C[q].append(np.array(g("clavicle_" + q).to_3x3().normalized()))
                u = n3(ha - sh); o = (el - sh) - u * dot(el - sh, u)
                if np.linalg.norm(o) < .012: o = np.array(g("lowerarm_" + q).to_3x3().normalized())[:, 2] * -1; o -= u * dot(o, u)
                O[q].append(n3(o)); T[q].append(ha); W[q].append(np.array(g("hand_" + q).to_3x3().normalized()) @ s.H0[q].T)
        for k in ("Rr", "p0", "p1", "hd", "Ch"): setattr(s, k, np.array(getattr(s, k)))
        s.act = []
        for q in "lr":
            s.S[q], s.C[q] = np.array(s.S[q]), np.array(s.C[q]); x = 1 if q == "r" else -1; s.out[q] = np.array(O[q]); s.R[q] = np.array(W[q])
            s.free[q] = np.array([P.get("wrist_" + q) is None for P in frames]); off = np.array(cs((x, 0, 0))) * FIST[0] + np.array(cs((0, 0, -1))) * FIST[1]; s.off = getattr(s, "off", {}); s.off[q] = off
            s.F[q] = np.array(T[q]) + np.where(s.free[q].all(), 0, 1) * mv(s.R[q], off)
        t = np.arange(n) / FPS; near = np.zeros(n); near[:] = 0
        for h in hits: near = np.maximum(near, np.clip(1 - np.maximum(0, np.abs(t - h) - .012) / .085, 0, 1))
        s.near, s.pin = near, np.array([i in pins for i in range(n)]); s.two = np.array([(P.get("two_w", 1.0) if ("two" in P or "fore" in P) else 0.0) for P in frames]); s.gun = any("fore" in P for P in frames)
        s.along = np.array([P.get("two", 0.0) for P in frames]); s.fore = np.array([P.get("fore", (0, 0)) for P in frames]); s.rifle = any("rifle" in P for P in frames)
        s.ax = {q: np.array(cs(((1 if q == "r" else -1), 0, 0) if any("aim_" + q in P for P in frames) and not (s.rifle and q == "r") else (0, 1, 0))) for q in "lr"}
        s.A0 = {q: mv(s.R[q], s.ax[q]) for q in "lr"}; s.long = opts.get("shaft", ()); s.cap = np.ones(n)

    def lead_in(s, o, pins, reach=9):
        """o: the same clip before its guard frames were replaced. The frames around each guard pose turn gradually into the guard's own arms, so nothing pops there."""
        for q in "lr":
            body = lambda p, i: mtm(p.Rr[i], p.R[q][i]); dF, dR, dO, gap = [], [], [], []
            for i in pins:
                D = body(s, i) @ body(o, i).T; a = angle(np.eye(3)[None], D[None])[0]; ax = np.array([D[2, 1] - D[1, 2], D[0, 2] - D[2, 0], D[1, 0] - D[0, 1]])
                if a > 179: w_, v = np.linalg.eigh(D + D.T); ax = v[:, -1]
                dR.append(n3(ax) * math.radians(a)); dF.append(s.Rr[i].T @ (s.F[q][i] - o.F[q][i])); u = n3(s.F[q][i] - s.S[q][i]); dO.append(math.atan2(np.cross(o.out[q][i], s.out[q][i]) @ u, o.out[q][i] @ s.out[q][i]))
            for j in range(s.n):
                if j in pins: continue
                k = min(range(len(pins)), key=lambda k: abs(pins[k] - j)); x = abs(pins[k] - j) / reach
                if x >= 1: continue
                w = 1 - x * x * (3 - 2 * x); Rr = s.Rr[j]; s.F[q][j] += Rr @ dF[k] * w
                if not s.free[q].all(): s.R[q][j] = expm((Rr @ dR[k] * w)[None])[0] @ s.R[q][j]
                u = n3(s.F[q][j] - s.S[q][j]); s.out[q][j] = expm((u * dO[k] * w)[None])[0] @ s.out[q][j]
            s.A0[q] = mv(s.R[q], s.ax[q])
        d = np.array([min(abs(i - k) for k in pins) for i in range(s.n)]); s.cap = np.minimum(1.0, np.array([.30, .30, .55, .8, 1.0])[np.minimum(np.maximum(d, np.roll(d, 1)), 4)]); s.cap[0] = 1.0

    def forward(s, X):
        """X (n, 2, 7): fist offset, rotation vector (rad), elbow swing (rad); in the frame of the turning body"""
        r = {}
        for k, q in enumerate("lr"):
            dp, w, ph = X[:, k, :3], X[:, k, 3:6], X[:, k, 6]; F = s.F[q] + mv(s.Rr, dp); alone = s.free[q].all()
            R = mm(expm(mv(s.Rr, w)), s.R[q]); T = F if alone else F - mv(R, s.off[q]); d = T - s.S[q]; L = np.linalg.norm(d, axis=1); u = d / L[:, None]; a, b = s.a, s.b
            Lc = np.minimum(L, (a + b) * .9995); al = (a * a - b * b + Lc ** 2) / (2 * Lc); h = np.sqrt(np.maximum(1e-10, a * a - al ** 2)); o = s.out[q] - u * dot(s.out[q], u)[:, None]; o = n3(o); c = np.cross(u, o)
            o = o * np.cos(ph)[:, None] + c * np.sin(ph)[:, None]; E = s.S[q] + u * al[:, None] + o * h[:, None]
            def fr(y): y = n3(y); z = -n3(o - y * dot(o, y)[:, None]); return np.stack((np.cross(y, z), y, z), -1)
            U, Lo = fr(E - s.S[q]), fr(T - E); H = mm(Lo, s.rH[q]) if alone else mm(R, s.H0[q]); t = np.zeros(s.n) if alone else twist(s.rH[q], Lo, H)
            Ls = mm(Lo, roty(wrap(t) * .4)); bend = angle_between(Lo[..., 1], H[..., 1]); r[q] = dict(F=F, R=R, T=T, L=L, o=o, E=E, U=U, Lo=Ls, H=H, t=t, bend=bend, ut=twist(s.rU[q], s.C[q], U))
        return r

    def residual(s, X):
        r = s.forward(X); out = []; n = s.n; nr = s.near; add = lambda v: out.append(v.reshape(n, -1)); hold = np.where(s.pin, s.o.get("pin", 1.0), s.o.get("firm", 1.0))
        for k, q in enumerate("lr"):
            f = r[q]; dp, w, ph = X[:, k, :3], X[:, k, 3:6], X[:, k, 6]; alone = s.free[q].all(); tied = s.two if q == "l" else np.zeros(n); lead = 1 - .97 * tied
            add(dp / (.09 - .06 * nr)[:, None] * (hold * lead)[:, None]); add(ph[:, None] / math.radians(110) * np.where(s.pin, s.o.get("pin", 1) * 3, 1)[:, None])
            if not alone:
                wide = np.where(s.free[q], 3.0, 1.0); ax = mtm(s.Rr, s.A0[q][..., None])[..., 0]; ro = dot(w, ax); pr = w - ax * ro[:, None]
                add(pr / np.radians((s.o.get("aim", 28.0) * (1 - nr) + min(6.5, s.o.get("aim", 28.0)) * nr) * wide)[:, None] * (hold * lead)[:, None]); add((ro / np.radians((70 - 40 * nr * s.o.get("edge", 1.0)) * wide * s.o.get("roll", 1.0) * (1 + 2 * tied)) * hold)[:, None])
                add(over(f["t"], LIM["turn"], 7)[:, None]); add(over(f["bend"], s.o.get("bend", LIM["bend"]), 5)[:, None]); add(over(np.linalg.norm(w, axis=1), 2.6, .05)[:, None])
            add(over(f["ut"], LIM["uarm"], 6)[:, None]); add(np.maximum(0, f["L"] - (s.a + s.b) * .992)[:, None] / .003); add(np.maximum(0, .20 - f["L"])[:, None] / .02)
            # clearance: elbow, forearm and fist against the torso line and the head
            ab = s.p1 - s.p0; l2 = dot(ab, ab)
            def tor(p): t = np.clip(dot(p - s.p0, ab) / l2, 0, 1); return np.linalg.norm(p - s.p0 - ab * t[:, None], axis=1)
            pts = [(f["E"], .165, .11), ((f["E"] + f["T"]) / 2, .15, .13), (f["F"], .155, .14)]
            if q == "r": A = mv(f["R"], s.ax[q]); pts += [(f["F"] + A * x, .12, .13) for x in s.long]
            for p, a, b in pts: add(np.maximum(0, a - tor(p))[:, None] / .02); add(np.maximum(0, b - np.linalg.norm(p - s.hd, axis=1))[:, None] / .02)
            for M in (f["U"], f["Lo"], f["H"]):
                B = mtm(s.Ch, M); v = np.zeros(n); wd = np.zeros(n); v[1:] = angle(B[:-1], B[1:]); wd[1:] = angle(M[:-1], M[1:]); add(over(v, LIM["speed"] * s.cap, 4)[:, None]); add(over(wd, (LIM["speed"] + 5) * s.cap, 3)[:, None]); add(v[:, None] / 90)
            for v, k2 in ((dp, .035), (w, .40), (ph[:, None], .45)): z = np.zeros_like(v); z[1:-1] = v[2:] - 2 * v[1:-1] + v[:-2]; add(z / k2)
        if s.two.max() > 0:
            A = mv(r["r"]["R"], s.ax["r"] if not s.rifle else np.array(cs((0, 1, 0)))); Al = mv(r["l"]["R"], np.array(cs((0, 1, 0)))); w = s.two ** 2
            if s.gun: up = mv(r["r"]["R"], np.array(cs((0, 0, 1)))); L = r["r"]["F"] + A * s.fore[:, :1] + up * s.fore[:, 1:2]; e = r["l"]["F"] - L; sl = dot(e, A)
            else: e = r["l"]["F"] - r["r"]["F"] - A * s.along[:, None]; sl = dot(e, A); add(np.linalg.norm(np.cross(A, Al), axis=1)[:, None] / .04 * w[:, None]); add(np.maximum(0, .5 - dot(A, Al))[:, None] / .1 * w[:, None])
            add((e - A * sl[:, None]) / .004 * w[:, None]); add((sl / s.o.get("slide", .006) * w)[:, None])
        return np.concatenate(out, 1)

    def solve(s, iters=60, X=None):
        n = s.n; nv = 14; X = np.zeros((n, 2, 7)) if X is None else X; lam = 1e-2; r = s.residual(X); c = (r ** 2).sum(); m = r.shape[1]; eps = 1e-5
        for it in range(iters):
            H = np.zeros((n * nv, n * nv)); J = np.zeros((n, m, 3, nv))                       # residual row i depends on frames i-1, i, i+1
            for col in range(min(3, n)):
                fr = np.arange(col, n, 3)
                for v in range(nv):
                    Y = X.copy(); Y[fr, v // 7, v % 7] += eps; D = (s.residual(Y) - r) / eps
                    for o in (-1, 0, 1): i = fr + o; ok = (i >= 0) & (i < n); J[i[ok], :, 1 - o, v] = D[i[ok]]
            g = np.zeros(n * nv)
            for i in range(n):
                js = [(i + o, J[i, :, 1 + o]) for o in (-1, 0, 1) if 0 <= i + o < n]
                for j, A in js:
                    g[j * nv:(j + 1) * nv] += A.T @ r[i]
                    for k, B in js: H[j * nv:(j + 1) * nv, k * nv:(k + 1) * nv] += A.T @ B
            done = False
            for _ in range(8):
                d = np.linalg.solve(H + np.diag(lam * (np.diag(H) + 1.0)), -g); mx = np.abs(d).max(); d *= min(1, .5 / max(mx, 1e-9)); Y = X + d.reshape(n, 2, 7); r2 = s.residual(Y); c2 = (r2 ** 2).sum()
                if c2 < c: done = c - c2 < 1e-4 * c; X, r, c, lam = Y, r2, c2, max(lam * .3, 1e-6); break
                lam *= 5
            else: break
            if done: break
        s.cost, s.iters = c, it + 1; return X

    def write(s, frames, X, euler_of):
        r = s.forward(X); out = []
        for i, P in enumerate(frames):
            P = dict(P); inv = s.Rr[i].T
            for q in "lr":
                f = r[q]
                if "hand_" + q not in P and "grip_" + q not in P: continue
                P.pop("grip_" + q, None); h = inv @ f["T"][i]; P["hand_" + q] = (-h[0], -h[1], h[2]); o = inv @ f["o"][i]; P["elbow_" + q] = (-o[0], -o[1], o[2]); P["phi_" + q] = 0.0
                if not s.free[q].all(): P["wrist_" + q] = euler_of(Mtx((inv @ f["R"][i]).tolist()))
            out.append(P)
        return out


def angle_between(a, b): return np.degrees(np.arctan2(np.linalg.norm(np.cross(a, b), axis=-1), dot(a, b)))


def relax(rig, frames, hits, pins, guard, mat_of, euler_of, opts=None, log=None):
    """frames: solved poses (kb_weapons); guard: solved guard pose for the frames in `pins` (None: nothing is pinned)"""
    opts = dict(opts or {}); frames = [dict(P) for P in frames]; before = Problem(rig, frames, hits, set(), mat_of, opts) if guard is not None else None
    if guard is not None:
        for i in pins:
            y = frames[i].get("root_yaw", 0.0); frames[i].update({k: guard[k] for k in guard if k[:-2] in ("hand", "wrist", "elbow", "phi")}); frames[i].pop("grip_l", None); frames[i].pop("grip_r", None); frames[i]["root_yaw"] = y
        opts["pin"] = 60.0
    p = Problem(rig, frames, hits, set(pins) if guard is not None else set(), mat_of, opts); 
    if before: p.lead_in(before, sorted(set(pins)))
    X = p.solve(opts.get("iters", 60))
    if log is not None: log["relax"] = "%d it cost %.0f" % (p.iters, p.cost); log["cost"] = p.cost; f = p.forward(X); log["relax"] += " off " + " ".join("%s%s" % (q, [int(angle_between(p.A0[q][round(h * FPS)], mv(f[q]["R"][round(h * FPS)], p.ax[q]))) for h in hits]) for q in "lr" if not p.free[q].all())
    return p.write(frames, X, euler_of)
