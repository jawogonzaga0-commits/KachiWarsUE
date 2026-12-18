"""Best yaw (about Z, hero frame) that turns an effect arc's plane onto the measured blade plane.
Arc planes copied from ref/slashes/effect.py (Q1..Q3) and ref/swordcombo/effect.py (SL); blade normals from analyze.py."""
import math, sys
def qmul(a, b):
    ax, ay, az, aw = a; bx, by, bz, bw = b
    return (aw*bx + ax*bw + ay*bz - az*by, aw*by - ax*bz + ay*bw + az*bx, aw*bz + ax*by - ay*bx + az*bw, aw*bw - ax*bx - ay*by - az*bz)
def qa(ax, deg):
    h = math.radians(deg) / 2; v = [0, 0, 0, math.cos(h)]; v["xyz".index(ax)] = math.sin(h); return tuple(v)
def rot(q, p):
    return qmul(qmul(q, (p[0], p[1], p[2], 0)), (-q[0], -q[1], -q[2], q[3]))[:3]
violet = {i + 1: qmul(qa("y", ry), qmul(qa("x", rx), qa("z", st))) for i, (rx, ry, st) in enumerate([(-20, -16, -130), (-54, 18, 60), (-8, 27, 170)])}
SL = [(62, 25, 60, 1), (10, 0, 225, -1), (-58, -20, 295, -1), (90, 10, 175, 1), (48, 150, 20, 1), (-6, 0, 155, 1)]
combo = {i + 1: (qmul(qa("z", y), qmul(qa("x", t), qa("z", s))), m) for i, (t, y, s, m) in enumerate(SL)}
def fit(n_arc, sense, n_blade):
    best = None
    for yd in range(-180, 180):
        r = rot(qa("z", yd), n_arc)
        d = sum(a * b for a, b in zip(r, n_blade))
        if best is None or abs(d) > abs(best[1]): best = (yd, d)
    yd, d = best
    ang = math.degrees(math.acos(min(1, abs(d))))
    base = math.degrees(math.acos(min(1, abs(sum(a * b for a, b in zip(n_arc, n_blade))))))
    return yd, ang, base, "same sweep" if d * sense > 0 else "opposite sweep"
def arc(kind, i):
    if kind == "violet": q = violet[i]; return rot(q, (0, 0, 1)), 1
    q, m = combo[i]; return rot(q, (0, 0, 1)), m
if __name__ == "__main__":
    # kind, arc index, blade normal
    for kind, i, nb, label in [
        ("violet", 1, (-0.34, -0.18, 0.92), "nightshade Q TwinDash 0.180"),
        ("violet", 1, (0.07, 0.14, -0.99), "nightshade W/F TwinUlt swing 1"),
        ("violet", 2, (0.12, 0.05, -0.99), "nightshade W/F TwinUlt swing 2"),
        ("violet", 1, (0.07, 0.99, 0.09), "raven R SpearUlt last chop"),
        ("combo", 1, (-0.13, -0.48, 0.86), "shogun F OdachiCuts 0.333"),
        ("combo", 2, (0.01, -0.04, -1.00), "shogun F OdachiCuts spin 0.53-0.62"),
        ("combo", 1, (0.52, -0.09, 0.85), "tigra W TigerUlt L 0.447"),
        ("combo", 2, (0.65, -0.72, 0.26), "tigra W TigerUlt L 0.760"),
        ("combo", 2, (0.57, 0.82, -0.04), "tigra W TigerUlt R 0.760"),
    ]:
        n, s = arc(kind, i)
        yd, ang, base, sense = fit(n, s, nb)
        print("%-40s %s arc %d normal (%.2f,%.2f,%.2f): unturned off %.0f deg -> yaw %4d off %.0f deg, %s" % (label, kind, i, *n, base, yd, ang, sense))
