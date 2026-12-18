"""NS_AbsoluteZero textures + meshes (system Python, numpy + Pillow). All procedural.

Theme: TIME STOPS. A clock-hand of frost sweeps once round the circle and stops at 12; under it frost-flowers (branching
dendrites) grow on the ground and 12 hexagonal ice prisms snap up in a clock-dial ring; then everything shatters at once.
"""
import math, os, random, sys
import numpy as np
from PIL import Image, ImageDraw
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(os.path.dirname(HERE)))
import gen_textures as GT
import gen_meshes as GM
smooth, grid, fbm, wrap = GT.smooth, GT.grid, GT.periodic_fbm, GT.sample_wrap
TEX, MSH = os.path.join(HERE, "textures"), os.path.join(HERE, "meshes")
os.makedirs(TEX, exist_ok=True); os.makedirs(MSH, exist_ok=True)
GM.OUT = MSH
N1, N2 = fbm(512, seed=81, base=8), fbm(512, seed=82, base=16, persistence=0.6)


def save(name, r, g=None, b=None):
    g = np.zeros_like(r) if g is None else g
    b = np.ones_like(r) if b is None else b
    a = np.stack([np.clip(c, 0, 1) for c in (r, g, b)], -1)
    Image.fromarray((a * 255 + 0.5).astype(np.uint8), "RGB").save(os.path.join(TEX, name + ".png"))


def blur(m, s):
    fy = np.fft.fftfreq(m.shape[0])[:, None]
    fx = np.fft.rfftfreq(m.shape[1])[None, :]
    k = np.exp(-2 * np.pi ** 2 * s * s * (fx * fx + fy * fy))
    return np.clip(np.fft.irfft2(np.fft.rfft2(m) * k, m.shape), 0, None).astype(np.float32)


def nz(n, sx, sy, seed=0):
    y, x = np.mgrid[0:n, 0:n].astype(np.float32)
    return wrap(N1, x * sx + seed * 37, y * sy + seed * 11) * 0.6 + wrap(N2, x * sx * 2 + 9, y * sy * 2 + seed * 5) * 0.4


class Paint:
    """Stroke canvas storing value (max) and an 'order' channel (min of growth order along strokes)."""
    def __init__(self, n, ss=2):
        self.n, self.ss = n, ss
        self.v = Image.new("F", (n * ss, n * ss), 0.0)
        self.o = Image.new("F", (n * ss, n * ss), 1.0)
        self.dv, self.do = ImageDraw.Draw(self.v), ImageDraw.Draw(self.o)

    def P(self, p):
        return ((p[0] * 0.5 + 0.5) * self.n * self.ss, (p[1] * 0.5 + 0.5) * self.n * self.ss)

    def seg(self, p0, p1, w0, w1, o0, o1, val=1.0):
        # draw in small pieces so the order value varies along the stroke (painted back-to-front: later = lower order wins)
        k = 4
        for i in range(k):
            a, b = i / k, (i + 1) / k
            q0 = (p0[0] + (p1[0] - p0[0]) * a, p0[1] + (p1[1] - p0[1]) * a)
            q1 = (p0[0] + (p1[0] - p0[0]) * b, p0[1] + (p1[1] - p0[1]) * b)
            w = max(1, int((w0 + (w1 - w0) * a) * self.ss))
            self.dv.line([self.P(q0), self.P(q1)], fill=val, width=w)
            self.do.line([self.P(q0), self.P(q1)], fill=float(o0 + (o1 - o0) * a), width=w + 2 * self.ss)

    def arrs(self):
        n = self.n
        v = np.asarray(self.v.resize((n, n), Image.BOX)).astype(np.float32)
        o = np.asarray(self.o.resize((n, n), Image.BOX)).astype(np.float32)
        return v, o


def dendrite(pt, c, r, rot, R, o0=0.0, o1=1.0, w=7.0, depth=3, arms=6):
    """Six-armed frost flower: each arm a main spine with side branches (recursive), angles hexagonal."""
    for k in range(arms):
        a = rot + k / arms * 2 * math.pi + R.uniform(-0.05, 0.05)
        branch(pt, c, a, r * R.uniform(0.85, 1.05), w, o0, o1, depth, R)


