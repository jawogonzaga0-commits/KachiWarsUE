"""Icons of the INT heroes."""
from shapes import *
from icons_agi import smoke, snow

# ------------------------------------------------------------------ pulsar
CY = Pal("22D3EE", "04304A", "A6F4FF", "FFFFFF")
MAG = Pal("8A5CFF", "1E0A50", "CDB4FF", "FFFFFF")


def pulsar_q(ic):   # Plasma Bolt: rifle fires a long bolt
    ic.pal = CY
    d = vdir(-30)
    ic.slash(d * -.1 + [0, -.0], d * 1.3, 0, .16, CY, .85, 1.1)
    ic.sprite("pulsar_w_tq", (-.28, .22), 1.20, 30, rim=1.0, gain=1.15)
    c = np.array([.60, -.36])
    ic.flames([(c[0] + .1, c[1] - .05, 240 + a, L, w) for a, L, w in ((0, .75, .34), (14, .55, .22), (-14, .55, .22))], CY, 1.0)
    ic.ball(c + [.08, -.05], .20, CY)
    for a in (20, 110, 200, 290):
        ic.bolt(c + [.08, -.05], c + [.08, -.05] + vdir(a) * .42, .025, CY, .2, 1)
    ic.ring(c + [-.10, .06], .34, .03, MAG, squash=2.2, tilt=-30, glow=.8, gap=(90, 270))


def pulsar_w(ic):   # Ion Field: electric hex floor
    ic.pal = CY
    import paint
    c, r, sq = (0, .30), .95, .48
    x, y = (XX - c[0]) / r, (YY - c[1]) / (r * sq)
    d = np.hypot(x, y)
    a = np.arctan2(y, x)
    hexd = np.maximum.reduce([np.abs(x), np.abs(x * .5 + y * .866), np.abs(x * .5 - y * .866)])
    s3 = math.sqrt(3)
    k = .20
    u, v = x / k, y / k
    g1 = np.stack([np.mod(u, s3) - s3 / 2, np.mod(v, 3) - 1.5])
    g2 = np.stack([np.mod(u - s3 / 2, s3) - s3 / 2, np.mod(v - 1.5, 3) - 1.5])
    q = np.abs(np.where((g1 ** 2).sum(0) < (g2 ** 2).sum(0), g1, g2))
    e = np.maximum(q[0], q[0] * .5 + q[1] * s3 / 2)
    m = smooth(.92, .90, hexd)
    ic.over(m, CY.ramp(.06 + .22 * (1 - d)), .9)
    ln = smooth(s3 / 2 - .16, s3 / 2 - .05, e) * m
    ic.over(ln, CY.ramp(.9 - .4 * d)).glow(ln, CY.c, .04, .9)
    P = [np.array(c) + np.array([math.cos(t), math.sin(t) * sq]) * r for t in np.radians(np.arange(7) * 60 + 30)]
    for i in (3, 4, 5, 2, 0, 1):                                   # rim and emitters
        ic.stroke([(np.array([P[i], P[i + 1]]), [.05, .05])], CY, .9)
    for i in (4, 3, 5, 2, 0, 1):
        p = P[i]
        ic.solid([p + [-.08, .06], p + [-.05, -.26], p + [.05, -.26], p + [.08, .06]], Pal("AFC0DA", "2A2A5A", "F4F8FF"), bevel=.03, outline=.016, flat=.5)
        ic.ball(p + [0, -.30], .07, CY)
    for i, j in ((0, 2), (3, 5), (4, 1), (2, 4), (1, 3), (5, 0)):
        ic.bolt(P[i] + [0, -.30], P[j] + [0, -.30], .028, CY, .14, 1)


