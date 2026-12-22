"""Paint the Wave 1 effect-part item icons and the 5 Core items that had none, with the skill-icon paint kit (new_heroes/paint.py).
python item_icons_wave1.py <out dir> [id ...]   ->  <out dir>/T_Item_<id>.png (256 px). Import with import_item_icons_wave1.py."""
import math, os, sys, zlib
import numpy as np

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "new_heroes"))
from paint import *          # noqa: F401,F403  (Icon, Pal, poly, ribbon, blur, smooth, bez, XX, YY, palettes)
from shapes import circle, star, shield_shape, chevron, spot, mirror, hexgrid  # noqa: F401

CY = Pal("22D3EE", "04304A", "A6F4FF", "FFFFFF")
ICE = Pal("7DD3FC", "0B2A4A", "D6F3FF", "FFFFFF")
MAG = Pal("8A5CFF", "1E0A50", "CDB4FF", "FFFFFF")
RED = Pal("F43F5E", "4A0414", "FFA3B5", "FFFFFF")
BLOOD = Pal("DC2626", "3A0404", "FF8A8A", "FFE4E4")
GRN = Pal("34D399", "053A28", "A7F3D0", "F2FFF8")
BLU = Pal("3B82F6", "0A1A5A", "9CC8FF", "FFFFFF")
ORG = Pal("FB923C", "5A1E04", "FFD2A8", "FFF7EE")
DUST = Pal("A8A29E", "2A2522", "D6D3D1", "F5F5F4")
PCB = Pal("1F6F4A", "062418", "3FA878", "9FE8C4")
DARKSTEEL = Pal("5B6B82", "141B28", "A9B8CC", "E8EEF6")


def curve(*pts, w=.08, a=.0, b=.0, peak=.5, n=40):
    """(points, widths) for Icon.stroke: a smooth curve through pts, tapered."""
    P = bez(*pts, n=n)
    return P, taper(len(P), w, a, b, peak)


def rect(x0, y0, x1, y1):
    return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]


def rrect(x0, y0, x1, y1, r):
    """Rounded rectangle polygon."""
    pts = []
    for cx, cy, a0 in ((x1 - r, y0 + r, -90), (x1 - r, y1 - r, 0), (x0 + r, y1 - r, 90), (x0 + r, y0 + r, 180)):
        for t in np.radians(np.linspace(a0, a0 + 90, 8)):
            pts.append((cx + math.cos(t) * r, cy + math.sin(t) * r))
    return pts


def chip(ic, c, half, pal_die, pins=GOLD, glow=None):
    """CPU package: PCB square, gold pins on all sides, a die in the middle."""
    x, y = c
    for i in range(6):
        t = -half * .75 + i * half * 1.5 / 5
        for P in (rect(x + t - .025, y - half - .09, x + t + .025, y - half + .02), rect(x + t - .025, y + half - .02, x + t + .025, y + half + .09),
                  rect(x - half - .09, y + t - .025, x - half + .02, y + t + .025), rect(x + half - .02, y + t - .025, x + half + .09, y + t + .025)):
            ic.solid(P, pins, outline=.008, bevel=.01, flat=.6)
    ic.solid(rrect(x - half, y - half, x + half, y + half, .05), PCB, outline=.016, bevel=.03, glow=glow)
    ic.solid(rrect(x - half * .58, y - half * .58, x + half * .58, y + half * .58, .03), pal_die, outline=.012, bevel=.03, flat=.62)


def throttle_cross(ic, c=(.48, .48), r=.2):
    """Red 'no healing' badge: a cross inside a ring with a bar through it."""
    ic.dark(poly(circle(c, r * 1.15)), .03, .8)
    ic.ring(c, r, .05, RED)
    ic.solid(rect(c[0] - r * .16, c[1] - r * .6, c[0] + r * .16, c[1] + r * .6), Pal("F1F5F9", "64748B", "FFFFFF"), outline=.008, bevel=.01)
    ic.solid(rect(c[0] - r * .6, c[1] - r * .16, c[0] + r * .6, c[1] + r * .16), Pal("F1F5F9", "64748B", "FFFFFF"), outline=.008, bevel=.01)
    d = np.array([math.cos(math.radians(-45)), math.sin(math.radians(-45))]) * r * .95
    ic.stroke([(np.array([np.array(c) - d, np.array(c) + d]), [.055, .055])], RED, .8, core=False)