def branch(pt, p, a, L, w, o0, o1, depth, R):
    steps = 6
    q = p
    for i in range(steps):
        t0, t1 = i / steps, (i + 1) / steps
        q1 = (p[0] + math.cos(a) * L * t1, p[1] + math.sin(a) * L * t1)
        pt.seg(q, q1, w * (1 - 0.75 * t0), w * (1 - 0.75 * t1), o0 + (o1 - o0) * t0, o0 + (o1 - o0) * t1)
        q = q1
        if depth > 0 and 0 < i < steps - 1:
            for sgn in (-1, 1):
                if R.random() < 0.85:
                    oo = o0 + (o1 - o0) * t1
                    branch(pt, q, a + sgn * math.pi / 3 * R.uniform(0.9, 1.1), L * (1 - t1) * R.uniform(0.35, 0.55), w * 0.5,
                           oo, oo + (o1 - o0) * (1 - t1) * 0.7, depth - 1, R)


def frost_flowers():
    """Ground plane (2.3 x radius): one big frost flower in the middle, 7 smaller ones round it.
    R = frost body, G = bright spines, B = growth order (0 grows first ... 1 last), so erosion by alpha GROWS it."""
    n = 1024
    R = random.Random(9)
    pt = Paint(n, 2)
    dendrite(pt, (0, 0), 0.62, 0.0, R, 0.0, 0.85, w=9, depth=3)
    for k in range(7):
        a = k / 7 * 2 * math.pi + 0.3 + R.uniform(-0.15, 0.15)
        rr = R.uniform(0.55, 0.72)
        c = (math.cos(a) * rr, math.sin(a) * rr)
        dendrite(pt, c, R.uniform(0.16, 0.26), R.uniform(0, 1), R, 0.2 + 0.1 * R.random(), 0.95, w=5, depth=2)
    v, o = pt.arrs()
    x, y, r, a = grid(n)
    halo = blur(v, 5) * 1.6
    cloud = smooth(0.25, 0.8, nz(n, 1.2, 1.2, 3)) * smooth(0.95, 0.5, r) * 0.35
    body = np.clip(v * 0.9 + halo * 0.6 + cloud, 0, 1) * smooth(1.0, 0.9, r)
    hot = np.clip(v ** 1.5, 0, 1) * smooth(0.98, 0.7, r)
    order = np.clip(np.minimum(o, blur(o, 3) + 0.05), 0, 1)
    order = np.where(v + halo > 0.05, order, np.clip(0.55 + r * 0.45, 0, 1))      # haze appears late, from the centre out
    ero = 1.0 - order                                                                 # high = goes first in M_FX
    save("T_GlFlowers", body, hot, np.clip(ero * 0.92 + 0.08 * nz(n, 3, 3, 5), 0, 1))


def frost_front():
    """Racing frost ring: thin bright jagged crystalline edge with a frosted trail inside (drawn at r = 0.9)."""
    n = 1024
    x, y, r, a = grid(n)
    j = nz(n, 3.5, 3.5, 4)
    spikes = np.abs(np.sin(a * 48 + j * 3)) ** 6 * 0.05
    rr = r + (j - 0.5) * 0.02 - spikes
    edge = np.exp(-((rr - 0.9) / 0.012) ** 2)
    trail = smooth(0.55, 0.9, rr) * smooth(0.93, 0.88, rr) * (0.35 + 0.65 * smooth(0.3, 0.7, nz(n, 2, 6, 7)))
    save("T_GlFront", np.clip(edge + trail * 0.6, 0, 1) * smooth(1, 0.96, r), edge ** 2, np.clip(0.5 + 0.5 * nz(n, 2, 2, 8), 0, 1))


def shade():
    """Deep 'stopped time' disc: soft dark fill with 12 faint clock ticks and a thin dial circle (R), dial (G)."""
    n = 1024
    x, y, r, a = grid(n)
    fill = smooth(1.0, 0.72, r) * (0.75 + 0.25 * nz(n, 1.5, 1.5, 11))
    ph = ((a / (2 * math.pi)) * 12 + 0.5) % 1.0 - 0.5
    ticks = np.exp(-(ph / 0.012) ** 2) * smooth(0.70, 0.73, r) * smooth(0.82, 0.79, r)
    big = np.exp(-(ph / 0.02) ** 2) * (np.abs(np.cos(a * 2)) > 0.999) * smooth(0.66, 0.70, r) * smooth(0.84, 0.81, r)
    dial = np.exp(-((r - 0.85) / 0.006) ** 2) + np.exp(-((r - 0.65) / 0.004) ** 2) * 0.6
    save("T_GlShade", fill, np.clip(ticks + big + dial, 0, 1), np.clip(0.6 * nz(n, 2, 2, 12) + 0.4 * (1 - r), 0, 1))


