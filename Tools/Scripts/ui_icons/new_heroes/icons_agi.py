"""Icons of the AGI heroes."""
from shapes import *

# ------------------------------------------------------------------ sylvan
GREEN = Pal("22C55E", "04331A", "8CF2A4", "F4FFE6")
WOOD = Pal("7A5230", "20120A", "C08A52", "F0CE98")
LEAF = Pal("35B84E", "0A3A1A", "A4EE7C", "F2FFD0")


def sylvan_q(ic):   # Piercing Arrow: one shot through a row of rings
    ic.pal = GREEN
    d = vdir(-35)
    for t, r in ((-.28, .50), (.18, .40), (.58, .30)):
        ic.ring(d * t, r, .055, GREEN, squash=2.3, tilt=-35, gap=(100, 260))
    ic.slash(-d * 1.4, d * .6, 0, .30, GREEN, .9, 1.2)
    arrow(ic, -d * .75, d * 1.02, GREEN, head=.40, w=.06, trail=False)
    for t, r in ((-.28, .50), (.18, .40), (.58, .30)):
        ic.ring(d * t, r, .055, GREEN, squash=2.3, tilt=-35, gap=(-80, 80))
    ic.sparks(16, (0, 0), .4, 1.0, dirn=-35)


def sylvan_w(ic):   # Thorn Snare: coil of thorny vines
    ic.pal = GREEN
    ic.ground((0, .70), 1.0, .30, GREEN, heat=.7)
    vine = Pal("4E8A34", "0E2410", "A8DC6A", "F0FFC8")

    def th(P, W, s0=1):
        T = np.gradient(P, axis=0)
        T /= np.linalg.norm(T, axis=1)[:, None] + 1e-9
        N = np.stack([-T[:, 1], T[:, 0]], 1)
        sp = []
        for j, i in enumerate(range(5, len(P) - 8, 9)):
            s = s0 if j % 2 else -s0
            sp.append([P[i] + N[i] * s * W[i] * .3, P[i + 3] + N[i + 3] * s * (W[i] * .5 + .12) + T[i] * .05, P[i + 7] + N[i + 7] * s * W[i] * .3])
        ic.solid(poly(*sp), Pal("C9D98A", "3A4416", "F4FFC8"), bevel=.02, outline=.012, flat=.6)
        ic.solid(ribbon([(P, W)]), vine, bevel=.04, outline=.02, flat=.5, glow=GREEN.deep)
    for a0, a1, sq in ((185, 355, .34),):
        P = circle((0, .52), .62, 80, sq, a0, a1)
        th(P, np.full(80, .11))
    for pts in (((-.62, .95), (-.80, .30), (-.30, -.05), (.10, -.42), (-.18, -.78), (-.42, -.58)), ((.60, .95), (.82, .25), (.40, -.10), (.30, -.50), (.62, -.80), (.78, -.52)),
                ((.05, 1.0), (.22, .55), (-.12, .22), (-.50, -.20), (-.78, -.50), (-.90, -.28))):
        P = bez(*pts, n=110)
        th(P, np.linspace(.17, .05, len(P)))
    P = circle((0, .58), .68, 80, .34, 0, 180)
    th(P, np.full(80, .13))


def sylvan_e(ic):   # Leaf Step: jump out of a swirl of leaves
    ic.pal = GREEN
    ic.swoosh((0, .42), .86, 20, 330, .24, GREEN, squash=.42, tilt=-8, strands=8)
    ic.swoosh((.0, .10), .70, 200, 480, .14, GREEN, squash=.40, tilt=-14, strands=6, k=.7)
    ic.sprite("sylvan_leap", (-.02, -.06), .95, 6, flip=False, rim=1.2, gain=1.5)
    for a, r, k in ((15, .85, .30), (60, .80, .26), (110, .84, .32), (160, .90, .28), (205, .80, .24), (250, .92, .20), (320, .88, .26), (285, .85, .16)):
        leaf(ic, vdir(a, .95) * r, k, a + 60, LEAF)


def sylvan_d(ic):   # Eagle Volley: eagle above three arrows
    ic.pal = GREEN
    for dx, dy in ((-.62, .10), (.0, .30), (.62, .10)):
        arrow(ic, (dx * .75, dy - .35), (dx * 1.1, dy + .60), GREEN, head=.24, w=.045)
    eag = Pal("3FA860", "06281A", "B8F2B0", "FFFFF0")
    gold = Pal("F0B030", "6A3A06", "FFE08A")
    for s in (-1, 1):
        for i in range(8):                                      # flight feathers, outer first
            a = math.radians(200 + i * 13) if s < 0 else math.radians(-20 - i * 13)
            b = np.array([s * (.10 + .085 * (7 - i)), -.30 - .02 * (7 - i)])
            L = .40 + .05 * (7 - i)
            d = np.array([s * math.cos(math.radians(8 + i * 11)), .12 + math.sin(math.radians(8 + i * 11)) * .9 - .45 * (7 - i) / 7])
            n = np.array([-d[1], d[0]]) * .075
            ic.solid([b - n, b + d * L * .7 - n * 1.1, b + d * L, b + d * L * .75 + n, b + n], eag, bevel=.025, outline=.012, flat=.38 + .02 * i)
        W = np.vstack([bez((s * .06, -.12), (s * .30, -.36), (s * .62, -.56), (s * .92, -.60), n=30), bez((s * .92, -.60), (s * .56, -.34), (s * .30, -.10), (s * .05, .10), n=30)])
        ic.solid(W, eag, bevel=.04, outline=.014, flat=.62)
    ic.solid(mirror(bez((0, -.40), (-.14, -.22), (-.13, .12), (0, .40), n=40)), eag, bevel=.06, outline=.016, flat=.5)
    H = bez((-.12, -.22), (-.18, -.48), (-.02, -.66), (.16, -.58), (.22, -.46), n=40)
    ic.solid(np.vstack([H, [(.10, -.36), (.08, -.22)]]), Pal("E8F4E0", "5E8A6A", "FFFFFF"), bevel=.05, outline=.016, flat=.65)
    ic.solid(np.vstack([bez((.12, -.56), (.28, -.56), (.36, -.42), (.30, -.30), n=24), [(.24, -.40), (.10, -.42)]]), gold, bevel=.03, outline=.012, flat=.6)
    ic.over(poly(circle((.08, -.52), .035)), np.array([.02, .05, .02])).over(ribbon([([(0, -.60), (.15, -.55)], [.02, .03])]), eag.deep)