def pulsar_e(ic):   # Phase Shift: body splits into phases
    ic.pal = CY
    ghosts(ic, "pulsar_dash", (0, .02), 1.02, 0, ((-.62, 0, .35), (-.40, 0, .5)), MAG)
    ic.sprite("pulsar_dash", (-.18, .02), 1.02, a=.8, mode="ghost")
    ic.sprite("pulsar_dash", (.12, .02), 1.02, rim=1.2, gain=1.15)
    im = ic.im.copy()                                           # glitch bands
    for _ in range(7):
        y0 = ic.rng.integers(60, S - 120)
        h = ic.rng.integers(10, 34)
        ic.im[y0:y0 + h, : S // 2 + 40] = np.roll(im[y0:y0 + h], int(ic.rng.integers(-70, 70)), 1)[:, : S // 2 + 40]
    ic.ring((.16, .02), .80, .05, CY, squash=1.0, broken=.35)
    for x, y, w in ((-.85, -.55, .10), (-.70, .60, .07), (-.95, .10, .08), (-.55, -.75, .05), (-.40, .78, .05)):
        ic.over(poly([(x - w, y - w), (x + w, y - w), (x + w, y + w), (x - w, y + w)]), CY.c, .8)


def pulsar_d(ic):   # Overcharge Beam: beam melts through armour plate
    ic.pal = CY
    pl = shield_shape((.28, -.02), .74)
    ic.solid(xf(pl - [.28, 0], (.28, 0), 1, 10), Pal("4E5A78", "0E1322", "8E9CBC", "D0DCF0"), bevel=.07, outline=.03, flat=.36, tex=.2)
    ic.solid(xf(shield_shape((0, 0), .56), (.28, 0), 1, 10), Pal("33406A", "0A0E20", "6A7AA8", "B8C8EC"), bevel=.06, outline=.014, flat=.34)
    c = np.array([.26, -.02])
    cr = []
    for a in range(0, 360, 36):
        p = [c]
        for i in range(4):
            p.append(p[-1] + vdir(a + ic.rng.uniform(-32, 32)) * .15)
        cr.append((np.array(p), np.linspace(.05, .008, 5)))
    ic.over(ribbon([(P, W * 1.5) for P, W in cr]), np.array([.02, .03, .05])).stroke(cr, CY, .8)
    ic.slash((-1.5, .50), (1.6, -.48), 0, .30, CY, .5, 1.4)
    ic.ball(c, .22, CY)
    ic.rays(c, 16, .1, .62, .05, CY)
    for s in (1, -1):
        P = bez((-1.1, .38 + s * .16), (-.75, .28 - s * .20), (-.40, .16 + s * .18), (-.05, .06 - s * .14), n=60)
        ic.stroke([(P, np.full(len(P), .03))], MAG, .8)
    ic.rocks(9, c, .5, .9, .06, Pal("7A86A0", "1A2030", "CBD4E6"), CY.c, -50, 60)


def pulsar_r(ic):   # Fusion Cannon: atom-orb strikes from above
    ic.pal = CY
    ic.add(np.exp(-(XX / .26) ** 2) * smooth(.2, -.5, YY), CY.c, .9)
    ic.add(np.exp(-(XX / .09) ** 2) * smooth(.2, -.2, YY), CY.core, .9)
    ic.ground((0, .78), 1.0, .26, CY)
    ic.rays((0, .70), 16, .1, .8, .06, CY, a0=185, a1=355)
    c = (0, .12)
    for t in (30, -30, 90):
        ic.ring(c, .70, .045, MAG if t == 90 else CY, squash=.34, tilt=t)
    ic.ball(c, .36, CY)
    ic.ring(c, .36, .03, CY)
    for t, a in ((30, 20), (-30, 160), (90, -60)):
        p = rot([vdir(a, .34) * .70], t)[0] + c
        ic.ball(p, .075, Pal("FFD84A", "B05A00", "FFF2B0"))


def pulsar_f(ic):   # Singularity Core: caged dark sun drags debris in
    ic.pal = CY
    d = np.hypot(XX, YY)
    for i in range(26):
        a, r = ic.rng.uniform(0, 360), ic.rng.uniform(.62, 1.15)
        ic.stroke([(np.array([vdir(a) * r, vdir(a + 26) * (r - .24)]), [.012, .045])], MAG if i % 3 == 0 else CY, .5)
    ic.add(np.exp(-((d - .42) / .10) ** 2), CY.c, 1.1)
    ic.swoosh((0, 0), .62, 0, 350, .24, MAG, strands=10, k=.8)
    ic.over(smooth(.40, .385, d), np.array([.01, .0, .04]))
    ic.ring((0, 0), .41, .04, CY)
    st = Pal("6C7CA8", "14163A", "B4C2E4", "F0F6FF")
    for i in range(3):                                          # containment claws
        a = i * 120 - 90
        P = np.array([(.40, -.15), (.66, -.24), (.92, -.14), (.98, 0), (.92, .14), (.66, .24), (.40, .15), (.58, 0)])
        ic.solid(rot(P, a), st, bevel=.05, outline=.022, flat=.40)
        ic.over(poly(rot([(.66, -.07), (.86, -.04), (.86, .04), (.66, .07)], a)), CY.core).glow(poly(rot([(.66, -.07), (.86, -.04), (.86, .04), (.66, .07)], a)), CY.c, .04, 1.5)
        ic.bolt(vdir(a) * .52, vdir(a + 120) * .52, .03, CY, .2, 1)
    ic.rocks(10, (0, 0), .70, 1.0, .055, lit=CY.c)
    spot(ic, (0, 0), .12, CY.core, 1.2)


# ------------------------------------------------------------------ stella
SBL = Pal("3B82F6", "0A1A5A", "9CC8FF", "FFFFFF")
STAR = Pal("FFC93A", "7A4A04", "FFEB9A", "FFFFFF")


def stars(ic, n, pal=None, k=.05, r0=.5, r1=1.05, c=(0, 0)):
    for _ in range(n):
        p = np.array(c) + vdir(ic.rng.uniform(0, 360)) * ic.rng.uniform(r0, r1)
        m = poly(star(p, k * ic.rng.uniform(.5, 1.4), 4, .25))
        ic.glow(m, (pal or SBL).c, .03, 1.0).over(m, (pal or SBL).core)


def stella_q(ic):   # Star Shard: spinning star bolt
    ic.pal = SBL
    for o, w in ((0, .34), (.20, .12), (-.20, .12)):
        n = vdir(52) * o
        ic.slash(np.array([-1.2, .95]) + n, np.array([.30, -.22]) + n, 0, w, SBL, .95)
    ic.swoosh((.26, -.20), .66, 120, 320, .12, SBL, strands=5, k=.7)
    faceted_star(ic, (.26, -.20), .60, 5, .42, -70, STAR)
    for p, r in (((-.50, .20), .13), ((-.18, .58), .10), ((-.72, .68), .08)):
        faceted_star(ic, p, r, 5, .42, -60, STAR, .6)


def stella_w(ic):   # Constellation: linked stars over a star map
    ic.pal = SBL
    ic.ring((0, 0), .90, .05, SBL).ring((0, 0), .80, .015, SBL, glow=.3)
    for a in range(0, 360, 15):
        ic.over(ribbon([(np.array([vdir(a) * .80, vdir(a) * (.74 if a % 45 else .68)]), [.014, .014])]), SBL.hi)
    P = np.array([(-.58, .30), (-.30, -.10), (-.42, -.52), (.06, -.34), (.50, -.56), (.34, .02), (.60, .40), (.06, .46)])
    L = [(0, 1), (1, 2), (1, 3), (3, 4), (3, 5), (5, 6), (5, 7), (7, 0)]
    ic.over(poly(P[[1, 3, 5, 7, 0]]), SBL.c, .35)
    ic.stroke([(P[list(e)], [.032, .032]) for e in L], SBL, 1.0)
    for i, p in enumerate(P):
        faceted_star(ic, p, .22 if i in (3, 5) else .16, 4, .34, -90, STAR if i in (3, 5, 1, 7) else Pal("9CC8FF", "1A3A9A", "E4F2FF"), 1.0)
    stars(ic, 16, k=.035, r0=.1, r1=.75)


def stella_e(ic):   # Comet Trail: riding a comet
    ic.pal = SBL
    P = bez((-1.15, .95), (-.60, .70), (-.05, .38), (.42, -.02), n=60)
    ic.stroke([(P, np.linspace(.02, .52, len(P)))], SBL, 1.2)
    for s in (1, -1):
        ic.stroke([(P + np.array([.10, .16]) * s, taper(len(P), .07, peak=.8))], STAR if s > 0 else SBL, .8)
    ic.ball((.46, -.04), .30, SBL)
    stars(ic, 16, STAR, .07, .2, .95, (-.35, .45))
    ic.sprite("stella_fly", (.04, -.22), 1.08, 8, rim=1.2, gain=1.55)


def stella_d(ic):   # Nebula Veil: bubble of nebula
    ic.pal = SBL
    d = np.hypot(XX, YY) / .84
    n, n2 = noise(ic.rng, 3, 5), noise(ic.rng, 4, 5)
    a = np.arctan2(YY, XX)
    sw = .5 + .5 * np.sin(a * 2 + d * 5 + n * 7)
    neb = Pal("3B5BE8", "070A34", "8FB2FF").ramp(.12 + .55 * n * sw) + C("B04CFF") * (smooth(.45, .75, n2) * .85)[..., None] + C("FF8AD8") * (smooth(.62, .85, n2 * (.6 + .6 * sw)) * .7)[..., None]
    m = smooth(1, .985, d)
    ic.glow(m, SBL.c, .12, .8).over(m, neb * (.55 + .6 * (1 - d ** 2))[..., None])
    for _ in range(22):
        p = vdir(ic.rng.uniform(0, 360)) * ic.rng.uniform(.05, .72)
        ic.over(poly(star(p, ic.rng.uniform(.025, .07), 4, .25)), np.ones(3))
    faceted_star(ic, (0, .02), .26, 4, .30, -90, STAR)
    ic.add(m * smooth(.78, 1.0, d), SBL.hi, .9)
    ic.ring((0, 0), .84, .05, SBL)
    ic.stroke([(circle((0, 0), .70, 30, 1, 200, 255), taper(30, .07))], Pal("FFFFFF", "9CC8FF"), .4)
    ic.ring((0, .04), 1.0, .045, STAR, squash=.26, tilt=-16, gap=(188, 352))


def stella_r(ic):   # Starfall
    ic.pal = SBL
    ic.ground((0, .80), 1.1, .24, SBL)
    v = vdir(118)
    for p, r in (((.62, -.62), .20), ((-.10, -.50), .24), ((-.66, -.12), .18), ((.50, .12), .28), ((-.22, .40), .34)):
        p = np.array(p)
        for o, w in ((0, 1.1), (.5, .4), (-.5, .4)):
            ic.slash(p - v * r * 4.6 + vdir(28) * r * o, p + vdir(28) * r * o, 0, r * w, SBL, .95, .8)
        faceted_star(ic, p, r, 5, .42, -90 + ic.rng.uniform(-20, 20), STAR)
    ic.rays((-.30, .80), 14, .1, .6, .05, STAR, a0=185, a1=355)


def stella_f(ic):   # Supernova
    ic.pal = SBL
    hot = Pal("FFC93A", "C2401A", "FFF0A8", "FFFFFF")
    n = noise(ic.rng, 4, 5)
    d = np.hypot(XX, YY)
    ic.over(smooth(.48, .70, n * 1.25 - np.abs(d - .72) * .9 + .22), Pal("5A4CFF", "0E0A4A", "C08AFF", "FFD0F4").ramp(n * 1.1 - .1), .95)
    ic.rays((0, 0), 26, .3, 1.30, .035, Pal("3B62F6", "1A1A7A", "9CB0FF"), jit=.8)
    ic.ring((0, 0), .92, .07, SBL, squash=.34, tilt=-20)
    ic.ball((0, 0), .34, hot)
    ic.rays((0, 0), 8, .1, .62, .05, hot, jit=0, a0=22.5, a1=382.5)
    P = star((0, 0), .92, 4, .075)
    ic.glow(poly(P), hot.c, .04, .6).over(poly(P), np.ones(3))
    ic.ring((0, 0), .92, .07, SBL, squash=.34, tilt=-20, gap=(180, 360))


# ------------------------------------------------------------------ ember
def ember_q(ic):   # Ember Lance: burning spear
    ic.pal = FIRE
    d, n = vdir(-40), vdir(50)
    ic.flames([(*(d * .30 + n * o), 230 + a, L, w) for o, a, L, w in ((0, 0, 1.7, .46), (.14, 8, 1.3, .30), (-.14, -8, 1.3, .30), (.05, 4, 1.5, .3))], FIRE, 1.1, .06)
    ic.over(ribbon([(np.array([-d * .95, d * .4]), [.04, .07])]), FIRE.core)
    H = np.array([(1.12, 0), (.62, -.21), (.16, -.12), (.30, 0), (.16, .12), (.62, .21)])
    R_ = lambda P: np.array([p[0] * d + p[1] * n for p in np.asarray(P)])
    ic.glow(poly(R_(H)), FIRE.c, .12, 1.4)
    ic.solid(R_(H), Pal("FF8A1E", "8A1500", "FFD25A", "FFFFE8"), bevel=.06, outline=.02, flat=.6)
    ic.over(poly(R_([(1.0, 0), (.60, -.08), (.34, 0), (.60, .08)])), FIRE.core)
    ic.sparks(22, (0, 0), .4, 1.0, pal=FIRE, dirn=-40)


def ember_w(ic):   # Fire Ring: flames bursting outward
    ic.pal = FIRE
    c = (0, .16)
    ic.ground(c, .95, .48, FIRE, heat=.7)
    pts = sorted(range(0, 360, 18), key=lambda a: math.sin(math.radians(a)))
    back = [a for a in pts if math.sin(math.radians(a)) < .1]
    T = lambda A, k: [(*(np.array(c) + vdir(a, .46) * .70), math.cos(math.radians(a)) * 40, k * ic.rng.uniform(.75, 1.25), .24) for a in A]
    ic.flames(T(back, .52), FIRE)
    ic.ring(c, .72, .07, FIRE, squash=.46)
    for a in (0, 180, 90, 38, 142):
        p = np.array(c) + vdir(a, .46) * .40
        chevron(ic, p, math.degrees(math.atan2(*(vdir(a, .46)[::-1]))), .12, .055, FIRE)
    ic.flames(T([a for a in pts if a not in back], .62), FIRE)


def ember_e(ic):   # Cinder Dash
    ic.pal = FIRE
    ic.flames([(.05, y, 270 + a, L, w) for y, a, L, w in ((-.30, 12, 1.1, .30), (-.05, 6, 1.35, .42), (.20, -2, 1.3, .42), (.45, -8, 1.1, .32), (.62, -6, .9, .22))], FIRE, 1.0, .08)
    ic.sprite("ember_dash", (.10, .0), 1.14, 0, rim=1.2, gain=1.5, pal=FIRE)
    ic.sparks(26, (-.3, .1), .3, 1.0, pal=FIRE, dirn=0)


def ember_d(ic):   # Wildfire: planted staff, fire runs over the ground
    ic.pal = FIRE
    ic.ground((0, .70), 1.15, .36, FIRE, heat=1.2)
    for x, y, L, w in ((-.80, .52, .50, .22), (-.55, .56, .62, .24), (.55, .56, .62, .24), (.80, .52, .50, .22), (-.30, .60, .5, .22), (.30, .60, .5, .22)):
        ic.flames([(x, y, -x * 14, L, w), (x + .08, y, 8, L * .7, w * .7), (x - .08, y, -8, L * .7, w * .7)], FIRE, .6)
    ic.sprite("ember_w_top", (0, -.10), 1.02, 90, rim=1.2, gain=1.5, pal=FIRE)
    for x, y, L, w in ((-.92, .86, .42, .24), (-.58, .92, .46, .26), (-.20, .96, .34, .22), (.20, .96, .34, .22), (.58, .92, .46, .26), (.92, .86, .42, .24)):
        ic.flames([(x, y, -x * 16, L, w), (x + .10, y, 10, L * .7, w * .7)], FIRE, .5)


def ember_r(ic):   # Phoenix Dive: phoenix strikes the ground
    ic.pal = FIRE
    ph = Pal("FF6A10", "7A1402", "FFB83A", "FFF6C8")
    ic.add(np.exp(-(np.hypot(XX, YY + .1) / .8) ** 2), FIRE.c, .35)
    ic.ground((0, .86), .95, .20, FIRE)
    ic.rays((0, .80), 18, .05, .70, .05, FIRE, a0=185, a1=355)
    ic.flames([(s * (.16 + .12 * i), -.30 - .06 * i, s * (14 + 9 * i), .62 - .03 * i, .20) for i in range(6) for s in (-1, 1)], FIRE, .8, .08)
    for s in (-1, 1):
        wing(ic, (s * .04, .10), 1.04, s, ph, up=.92)
    ic.flames([(x, .18, 180 + a, L, .20) for x, a, L in ((0, 0, .74), (-.07, 16, .62), (.07, -16, .62), (-.10, 32, .46), (.10, -32, .46))], ph, .8, .07)
    ic.solid(mirror(bez((0, -.34), (-.13, -.22), (-.17, .04), (-.09, .28), (0, .36), n=50)), ph, bevel=.07, outline=.016, flat=.6)
    ic.flames([(-.04, -.52, a, L, .10) for a, L in ((-28, .34), (-8, .42), (-50, .28))], ph, .6, .08)
    ic.solid(np.vstack([bez((-.11, -.22), (-.15, -.44), (-.02, -.60), (.13, -.54), (.16, -.42), n=40), [(.10, -.22)]]), ph, bevel=.05, outline=.016, flat=.7)
    ic.solid(np.vstack([bez((.11, -.54), (.24, -.50), (.32, -.36), n=20), [(.20, -.40), (.10, -.40)]]), Pal("FFE08A", "9A4A04", "FFF8D8"), bevel=.02, outline=.012, flat=.65)
    ic.over(poly([(.0, -.50), (.10, -.48), (.04, -.44)]), np.array([.3, .02, .0]))


def ember_f(ic):   # Inferno Crown
    ic.pal = FIRE
    spot(ic, (0, 0), .8, FIRE.c, .4)
    T = [(x, .30, x * 22, L, .30) for x, L in ((-.62, .78), (-.32, .70), (0, 1.15), (.32, .70), (.62, .78), (-.47, .5), (-.16, .55), (.16, .55), (.47, .5))]
    ic.flames(T, FIRE, 1.1, .07)
    cr = np.array([(-.64, .62), (-.80, -.16), (-.46, .20), (-.36, -.30), (-.14, .14), (0, -.52), (.14, .14), (.36, -.30), (.46, .20), (.80, -.16), (.64, .62)])
    ic.solid(cr, Pal("D8661A", "3A0C02", "FFB83A", "FFF2B8"), bevel=.08, outline=.03, flat=.46, glow=FIRE.c)
    ic.over(ribbon([(cr[1:10] * .90 + [0, .07], np.full(9, .018))]), Pal("FFC23E").hi, .8)
    b = np.vstack([bez((-.66, .48), (0, .60), (.66, .48), n=30), bez((.64, .70), (0, .82), (-.64, .70), n=30)])
    ic.solid(b, Pal("8A2408", "2A0602", "E86A1A"), bevel=.04, outline=.02, flat=.5)
    for x, y, r in ((-.46, .605, .07), (0, .665, .10), (.46, .605, .07)):
        ic.ball((x, y), r, Pal("FF3A1A", "7A0404", "FFC07A"))
    for x, y in ((-.80, -.18), (-.36, -.33), (0, -.56), (.36, -.33), (.80, -.18)):
        ic.flames([(x, y + .08, x * 14 + d, L, w) for d, L, w in ((0, .40, .17), (-16, .26, .10), (16, .26, .10))], FIRE, .7, .1)
    ic.sparks(16, (0, -.1), .7, 1.05, pal=FIRE, a0=190, a1=350)


# ------------------------------------------------------------------ jade
JD = Pal("10B981", "033A30", "7DF2C4", "F2FFF6")
STONE = Pal("3FA888", "0A2E2A", "A8E8CC", "F2FFF8")


def plus(ic, c, r, pal=JD, glow=1.0):
    w = r * .34
    P = np.array([(-w, -r), (w, -r), (w, -w), (r, -w), (r, w), (w, w), (w, r), (-w, r), (-w, w), (-r, w), (-r, -w), (-w, -w)]) + c
    m = poly(P)
    ic.glow(m, pal.c, .05, 1.2 * glow).over(smooth(.05, .5, blur(m, .01)), pal.deep * .5).over(m, pal.core)


def fox(ic, at, k, deg, pal, sx=1):
    """Spirit fox head in profile, flying to the right with a burning mane."""
    T = lambda P: xf(P, at, k, deg, sx=sx)
    P = [(1.05, .18), (.62, -.10), (.36, -.30), (.34, -.80), (.06, -.42), (-.14, -.82), (-.22, -.30), (-.60, -.16), (-.44, .06), (-.72, .26), (-.36, .34), (-.40, .60), (.02, .50), (.40, .48), (.92, .30)]
    m = poly(T(P))
    ic.glow(m, pal.c, .12, 1.0)
    ic.solid(T(P), pal, bevel=.09 * k * 1.4, outline=.018, flat=.62)
    e = T([(.22, -.02), (.46, -.02), (.34, .09)])
    ic.over(poly(e), pal.deep * .4)
    ic.over(poly(T(circle((1.0, .20), .06))), pal.deep * .4)
    q = T([(.94, .30), (.62, .33), (.44, .28)])
    ic.over(ribbon([(q, [.02 * k, .03 * k, .01 * k])]), pal.deep)


def jade_q(ic):   # Spirit Bolt: fox spirit thrown from the orb staff
    ic.pal = JD
    ic.sprite("jade_w_flat", (-.50, .54), 1.10, 40, rim=.9, gain=1.35)
    ic.flames([(.28, -.28, 232 + a, L, w) for a, L, w in ((0, 1.1, .34), (16, .85, .24), (-16, .9, .24), (30, .55, .18), (-30, .6, .18))], JD, 1.0, .12)
    fox(ic, (.36, -.34), .52, -32, Pal("4FE0B0", "067050", "D0FFE8", "FFFFFF"))
    ic.sparks(18, (.3, -.3), .5, 1.0, dirn=-38)


def jade_w(ic):   # Jade Blessing: jade disc of healing
    ic.pal = JD
    ic.rays((0, 0), 24, .55, 1.15, .05, JD, a=.6, jit=.2)
    ic.ring((0, 0), .92, .05, JD, broken=.3)
    m = poly(circle((0, 0), .66)) * (1 - poly(circle((0, 0), .24)))
    ic.solid(m, Pal("2FBF90", "06483A", "A0F2D0", "FFFFFF"), bevel=.07, outline=.03, flat=.55, tex=.15, glow=JD.c)
    ic.ring((0, 0), .56, .022, GOLD, glow=0, core=False).ring((0, 0), .33, .022, GOLD, glow=0, core=False)
    for i in range(8):
        c = vdir(i * 45) * .445
        S_ = bez((-.07, .05), (-.07, -.06), (.05, -.06), (.05, .03), (-.01, .03), n=24)
        ic.over(ribbon([(rot(S_, i * 45 + 90) + c, np.full(len(S_), .026))]), JD.deep)
    ic.ball((0, 0), .22, JD)
    plus(ic, (0, 0), .22)
    for c, r in (((-.74, -.66), .14), ((.76, -.58), .17), ((-.80, .56), .16), ((.72, .70), .13)):
        plus(ic, c, r)


def jade_e(ic):   # Wind Walk
    ic.pal = JD
    for c, r, a0, a1, w, sq in (((0, .62), .78, 10, 340, .20, .30), ((.02, .30), .60, 190, 520, .15, .30), ((-.02, -.02), .80, 20, 330, .13, .28), ((0, -.42), .52, 180, 480, .10, .28)):
        ic.swoosh(c, r, a0, a1, w, JD, squash=sq, tilt=-10, strands=6)
    ic.sprite("jade_step", (-.02, .0), 1.04, 0, rim=1.2, gain=1.35)
    for c, r, w, sq in (((0, .62), .78, .12, .30), ((-.02, -.02), .80, .08, .28)):
        ic.swoosh(c, r, 60, 178, w, JD, squash=sq, tilt=-10, strands=5)
    for p, k, d in (((.78, .50), .24, 60), ((-.80, .30), .22, -80), ((.66, -.30), .18, 30), ((-.62, -.60), .18, -40)):
        leaf(ic, p, k, d, Pal("3FCF8E", "0A4A34", "B8FFD0"))


def mask(ic, at, k, pal, eye):
    """Carved ancestor mask."""
    T = lambda P: xf(P, at, k)
    ic.solid(T(mirror(bez((0, -1.0), (-.46, -.92), (-.70, -.46), (-.62, .20), (-.36, .74), (0, 1.0), n=60))), pal, bevel=.09, outline=.025, flat=.5, tex=.15, glow=eye)
    for s in (-1, 1):
        e = T(np.array([(.12, -.16), (.28, -.34), (.54, -.30), (.46, -.12), (.26, -.06)]) * [s, 1])
        ic.over(poly(e), pal.deep * .3).glow(poly(e), eye, .035, 2.0)
        spot(ic, T([(s * .33, -.20)])[0], .10 * k, np.ones(3), 1.0)
        B = T(bez((s * .08, -.36), (s * .34, -.56), (s * .60, -.42), n=20))
        N = T(np.array([(s * .20, .18), (s * .46, .30), (s * .44, .02)]))
        ic.over(ribbon([(B, taper(len(B), .09 * k, a=.5, b=.5))]), GOLD.c).over(ribbon([(N, [.02 * k, .05 * k, .02 * k])]), GOLD.c)
    ic.solid(T(mirror([(0, -.34), (-.07, -.28), (-.13, .20), (0, .26)])), pal, bevel=.03, outline=.012, flat=.62)
    ic.over(poly(T(mirror([(0, .42), (-.30, .38), (-.24, .60), (0, .66)]))), pal.deep * .3)
    for x in (-.15, 0, .15):
        ic.over(poly(T([(x - .055, .42), (x + .055, .42), (x + .045, .53), (x - .045, .53)])), pal.core)
    ic.ball(T([(0, -.66)])[0], .12 * k, JD)


def jade_d(ic):   # Ancestral Ward: guardian mask on a ward shield
    ic.pal = JD
    H = circle((0, 0), .90, 7, 1, 30, 390)
    ic.glow(poly(H), JD.c, .12, 1.0).over(poly(H), JD.ramp(.16 + .25 * np.hypot(XX, YY)), .85)
    ic.add(hexgrid(.16) * poly(H) * smooth(.3, .9, np.hypot(XX, YY)), JD.hi, .5)
    ic.stroke([(np.array([H[i], H[i + 1]]), [.07, .07]) for i in range(6)], JD, 1.0)
    for i in range(6):
        ic.solid(circle(H[i], .09), GOLD, bevel=.04, outline=.016, flat=.6)
    mask(ic, (0, .0), .62, STONE, JD.hi)


def jade_r(ic):   # Spirit Totem: carved totem in its field
    ic.pal = JD
    ic.ground((0, .76), 1.0, .28, JD, heat=.8)
    ic.ring((0, .74), .88, .06, JD, squash=.28).ring((0, .74), .58, .04, JD, squash=.28)
    ic.add(np.exp(-(XX / .36) ** 2) * smooth(.8, -.2, YY), JD.c, .5)
    wood = Pal("8A6238", "26160A", "D0A468", "FFEBC0")
    for s in (-1, 1):                                             # wings of the top bird
        for i in range(4):
            a = np.array([s * .20, -.42 + i * .07])
            b = np.array([s * (.92 - i * .13), -.72 + i * .15])
            n = np.array([0, .065])
            ic.solid([a - n, b - n * .8, b + [s * .03, .0], b + n * .8, a + n], STONE if i % 2 == 0 else Pal("E0B040", "5A3A08", "FFE090"), bevel=.03, outline=.014, flat=.5)
    for y0, y1, w, e in ((.22, .78, .30, 1), (-.28, .24, .27, 0), (-.80, -.26, .25, 1)):
        ic.solid([(-w, y1), (-w * .92, y0), (w * .92, y0), (w, y1)], wood if e else STONE, bevel=.06, lx=-1, ly=-.2, outline=.024, flat=.45, tex=.25)
        h = y1 - y0
        for s in (-1, 1):
            E = circle((s * w * .46, y0 + h * .34), w * .24, sy=.85)
            ic.over(poly(E), np.array([.02, .07, .06])).glow(poly(E), JD.hi, .03, 1.6)
            spot(ic, (s * w * .46, y0 + h * .34), w * .11, np.ones(3), 1.6)
            ic.over(ribbon([([(s * w * .12, y0 + h * .20), (s * w * .80, y0 + h * .08)], [.03, .05])]), GOLD.c)
        ic.over(poly([(-w * .62, y0 + h * .66), (w * .62, y0 + h * .66), (w * .5, y0 + h * .88), (-w * .5, y0 + h * .88)]), np.array([.05, .03, .03]))
        for x in (-.4, -.13, .13, .4):
            ic.over(poly([(x * w - .03, y0 + h * .66), (x * w + .03, y0 + h * .66), (x * w, y0 + h * .78)]), np.array([.95, .95, .85]))
    ic.solid([(-.07, -.60), (.07, -.60), (0, -.42)], GOLD, bevel=.02, outline=.012, flat=.65)
    ic.ball((0, -.88), .10, JD)
    plus(ic, (-.66, .28), .12)
    plus(ic, (.70, .14), .14)


def jade_f(ic):   # Great Harmony: yin-yang of jade and gold light
    ic.pal = JD
    gd = Pal("FFD25A", "8A5A08", "FFF0B0", "FFFFFF")
    spot(ic, (0, 0), .85, JD.c, .6)
    ic.rays((0, 0), 32, .6, 1.3, .05, gd, jit=.15, a=.9)
    R_ = .62
    d = np.hypot(XX, YY)
    tilt = math.radians(-25)
    x, y = XX * math.cos(tilt) + YY * math.sin(tilt), -XX * math.sin(tilt) + YY * math.cos(tilt)
    up, dn = np.hypot(x, y + R_ / 2), np.hypot(x, y - R_ / 2)
    g = ((x > 0) & (dn > R_ / 2)) | (up < R_ / 2)
    g = blur(g.astype(np.float32), .003)
    m = smooth(R_, R_ - .012, d)
    ic.over(smooth(R_ + .05, R_ + .03, d), np.array([.02, .06, .05]))
    sh = .5 - .35 * (x * .3 + y * .7) / R_ - .2 * smooth(.35, R_, d) + .18 * (noise(ic.rng, 6) - .5)
    ic.over(m, Pal("12A878", "033A30", "6CF0C0").ramp(sh)).over(m * g, gd.ramp(sh + .12))
    ed = np.clip(blur(g, .012) * (1 - blur(g, .012)) * 4, 0, 1) ** 2 * m
    ic.over(ed, np.ones(3), .9)
    v = np.array([math.sin(-tilt), -math.cos(tilt)]) * R_ / 2
    ic.ball(v, .10, JD)
    ic.ball(-v, .10, gd)
    ic.ring((0, 0), R_ + .02, .06, gd).ring((0, 0), .90, .04, JD, broken=.3)
    for a in range(0, 360, 60):
        leaf(ic, vdir(a + 10) * .80, .22, a + 100, Pal("3FCF8E", "0A4A34", "C8FFD8"))


# ------------------------------------------------------------------ raven
RV = Pal("9A6CFF", "170A3C", "D2BCFF", "FFFFFF")
EYE = np.array([1.0, .25, .75], np.float32)


def raven_q(ic):   # Talon Thrust: spear with three talon cuts
    ic.pal = RV
    d, n = vdir(-38), vdir(52)
    for o, w in ((.30, .13), (-.30, .13), (0, .20)):
        ic.slash(-d * 1.1 + n * o * .6, d * (1.05 - abs(o)) + n * o, .06 * np.sign(o), w, RV, .75)
    ic.sprite("raven_w_flat", (-.02, .02), 1.36, 38, rim=1.2, gain=1.9)
    for o in (.36, -.36):
        ic.crystal(d * .45 + n * o * .9, d * .86 + n * o * .72, .13, Pal("B9A6E8", "2A1850", "F4ECFF"), shoulder=.3)
    ic.rays(d * .90, 10, .03, .34, .03, RV)
    for p, g in (((-.62, -.12), 70), ((.05, .66), 140)):
        feather(ic, p, .34, g, RV)


def raven_w(ic):   # Feather Storm: feathers whirl outward
    ic.pal = RV
    ic.swoosh((0, 0), .92, 10, 185, .26, RV, strands=8, k=.8)
    ic.swoosh((0, 0), .92, 190, 365, .26, RV, strands=8, k=.8)
    for i in range(7):
        a = i * 360 / 7
        feather(ic, vdir(a) * .74 + vdir(a + 90) * -.30, .66, a + 150, RV)
    for i in range(4):
        a = i * 90 + 40
        feather(ic, vdir(a) * .30 + vdir(a + 90) * -.16, .40, a + 150, RV)
    spot(ic, (0, 0), .16, RV.core, 1.0)


def wing(ic, at, k, s, pal, up=1.0):
    """Spread wing, s = side."""
    T = lambda P: np.asarray(P, float) * [s * k, k] + at
    for row, (n, L, flat) in enumerate(((9, 1.0, .30), (8, .66, .42), (7, .38, .56))):
        for i in range(n):
            t = i / (n - 1)
            b = np.array([.08 + .62 * t, -.10 - .62 * t * up + .10 * t * t])
            a = math.radians(84 - 74 * t)
            l = L * (.55 + .5 * math.sin(math.pi * (.25 + .6 * t)))
            d = np.array([math.cos(a), math.sin(a)]) * l
            m = np.array([-d[1], d[0]]) / l * .085
            ic.solid(T([b - m, b + d * .75 - m * 1.1, b + d, b + d * .80 + m, b + m]), pal, bevel=.025, outline=.012, flat=flat)
    A = bez((0, .0), (.30, -.36 * up), (.62, -.74 * up), (.84, -.78 * up), n=30)
    ic.solid(ribbon([(T(A), np.linspace(.17, .07, len(A)) * k)]), pal, bevel=.04, outline=.014, flat=.6)


def raven_e(ic):   # Black Wing: lifts off on black wings
    ic.pal = RV
    spot(ic, (0, -.1), .75, RV.c, .75)
    ic.ring((0, -.06), .80, .04, RV, broken=.3)
    bl = Pal("5A3AA8", "0C0620", "A88AF0", "EFE4FF")
    for s in (-1, 1):
        wing(ic, (s * .05, -.04), 1.02, s, bl)
    ic.sprite("raven_leap", (.0, .12), 1.02, 0, rim=1.3, gain=1.7)
    for p, g in (((-.60, .74), 200), ((.62, .70), 150)):
        feather(ic, p, .30, g, RV)


def raven_skull(ic, at, k, pal, eye, sx=1, deg=0):
    """Bird skull in profile."""
    T = lambda P: xf(P, at, k, deg, sx=sx)
    U = np.vstack([bez((-.82, .10), (-.80, -.40), (-.40, -.66), (.0, -.46), (.40, -.30), (.84, -.10), (1.12, .34), n=80), bez((1.12, .34), (.70, .16), (.30, .20), (.02, .24), (-.30, .40), (-.62, .36), (-.82, .10), n=50)])
    ic.glow(poly(T(U)), eye, .10, .8)
    ic.solid(T(np.vstack([bez((-.36, .42), (.0, .34), (.40, .32), (.86, .42), n=30), bez((.86, .42), (.40, .52), (-.06, .58), (-.36, .42), n=30)])), pal, bevel=.03, outline=.018, flat=.42)
    ic.solid(T(U), pal, bevel=.09 * k * 1.4, outline=.026, flat=.6, tex=.2)
    c = T([(-.30, -.14)])[0]
    ic.over(poly(T(circle((-.30, -.14), .20, sy=1.05))), np.array([.05, .01, .08]))
    spot(ic, c, .15 * k, eye, 1.6)
    spot(ic, c, .06 * k, np.ones(3), 1.3)
    ic.over(poly(T(bez((.22, -.12), (.36, -.14), (.48, -.04), (.34, -.04), (.22, -.12), n=20))), pal.deep * .5)
    q = T([(-.62, -.30), (-.50, -.42), (-.54, -.54)])
    ic.over(ribbon([(q, [.02 * k, .03 * k, .01 * k])]), pal.deep)


def raven_d(ic):   # Hex of Ravens: bird skull in a hexagram
    ic.pal = RV
    ic.ring((0, 0), .90, .055, RV).ring((0, 0), .78, .018, RV, glow=.3)
    for o in (-90, 90):
        P = np.array([vdir(o + i * 120) * .78 for i in range(4)])
        ic.stroke([(P[i:i + 2], [.04, .04]) for i in range(3)], RV, .8)
    for a in range(30, 390, 60):
        ic.ball(vdir(a) * .78, .06, Pal("FF4FD0", "5A0A50", "FFB0EC"))
    ic.dark(poly(circle((0, 0), .50)), .08, .6)
    raven_skull(ic, (-.06, .02), .60, Pal("CFC4E4", "3A2C5A", "FFFFFF"), EYE)


def raven_r(ic):   # Murder of Crows: the flock circles in before a pale moon
    ic.pal = RV
    d = np.hypot(XX, YY) / .62
    ic.add(np.exp(-(d * .62) ** 4), RV.c, .6)
    ic.over(smooth(1, .97, d), Pal("B497FF", "5A34C0", "E2D4FF", "FFFFFF").ramp(1.0 - d * .42 - .25 * smooth(.45, .65, noise(ic.rng, 5))))
    ic.swoosh((0, .02), .98, 10, 178, .16, RV, strands=6, k=.7)
    ic.swoosh((0, .02), .98, 190, 358, .16, RV, strands=6, k=.7)
    for p, k, f, dg, sx in (((-.62, -.50), .30, 0, -18, 1), ((.64, -.52), .28, 0, 14, -1), ((-.70, .52), .28, -.1, 16, 1), ((.66, .58), .30, -.1, -16, -1)):
        crow(ic, p, k, dg, RV, f, EYE, sx=sx)
    crow(ic, (.04, .20), .62, -12, RV, -.05, EYE, rim=.6)


def raven_f(ic):   # Spirit of the Raven King: crowned raven head
    ic.pal = RV
    spot(ic, (0, 0), .85, RV.c, .5)
    ic.rays((0, 0), 26, .6, 1.3, .06, RV, a=.7)
    bl = Pal("3E2A80", "07031A", "7E62D6", "DCCBFF")
    ic.flames([(-.30, .34, -100 + a, L, w) for a, L, w in ((0, .95, .40), (24, 1.0, .40), (-24, .9, .36), (48, .95, .34), (-48, .8, .32))], Pal("5A34C8", "0E0530", "8A66EC", "C0A6FF"), .8, .12)
    nk = np.vstack([bez((-.60, -.20), (-.84, .20), (-.80, .60), (-.96, 1.1), n=30), bez((.40, 1.1), (.30, .74), (.08, .46), (.14, .20), n=30)])
    ic.solid(nk, bl, bevel=.08, outline=.02, flat=.30)
    ic.solid(np.vstack([bez((.10, .24), (.50, .25), (.84, .40), n=20), bez((.84, .40), (.46, .46), (.06, .40), n=20)]), Pal("34304A", "0A0814", "7A7498"), bevel=.03, outline=.018, flat=.42)
    B = np.vstack([bez((.02, -.36), (.46, -.32), (.84, -.08), (1.02, .44), n=40), bez((1.02, .44), (.76, .24), (.42, .22), (.02, .30), n=30)])
    ic.solid(B, Pal("4E4868", "0C0918", "A098C0", "FFFFFF"), bevel=.07, outline=.022, flat=.46)
    ic.over(poly(bez((.34, -.06), (.46, -.10), (.56, -.02), (.44, .0), (.34, -.06), n=20)), np.array([.03, .02, .06]))
    ic.solid(bez((-.66, .24), (-.72, -.12), (-.52, -.42), (-.16, -.54), (.14, -.42), (.26, -.18), (.20, .10), (.06, .34), (-.28, .46), (-.56, .40), (-.66, .24), n=110), bl, bevel=.12, outline=.016, flat=.44)
    R_ = ic.rng                                                   # hackles: rows of pointed feathers
    for y0, n, L in ((.30, 5, .34), (.46, 6, .38), (.66, 7, .40)):
        for q in range(n):
            x = -.70 + .86 * q / (n - 1) + R_.uniform(-.03, .03)
            a = 96 + 24 * (1 - q / (n - 1))
            P = bez((x, y0), np.array([x, y0]) + vdir(a) * L * .6 + [.02, 0], np.array([x, y0]) + vdir(a) * L, n=16)
            m = ribbon([(P, np.interp(np.linspace(0, 1, len(P)), [0, .45, 1], [.12, .17, .0]))])
            ic.solid(m, bl, bevel=.03, outline=.012, flat=.42)
            ic.over(ribbon([(P, np.linspace(.014, .004, len(P)))]), bl.hi, .7)
    for y, a, L in ((-.30, 4, .30), (-.20, 8, .36), (-.08, 12, .30), (.06, 10, .34), (.18, 4, .28)):   # bristles over the beak
        P = bez((.14, y), np.array([.14, y]) + vdir(a) * L, n=10)
        ic.over(ribbon([(P, np.linspace(.075, .0, len(P)))]), bl.c).over(ribbon([(P, np.linspace(.02, .0, len(P)))]), bl.hi)
    e = [(-.14, -.08), (.0, -.20), (.18, -.12), (.04, -.01)]
    ic.over(poly(e), np.array([1, .75, .95])).glow(poly(e), EYE, .05, 3.0)
    ic.over(ribbon([([(-.22, -.16), (.24, -.22)], [.03, .07])]), bl.deep)
    cr = np.array([(-.46, .26), (-.60, -.34), (-.26, -.02), (0, -.56), (.26, -.02), (.60, -.34), (.46, .26)])
    ic.solid(xf(cr, (-.20, -.62), .62, -6), GOLD, bevel=.04, outline=.022, flat=.62, glow=GOLD.deep)
    for x, y in ((-.60, -.38), (0, -.60), (.60, -.38)):
        ic.ball(xf([(x, y)], (-.20, -.62), .62, -6)[0], .05, Pal("FF4FD0", "5A0A50", "FFB0EC"))