def hand():
    """Clock hand along +U: needle from the pivot (u=0) to the tip (u=1), with a frost-feather fringe."""
    w, h = 512, 128
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    u, v = (x + 0.5) / w, ((y + 0.5) / h) * 2 - 1
    half = 0.08 + 0.5 * np.clip(1 - u, 0, 1) ** 2 * (u > 0.08) + 0.3 * np.exp(-((u - 0.05) / 0.04) ** 2)
    core = np.exp(-(v / (half * 0.35)) ** 2) * smooth(1.0, 0.9, u)
    feather = np.exp(-(v / (half * 1.4)) ** 2) * (0.4 + 0.6 * np.abs(np.sin(u * 60))) * smooth(1.0, 0.85, u)
    pivot = np.exp(-(((u - 0.03) / 0.03) ** 2 + (v / 0.45) ** 2))
    img = np.zeros((128, 512), np.float32)
    body = np.clip(core + feather * 0.5 + pivot, 0, 1) * smooth(0, 0.01, u)
    # square texture: put the strip into the middle band of a 512x512 image (plane mesh is square)
    full = np.zeros((512, 512), np.float32); hot = np.zeros_like(full)
    full[192:320] = body; hot[192:320] = core ** 2
    save("T_GlHand", full, hot)


def glint():
    n = 128
    x, y, r, a = grid(n)
    s = np.exp(-np.abs(x) / .035) * np.exp(-np.abs(y) / .3) + np.exp(-np.abs(y) / .035) * np.exp(-np.abs(x) / .3)
    s2 = np.exp(-np.abs(x + y) / .05) * np.exp(-np.abs(x - y) / .14) + np.exp(-np.abs(x - y) / .05) * np.exp(-np.abs(x + y) / .14)
    m = (np.exp(-r * r * 30) + s * .8 + s2 * .3) * smooth(1, .7, r)
    save("T_GlGlint", np.clip(m, 0, 1), np.exp(-r * r * 70))


def mist():
    n = 256
    rows = []
    for j in range(2):
        row = []
        for i in range(2):
            x, y, r, a = grid(n)
            d = nz(n, 1.6, 1.6, 30 + j * 2 + i)
            sh = smooth(0.95, 0.2, r * (0.7 + 0.6 * d))
            dens = sh * (0.35 + 0.75 * d)
            row.append(np.stack([dens, dens ** 2 * 0.5, np.clip(d * .7 + .3 * (1 - r), 0, 1)], -1))
        rows.append(np.concatenate(row, 1))
    m = np.concatenate(rows, 0)
    save("T_GlMist", m[..., 0], m[..., 1], m[..., 2])


def burst():
    """Shatter splash on the ground: many thin straight radial ice streaks (R), bright core lines (G)."""
    n = 1024
    R = random.Random(14)
    pt = Paint(n, 2)
    for k in range(70):
        a = R.uniform(0, 2 * math.pi)
        r0 = R.uniform(0.45, 0.7); r1 = r0 + R.uniform(0.15, 0.4)
        pt.seg((math.cos(a) * r0, math.sin(a) * r0), (math.cos(a) * r1, math.sin(a) * r1), R.uniform(2, 6), 1, 0, 1)
    v, _ = pt.arrs()
    x, y, r, a = grid(n)
    save("T_GlBurst", np.clip(v * 0.9 + blur(v, 4) * 1.5, 0, 1) * smooth(1, 0.92, r), v ** 2, np.clip(0.4 + 0.6 * nz(n, 2, 2, 15), 0, 1))