def sylvan_r(ic):   # Forest Barrage: rain of arrows into the forest floor
    ic.pal = GREEN
    for x, h in ((-.82, .9), (-.48, .6), (.50, .62), (.84, .95)):      # dark pines
        for i in range(3):
            y = .62 - i * h * .32
            w = .30 - i * .07
            ic.over(poly([(x - w, y), (x, y - h * .5), (x + w, y)]), mix(GREEN.deep * .7, GREEN.c, .12 + i * .06))
    ic.ground((0, .72), 1.05, .30, GREEN)
    ic.ring((0, .70), .80, .05, GREEN, squash=.30)
    for x, y, k in ((-.70, -.38, .7), (.02, -.52, .7), (.66, -.60, .7), (-.36, .02, 1.0), (.36, -.02, 1.0), (-.02, .42, 1.25)):
        v = vdir(112)
        arrow(ic, np.array([x, y]) - v * .30 * k, np.array([x, y]) + v * .28 * k, GREEN, head=.21 * k, w=.04 * k)
    for x, y in ((-.46, .66), (.22, .68), (.10, .84)):
        ic.rays((x, y), 9, .03, .26, .03, GREEN, a0=180, a1=360)


def sylvan_f(ic):   # Heart of the Wild: antlered glowing heart
    ic.pal = GREEN
    spot(ic, (0, .1), .75, GREEN.c, .6)
    for s in (-1, 1):
        it = []
        M = bez((s * .10, -.10), (s * .30, -.42), (s * .62, -.50), (s * .74, -.94), n=40)
        it.append((M, np.linspace(.12, .03, len(M))))
        for i, e in ((12, (s * .16, -.80)), (22, (s * .42, -.94)), (28, (s * .96, -.62))):
            q = bez(M[i], (M[i] + np.array(e)) / 2 + [s * .04, .05], e, n=20)
            it.append((q, np.linspace(.085, .02, len(q))))
        ic.solid(ribbon(it), Pal("B98A50", "3A2210", "F0D09A", "FFF6D8"), bevel=.03, outline=.018, flat=.55, glow=GREEN.c)
    H = mirror(bez((0, -.12), (-.22, -.34), (-.56, -.22), (-.60, .14), (-.34, .52), (0, .86), n=70))
    ic.solid(H, Pal("22C55E", "04331A", "9CFFA8", "F8FFE0"), bevel=.14, outline=.03, flat=.5, glow=GREEN.c)
    spot(ic, (0, .22), .26, GREEN.core, .9)
    for a, b in (((0, .80), (-.42, .0)), ((.02, .78), (.40, .02)), ((0, .70), (.05, .0))):
        q = bez(a, ((a[0] + b[0]) / 2 + .08, (a[1] + b[1]) / 2), b, n=24)
        ic.over(ribbon([(q, np.linspace(.05, .012, len(q)))]), GREEN.core, .75)
    for p, k, d in (((-.70, .55), .30, -50), ((.70, .55), .30, 50), ((-.82, .16), .24, -70), ((.82, .16), .24, 70), ((-.42, .84), .26, -110), ((.42, .84), .26, 110)):
        leaf(ic, p, k, d, LEAF)
    ic.sparks(14, (0, .1), .8, 1.1)


# ------------------------------------------------------------------ glacia
ICE = Pal("5CC4F4", "0A3558", "BFEBFF", "FFFFFF")


def snow(ic, c, r, w, pal=ICE, deg=0, glow=1.0):
    it = []
    for i in range(6):
        a = i * 60 + deg - 90
        v = vdir(a)
        it.append((np.array([c, np.array(c) + v * r]), [w, w * .6]))
        for t, l in ((.42, .30), (.70, .24)):
            for s in (-1, 1):
                q = np.array(c) + v * r * t
                it.append((np.array([q, q + vdir(a + s * 52) * r * l]), [w * .8, w * .4]))
    ic.stroke(it, pal, glow)


