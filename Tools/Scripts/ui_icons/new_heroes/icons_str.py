"""Icons of the STR heroes."""
from shapes import *

RED = Pal("E01E26", "3A0208", "FF6A5E", "FFE6DC")
BONE = Pal("B79F7E", "2C1512", "E2CDA6", "FFF6E0")


# ------------------------------------------------------------------ reaper
def reaper_q(ic):   # Crimson Sweep: wide arc + blood
    ic.pal = RED
    ic.swoosh((-.05, .02), .86, 150, 385, .42, strands=12, k=1.2)
    ic.swoosh((-.05, .02), .60, 190, 372, .16, strands=6, k=.5)
    ic.sprite("reaper_w_flat", (.10, .12), 1.12, 28, rim=1.1)
    for x, y, r in ((.62, .62, .07), (.80, .42, .045), (.42, .82, .05), (-.75, -.62, .04), (.25, .88, .03)):
        ic.ball((x, y), r, RED)
    ic.sparks(22, (0, 0), .75, 1.1)


def reaper_w(ic):   # Soul Hook: chained hook drags a soul
    ic.pal = RED
    soul = Pal("5FD6C4", "0A3A40", "B6FFF0")
    P = bez((.98, -.98), (.55, -.62), (.45, -.42), (.12, -.14))
    ic.glow(ribbon([(P, np.full(len(P), .12))]), RED.c, .07, 1.2)
    ic.flames([(-.50, .20, 215 + d, L, w) for d, L, w in ((0, .8, .36), (18, .65, .24), (-20, .7, .24))], soul, .6)
    ic.ball((-.44, .12), .30, soul)
    for s in (-.10, .10):
        ic.over(poly(circle((-.44 + s, .06), .050, sy=1.5)), np.array([0, .08, .1]))
    ic.over(poly(circle((-.44, .25), .055, sy=1.4)), np.array([0, .08, .1]))
    chain(ic, P, STEEL, n=9, lit=RED.c)
    out = bez((.16, -.22), (.36, .10), (.30, .54), (-.10, .84), (-.58, .74), (-.86, .40), (-.96, .02), n=90)
    inn = np.vstack([bez((-.96, .02), (-.70, .30), n=8), [(-.50, .26)], bez((-.60, .42), (-.34, .56), (-.08, .46), (.07, .22), (.06, .0), (-.06, -.16), n=80)])
    ic.glow(poly(np.vstack([out, inn])), RED.c, .1, 1.2)
    ic.solid(np.vstack([out, inn]), Pal("B51D25", "2A060A", "FF8C7C", "FFF0E8"), bevel=.06, flat=.45, outline=.025)
    ic.stroke([(inn, taper(len(inn), .03))], RED, .8)
    ic.solid(circle((.06, -.17), .13), STEEL, bevel=.04)
    ic.sparks(18, (-.2, .2), .6, 1.05)


def reaper_e(ic):   # Grave Step: dash past a tombstone
    ic.pal = RED
    T = np.vstack([[(.22, .80)], bez((.22, -.10), (.34, -.40), (.58, -.50), (.82, -.40), (.94, -.10), n=60), [(.94, .80)]])
    ic.ground((.1, .82), 1.0, .26, RED, heat=.7)
    ic.solid(T, Pal("4B5468", "10141F", "8A96AE"), bevel=.04, tex=.5, flat=.35, glow=RED.deep)
    ic.over(ribbon([([(.58, -.30), (.58, .18)], [.07, .07]), ([(.44, -.16), (.72, -.16)], [.07, .07])]), np.array([.05, .05, .09]))
    ghosts(ic, "reaper_dash", (-.12, .02), 1.25, 0, ((-.48, 0, .22), (-.32, 0, .38), (-.16, 0, .6)))
    speed(ic, (-.45, -.18, .1, .38, .62), -1.05, -.05, .05, RED, .04)
    ic.sprite("reaper_dash", (-.10, .02), 1.25, rim=1.2, gain=1.5)


def reaper_d(ic):   # Blood Pact: blood drop in a pact ring
    ic.pal = RED
    for d in range(0, 360, 60):
        ic.stroke([(np.array([vdir(d) * .80, vdir(d + 120) * .80]), [.022, .022])], RED, .4)
    ic.ring((0, 0), .86, .06, RED).ring((0, 0), .80, .02, RED, glow=.3)
    m = poly(mirror(bez((0, -.78), (-.16, -.38), (-.46, .02), (-.46, .36), (-.22, .62), (0, .66), n=70)))
    ic.dark(m, .08, .8).glow(m, RED.c, .12, 1.4)
    ic.solid(m, Pal("C4101C", "3A0208", "FF5A50", "FFD8CC"), bevel=.13, flat=.45, outline=.03)
    ic.over(poly(bez((-.28, .10), (-.32, .30), (-.18, .50), (-.22, .30), (-.12, .02), (-.28, .10))), RED.core, .9)
    ic.over(poly(circle((.14, -.12), .04, sy=1.6)), RED.core, .8)
    for s in (-1, 1):
        for i in range(2):
            chevron(ic, (s * .72, .16 - i * .26), -90, .13, .06, Pal("FF7A5C"))
    ic.sparks(14, (0, 0), .9, 1.15)