def fan(ic, c, r, blades, pal, hub=STEEL, frame=DARKSTEEL, sweep=28):
    ic.solid(rrect(c[0] - r * 1.12, c[1] - r * 1.12, c[0] + r * 1.12, c[1] + r * 1.12, .09), frame, outline=.018, bevel=.04, tex=.4)
    ic.dark(poly(circle(c, r * 1.02)), .02, .9)
    for i in range(blades):
        a = math.radians(i * 360 / blades)
        P = [np.array(c) + np.array([math.cos(a + math.radians(o)), math.sin(a + math.radians(o))]) * rr
             for o, rr in ((-12, r * .25), (0, r * .95), (sweep, r * .95), (sweep * .6, r * .3))]
        ic.solid(P, pal, outline=.01, bevel=.02, flat=.55)
    ic.solid(circle(c, r * .26), hub, outline=.012, bevel=.03)


# ------------------------------------------------------------------------------------------------ Wave 1

def core_dust_filter(ic):
    fan(ic, (-.08, -.04), .62, 7, DUST, hub=DUST)
    for k in range(12):                                        # dust clumps on the grille
        p = (ic.rng.uniform(-.65, .5), ic.rng.uniform(-.6, .5))
        ic.solid(circle(p, ic.rng.uniform(.04, .09)), Pal("78716C", "1C1917", "A8A29E"), outline=.006, bevel=.02, tex=.8, flat=.4)
    for i in range(5):                                         # grille bars
        y = -.62 + i * .29
        ic.solid(rect(-.74, y - .018, .58, y + .018), DARKSTEEL, outline=.006, bevel=.01)
    throttle_cross(ic, (.5, .5), .26)


def core_thermal_throttler(ic):
    ic.firebase(.02, -.55, .55, 9, .75, FIRE, w=.22)
    chip(ic, (0, .32), .42, ORG, glow=FIRE.c)
    ic.sparks(16, (0, -.2), .3, .95, pal=FIRE, a0=200, a1=340)
    throttle_cross(ic, (.56, .62), .2)


def tank_core_subambient_chiller(ic):
    ic.ring((0, 0), .86, .05, ICE, broken=.35)
    ic.ring((0, 0), .74, .03, ICE, a=.7)
    fan(ic, (0, 0), .5, 9, ICE, hub=Pal("E0F2FE", "38BDF8", "FFFFFF"), frame=Pal("1E3A5F", "071426", "5B88B8"))
    for a in range(0, 360, 60):                                # frost spikes
        d = np.array([math.cos(math.radians(a)), math.sin(math.radians(a))])
        ic.crystal(d * .62, d * .95, .07, ICE, glow=.7)


def core_chassis_toolkit(ic):
    ic.solid(rrect(-.7, -.3, .7, .75, .06), DARKSTEEL, outline=.016, bevel=.04, tex=.6)       # armor plate
    for x, y in ((-.55, -.15), (.55, -.15), (-.55, .6), (.55, .6)):
        ic.solid(circle((x, y), .045), STEEL, outline=.006, bevel=.01)
    ic.stroke([curve((-.1, -.3), (.05, .05), (-.08, .3), (.12, .72), w=.05, a=.2, b=.2, n=20)], GOLD, .9)      # crack
    T = lambda P, deg: rot(np.asarray(P), deg)
    ic.solid(T(np.vstack([rect(-.07, -.15, .07, .85)]), -38), STEEL, outline=.014, bevel=.03, tex=.3)                # wrench handle
    ic.solid(T(np.vstack([[(-.22, -.62), (-.1, -.85), (-.06, -.5), (.06, -.5), (.1, -.85), (.22, -.62), (.2, -.32), (-.2, -.32)]]), -38), STEEL,
             outline=.014, bevel=.03)
    ic.solid(T(rect(-.05, -.25, .05, .55), 38), Pal("D4D4D8", "3F3F46", "FFFFFF"), outline=.012, bevel=.02)        # screwdriver
    ic.solid(T(rrect(-.1, .45, .1, .95, .05), 38), Pal("EAB308", "5A3E04", "FDE68A"), outline=.014, bevel=.03)