def glacia_q(ic):   # Ice Arrow: bow looses a crystal arrow
    ic.pal = ICE
    ic.sprite("glacia_w_flat", (-.26, .24), .95, -50, rim=.9, gain=1.25, flip=False)
    d = vdir(-40)
    ic.slash(-d * 1.3, d * .3, 0, .16, ICE, .9)
    ic.over(ribbon([(np.array([-d * .75, d * .5]), [.05, .05])]), ICE.core)
    n = vdir(50)
    for s in (1, -1):
        ic.crystal(d * .30 + n * s * .02, d * .42 + n * s * .34, .14)
        ic.crystal(d * .45, d * .20 + n * s * .30, .10)
    ic.crystal(d * .22, d * 1.12, .34, shoulder=.45)
    ic.sparks(20, (.3, -.25), .3, .9)


def glacia_w(ic):   # Frozen Ground: ice spreads over the floor
    ic.pal = ICE
    ic.ground((0, .42), 1.10, .50, ICE, heat=1.15, cells=34)
    snow(ic, (0, 0), .01, .01)
    for a in range(0, 360, 60):                                # flat snowflake in perspective
        v = vdir(a + 15, .46)
        ic.stroke([(np.array([(0, .42), np.array([0, .42]) + v * .80]), [.05, .03])], ICE, .6)
    ring = sorted([(a, vdir(a, .46) * .84 + [0, .42]) for a in range(0, 360, 24)], key=lambda q: q[1][1])
    for a, p in ring:
        h = ic.rng.uniform(.26, .46) * (1.1 if p[1] < .42 else .7)
        ic.crystal(p, p + [math.cos(math.radians(a)) * .14, -h], .13, shoulder=.6, glow=.3)


def glacia_e(ic):   # Glacial Slide: sliding on an ice ribbon
    ic.pal = ICE
    top = bez((-1.1, .30), (-.50, .58), (.10, .70), (.70, .60), (1.1, .34), n=80)
    for i, w in ((0, .20), (1, .10)):
        ic.stroke([(top + [0, i * .20], np.linspace(.02, w, len(top)))], ICE, .9)
    for x in (-.85, -.60, -.36, -.12):
        ic.crystal((x, .62 + x * .18 + .1), (x - .16, .20 + x * .25), .13)
    speed(ic, (-.55, -.25, .05), -1.1, -.25, .045, ICE, .1)
    ic.sprite("glacia_slide", (.16, -.04), 1.02, 10, rim=1.1, gain=1.2)
    ic.sparks(18, (.3, .62), .2, .8, a0=180, a1=360)


def glacia_d(ic):   # Shatter Shot: arrow breaks a block of ice
    ic.pal = ICE
    ic.rays((.12, -.02), 20, .2, 1.1, .05, ICE, a=.8)
    P = circle((.12, -.02), .5, 7, 1.15, 12, 372)[:-1]
    c = np.array([.12, -.02])
    for i in range(6):                                         # pieces pushed outward
        A, B = P[i], P[(i + 1) % 6]
        o = ((A + B) / 2 - c) * ic.rng.uniform(.22, .42)
        mid = (A + B) / 2
        l = .5 - ((mid - c) @ np.array([.5, .8])) * 1.1
        ic.solid(np.array([c, A, B]) + o, Pal("5CC4F4", "0A3558", "CFF2FF"), bevel=.04, outline=.016, flat=.35 + .4 * l, glow=ICE.c)
        ic.over(poly(np.array([c + (A - c) * .25, A, mid]) + o), ICE.core, .45)
    ic.dark(poly([(-1.1, .46), (.40, -.30), (.78, -.34), (.52, .02), (-1.0, .68)]), .06, 1.0)   # dark gap so the arrow reads on the ice
    ic.slash((-1.2, .66), (.45, -.16), 0, .10, ICE, .9)
    ic.crystal((.22, -.04), (.86, -.36), .34, Pal("E6F8FF", "2C7FB8", "FFFFFF"), glow=1.0, shoulder=.35)
    for i in range(16):
        a = ic.rng.uniform(0, 360)
        p = c + vdir(a) * ic.rng.uniform(.65, 1.0)
        ic.crystal(p, p + vdir(a) * ic.rng.uniform(.08, .20), ic.rng.uniform(.04, .09), glow=.3)


def glacia_r(ic):   # Blizzard Rain: icicles from a storm cloud
    ic.pal = ICE
    for x, y, L in ((-.74, -.10, .55), (-.40, .02, .85), (-.04, -.05, .70), (.32, .05, .95), (.70, -.08, .60), (-.60, .55, .30), (.10, .72, .26)):
        e = np.array([x - .12 * L * 1.6, y + L * .95])
        ic.slash((x + .12, y - .2), e, 0, .06, ICE)
        ic.crystal(np.array([x, y]), e, .12 + .05 * L, shoulder=.35)
    st = Pal("5E8FB8", "0E2740", "BFE2F6", "F4FCFF")
    for y, n, q in ((-.40, 8, .26), (-.56, 8, .30), (-.74, 7, .30)):
        for i in range(n):
            puff(ic, (i / (n - 1) * 2 - 1) * (1.0 + y * .25), y + ic.rng.uniform(-.06, .06), q * ic.rng.uniform(.8, 1.15), st, lit=(-.3, -1), lo=.18 - y * .28, hi=.30)
    for x, y in ((-.75, .75), (.5, .35), (.85, .6), (-.15, .9)):
        snow(ic, (x, y), .11, .022, glow=.5)