def reaper_r(ic):   # Harvest Moon: red moon, spinning scythe
    ic.pal = RED
    c, r = (.02, -.05), .62
    d = np.hypot(XX - c[0], YY - c[1]) / r
    n = noise(ic.rng, 5, 4)
    moon = Pal("E2463A", "5A0A10", "FFA27E", "FFF0D8")
    ic.add(np.exp(-(d * .62) ** 4), RED.c, .7)
    ic.over(smooth(1, .97, d), moon.ramp(.78 - .35 * smooth(.40, .62, n) - .35 * smooth(.3, 1, d) - .25 * (XX - YY * .6)))
    ic.swoosh((0, .05), .98, -20, 185, .30, squash=.55, tilt=-18, strands=10)
    ic.swoosh((0, .05), .98, 175, 350, .20, squash=.55, tilt=-18, strands=8, k=.6, head=.8)
    ic.sprite("reaper_w_flat", (-.02, .06), 1.18, 152, flip=True, rim=1.2, gain=1.5)
    ic.sparks(18, (0, 0), .8, 1.1)


def reaper_f(ic):   # Reaper's Verdict: skull under crossed scythes
    ic.pal = RED
    for x, w in ((-.62, .03), (.62, .03), (-.36, .05), (.36, .05), (0, .34)):
        ic.add(np.exp(-((XX - x) / w) ** 2) * smooth(1.1, -.8, YY), RED.c, .5)
    ic.sprite("reaper_w_flat", (.16, -.06), 1.22, 58, rim=1.3, gain=1.5)
    ic.sprite("reaper_w_flat", (-.16, -.06), 1.22, 122, flip=True, rim=1.3, gain=1.5)
    ic.dark(poly(circle((0, .2), .5)), .1, .85)
    skull(ic, (0, .18), .62, BONE, RED.c * 1.1)
    ic.firebase(1.04, -.9, .9, 11, .42, Pal("D3121E", "3A0208", "FF5A4A", "FFD2C0"), .2)


# ------------------------------------------------------------------ vanguard
CORE = Pal("FF5A1F", "6E1200", "FFB066", "FFF4DC")


def vanguard_q(ic):   # Rocket Jab
    ic.pal = Pal("9FC4F0")
    for i in range(9):
        y = ic.rng.uniform(-.9, .9)
        ic.slash((-1.1, y + .28), (.2 + ic.rng.random() * .7, y - .18), 0, .05)
    ic.rays((-.42, .12), 22, .2, .95, .10, CORE, jit=.8)
    ic.flames([(-.28, .10 + dy, a, L, w) for dy, a, L, w in ((0, 258, 1.0, .5), (-.18, 268, .8, .3), (.2, 250, .85, .3), (.06, 262, .95, .3))], FIRE, 1.1, .08)
    ic.sprite("vanguard_w_tq", (.10, -.04), 1.06, 14, pal=Pal("BFE0FF"), gain=1.25, gamma=1.1)
    for r, x in ((.30, .84), (.42, .70)):
        ic.ring((x, -.16), r, .035, Pal("CFE6FF"), squash=2.6, tilt=-12, gap=(100, 260), glow=.6)
    ic.sparks(20, (.1, 0), .6, 1.1, pal=FIRE)


def vanguard_w(ic):   # Reactor Vent: round core venting steam jets
    ic.pal = CORE
    steam = Pal("B9C7DA", "46566E", "F2F7FF")
    for i in range(8):
        v = vdir(i * 45 + 22.5)
        for j in range(5):
            q, rr = v * (.46 + j * .15), .07 + j * .035
            d = np.hypot(XX - q[0], YY - q[1]) + (noise(ic.rng, 9, 3) - .5) * rr * 1.1
            ic.over(smooth(rr, rr * .7, d) * (1 - j * .13), steam.ramp(.85 - j * .10 - .3 * (YY - q[1]) / rr))
        ic.stroke([(np.array([v * .3, v * .85]), [.07, .0])], CORE, .7)
    for i in range(8):
        P = np.array([(.30, -.12), (.52, -.17), (.60, -.08), (.60, .08), (.52, .17), (.30, .12)])
        ic.solid(rot(P, i * 45), Pal("C9D4E2", "39465A", "FFFFFF"), bevel=.03, outline=.016, flat=.5)
    ic.ring((0, 0), .40, .09, Pal("8C9BB2", "2A3346"), glow=0, core=False)
    ic.ball((0, 0), .33, CORE)
    ic.ring((0, 0), .24, .03, Pal("FFD9A8"))
    ic.over(poly(star((0, 0), .17, 3, .45, 90)), np.ones(3))