def core_root_access_key(ic):
    ic.ring((-.32, -.32), .3, .1, MAG)
    ic.ring((-.32, -.32), .14, .04, MAG, a=.8)
    ic.stroke([(np.array([(-.1, -.1), (.68, .68)]), [.12, .12])], MAG, 1.0)
    for t, L in ((.38, .2), (.52, .14), (.64, .22)):
        p = np.array([t, t]) + .02
        ic.stroke([(np.array([p, p + np.array([.13, -.13]) * L / .2]), [.07, .07])], MAG, .8)
    ic.sparks(14, (-.32, -.32), .35, .8, pal=MAG)
    ic.over(hexgrid(.12, .06) * smooth(.95, .55, np.hypot(XX - .3, YY + .4)), MAG.c, .25)


def tank_core_voltage_regulator(ic):
    sh = shield_shape((0, .02), .86)
    ic.solid(sh, Pal("1E3A8A", "07102E", "3B82F6"), outline=.02, bevel=.05, tex=.3, glow=BLU.c)
    ic.bolt((.1, -.62), (-.08, .58), .09, Pal("FDE047", "6B4E04", "FEF9C3"), .12, 1)
    for i, y in enumerate((.12, .3, .48)):
        chevron(ic, (.44, y), -90, .1, .05, CY, .7)


def core_thermal_failsafe(ic):
    sh = shield_shape((0, .02), .82)
    ic.solid(sh, DARKSTEEL, outline=.02, bevel=.05, tex=.4, glow=ORG.c)
    ic.ring((0, .02), .62, .04, ORG, a=.8, gap=(250, 290))
    ic.solid(rrect(-.1, -.55, .1, .3, .1), Pal("F1F5F9", "64748B", "FFFFFF"), outline=.014, bevel=.02)               # thermometer
    ic.solid(circle((0, .36), .17), Pal("F1F5F9", "64748B", "FFFFFF"), outline=.014, bevel=.02)
    ic.ball((0, .36), .12, FIRE)
    ic.stroke([(np.array([(0, .25), (0, -.2)]), [.07, .07])], FIRE, .8)


def core_sleep_mode(ic):
    m = np.clip(poly(circle((0, -.02), .68)) - poly(circle((.3, -.22), .58)), 0, 1)
    ic.solid(m, ICE, outline=.018, bevel=.05, glow=ICE.c)
    ic.ring((.26, .26), .24, .06, Pal("E0F2FE", "38BDF8", "FFFFFF"), gap=(240, 300))              # power symbol
    ic.stroke([(np.array([(.26, -.02), (.26, .22)]), [.06, .06])], Pal("E0F2FE", "38BDF8", "FFFFFF"), .9)
    for p, k in (((-.52, -.6), .09), ((.6, -.55), .07), ((.7, .7), .06)):
        ic.solid(star(p, k, 4, .35), ICE, outline=.0, bevel=.01, glow=ICE.c)


def core_macro_pad(ic):
    ic.solid(rrect(-.78, -.62, .78, .7, .1), DARKSTEEL, outline=.018, bevel=.04, tex=.4)
    for r in range(3):
        for c in range(3):
            x, y = -.5 + c * .5, -.36 + r * .48
            lit = (r, c) == (1, 1)
            ic.solid(rrect(x - .19, y - .18, x + .19, y + .18, .05), MAG if lit else Pal("334155", "0F172A", "64748B"), outline=.012, bevel=.03,
                     glow=MAG.c if lit else None)
    ic.bolt((0, -.05), (.0, -.85), .05, MAG, .2, 1)
    chevron(ic, (.62, -.72), -45, .12, .05, MAG)