def glacia_f(ic):   # Absolute Zero: giant snowflake burst
    ic.pal = ICE
    spot(ic, (0, 0), .8, ICE.c, .7)
    for i in range(24):
        a = i * 15 + ic.rng.uniform(-4, 4)
        ic.crystal(vdir(a) * .70, vdir(a) * ic.rng.uniform(.92, 1.2), .12, glow=.3)
    ic.ring((0, 0), .72, .06, ICE)
    d = np.hypot(XX, YY) / .70
    ic.over(smooth(1, .96, d), Pal("2A7AB8", "05203C", "6CC8F4").ramp(.12 + .4 * d ** 2), .9)
    snow(ic, (0, 0), .64, .10)
    ic.over(poly(star((0, 0), .20, 6, .58)), np.ones(3))


# ------------------------------------------------------------------ nightshade
VIO = Pal("8B45FF", "16063A", "C79BFF", "FBF2FF")
TOX = Pal("7CE03A", "143A08", "D0FF7A", "FBFFE0")


def smoke(ic, c, r, pal, k=.8, seed_f=4):
    n = noise(ic.rng, seed_f, 4)
    d = np.hypot(XX - c[0], YY - c[1]) / r
    m = smooth(.42, .62, n * (1.35 - d * .75)) * smooth(1.25, .6, d)
    ic.over(m * k, pal.ramp(n * .75 - .12))


def moon(ic, c, r, pal, k=.34, deg=-30):
    o = circle(c, r, 80)
    v = vdir(deg)
    m = poly(o) * (1 - poly(circle(np.array(c) + v * r * k * 1.5, r * .86, 80)))
    ic.glow(m, pal.c, .10, 1.0).over(m, pal.ramp(.85 + .25 * (noise(ic.rng, 6) - .5)))


def nightshade_q(ic):   # Shadow Slash: blade through a black-violet cut
    ic.pal = VIO
    smoke(ic, (-.3, .25), .9, VIO, .55)
    ic.slash((-1.1, .85), (1.05, -.75), .10, .34, Pal("5A1ED0", "0C0324", "9A5CFF", "D9B8FF"), .62, 1.1)
    ic.slash((-1.0, .48), (.75, -.92), .10, .07, VIO)
    ic.slash((-.60, 1.05), (1.1, -.35), .10, .07, VIO)
    ic.sprite("nightshade_w_flat", (.10, -.06), 1.22, 38, rim=1.3, gain=1.7)
    ic.sparks(18, (0, 0), .5, 1.0, dirn=-38)


def nightshade_w(ic):   # Poison Edge: blade dripping poison
    ic.pal = VIO
    smoke(ic, (0, .5), .9, TOX, .45)
    ic.sprite("nightshade_w_flat", (0, -.16), 1.38, -24, rim=1.1, gain=1.7, pal=TOX)
    e = [(-.28, -.12), (.02, .00), (.34, .16), (.66, .30)]
    it = []
    for (x, y), L in zip(e, (.34, .62, .42, .26)):
        it.append((np.array([(x, y), (x, y + L * .6), (x, y + L)]), [.10, .035, .05]))
        ic.ball((x, y + L), .065, TOX)
    ic.stroke(it, TOX, .9)
    ic.solid(circle((0, .86), .62, sy=.16), TOX, bevel=.05, outline=.015, flat=.45, glow=TOX.c)
    for x, y, r in ((-.55, .55, .08), (-.30, .70, .05), (.45, .72, .06), (.72, .62, .09), (-.75, .30, .045), (.86, .34, .04), (-.12, .78, .04)):
        ic.ring((x, y), r, .022, TOX)
        ic.over(poly(circle((x - r * .3, y - r * .35), r * .22)), np.ones(3))


def nightshade_e(ic):   # Night Step: shadow steps out of a moon gate
    ic.pal = VIO
    moon(ic, (.0, -.02), .84, Pal("B48CFF", "2A0F5E", "E6D4FF"), .34, 165)
    smoke(ic, (-.45, .25), .75, VIO, .8)
    ghosts(ic, "nightshade_dash", (.10, .06), 1.15, 4, ((-.52, .06, .25), (-.28, .03, .45)))
    ic.sprite("nightshade_dash", (.10, .06), 1.15, 4, mode="shade", rim=1.4)
    speed(ic, (.0, .30, .52), -1.1, -.45, .04, VIO, .03)


def nightshade_d(ic):   # Silent Mark: an eye in a target with three daggers
    ic.pal = VIO
    pk = Pal("E03CFF", "3A0650", "F7A8FF")
    ic.ring((0, 0), .78, .05, VIO).ring((0, 0), .62, .02, VIO, broken=.4)
    for a in (-90, 30, 150):
        v, n = vdir(a), vdir(a + 90)
        ic.solid([v * .42, v * .66 + n * .09, v * .80 + n * .05, v * .80 - n * .05, v * .66 - n * .09], Pal("B9A6E8", "2A1850", "F4ECFF"), bevel=.03, outline=.014, flat=.55, glow=VIO.c)
        ic.solid([v * .80 + n * .16, v * .86 + n * .16, v * .86 - n * .16, v * .80 - n * .16], VIO, bevel=.02, outline=.012)
        ic.solid([v * .86 + n * .035, v * 1.06 + n * .035, v * 1.06 - n * .035, v * .86 - n * .035], Pal("4A3A78", "120828", "9A88D0"), bevel=.02, outline=.012)
    E = np.vstack([bez((-.50, 0), (-.22, -.26), (.22, -.26), (.50, 0), n=40), bez((.50, 0), (.22, .24), (-.22, .24), (-.50, 0), n=40)])
    m = poly(E)
    ic.glow(m, pk.c, .10, 1.2).over(smooth(.02, .5, blur(m, .02)), VIO.deep).over(m, np.array([.10, .02, .16]))
    d = np.hypot(XX, YY) / .23
    ic.over(m * smooth(1, .93, d), pk.ramp(1.1 - d * .8))
    ic.over(poly(np.array([(0, -.20), (.055, 0), (0, .20), (-.055, 0)])), np.array([.03, 0, .05]))
    ic.stroke([(E[:40], taper(40, .05)), (E[40:], taper(len(E) - 40, .04))], VIO, .8)