def vanguard_e(ic):   # Titan Grip: fist to the camera, everything is dragged in
    ic.pal = Pal("8FC2FF")
    for i in range(16):
        v, n = vdir(i * 22.5 + 8), vdir(i * 22.5 + 98)
        ic.stroke([(np.array([v * 1.35, v * .74]), [.015, .07])], glow=.5)
        if i % 2 == 0:
            ic.stroke([([v * 1.0 + n * .13, v * .80, v * 1.0 - n * .13], [.05, .06, .05])], Pal("FF8A3C"), .8)
    ic.ring((0, 0), .72, .05, broken=.35)
    ic.sprite("vanguard_w_end", (-.04, .02), 1.42, 4, pal=Pal("BFE0FF"), gain=1.25, gamma=1.1)
    for a, b in (((-.70, -.45), (.05, -.62)), ((.15, .62), (.78, .30)), ((-.72, .35), (-.15, .66))):
        ic.bolt(a, b, .045, Pal("FFD54A", "8A5200", "FFF0A0"), .22)


def vanguard_d(ic):   # Armor Overload: plated shield with a reactor
    ic.pal = Pal("A9CFFF")
    ic.rays((0, 0), 20, .5, 1.15, .05, Pal("7FB2F2"), a=.7)
    ic.solid(shield_shape((0, .0), .86), Pal("8795AC", "222B3C", "D5DFEC"), bevel=.05, outline=.03, flat=.4, glow=ic.pal.c)
    plates = [[(-.06, -.74), (-.66, -.60), (-.70, -.12), (-.34, -.06), (-.06, -.32)], [(-.70, -.02), (-.36, .04), (-.06, .30), (-.06, .76), (-.40, .50), (-.60, .22)]]
    for q in plates:
        for s in (1, -1):
            ic.solid(np.array(q) * [s, 1], Pal("DCE5F0", "566479", "FFFFFF"), bevel=.04, outline=.012, flat=.62)
    for s in (1, -1):
        ic.over(poly(np.array([(-.60, -.52), (-.36, -.58), (-.36, -.48), (-.60, -.42)]) * [s, 1]), CORE.c)
        ic.over(poly(np.array([(-.54, .22), (-.46, .40), (-.38, .36), (-.44, .16)]) * [s, 1]), CORE.c)
    ic.ring((0, 0), .30, .08, Pal("5A677D", "1A2130"), glow=0, core=False)
    ic.ball((0, 0), .25, CORE)
    ic.over(poly(star((0, 0), .16, 4, .3)), np.ones(3))
    ic.ring((0, 0), .95, .05, Pal("CFE6FF"), broken=.55)


def vanguard_r(ic):   # Meteor Knuckle: fist slams down as a meteor
    ic.pal = CORE
    ic.ground((0, .66), 1.0, .36, CORE)
    ic.flames([(x, .12, a, L, w) for x, a, L, w in ((0, 8, 1.3, .7), (-.3, -4, 1.1, .4), (.32, 16, 1.15, .4), (.15, 10, 1.25, .4), (-.15, 2, 1.2, .4))], FIRE, 1.2, .07)
    ic.rays((0, .62), 18, .1, 1.0, .07, CORE, a0=185, a1=355)
    ic.ring((0, .68), .88, .07, CORE, squash=.28)
    ic.rocks(16, (0, .6), .45, 1.05, .07, lit=CORE.c, a0=190, a1=350)
    ic.sprite("vanguard_w_flat", (.02, .04), 1.02, -92, pal=CORE, gain=1.25, gamma=1.1)
    spot(ic, (0, .70), .5, CORE.hi, .9, .2)


def vanguard_f(ic):   # Core Meltdown: the hero's core explodes
    ic.pal = CORE
    spot(ic, (0, -.05), .75, CORE.c, .9)
    ic.rays((0, -.05), 30, .3, 1.35, .10, Pal("FF8A2E", "A02800", "FFD08A"), jit=.6)
    ic.ball((0, -.05), .62, CORE)
    ic.ring((0, -.05), .80, .05, Pal("FFE2B8"), broken=.3)
    ic.sprite("vanguard_power", (0, .30), 1.36, rim=.5, mode="shade", tint=np.array([.10, .05, .06]))
    ic.ball((0, -.04), .17, Pal("FFC060", "FF6A10", "FFF0C0", "FFFFFF"))
    ic.rays((0, -.04), 8, .05, .55, .03, Pal("FFE9C0", "FF9A30", "FFFFFF"), jit=0)


# ------------------------------------------------------------------ havoc
OLIVE = Pal("84A332", "1E280A", "C6E06A", "FBFFE0")
OLM = Pal("5E7030", "161C0C", "A3B85E", "E9F5B0")


def muzzle(ic, at, deg, k, pal=FIRE):
    sh = [rot([(0, -w), (L, 0), (0, w)], a) for a, L, w in
          ((0, 1.0, .20), (28, .72, .14), (-28, .72, .14), (62, .5, .12), (-62, .5, .12), (110, .3, .1), (-110, .3, .1))]
    P = lambda s: poly(*[xf(q * s, at, k, deg) for q in sh])
    ic.glow(P(1), pal.c, .12, 1.3).over(P(1), pal.c).over(P(.74), pal.hi).over(P(.45), pal.core)