def core_blue_screen(ic):
    ic.solid(rrect(-.86, -.68, .86, .5, .06), DARKSTEEL, outline=.02, bevel=.04)
    ic.over(poly(rect(-.76, -.58, .76, .4)), BLU.ramp(.45 + .15 * np.sin(YY * 60)), 1.0)
    ic.glow(poly(rect(-.76, -.58, .76, .4)), BLU.c, .08, .5)
    for i, w in enumerate((.9, .6, 1.1, .5)):                               # error text lines
        y = -.05 + i * .1
        ic.over(poly(rect(-.6, y, -.6 + w, y + .035)), np.array([.85, .9, 1.0]), .85)
    ic.stroke([(np.array([(-.5, -.42), (-.2, -.18)]), [.06, .06]), (np.array([(-.5, -.18), (-.2, -.42)]), [.06, .06])], Pal("F1F5F9", "64748B", "FFFFFF"), .6)
    ic.solid(rect(-.12, .5, .12, .7), DARKSTEEL, outline=.012, bevel=.02)
    ic.solid(rrect(-.42, .68, .42, .8, .04), DARKSTEEL, outline=.012, bevel=.02)
    ic.slash((.2, -.9), (.75, .9), .1, .09, RED, glow=1.2)


def sup_core_hotswap_battery(ic):
    ic.solid(rrect(-.4, -.62, .4, .78, .08), DARKSTEEL, outline=.02, bevel=.05, tex=.3, glow=GRN.c)
    ic.solid(rrect(-.16, -.78, .16, -.6, .03), STEEL, outline=.012, bevel=.02)
    for i in range(4):
        y = .52 - i * .3
        ic.solid(rrect(-.3, y - .11, .3, y + .11, .03), GRN, outline=.01, bevel=.03, flat=.6)
    ic.solid(rect(-.05, -.1, .05, .26), Pal("F2FFF8", "34D399", "FFFFFF"), outline=.0, bevel=.01)
    ic.solid(rect(-.18, .03, .18, .13), Pal("F2FFF8", "34D399", "FFFFFF"), outline=.0, bevel=.01)
    ic.ring((0, .08), .82, .05, GRN, gap=(60, 120))
    chevron(ic, (-.66, -.46), -60, .12, .05, GRN)
    chevron(ic, (.66, .62), 120, .12, .05, GRN)


def core_quickboot_chip(ic):
    chip(ic, (0, .05), .48, CY, glow=CY.c)
    ic.ring((0, .05), .28, .06, Pal("E0FBFF", "0891B2", "FFFFFF"), gap=(300, 350))
    chevron(ic, (.26, -.12), 70, .08, .045, Pal("E0FBFF", "0891B2", "FFFFFF"))
    ic.stroke([(np.array([(0, .05), (0, -.12)]), [.04, .04]), (np.array([(0, .05), (.13, .12)]), [.04, .04])], Pal("E0FBFF", "0891B2", "FFFFFF"), .6)
    for y in (-.7, -.55):
        ic.slash((-.85, y), (-.25, y), 0, .04, CY)


# ------------------------------------------------------------------------------------------------ Core items without an icon

def core_blood_loop_gpu(ic):
    ic.solid(rrect(-.88, -.38, .88, .4, .06), DARKSTEEL, outline=.02, bevel=.04, tex=.5)
    for x in (-.42, .42):
        fan(ic, (x, 0), .27, 7, BLOOD, hub=DARKSTEEL, frame=Pal("27272A", "09090B", "52525B"))
    ic.solid(rect(-.7, .4, .7, .5), GOLD, outline=.008, bevel=.01)
    ic.stroke([curve((-.75, -.4), (-.9, -.9), (.0, -.95), (.9, -.9), (.75, -.4), w=.09, a=.9, b=.9, n=40)], BLOOD, 1.0)
    for k in range(6):
        ic.ball((ic.rng.uniform(-.7, .7), ic.rng.uniform(.6, .85)), ic.rng.uniform(.03, .05), BLOOD)