def nightshade_r(ic):   # Moonless Execution: crossed blades before an eclipse
    ic.pal = VIO
    d = np.hypot(XX, YY)
    ic.rays((0, 0), 28, .5, 1.2, .07, VIO, jit=.7)
    ic.add(np.exp(-((d - .56) / .10) ** 2), VIO.hi, .9)
    ic.over(smooth(.57, .555, d), np.array([.02, .0, .05]) + VIO.c * (.18 * smooth(.3, .57, d))[..., None])
    for a, f in ((52, False), (128, True)):
        ic.sprite("nightshade_w_flat", (0, 0), 1.36, a, flip=f, rim=1.3, gain=1.8)
    ic.rays((0, -.0), 8, .04, .42, .03, Pal("F0DCFF", "8B45FF"), jit=.1)


def nightshade_f(ic):   # Curtain of Night: dark drapes open on glowing eyes
    ic.pal = VIO
    ic.over(smooth(1.25, .2, np.hypot(XX / .62, (YY - .05) / 1.0)), Pal("A884FF", "4A1E9E", "CDB4FF").ramp(.5 + .2 * (1 - np.abs(YY))), .95)   # moonlight behind the figure
    for x, y in ((-.35, -.75), (.40, -.70), (.30, -.28), (-.38, -.30)):
        ic.over(poly(star((x, y), .06, 4, .3)), VIO.core)
    ic.sprite("nightshade_power", (0, .34), 1.10, mode="shade", rim=.35)
    for s in (-1, 1):
        ic.over(poly(star((s * .045, -.46), .05, 4, .3)), VIO.core)
    for s in (-1, 1):
        edge = bez((s * .16, -1.1), (s * .40, -.40), (s * .62, .20), (s * .42, 1.1), n=50)
        m = poly(np.vstack([edge, [(s * 1.1, 1.1), (s * 1.1, -1.1)]]))
        ic.dark(m, .05, .7)
        fold = np.sin((XX * s + .18 * np.sin(YY * 1.8)) * 19)
        ic.over(m, Pal("4A1E9E", "0A0320", "8A55E8", "C9A6FF").ramp(.28 + .28 * fold + .10 * YY))
        ic.stroke([(edge, np.full(len(edge), .035))], VIO, .9)
    smoke(ic, (0, 1.05), .5, VIO, .5, 4)


# ------------------------------------------------------------------ tigra
TIG = Pal("F97316", "4A1602", "FFB45A", "FFF2D2")


def claws(ic, c, L, w, deg, gap, pal, n=3, bend=.16, glow=1.0):
    """Parallel claw cuts."""
    v, m = vdir(deg), vdir(deg + 90)
    for i in range(n):
        o = np.array(c) + m * (i - (n - 1) / 2) * gap + v * (.10 * L * (1 - abs(i - (n - 1) / 2)))
        ic.slash(o - v * L / 2, o + v * L / 2, bend, w * (1 - .12 * abs(i - (n - 1) / 2)), pal, .55, glow)