def havoc_q(ic):   # Cannon Shot
    ic.pal = OLIVE
    for y in (-.9, -.55, .7, .95):
        ic.slash((-1.0, y + .25), (.9, y - .30), 0, .05)
    muzzle(ic, (.28, -.10), -24, .9)
    ic.sprite("havoc_w_tq", (-.20, .14), 1.22, 24, gain=1.7, pal=OLIVE)
    ic.solid(circle((.78, -.45), .16), Pal("4A5162", "0E121C", "B8C2D6"), bevel=.07, outline=.02, glow=FIRE.c)
    ic.ring((.62, -.36), .34, .04, FIRE, squash=2.2, tilt=-24, gap=(80, 280), glow=.6)
    ic.sparks(22, (.45, -.28), .4, .95, pal=FIRE)


def canister(ic, at, k, deg, pal=OLM):
    T = lambda P: xf(P, at, k, deg)
    ic.solid(T([(-.75, -.30), (.45, -.30), (.75, -.14), (.75, .14), (.45, .30), (-.75, .30)]), pal, bevel=.13 * k, lx=0, ly=-1, outline=.02, flat=.55, glow=FIRE.deep)
    for x in (-.45, .2):
        ic.over(poly(T([(x, -.30), (x + .14, -.30), (x + .14, .30), (x, .30)])), FIRE.c)
    for s in (1, -1):
        ic.solid(T([(-.62, .2 * s), (-1.15, .55 * s), (-1.05, .1 * s), (-.72, .06 * s)]), Pal("4A5162", "0E121C", "8E9AB0"), bevel=.02, outline=.012)


def havoc_w(ic):   # Napalm Barrage: canister over a wall of fire
    ic.pal = FIRE
    ic.ground((0, .82), 1.15, .26, FIRE)
    ic.firebase(.92, -1.0, 1.0, 13, 1.05, FIRE, .34, 4)
    ic.slash((-.95, -1.05), (-.28, -.50), 0, .12, FIRE)
    ic.slash((.05, -1.05), (.50, -.62), 0, .09, FIRE)
    canister(ic, (-.22, -.42), .46, 40)
    canister(ic, (.56, -.56), .30, 42)
    ic.sparks(20, (0, .3), .4, 1.0, pal=FIRE, a0=200, a1=340)


def havoc_e(ic):   # Recoil Blast: thrown back by her own shot
    ic.pal = OLIVE
    ic.rays((.66, .05), 24, .1, .8, .09, FIRE)
    ic.ball((.70, .04), .22, FIRE)
    for r in (.5, .72):
        ic.ring((.62, .14), r, .05, OLIVE, broken=.4)
    ghosts(ic, "havoc_back", (-.14, -.02), 1.02, 8, ((-.34, -.14, .28), (-.17, -.07, .5)))
    ic.sprite("havoc_back", (-.14, -.02), 1.02, 8, gain=1.8, rim=1.2)
    for y in (-.62, -.1, .5):
        chevron(ic, (-.94, y), 180, .16, .06, OLIVE)


def havoc_d(ic):   # Bunker Down: armoured bunker under a dome
    ic.pal = OLIVE
    d = np.hypot(XX, (YY - .55) / 1.12)
    dome = smooth(1.0, .98, d / .95) * (YY < .62)
    ic.over(dome, OLIVE.ramp(.15 + .5 * smooth(.55, 1.0, d / .95) ** 2), .55)
    ic.add(hexgrid(.17) * dome * smooth(.2, .95, d), OLIVE.hi, .55)
    ic.ring((0, .55), .95, .06, OLIVE, squash=1.12, gap=(5, 175))
    ic.ground((0, .72), 1.0, .24, OLIVE, heat=.6)
    conc = Pal("6E7A58", "1B2114", "AEBB8C", "E8F2C8")
    ic.solid([(-.74, .66), (-.56, .02), (.56, .02), (.74, .66)], conc, bevel=.06, flat=.42, tex=.4, outline=.03)
    ic.solid([(-.66, .06), (-.46, -.20), (.46, -.20), (.66, .06)], conc, bevel=.05, flat=.72, tex=.4, outline=.025)
    ic.over(poly([(-.46, .16), (.46, .16), (.42, .34), (-.42, .34)]), np.array([.02, .025, .02]))
    for x in (-.17, .17):
        spot(ic, (x, .25), .10, FIRE.c, 2.2, .5)
    for y, w in ((.60, .17), (.76, .19)):
        for x in (-.5, 0, .5):
            ic.solid(circle((x + (.12 if y > .7 else -.06), y), w, sy=.5), Pal("7A6A3E", "1E1808", "B09C62", "D8C88E"), bevel=.05, outline=.018, flat=.42)