def ice():
    """Tileable facet texture for M_Solid (UV.y = 0 root .. 1 tip, UV.x frac = across a facet).
    R = body value (darker root, cloudy veins), G = glowing facet edges + root glow + a frozen inner vein."""
    n = 256
    y, x = np.mgrid[0:n, 0:n].astype(np.float32)
    u, v = (x + 0.5) / n, (y + 0.5) / n
    cl = nz(n, 2, 0.8, 21)
    R = np.clip(0.25 + 0.55 * v + 0.35 * (cl - 0.5), 0, 1)
    edge = np.abs(u * 2 - 1) ** 16
    vein = np.exp(-((u - 0.5 - 0.15 * np.sin(v * 9 + 1)) / 0.03) ** 2) * smooth(0.1, 0.4, v) * smooth(0.95, 0.6, v) * 0.5
    G = np.clip(edge * 0.9 + np.exp(-v * 9) * 0.7 + vein, 0, 1)
    save("T_GlIce", R, G)


# ------------------------------------------------------------------ meshes
def prism(m, base, h, w, lean, yaw, cid, sides=6, seed=0):
    """Hexagonal ice prism with a faceted point. Authored standing at `base`, leaning `lean` rad outward (along yaw).
    UV: u = cid + across facet (per-facet UVs give edge lines), v = 0 root .. 1 tip."""
    R = random.Random(seed)
    th0 = R.uniform(0, 1)
    ang = [th0 + i / sides * 2 * math.pi for i in range(sides)]
    zl = [-0.15 * h, 0.78 * h]
    cl, sl = math.cos(lean), math.sin(lean)
    cy, sy = math.cos(yaw), math.sin(yaw)

    def X(p):
        x, y, z = p
        x, z = x * cl + z * sl, -x * sl + z * cl
        x, y = x * cy - y * sy, x * sy + y * cy
        return (x + base[0], y + base[1], z + base[2])
    rings = [[X((math.cos(a) * w * (1 - 0.1 * k), math.sin(a) * w * (1 - 0.1 * k), z)) for a in ang] for k, z in enumerate(zl)]
    tip = X((R.uniform(-0.1, 0.1) * w, R.uniform(-0.1, 0.1) * w, h))
    cen = X((0, 0, h * 0.4))

    def face(pts, uvs):
        a, b, c = pts[0], pts[1], pts[2]
        u = [b[i] - a[i] for i in range(3)]; q = [c[i] - a[i] for i in range(3)]
        n = (u[1] * q[2] - u[2] * q[1], u[2] * q[0] - u[0] * q[2], u[0] * q[1] - u[1] * q[0])
        fc = [sum(p[i] for p in pts) / len(pts) - cen[i] for i in range(3)]
        flip = sum(n[i] * fc[i] for i in range(3)) < 0
        if flip:
            n = tuple(-v for v in n)
        ids = [m.vert(p, (cid + .002 + .996 * uv[0], uv[1]), n) for p, uv in zip(pts, uvs)]
        for i in range(1, len(ids) - 1):
            m.tri(*((ids[0], ids[i + 1], ids[i]) if flip else (ids[0], ids[i], ids[i + 1])))
    for i in range(sides):
        j = (i + 1) % sides
        face([rings[0][i], rings[0][j], rings[1][j], rings[1][i]], [(0, 0), (1, 0), (1, 0.78), (0, 0.78)])
        face([rings[1][i], rings[1][j], tip], [(0, 0.78), (1, 0.78), (.5, 1)])


def meshes():
    # one dial crystal: main prism + two small side prisms at its foot. Base at (100, 0); height 100 (scaled per hour)
    m = GM.Mesh()
    prism(m, (100, 0, 0), 100, 9, math.radians(10), 0, 0, seed=1)
    prism(m, (97, 8, 0), 46, 5, math.radians(28), math.radians(40), 1, seed=2)
    prism(m, (99, -7, 0), 34, 4.5, math.radians(32), math.radians(-50), 2, seed=3)
    m.write("SM_GlDial")
    for k in range(2):
        m = GM.Mesh()
        prism(m, (0, 0, -35), 80, 16 + 8 * k, 0, 0, k, sides=4 + k, seed=20 + k)
        m.write(f"SM_GlShard{k + 1}")


if __name__ == "__main__":
    for f in (ice, frost_flowers, frost_front, shade, hand, glint, mist, burst, meshes):
        f(); print(f.__name__)