def tiger_face(ic, at, k, roar=True, pal=None):
    """Front tiger head."""
    T = lambda P: xf(P, at, k)
    fur = pal or Pal("F07A1C", "5A1C04", "FFBE66", "FFF2D8")
    white, dk = Pal("F2E6D4", "8A6A50", "FFFFFF"), np.array([.06, .025, .02], np.float32)
    cheek = np.vstack([bez((0, -.84), (-.36, -.80), (-.64, -.60), (-.78, -.26), n=40), [(-1.02, -.14)], bez((-.84, -.02), (-.86, .06), n=4), [(-1.08, .22)], bez((-.86, .24), (-.86, .34), n=4), [(-1.0, .56)],
                       bez((-.76, .52), (-.72, .60), n=4), [(-.76, .84)], bez((-.54, .78), (-.28, .96), (0, 1.0), n=20)])
    for s in (-1, 1):
        ic.solid(T(bez((.30, -.70), (.46, -.98), (.76, -1.10), (.86, -.84), (.80, -.46), n=40) * [s, 1]), fur, bevel=.05, outline=.022, flat=.45)
        ic.over(poly(T(bez((.50, -.72), (.58, -.90), (.72, -.96), (.77, -.80), (.73, -.58), n=30) * [s, 1])), dk)
    ic.solid(T(mirror(cheek)), fur, bevel=.09, outline=.026, flat=.5, glow=TIG.c)
    for s in (-1, 1):
        ic.solid(T(bez((.08, .08), (.36, .08), (.62, .26), (.62, .58), (.36, .84), (.06, .90), n=50) * [s, 1]), white, bevel=.05, outline=0, flat=.55)
        ic.solid(T(np.array([(.12, -.38), (.34, -.56), (.54, -.44), (.36, -.34)]) * [s, 1]), white, bevel=.03, outline=0, flat=.6)
        for q in ([(.0, -.78), (.07, -.60), (.0, -.46)], [(.12, -.80), (.24, -.66), (.16, -.50)], [(.34, -.80), (.42, -.70), (.30, -.60)],
                  [(.96, -.10), (.66, -.12), (.56, -.04), (.84, .0)], [(1.0, .26), (.72, .14), (.62, .20), (.84, .30)], [(.88, .57), (.74, .40), (.66, .44), (.70, .56)], [(.74, -.40), (.62, -.30), (.70, -.24)]):
            ic.over(poly(T(np.array(q) * [s, 1])), dk)
        e = T(np.array([(.14, -.12), (.30, -.30), (.54, -.28), (.40, -.10)]) * [s, 1])
        ic.over(poly(T(np.array([(.08, -.06), (.28, -.36), (.62, -.32), (.44, -.04)]) * [s, 1])), dk)
        ic.over(poly(e), np.array([1, .86, .25])).glow(poly(e), np.array([1, .6, .1]), .04, 1.5)
        ic.over(poly(T(np.array([(.31, -.28), (.36, -.19), (.33, -.11), (.28, -.19)]) * [s, 1])), dk)
    ic.solid(T(mirror([(0, -.20), (-.10, -.16), (-.12, .02), (0, .05)])), fur, bevel=.03, outline=0, flat=.65)
    ic.solid(T(mirror([(0, .0), (-.17, -.02), (-.12, .12), (0, .20)])), Pal("C2483A", "4A1010", "F2907A"), bevel=.03, outline=.014, flat=.55)
    if roar:
        mo = poly(T(mirror(bez((0, .24), (-.18, .22), (-.40, .34), (-.36, .66), (-.20, .86), (0, .88), n=40))))
        ic.over(smooth(.05, .5, blur(mo, .012)), dk).over(mo, np.array([.34, .03, .03]))
        ic.over(poly(T(mirror(bez((0, .62), (-.16, .64), (-.18, .82), (0, .86), n=24)))), np.array([.88, .32, .28]))
        for s in (-1, 1):
            ic.over(poly(T(np.array([(.16, .24), (.33, .28), (.26, .58)]) * [s, 1])), np.array([1, .98, .9])).over(poly(T(np.array([(.14, .85), (.30, .74), (.23, .54)]) * [s, 1])), np.array([1, .96, .86]))


def tigra_q(ic):   # Pounce: clawed leap
    ic.pal = TIG
    ic.ground((-.45, .84), .7, .24, TIG, heat=.8)
    for k, w in ((.0, .12), (.16, .08), (-.14, .08)):
        P = bez((-.90, .86), (-.70 + k, .05), (-.15, -.45 + k), (.35, -.40 + k), n=50)
        ic.stroke([(P, taper(len(P), w, peak=.8))], TIG)
    ic.sprite("tigra_dash", (.0, -.04), 1.02, -8, rim=1.2, gain=1.6)
    ic.rocks(9, (-.5, .8), .2, .5, .06, lit=TIG.c, a0=190, a1=350)


def tigra_w(ic):   # Claw Frenzy: cuts from all sides
    ic.pal = TIG
    ic.swoosh((0, 0), .95, 0, 170, .20, TIG, strands=6, k=.6)
    ic.swoosh((0, 0), .95, 180, 350, .20, TIG, strands=6, k=.6)
    claws(ic, (-.05, .05), 1.55, .13, 48, .25, Pal("E8501A", "3A0A02", "FF9A4A"), bend=.12)
    claws(ic, (.05, -.05), 1.55, .13, 132, .25, Pal("FFA030", "5A1E02", "FFD88A"), bend=-.12)
    ic.ball((0, 0), .10, TIG)
    ic.sparks(20, (0, 0), .5, 1.0)


def tigra_e(ic):   # Savage Uppercut: claw rises
    ic.pal = TIG
    ic.ground((0, .88), .9, .20, TIG)
    for x, w, h in ((-.60, .10, .2), (-.38, .13, -.1), (.46, .13, -.1), (.68, .10, .2)):
        ic.slash((x * 1.1, .95), (x * .8, -.95 + h), .04 * (1 if x > 0 else -1), w, TIG, .7)
    ic.sprite("tigra_w_top", (0, .04), 1.12, 90, rim=1.3, gain=1.7)
    for x in (-.28, 0, .28):
        ic.rays((x * .9, -.82 + abs(x) * .3), 7, .02, .24, .03, Pal("FFD890"))
    ic.rocks(10, (0, .8), .4, .85, .06, lit=TIG.c, a0=190, a1=350)


def tigra_d(ic):   # Tiger Roar
    ic.pal = TIG
    for r in (.62, .80, .98):
        ic.ring((0, .12), r, .07, TIG, broken=.35, a=1.25 - r * .5)
    ic.rays((0, .2), 24, .6, 1.3, .05, TIG, a=.7)
    tiger_face(ic, (0, .02), .76)