def bomb(ic, at, k, deg=90):
    T = lambda P: xf(P, at, k, deg)
    for s in (1, -1, 0):
        ic.solid(T([(-.62, .10 * s), (-1.12, .48 * s if s else .06), (-1.22, .48 * s if s else -.06), (-.95, .04 * s)]), Pal("6B7690", "151B28", "AEB9CE"), bevel=.02, outline=.012)
    q = bez((-.95, -.06), (-.5, -.30), (.1, -.40), (.62, -.28), (1.0, 0), (.62, .28), (.1, .40), (-.5, .30), (-.95, .06), n=80)
    ic.solid(T(q), OLM, bevel=.16 * k, lx=-.8, ly=-.4, outline=.022, flat=.55, glow=FIRE.deep)
    ic.over(poly(T([(.30, -.38), (.46, -.35), (.46, .35), (.30, .38)])), FIRE.c)


def havoc_r(ic):   # Carpet Bombing: a row of bombs
    ic.pal = OLIVE
    ic.ground((0, .84), 1.15, .22, FIRE)
    for x, k in ((-.72, .8), (-.02, 1.0), (.70, .8)):
        ic.rays((x, .74), 14, .1, .62 * k, .07, FIRE, a0=185, a1=355)
        ic.flames([(x + d, .84, a, .5 * k, .2) for d, a in ((-.12, -18), (0, 0), (.12, 18))], FIRE, .8)
    for x, y, k in ((-.62, -.42, .36), (.0, -.08, .46), (.62, -.48, .36)):
        for dx in (-.08, .08):
            ic.slash((x + dx, y - 1.1), (x + dx, y - k * .8), 0, .035, OLIVE)
        bomb(ic, (x, y), k)


def havoc_f(ic):   # Doomsday Round: nuclear mushroom
    ic.pal = FIRE
    spot(ic, (0, -.2), .8, FIRE.c, .55)
    ic.ground((0, .86), 1.15, .2, FIRE)
    nuke = Pal("E8641A", "3A0E08", "FFC25A", "FFF6D0")
    cloud(ic, (0, .74), 1.0, .16, nuke, n=16)
    ic.over(poly([(-.16, .8), (-.13, .1), (-.24, -.15), (.24, -.15), (.13, .1), (.16, .8)]), nuke.ramp(.75 - np.abs(XX) * 3.2 + .3 * (noise(ic.rng, 8, sx=2) - .5)))
    ic.ring((0, .30), .40, .07, nuke, squash=.30)
    for x, y, q in ((-.52, -.22, .24), (.52, -.22, .24), (-.30, -.46, .30), (.30, -.46, .30), (0, -.56, .34), (-.28, -.18, .24), (.28, -.18, .24), (0, -.20, .28)):
        puff(ic, x, y, q, nuke, lo=.42, hi=.40)
    skull(ic, (0, -.34), .34, Pal("FFB648", "8A2A08", "FFE9A0"), np.array([1, .35, .05]))
    ic.ring((0, -.10), .86, .05, Pal("B6D84A"), squash=.24)
    ic.sparks(20, (0, -.2), .75, 1.1, pal=FIRE)


# ------------------------------------------------------------------ azure
BLUE = Pal("2F74FF", "061A5A", "8FC0FF", "F2F8FF")


def azure_q(ic):   # Azure Cleave: fan shaped cut
    ic.pal = BLUE
    for r, w, k in ((1.36, .34, 1.1), (1.02, .24, .8), (.72, .18, .6)):
        ic.swoosh((-.62, .62), r, 262, 375, w, BLUE, strands=10, k=k)
    ic.sprite("azure_w_flat", (-.12, .16), 1.45, 43, rim=1.2, gain=1.35)
    ic.sparks(20, (-.6, .6), 1.1, 1.75, a0=-90, a1=0, pal=BLUE)


def azure_w(ic):   # Shield of Dawn: shield before the rising sun
    ic.pal = BLUE
    sun = Pal("FFB52E", "8A3C00", "FFE08A", "FFFBE6")
    spot(ic, (0, -.25), .7, sun.c, .55)
    ic.rays((0, -.2), 24, .5, 1.3, .06, sun, jit=.15)
    ic.ring((0, -.2), .74, .05, sun)
    ic.solid(shield_shape((0, .06), .80), GOLD, bevel=.05, outline=.03, flat=.55, glow=sun.c)
    ic.solid(shield_shape((0, .06), .66), Pal("2A66E8", "0A1F66", "7FB4FF"), bevel=.10, outline=.015, flat=.45)
    ic.over(poly([(0, -.50), (-.07, -.38), (-.07, .72), (0, .76), (.07, .72), (.07, -.38)]), GOLD.hi).over(poly([(-.54, -.16), (.54, -.16), (.52, -.02), (-.52, -.02)]), GOLD.hi)
    faceted_star(ic, (0, -.09), .36, 8, .5, pal=sun)


def azure_e(ic):   # King's Charge
    ic.pal = BLUE
    speed(ic, np.linspace(-.8, .85, 12), -1.1, -.1, .045, BLUE)
    for k in (1.0, .74):
        P = bez((-.15, -.78 * k), (.50, -.52 * k), (.95, -.02), (.50, .48 * k), (-.15, .74 * k), n=70)
        ic.stroke([(P, taper(len(P), .13 * k))], BLUE, 1.0)
    ic.sprite("azure_dash", (-.04, .10), 1.14, 0, rim=1.2, gain=1.35)
    ic.rays((.94, -.10), 12, .05, .42, .04, GOLD)