def core_soul_drain_chip(ic):
    chip(ic, (0, .25), .38, MAG, glow=MAG.c)
    ic.stroke([curve((0, .1), (-.4, -.2), (.4, -.45), (-.1, -.85), w=.14, a=.1, b=.9, peak=.3, n=40)], MAG, 1.1)
    ic.stroke([curve((.15, .05), (.5, -.25), (.0, -.5), (.35, -.8), w=.08, a=.1, b=.9, peak=.3, n=30)], MAG, .8)
    ic.ball((-.1, -.82), .07, MAG)


def tank_core_arcane_firewall(ic):
    ic.firebase(.6, -.7, .7, 10, 1.2, Pal("38BDF8", "0A2A5A", "A6E4FF", "FFFFFF"), w=.24)
    sh = shield_shape((0, .05), .74)
    ic.solid(sh, Pal("1E3A8A", "07102E", "60A5FA"), outline=.02, bevel=.05, tex=.3, glow=CY.c, a=.95)
    for i in range(3):                                             # brick wall lines on the shield
        y = -.3 + i * .3
        ic.over(poly(rect(-.5, y, .5, y + .03)), CY.c, .7)
        for x in ((-.25, .25) if i % 2 else (0,)):
            ic.over(poly(rect(x - .015, y, x + .015, y + .3)), CY.c, .55)


def tank_core_blast_plate(ic):
    ic.rays((0, 0), 18, .4, .98, .09, FIRE)
    ic.solid(rrect(-.5, -.55, .5, .6, .08), DARKSTEEL, outline=.02, bevel=.05, tex=.6)
    for x, y in ((-.36, -.4), (.36, -.4), (-.36, .45), (.36, .45)):
        ic.solid(circle((x, y), .05), STEEL, outline=.006, bevel=.01)
    ic.solid(star((0, .02), .3, 6, .5), ORG, outline=.012, bevel=.03, glow=FIRE.c)


def core_breach_leech(ic):
    ic.solid(rrect(-.68, -.2, .5, .8, .06), DARKSTEEL, outline=.018, bevel=.04, tex=.6)
    for i in range(3):                                             # claw rakes
        x = -.5 + i * .3
        ic.slash((x, -.85), (x + .35, .7), .12, .09, ORG, glow=1.1)
    for k in range(7):
        ic.ball((ic.rng.uniform(-.6, .4), ic.rng.uniform(.3, .75)), ic.rng.uniform(.03, .05), BLOOD)
    ic.stroke([curve((.45, .1), (.75, -.1), (.6, -.5), (.85, -.75), w=.07, a=.2, b=.9, n=24)], BLOOD, .8)


TINT = dict(core_dust_filter="A8A29E", core_thermal_throttler="F97316", tank_core_subambient_chiller="7DD3FC", core_chassis_toolkit="EAB308",
            core_root_access_key="8B5CF6", tank_core_voltage_regulator="38BDF8", core_thermal_failsafe="FB923C", core_sleep_mode="93C5FD",
            core_macro_pad="A78BFA", core_blue_screen="3B82F6", sup_core_hotswap_battery="34D399", core_quickboot_chip="22D3EE",
            core_blood_loop_gpu="DC2626", core_soul_drain_chip="A855F7", tank_core_arcane_firewall="38BDF8", tank_core_blast_plate="F97316",
            core_breach_leech="F97316")


def main():
    out = sys.argv[1]
    ids = sys.argv[2:] or list(TINT)
    os.makedirs(out, exist_ok=True)
    for i in ids:
        ic = Icon(zlib.crc32(i.encode()), TINT[i])
        globals()[i](ic)
        ic.save(os.path.join(out, "T_Item_%s.png" % i))
        print("ok", i)


if __name__ == "__main__":
    main()