def tigra_r(ic):   # Predator Rush: low sprint, tearing the ground
    ic.pal = TIG
    speed(ic, np.linspace(-.6, .9, 10), -1.15, .0, .06, TIG)
    ghosts(ic, "tigra_dash", (.14, .10), 1.12, -38, ((-.60, 0, .22), (-.40, 0, .38), (-.20, 0, .6)))
    claws(ic, (-.10, .80), 1.9, .075, 0, .13, Pal("FF8A2E", "4A1602", "FFD08A"), bend=.0)
    P = np.array([(1.08, -.02), (.62, -.50), (.80, -.02), (.62, .46)])
    ic.glow(poly(P), TIG.c, .06, .9).over(poly(P), TIG.hi)
    ic.sprite("tigra_dash", (.10, .06), 1.12, -38, rim=1.2, gain=1.6)


def tigra_f(ic):   # Beast Unleashed: burning tiger spirit behind the striker
    ic.pal = TIG
    ic.flames([(x, y, a, L, .34) for s in (-1, 1) for x, y, a, L in ((s * .12, -.30, s * 5, .72), (s * .34, -.20, s * 12, .80), (s * .52, .0, s * 22, .85), (s * .58, .25, s * 34, .78), (s * .56, .50, s * 48, .66))], Pal("E8380A", "4A0A02", "FF9A2E", "FFE6A0"), 1.0, .10)
    tiger_face(ic, (0, -.10), .62, roar=False, pal=Pal("C83A0C", "3A0A02", "FF8A30", "FFE0A0"))
    ic.dark(poly([(-.5, 1), (-.3, .3), (.3, .3), (.5, 1)]), .12, .75)
    ic.sprite("tigra_power", (0, .58), .92, mode="shade", rim=1.5, tint=np.array([.07, .02, .02]))


# ------------------------------------------------------------------ maverick
BRASS = Pal("D4A017", "3E2604", "FFDC78", "FFFBE4")
SHOT = Pal("FF9A1F", "7A2A02", "FFD860", "FFFBE0")


def gunflash(ic, at, deg, k, pal=SHOT):
    sh = [rot([(0, -w), (L, 0), (0, w)], a) for a, L, w in ((0, 1.0, .18), (32, .6, .12), (-32, .6, .12), (75, .4, .1), (-75, .4, .1))]
    for s, c in ((1, pal.c), (.72, pal.hi), (.42, pal.core)):
        m = poly(*[xf(q * s, at, k, deg) for q in sh])
        if s == 1:
            ic.glow(m, pal.c, .10, 1.2)
        ic.over(m, c)


def maverick_q(ic):   # Double Tap: two rounds in a row
    ic.pal = BRASS
    gunflash(ic, (.02, .04), -24, .62)
    ic.sprite("maverick_w_flat", (-.42, .30), 1.05, 24, rim=1.0, gain=1.5)
    for at, k in (((.50, -.12), .17), ((.64, -.52), .17)):
        bullet(ic, at, k, -24, SHOT)
    ic.ring((.50, -.12), .20, .03, SHOT, squash=2, tilt=-24, gap=(70, 290), glow=.5)
    ic.ring((.64, -.52), .20, .03, SHOT, squash=2, tilt=-24, gap=(70, 290), glow=.5)
    ic.sparks(14, (.2, -.1), .3, .9, pal=SHOT)


def maverick_w(ic):   # Tumble Shot: dive roll with both guns
    ic.pal = BRASS
    dust = Pal("B08A52", "3A2612", "E8CE9A")
    for i, (x, y, q) in enumerate(((-.85, .72, .20), (-.60, .80, .24), (-.28, .84, .18), (.05, .88, .14), (-.95, .48, .14))):
        puff(ic, x, y, q, dust, .9, (-.3, -1))
    ic.swoosh((-.06, .0), .88, 110, 395, .20, BRASS, strands=8)
    P = rot(np.array([(.28, 0), (-.10, -.24), (-.10, .24)]), 118, (0, 0)) + vdir(38) * .80 + [-.06, 0]
    ic.over(poly(P), BRASS.hi).glow(poly(P), BRASS.c, .05, 1.0)
    ic.sprite("maverick_tumble", (.0, .0), 1.10, 16, rim=1.1, gain=1.5)
    gunflash(ic, (.86, -.46), -30, .34)
    gunflash(ic, (.82, -.22), -18, .30)


def maverick_e(ic):   # Flash Bang
    ic.pal = BRASS
    fl = Pal("FFE9A8", "B07A10", "FFF8DC", "FFFFFF")
    spot(ic, (0, -.1), .7, fl.hi, .7)
    ic.rays((.0, -.12), 26, .25, 1.25, .10, fl, jit=.6)
    ic.ring((0, -.12), .74, .05, fl, broken=.4)
    T = lambda P: xf(P, (.0, .16), .62, 16)
    can = Pal("3E4A5E", "0C1018", "8290A8", "DCE6F4")
    ic.solid(T([(-.34, -.50), (.34, -.50), (.34, .80), (-.34, .80)]), can, bevel=.10, lx=-1, ly=0, outline=.03, flat=.5)
    for y in (-.38, .50):
        ic.solid(T([(-.36, y), (.36, y), (.36, y + .16), (-.36, y + .16)]), BRASS, bevel=.04, lx=-1, ly=0, outline=.014, flat=.55)
    for y in (-.06, .24):
        for x in (-.17, .17):
            m = poly(T([(x - .085, y - .08), (x + .085, y - .08), (x + .085, y + .08), (x - .085, y + .08)]))
            ic.over(m, fl.hi).glow(m, fl.hi, .03, .8)
    ic.solid(T([(-.22, -.78), (.22, -.78), (.28, -.50), (-.28, -.50)]), can, bevel=.05, outline=.02, flat=.6)
    ic.solid(T([(.10, -.92), (.50, -.80), (.60, -.10), (.48, -.10), (.38, -.66), (.06, -.76)]), BRASS, bevel=.03, outline=.018, flat=.6)
    ic.solid(poly(T(circle((-.40, -.80), .22))) * (1 - poly(T(circle((-.40, -.80), .13)))), BRASS, bevel=.03, outline=.016, flat=.6)
    faceted_star(ic, (-.26, -.46), .30, 4, .22, pal=fl)