def azure_d(ic):   # Taunting Banner
    ic.pal = BLUE
    ic.ground((0, .74), 1.0, .28, BLUE, heat=.8)
    ic.ring((0, .72), .88, .06, GOLD, squash=.30)
    for s in (-1, 1):
        for x in (.62, .88):
            chevron(ic, (s * (x - .12), .72), 0 if s < 0 else 180, .13, .06, GOLD)
    ic.solid([(-.50, -.86), (-.42, -.86), (-.42, .74), (-.50, .74)], GOLD, bevel=.02, flat=.55)
    ic.solid(star((-.46, -.88), .13, 4, .45), GOLD, bevel=.03, flat=.7)
    top = bez((-.42, -.74), (-.05, -.82), (.30, -.66), (.74, -.74), n=40)
    bot = bez((.58, .02), (.28, .10), (-.05, -.04), (-.42, .06), n=40)
    m = poly(np.vstack([top, [(.60, -.34)], bot]))
    ic.glow(m, BLUE.c, .1, 1.0)
    ic.over(smooth(.02, .5, blur(m, .014)), np.array([.01, .02, .05]))
    ic.over(m, Pal("2563EB", "0A1C66", "6FA6FF").ramp(.47 + .25 * np.sin(XX * 7 + 1.2)))
    ic.over(ribbon([(top + [0, .05], np.full(len(top), .05)), (bot - [0, .05], np.full(len(bot), .05))]) * m, GOLD.hi)
    cr = np.array([(-.26, .30), (-.34, -.18), (-.14, .04), (0, -.32), (.14, .04), (.34, -.18), (.26, .30)])
    ic.solid(xf(cr, (.08, -.34), .85), GOLD, bevel=.03, outline=.015, flat=.7)
    ic.sparks(10, (0, .4), .5, 1.0, pal=BLUE, a0=180, a1=360)


def azure_r(ic):   # Judgement Blade: giant sword from the sky
    ic.pal = BLUE
    ic.add(np.exp(-(XX / .34) ** 2) * smooth(1.0, -.4, YY - .2), BLUE.c, .9)
    for x in (-.40, -.26, .28, .42):
        ic.slash((x, -1.1), (x, .45), 0, .035, BLUE)
    ic.ground((0, .70), 1.0, .32, BLUE)
    ic.ring((0, .68), .84, .06, BLUE, squash=.30).ring((0, .68), .52, .05, BLUE, squash=.30)
    ic.rays((0, .64), 16, .1, .75, .06, BLUE, a0=185, a1=355)
    ic.rocks(12, (0, .6), .5, 1.0, .06, lit=BLUE.c, a0=195, a1=345)
    ic.sprite("azure_w_flat", (0, -.14), 1.48, -90, rim=1.5, gain=1.4)
    spot(ic, (0, .68), .30, BLUE.core, 1.0, .3)


def azure_f(ic):   # Azure Sanctum: pillared holy circle with a crown
    ic.pal = BLUE
    spot(ic, (0, -.1), .6, BLUE.c, .55, 1.3)
    c = (0, .56)
    ic.ring(c, .90, .07, BLUE, squash=.34).ring(c, .66, .03, BLUE, squash=.34)
    pil = Pal("5B93FF", "12307E", "C9E0FF")
    for a in sorted((i * 60 + 30 for i in range(6)), key=lambda a: math.sin(math.radians(a))):
        x, y = np.array(c) + vdir(a, .27 / .80) * .80
        k = .80 + .22 * math.sin(math.radians(a))
        ic.add(np.exp(-((XX - x) / (.07 * k)) ** 2) * smooth(.1, -.2, YY - y) * smooth(-1.0, -.3, YY), BLUE.c, .7)
        ic.solid([(x - .07 * k, y), (x - .06 * k, y - .78 * k), (x + .06 * k, y - .78 * k), (x + .07 * k, y)], pil, bevel=.03, lx=-1, ly=0, outline=.014, flat=.5)
        for yy in (y, y - .80 * k):
            ic.solid([(x - .11 * k, yy + .04), (x - .11 * k, yy - .04), (x + .11 * k, yy - .04), (x + .11 * k, yy + .04)], GOLD, bevel=.02, outline=.012, flat=.6)
    ic.add(np.exp(-((XX / .20) ** 2)) * smooth(.75, .2, YY), BLUE.hi, .5)
    cr = np.array([(-.60, .42), (-.78, -.36), (-.34, .02), (0, -.60), (.34, .02), (.78, -.36), (.60, .42)])
    ic.solid(xf(cr, (0, -.26), .62), GOLD, bevel=.05, outline=.025, flat=.62, glow=GOLD.c)
    ic.over(poly(xf([(-.60, .42), (-.63, .22), (.63, .22), (.60, .42)], (0, -.26), .62)), GOLD.deep * 1.4)
    for x, y in ((-.78, -.40), (0, -.64), (.78, -.40), (-.3, .32), (0, .32), (.3, .32)):
        ic.ball((x * .62, y * .62 - .26), .055, BLUE)