def maverick_d(ic):   # Reload: open cylinder, six rounds, turning
    ic.pal = BRASS
    for a in (-60, 120):
        ic.stroke([(circle((0, 0), .86, 60, 1, a, a + 130), taper(60, .12, a=.1, b=.9, peak=.9))], SHOT, .9)
        e = vdir(a + 138) * .86
        v, n = vdir(a + 138 + 90), vdir(a + 138)
        q = [e + v * .16, e - v * .12 + n * .18, e - v * .12 - n * .18]
        ic.glow(poly(q), SHOT.c, .05, 1).over(poly(q), SHOT.hi)
    cyl = poly(circle((0, 0), .68))
    for i in range(6):                                          # flutes
        cyl = cyl * (1 - poly(circle(vdir(i * 60) * .72, .12)))
    ic.solid(cyl, Pal("6E7688", "1A202C", "C4CCD8"), bevel=.07, outline=.03, flat=.5, glow=SHOT.deep)
    for i in range(6):
        c = vdir(i * 60 + 30) * .40
        ic.over(poly(circle(c, .185)), np.array([.03, .03, .05]))
        ic.solid(circle(c, .16), BRASS, bevel=.05, outline=.01, flat=.62, glow=SHOT.deep)
        ic.ring(c, .115, .02, BRASS, glow=0, core=False)
        ic.solid(circle(c, .065), Pal("C8742E", "4A1C08", "FFC890"), bevel=.03, outline=.008, flat=.6)
    ic.solid(circle((0, 0), .12), STEEL, bevel=.05, outline=.016, flat=.6)
    ic.sparks(12, (0, 0), .85, 1.1, pal=SHOT)


def maverick_r(ic):   # Bullet Storm: crossed revolvers, rounds all around
    ic.pal = BRASS
    ic.ring((0, 0), .62, .05, SHOT, broken=.45)
    for i in range(10):
        a = i * 36 + 18
        bullet(ic, vdir(a) * .84, .12, a, SHOT)
    ic.sprite("maverick_w_flat", (.06, .10), 1.12, 42, rim=1.0, gain=1.5)
    ic.sprite("maverick_w_flat", (-.06, .10), 1.12, 138, flip=True, rim=1.0, gain=1.5)
    gunflash(ic, (.50, -.42), -42, .34)
    gunflash(ic, (-.50, -.42), -138, .34)


def maverick_f(ic):   # High Noon: gunslinger hat before the noon sun in the sights
    ic.pal = BRASS
    sun = Pal("FFB01F", "B03A04", "FFE070", "FFFFF0")
    d = np.hypot(XX, YY + .12)
    ic.add(np.exp(-(d / .85) ** 2), np.array([1, .45, .08]), .8)
    ic.rays((0, -.12), 24, .60, 1.3, .07, sun, jit=.1)
    ic.over(smooth(.60, .585, d), sun.ramp(1.15 - d * .9))
    red = Pal("E8201A", "4A0404", "FF7A5A")
    crosshair(ic, (0, -.12), .74, red, .055)
    dk = Pal("3A2012", "0A0504", "8A5A30", "E8B870")
    ic.solid(np.vstack([[(-.80, 1.1)], bez((-.72, .92), (-.36, .70), (-.18, .50), n=20), bez((.18, .50), (.36, .70), (.72, .92), n=20), [(.80, 1.1)]]), dk, bevel=.06, outline=.02, flat=.22)
    ic.solid(mirror(bez((0, .18), (-.20, .22), (-.24, .48), (-.12, .68), (0, .72), n=40)), dk, bevel=.05, outline=.02, flat=.12)
    ic.solid(mirror(np.vstack([bez((0, -.22), (-.12, -.30), (-.30, -.24), (-.36, .16), n=30)])), dk, bevel=.06, outline=.024, flat=.5)
    ic.solid(mirror(np.vstack([bez((0, .14), (-.40, .12), (-.76, .02), (-.92, -.12), n=30), bez((-.92, -.12), (-.72, .26), (-.30, .36), (0, .36), n=30)])), dk, bevel=.05, outline=.024, flat=.55)
    ic.over(poly(mirror([(0, .06), (-.35, .04), (-.36, .14), (0, .17)])), red.c)
    ic.solid(star((0, .86), .15, 5, .45), BRASS, bevel=.03, outline=.016, flat=.65)
    for s in (-1, 1):
        spot(ic, (s * .09, .46), .035, np.array([1, .75, .2]), 1.8, .7)