# ------------------------------------------------------------------ shogun
SRED = Pal("F02A1E", "4A0404", "FF8A4A", "FFF0D0")
DRAGON = Pal("D8201C", "4A0606", "FF8438", "FFE7A8")


def petals(ic, n, pal, r0=.5, r1=1.0, k=.10):
    L = bez((0, 0), (-.4, -.4), (-.25, -.95), (0, -.8), (.25, -.95), (.4, -.4), (0, 0), n=40)
    for _ in range(n):
        ic.solid(xf(L, vdir(ic.rng.uniform(0, 360)) * ic.rng.uniform(r0, r1), k * ic.rng.uniform(.6, 1.2), ic.rng.uniform(0, 360)), pal, bevel=.02, outline=.008, flat=.6)


def shogun_q(ic):   # Iaido Draw: one razor line through the red disc
    ic.pal = SRED
    d = np.hypot(XX, YY)
    ic.over(smooth(.66, .645, d), SRED.ramp(.30 - .18 * YY), .95)
    ic.add(np.exp(-(d / .8) ** 4), SRED.c, .25)
    ic.over(smooth(.055, .045, np.abs(YY + .36 * XX)) * (d < .68), np.array([.01, .015, .03]))
    ic.sprite("shogun_w_top", (-.02, .28), 1.45, 20, flip=True, rim=.9, gain=1.5)
    ic.slash((-1.15, .414), (1.15, -.414), 0, .085, Pal("FF5A3A", "7A0808", "FFD0A8"), .75, 1.4)
    ic.rays((.62, -.22), 14, .04, .50, .03, Pal("FFD9A0"))
    ic.sparks(16, (.5, -.2), .2, .8, pal=SRED)


def shogun_w(ic):   # Rising Dragon: serpentine dragon climbs up
    ic.pal = SRED
    ic.firebase(1.02, -.8, .8, 9, .55, FIRE, .26)
    P = bez((-.10, 1.05), (.62, .72), (.50, .32), (-.40, .30), (-.62, -.08), (-.10, -.34), (.02, -.50), n=150)
    W = np.interp(np.linspace(0, 1, len(P)), [0, .3, .85, 1], [.12, .25, .25, .22])
    T = np.gradient(P, axis=0)
    T /= np.linalg.norm(T, axis=1)[:, None]
    N = np.stack([-T[:, 1], T[:, 0]], 1)
    sp = [[P[i] + N[i] * W[i] * .42, P[i + 4] + N[i + 4] * W[i] * .95 - T[i] * .06, P[i + 8] + N[i + 8] * W[i] * .42] for i in range(4, len(P) - 9, 8)]
    ic.solid(poly(*sp), GOLD, bevel=.02, outline=.012, flat=.6)
    ic.solid(ribbon([(P, W)]), DRAGON, bevel=.07, outline=.025, flat=.45, glow=SRED.c)
    for i in range(6, len(P) - 4, 5):
        q = [P[i] + N[i] * W[i] * .40, P[i] + T[i] * .05 + N[i] * W[i] * .02, P[i] - N[i] * W[i] * .40]
        ic.over(ribbon([(q, [.008, .016, .008])]), DRAGON.deep)
    ic.over(ribbon([(P - N * (W * .30)[:, None], W * .22)]), GOLD.hi, .85)
    dragon_head(ic, (.20, -.52), .50, DRAGON, -28)


def shogun_e(ic):   # Crescent Wave: flying crescent
    ic.pal = SRED
    for y, x1 in ((-.62, .0), (-.34, .15), (-.05, .22), (.24, .15), (.52, .0)):
        ic.slash((-1.1, y * .7 + .30), (x1, y - .05), 0, .07, SRED)
    o = bez((-.42, -.92), (.40, -.70), (.86, .0), (.40, .72), (-.42, .92), n=90)
    i = bez((-.42, .92), (.12, .50), (.30, .0), (.12, -.50), (-.42, -.92), n=90)
    m = poly(np.vstack([o, i]))
    ic.glow(m, SRED.c, .14, 1.3).over(smooth(.03, .5, blur(m, .012)), SRED.deep)
    e = np.hypot(XX + .30, YY)
    ic.over(m * smooth(.50, .85, e), SRED.ramp(.25 + smooth(.62, 1.10, e + .05 * np.sin(np.arctan2(YY, XX + .3) * 9)) * .85 + .25 * (noise(ic.rng, 4, sx=1, sy=4) - .5)))
    ic.stroke([(o, taper(len(o), .05))], SRED, .6)
    q = bez((-.62, -.55), (.02, -.34), (.14, 0), (.02, .34), (-.62, .55))
    ic.stroke([(q, taper(len(q), .06))], SRED, .7)
    ic.sparks(18, (.2, 0), .6, 1.1, pal=SRED)


def kabuto(ic, at, k):
    """Samurai helmet with a war mask, shouting."""
    T = lambda P: xf(P, at, k)
    lac = Pal("B51A1C", "2C0406", "F2604A", "FFD2B0")
    ic.glow(poly(T(circle((0, 0), .9))), SRED.c, .16, 1.0)
    for s in (-1, 1):
        ic.solid(T(np.array([(.30, -.34), (.95, -.10), (1.12, .52), (.62, .44), (.50, .02)]) * [s, 1]), lac, bevel=.05, outline=.02, flat=.40)
        for y in (.08, .28):
            ic.over(ribbon([(T(np.array([(.58, y - .02), (1.04, y + .06)]) * [s, 1]), [.03 * k, .03 * k])]), GOLD.c)
        h = np.vstack([bez((.16, -.52), (.52, -.72), (.80, -1.05), (.78, -1.45), n=40), bez((.78, -1.45), (1.02, -1.0), (.80, -.52), (.30, -.30), n=40)])
        ic.solid(T(h * [s, 1]), GOLD, bevel=.04, outline=.02, flat=.62)
    ic.solid(T(mirror(bez((0, -.92), (-.42, -.84), (-.68, -.48), (-.70, -.12), n=40))), lac, bevel=.10, outline=.025, flat=.5)
    ic.solid(T(mirror([(0, -.02), (-.72, -.18), (-.74, -.34), (0, -.22)])), GOLD, bevel=.03, outline=.016, flat=.6)
    ic.ball(T([(0, -.46)])[0], .12 * k, FIRE)
    f = [(0, -.04), (-.58, -.12), (-.60, .22), (-.44, .66), (-.20, .98), (0, 1.02)]
    ic.solid(T(mirror(f)), Pal("3A3F50", "0A0C14", "7C869C"), bevel=.07, outline=.02, flat=.45)
    for s in (-1, 1):
        e = T(np.array([(.12, .16), (.48, -.0), (.44, .18), (.20, .24)]) * [s, 1])
        ic.over(poly(e), np.array([1, .85, .35])).glow(poly(e), SRED.hi, .05, 2.2)
        ic.over(ribbon([(T(np.array([(.10, .06), (.52, -.10)]) * [s, 1]), [.05 * k, .08 * k])]), lac.c)
    mo = poly(T(mirror([(0, .46), (-.30, .42), (-.34, .62), (-.22, .84), (0, .88)])))
    ic.over(mo, SRED.c * .6).add(mo, SRED.c, .4)
    for x, l in ((-.24, .16), (-.08, .10), (.08, .10), (.24, .16)):
        ic.over(poly(T([(x - .06, .43), (x + .06, .43), (x, .43 + l)])), BONE.hi).over(poly(T([(x - .05, .87), (x + .05, .87), (x, .87 - l * .8)])), BONE.hi)


def shogun_d(ic):   # War Cry
    ic.pal = SRED
    for r in (.68, .84, 1.0):
        ic.ring((0, .30), r, .06, SRED, broken=.35, a=1.2 - r * .5)
    ic.rays((0, .30), 22, .5, 1.35, .05, SRED, a=.85)
    kabuto(ic, (0, .02), .62)


def shogun_r(ic):   # Dragon Descent: dragon head dives down
    ic.pal = SRED
    ic.ground((.22, .80), 1.0, .24, FIRE)
    ic.flames([(-.10, -.20, a, L, w) for a, L, w in ((-38, 1.1, .4), (-50, .9, .3), (-26, 1.1, .34), (-60, .7, .24), (-14, .9, .28), (-40, 1.2, .3))], FIRE, 1.1, .1)
    ic.rays((.46, .74), 18, .1, .75, .06, FIRE, a0=185, a1=355)
    ic.rocks(12, (.4, .7), .35, .85, .06, lit=FIRE.c, a0=190, a1=350)
    dragon_head(ic, (.06, .06), .70, DRAGON, 50)


def shogun_f(ic):   # Thousand Cuts
    ic.pal = SRED
    r = ic.rng
    for i in range(13):
        v, o = rot([(1.15, 0)], i * 180 / 13 + r.uniform(-5, 5))[0], r.uniform(-.28, .28, 2)
        ic.slash(-v + o, v + o, r.uniform(-.05, .05), r.uniform(.035, .075), Pal("E01812", "4A0404", "FF5A3A", "FFC8A0") if i % 3 else Pal("FF6A4A", "A01010", "FFC0A0"), r.uniform(.35, .65), .35)
    ic.dark(poly(rot([(-.8, -.16), (.8, -.10), (.8, .10), (-.8, .16)], -52)), .05, .7)
    ic.sprite("shogun_w_top", (0, .0), 1.50, 52, flip=True, rim=1.3, gain=1.6)
    ic.rays((.28, -.36), 10, .03, .36, .03, Pal("FFC890", "B02010"))
    petals(ic, 20, Pal("FF5E6E", "7A0A1C", "FFC2C2"), .45, .98)
