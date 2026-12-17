# Authored clips of the 15 new heroes (key poses; see kb_clips.py for the pose channels and kb_weapons.py for aim / two / fore).
# Stance, weight shift and rhythm follow each weapon's school (studied, not copied): the hips start every strike, the chest turns further than the
# hips, the weapon arrives last, the front knee takes the weight, and every clip ends where it began so attacks chain.
# Character space: (right, forward, up) metres, degrees; yaw + = left, pitch + = up (weapon) / forward (body).
import math
from kb_clips import A, GUARD, idle


def P(base, **kw):
    d = dict(base); d.update(kw); return d


def W(r, f, u, yaw, pitch, roll, s="r"):
    """weapon in hand s: fist position, then where the head points; roll (right hand) 90 edge down, 180 edge left, 0 edge right"""
    return {"grip_" + s: (r, f, u), "wrist_" + s: (yaw, pitch, roll)}


def AIM(r, f, u, yaw, pitch, cant=0.0, s="r"):
    return {"grip_" + s: (r, f, u), "aim_" + s: (yaw, pitch, cant)}


def B(pel, hips, chest, lean=0.0, look=0.0, **kw):
    """body: pelvis offset, hips (yaw, pitch), chest (yaw, pitch), side lean; the head keeps looking at the target (+ look)"""
    d = dict(pelvis=pel, pelvis_rot=(hips[0], hips[1], lean * .5), spine=(chest[0], chest[1], lean),
             head=(-(hips[0] + chest[0]) * .92 + look, -(hips[1] + chest[1]) * .62, -lean * .8)); d.update(kw); return d


def FEET(l, r, lt=-10, rt=-40, heel=0.0, lheel=0.0):
    """ankles (right, forward[, up]), toe directions, heel lift of the rear (right) and front (left) foot"""
    up = lambda p: (p[0], p[1], A + (p[2] if len(p) > 2 else 0.0))
    return dict(foot_l=up(l), foot_r=up(r), footrot_l=(lt, lheel, 0), footrot_r=(rt, heel, 0))


LUNGE = FEET((-.15, .46), (.17, -.30, .02), -8, -2, 36)          # weight on the front knee, rear heel up
DEEP = FEET((-.17, .52), (.18, -.38, .03), -8, -2, 44)
STEP = FEET((-.17, -.24, .02), (.16, .42), 12, 8, 0, 34)           # right foot in front


def HL(r, f, u, e=(-.6, -.3, -1), fist=.35, spread=.4): return dict(hand_l=(r, f, u), elbow_l=e, fist_l=fist, spread_l=spread)


def fr(t): return round(t * 30) / 30                             # keys and hits sit on whole frames


def shift(keys, t0): return [(fr(t + t0), p, e) for t, p, e in keys]


def combo(base, *parts):
    """[(keys, hit, length)] -> sections A1.. ; keys are written between the guard poses"""
    k, n, sec, t = [], [], [], 0.0
    for i, (keys, hit, ln) in enumerate(parts):
        k += shift([(0.0, base, "smooth")] + keys + [(ln, base, "smooth")], t); n.append(("Hit", round(fr(t + hit), 4))); sec.append(("A%d" % (i + 1), round(t, 4)))
        t = round((t + ln) * 30 + 1) / 30                 # the next section starts on its own frame
    return dict(keys=k, notifies=n, sections=sec)


def angry(t, end, mouth=0.0):
    m = {"Fcl_ALL_Angry": .9, "Fcl_MTH_Large": mouth}; return [(0.0, {}), (t, m), (end * .72, m), (end, {})]


def skill(base, keys, hit, ln, face=None, extra=(), end=None):
    return dict(keys=shift([(0.0, base, "smooth")] + keys + [(ln, end or base, "smooth")], 0), notifies=[(a, round(fr(t), 4)) for a, t in [("Hit", hit)] + list(extra)], face=face or angry(hit * .7, ln))


# ================================================================================================ reaper: scythe, both hands, blade edge on the finger side
SC = P(GUARD, **B((0, 0, -.16), (-36, 5), (-14, 8)), **FEET((-.18, .30), (.20, -.28), -14, -52), two=-.28, two_w=1.0, elbow_r=(.8, -.6, -.5), elbow_l=(-.8, -.2, -.6),
       **W(.24, .26, .98, -104, 4, 130))


def clip_scythe_basic():
    th1 = P(SC, **B((-.02, .12, -.20), (34, 6), (36, 8), -6), **FEET((-.16, .42), (.18, -.26, .03), -4, -5, 40), **W(-.22, .40, 1.10, 88, 12, 178))
    a1 = [(.15, P(SC, **B((.02, -.07, -.21), (-50, 5), (-36, 8), 4), **W(.36, .02, 1.00, -152, 8, 150)), "smooth"),
          (.22, P(SC, **B((.01, .04, -.22), (-8, 8), (-24, 12)), **LUNGE, **W(.34, .32, .96, -88, -2, 172)), "in"),
          (.27, P(SC, **B((0, .12, -.24), (16, 9), (10, 13), -4), **LUNGE, **W(.10, .52, 1.00, -22, -2, 178)), "linear"),
          (.36, th1, "out"), (.45, P(th1, **W(-.22, .38, 1.14, 102, 16, 176)), "smooth"),
          (.60, P(SC, **B((0, .04, -.12), (-6, 2), (2, 2)), **W(.08, .32, 1.22, 24, 66, 150)), "smooth")]
    th2 = P(SC, **B((.02, .12, -.18), (-30, 5), (-38, 4), 6), **STEP, **W(.34, .26, 1.14, -96, 14, 10))
    a2 = [(.16, P(SC, **B((-.02, .02, -.18), (36, 6), (38, 10), -4), **FEET((-.16, .14), (.17, .02), 0, 0), **W(-.22, .34, 1.06, 120, 6, 20)), "smooth"),
          (.23, P(SC, **B((0, .10, -.20), (6, 8), (14, 12)), **STEP, **W(-.12, .46, 1.04, 62, 2, 12)), "in"),
          (.28, P(SC, **B((.01, .13, -.21), (-12, 8), (-12, 10), 3), **STEP, **W(.08, .52, 1.04, 8, 2, 6)), "linear"),
          (.37, th2, "out"), (.46, P(th2, **W(.36, .20, 1.18, -110, 18, 14)), "smooth")]
    top = P(SC, **B((0, -.05, .01), (-20, -6), (-14, -16)), **FEET((-.15, .24), (.17, -.14), -10, -40), **W(.14, .12, 1.54, -8, 122, 90), clav_r=(22, 0), clav_l=(20, 0), elbow_r=(1, .2, 0), elbow_l=(-1, .2, 0))
    chop = P(SC, **B((0, .16, -.34), (14, 18), (14, 26)), **DEEP, **W(.10, .44, .68, -8, 4, 92), elbow_r=(1, 0, -.4), elbow_l=(-1, -.2, -.3))
    a3 = [(.10, P(SC, **B((0, -.02, -.08), (-30, 0), (-20, -4)), **W(.26, .20, 1.24, -70, 60, 90)), "smooth"), (.22, top, "smooth"), (.26, P(top, **W(.14, .10, 1.56, -8, 128, 90)), "smooth"),
          (.34, chop, "in"), (.47, P(chop, **dict(W(.10, .43, .70, -8, 8, 92), pelvis=(0, .15, -.31))), "out"),
          (.62, P(SC, **B((0, .06, -.2), (-18, 8), (0, 14)), **W(.22, .36, .92, -62, -8, 110)), "smooth")]
    return combo(SC, (a1, .27, .74), (a2, .28, .70), (a3, .34, .80))


def clip_scythe_spin():
    # full turn on the front foot with the blade level, body leaning away from it, then a rising finish
    lv = P(SC, **B((0, .02, -.16), (4, 5), (-10, 6), 8), foot_l=(-.06, .05, A), footrot_l=(0, 14, 0), foot_r=(.26, -.06, A + .06), footrot_r=(-10, 26, 0), **W(.26, .40, 1.02, -62, 0, 176))
    keys = [(.17, P(SC, root_yaw=-26, **B((.02, -.06, -.24), (-46, 8), (-38, 12), 4), **W(.34, .06, .98, -122, 4, 160)), "smooth"),
            (.27, P(lv, root_yaw=50), "smooth"), (.38, P(lv, root_yaw=190), "linear"), (.51, P(lv, root_yaw=340), "linear"),
            (.62, P(SC, root_yaw=372, **B((0, .12, -.22), (30, 8), (30, 12), -4), **LUNGE, **W(-.20, .42, 1.12, 80, 14, 178)), "out"),
            (.80, P(SC, root_yaw=360, **B((0, .04, -.12), (-4, 2), (2, 2)), **W(.08, .32, 1.22, 24, 60, 150)), "smooth")]
    return skill(SC, keys, .27, 1.04, end=P(SC, root_yaw=360))


def clip_scythe_reap():
    # ultimate: the scythe is raised to the moon, a low turn gathers everything, the blade falls into a kneeling cut
    sky = P(SC, **B((0, -.02, .02), (-14, -6), (-6, -14)), **FEET((-.12, .18), (.13, -.12), -8, -40), **W(.10, .20, 1.56, -60, 64, 40), clav_r=(22, 0), clav_l=(14, 0))
    lv = P(SC, **B((0, .02, -.24), (4, 8), (-12, 12), 8), foot_l=(-.07, .06, A), footrot_l=(0, 14, 0), foot_r=(.30, -.08, A + .04), footrot_r=(-10, 26, 0), **W(.28, .38, .96, -66, -3, 176))
    top = P(SC, root_yaw=360, **B((0, .02, .00), (-16, -4), (-12, -14)), **FEET((-.15, .26), (.17, -.14), -10, -35, 10), **W(.14, .14, 1.54, -6, 118, 92), clav_r=(22, 0), clav_l=(20, 0), elbow_r=(1, .2, 0), elbow_l=(-1, .2, 0))
    fall = P(SC, root_yaw=360, **B((0, .16, -.42), (14, 20), (16, 32)), **FEET((-.19, .50), (.20, -.36, .03), -8, -22, 50), **W(.10, .42, .56, -8, 2, 92), elbow_r=(1, 0, -.4), elbow_l=(-1, -.2, -.3))
    keys = [(.20, sky, "smooth"), (.28, P(sky, pelvis=(0, -.02, .03)), "linear"), (.38, P(lv, root_yaw=70), "smooth"), (.48, P(lv, root_yaw=215), "linear"), (.59, top, "out"),
            (.66, fall, "in"), (.96, P(fall, pelvis=(0, .15, -.40)), "out"), (1.16, P(SC, root_yaw=360, **B((0, .06, -.22), (-14, 10), (0, 16)), **W(.24, .36, .90, -64, -8, 110)), "smooth")]
    return skill(SC, keys, .66, 1.42, angry(.2, 1.42, .6), end=P(SC, root_yaw=360))


# ================================================================================================ vanguard: worn mech fists, heavy boxer
MF = P(GUARD, punch=1.0, **B((0, 0, -.16), (-32, 5), (-8, 9)), **FEET((-.20, .28), (.21, -.26), -14, -44, 8), hand_l=(-.215, .38, 1.14), hand_r=(.255, .23, 1.10), elbow_l=(-.7, -.2, -1), elbow_r=(.8, -.4, -.9))      # the fists are 30 cm wide: keep 47 cm between the hands


def clip_mech_basic():
    h1 = P(MF, **B((0, .18, -.23), (26, 8), (34, 12)), **LUNGE, hand_r=(.05, .72, 1.12), elbow_r=(1, 0, -.5), clav_r=(0, 20), hand_l=(-.34, .10, 1.07), elbow_l=(-.8, -.9, -.3))
    a1 = [(.15, P(MF, **B((.02, -.07, -.21), (-46, 3), (-30, 4)), hand_r=(.36, -.14, 1.02), elbow_r=(.6, -1, -.2), clav_r=(0, -10), hand_l=(-.06, .44, 1.12)), "smooth"),
          (.23, h1, "in"), (.32, P(h1, pelvis=(0, .19, -.24)), "out"), (.42, P(h1, **B((0, .12, -.20), (10, 8), (18, 10)), hand_r=(.14, .44, 1.08), clav_r=(0, 6)), "smooth")]
    h2 = P(MF, **B((.02, .14, -.22), (-40, 8), (-34, 8), 5), **FEET((-.14, .42), (.20, -.26), -34, -40), hand_l=(.02, .56, 1.12), elbow_l=(-1, .1, .1), clav_l=(4, 18), hand_r=(.34, .12, 1.06))
    a2 = [(.16, P(MF, **B((-.02, .02, -.22), (6, 6), (34, 8), -6), hand_l=(-.48, .10, 1.00), elbow_l=(-1, -.6, 0), clav_l=(0, -10), hand_r=(.16, .30, 1.16)), "smooth"),
          (.25, h2, "in"), (.34, P(h2, **B((.03, .14, -.21), (-48, 8), (-44, 8), 6), hand_l=(.10, .50, 1.14), hand_r=(.38, .02, 1.00)), "out"), (.44, P(h2, hand_l=(-.06, .44, 1.08), pelvis=(.02, .10, -.19)), "smooth")]
    up = P(MF, **B((0, -.03, .03), (-8, -6), (-4, -20)), **FEET((-.20, .22), (.21, -.14), -10, -30, 14), hand_l=(-.20, .16, 1.70), hand_r=(.20, .16, 1.70), elbow_l=(-1, .3, 0), elbow_r=(1, .3, 0), clav_l=(26, 0), clav_r=(26, 0))
    h3 = P(MF, **B((0, .18, -.36), (4, 20), (2, 32)), **DEEP, hand_l=(-.235, .66, .78), hand_r=(.235, .68, .78), elbow_l=(-1, 0, -.1), elbow_r=(1, 0, -.1), clav_l=(0, 18), clav_r=(0, 18))
    a3 = [(.19, up, "smooth"), (.24, P(up, pelvis=(0, -.04, .04)), "smooth"), (.32, h3, "in"), (.46, P(h3, pelvis=(0, .17, -.33)), "out")]
    return combo(MF, (a1, .23, .66), (a2, .25, .70), (a3, .32, .80))


def clip_mech_rush():
    coil = P(MF, **B((.01, -.10, -.28), (-50, 12), (-34, 14)), **FEET((-.18, .26), (.20, -.34), -16, -56, 10), hand_r=(.34, -.18, .98), elbow_r=(.6, -1, 0), clav_r=(0, -12), hand_l=(.00, .42, 1.06))
    hit = P(MF, **B((0, .22, -.28), (20, 14), (40, 18)), **DEEP, hand_r=(.02, .84, 1.02), elbow_r=(1, 0, -.4), clav_r=(0, 24), hand_l=(-.32, .06, .98), elbow_l=(-.8, -1, -.1))
    back = P(hit, **B((0, .18, -.20), (6, 4), (10, 0)), hand_r=(.12, .54, 1.18), clav_r=(4, 4), hand_l=(-.22, .26, 1.08), elbow_l=(-.7, -.5, -.8))
    return skill(MF, [(.17, coil, "smooth"), (.23, P(coil, pelvis=(.01, -.12, -.31)), "smooth"), (.30, hit, "in"), (.50, P(hit, pelvis=(0, .24, -.30)), "linear"), (.62, back, "out")], .30, .94)


def clip_mech_slam():
    # leap: Hit = take-off (the engine moves the body for 0.36 s), both fists meet the ground 0.43 s later
    coil = P(MF, **B((0, -.04, -.38), (0, 16), (0, 26)), **FEET((-.22, .14), (.22, -.10), 4, -10), hand_l=(-.28, -.02, .74), hand_r=(.28, -.02, .74), elbow_l=(-.8, -1, 0), elbow_r=(.8, -1, 0))
    fly = P(MF, **B((0, .06, .24), (0, -6), (0, -18)), foot_l=(-.15, .12, A + .22), foot_r=(.16, -.14, A + .16), footrot_l=(0, 44, 0), footrot_r=(0, 54, 0), hand_l=(-.22, .26, 1.92), hand_r=(.22, .26, 1.92), clav_l=(24, 0), clav_r=(24, 0), elbow_l=(-1, .2, 0), elbow_r=(1, .2, 0))
    apex = P(fly, **B((0, .12, .74), (0, -10), (0, -24)), hand_l=(-.21, .12, 2.40), hand_r=(.21, .12, 2.40), foot_l=(-.16, .20, 1.02), foot_r=(.16, -.22, .92), knee_l=(-.2, 1, .4), knee_r=(.2, 1, .2))
    slam = P(MF, **B((0, .14, -.46), (0, 26), (0, 40)), **FEET((-.30, .30), (.28, -.24), 14, -22, 24), knee_l=(-.8, 1, 0), knee_r=(.8, 1, 0), hand_l=(-.22, .76, .25), hand_r=(.23, .74, .25), elbow_l=(-1, 0, .4), elbow_r=(1, 0, .4), clav_l=(0, 18), clav_r=(0, 18))
    keys = [(.22, coil, "smooth"), (.30, fly, "snap"), (.50, apex, "out"), (.65, P(apex, **B((0, .16, .26), (0, 6), (0, 20)), hand_l=(-.24, .46, 1.76), hand_r=(.24, .46, 1.76), foot_l=(-.24, .26, A + .30), foot_r=(.24, -.14, A + .32)), "in"),
            (.73, slam, "in"), (1.00, P(slam, pelvis=(0, .14, -.43)), "out")]
    return skill(MF, keys, .30, 1.38, angry(.2, 1.38, .8), extra=[("Impact", .73)])


def clip_mech_melt():
    # reactor release on the spot: fists closed in front of the core, shudder, burst open
    fold = P(MF, **B((0, -.04, -.34), (0, 14), (0, 30)), **FEET((-.26, .12), (.26, -.04), 10, -14), hand_l=(-.225, .44, .88), hand_r=(.225, .46, .88), elbow_l=(-1, -.1, -.5), elbow_r=(1, -.1, -.5), punch=0.0)
    burst = P(MF, **B((0, .04, -.10), (0, -8), (0, -24)), **FEET((-.28, .12), (.28, -.04), 10, -14), hand_l=(-.48, .12, 1.36), hand_r=(.48, .12, 1.36), elbow_l=(-1, -.4, -.5), elbow_r=(1, -.4, -.5), clav_l=(10, -8), clav_r=(10, -8), punch=0.0)
    return skill(MF, [(.20, fold, "smooth"), (.28, P(fold, pelvis=(.01, -.04, -.36)), "linear"), (.34, P(fold, pelvis=(-.01, -.04, -.35)), "linear"), (.40, P(fold, pelvis=(0, -.04, -.37)), "linear"),
                      (.48, burst, "snap"), (.88, P(burst, pelvis=(0, .04, -.13)), "out")], .48, 1.30, angry(.3, 1.30, 1.0))


# ================================================================================================ havoc: heavy cannon at the hip, left hand under the barrels
CN = P(GUARD, **B((0, 0, -.15), (-38, 4), (6, 4)), **FEET((-.19, .30), (.21, -.28), -12, -46), rifle=1.0, fore=(.34, .00), elbow_r=(.7, -1, -.4), elbow_l=(-.8, -.2, -1), **AIM(.25, .06, .98, 8, -4, 8))


def shoot(aim, kick, lift, back, t, crouch=0.0):
    """aim -> fire -> recoil through the hips -> settle; `kick` metres the weapon comes back, `lift` degrees of muzzle climb"""
    r, f, u = aim["grip_r"]; y, p, c = aim["aim_r"]; px, pf, pu = aim["pelvis"]; hy, hp, hr = aim["pelvis_rot"]; sy, sp, sr = aim["spine"]
    rec = P(aim, grip_r=(r, f - kick, u + kick * .35), aim_r=(y, p + lift, c - 3), pelvis=(px, pf - back, pu - .03 - crouch), pelvis_rot=(hy - 4, hp - back * 60, hr), spine=(sy - 3, sp - back * 130, sr))
    return [(t, P(aim, pelvis=(px, pf + .015, pu)), "snap"), (t + .07, rec, "snap"), (t + .20, P(aim, grip_r=(r, f - kick * .25, u), aim_r=(y, p + lift * .2, c)), "out")]


def clip_cannon_basic():
    aim = P(CN, **B((0, .05, -.18), (-40, 7), (10, 8)), **FEET((-.18, .36), (.21, -.34), -10, -48), **AIM(.23, .10, 1.00, 0, 0, 4))
    a1 = [(.12, P(CN, **B((0, -.01, -.19), (-40, 5), (6, 6)), **AIM(.24, .08, .98, 4, -6, 6)), "smooth")] + shoot(aim, .09, 13, .07, .20)
    low = P(aim, **B((0, .04, -.24), (-40, 8), (12, 10)), **AIM(.23, .09, .94, 0, 2, 4))
    a2 = [(.12, P(low, pelvis=(0, 0, -.25)), "smooth")] + shoot(low, .09, 14, .07, .20)
    big = P(aim, **B((0, .07, -.24), (-42, 9), (12, 11)), **FEET((-.18, .42), (.22, -.38), -10, -48), **AIM(.23, .11, .97, 0, 2, 4))
    a3 = [(.18, P(big, **B((0, -.04, -.27), (-44, 8), (8, 8)), **AIM(.25, .02, .94, 0, -4, 6)), "smooth")] + shoot(big, .13, 22, .12, .28, .02)
    return combo(CN, (a1, .20, .64), (a2, .20, .64), (a3, .28, .80))


def clip_cannon_skill():
    br = P(CN, **B((0, .02, -.30), (-42, 12), (10, 12)), **FEET((-.20, .42), (.23, -.40), -10, -50), **AIM(.24, .08, .88, 0, 3, 4))
    keys = [(.16, P(br, **dict(AIM(.26, .02, .88, 2, -8, 8), pelvis=(0, -.04, -.30))), "smooth"), (.28, br, "smooth")] + shoot(br, .15, 26, .15, .34, .02) + [(.74, P(br, pelvis=(0, .0, -.24)), "smooth")]
    return skill(CN, keys, .34, 1.02, angry(.2, 1.02, .5))


def clip_cannon_ult():
    # kneels, the barrels climb to the sky, two shells leave; the second one nearly sits her down
    kn = P(CN, **B((0, .02, -.46), (-40, 2), (8, -8)), **FEET((-.18, .34), (.20, -.30, .02), -10, -44, 62), knee_r=(.3, 1, -1.0), **AIM(.25, .10, .80, 0, 42, 4))
    kn.update(elbow_r=(.7, -1, -.2), fore=(.32, .00))
    r1 = P(kn, **B((0, -.05, -.50), (-42, -4), (6, -16)), **AIM(.26, .03, .74, 0, 52, 2))
    keys = [(.22, P(kn, **dict(AIM(.26, .06, .84, 4, 20, 8), pelvis=(0, 0, -.40))), "smooth"), (.38, kn, "smooth"), (.46, P(kn, **AIM(.25, .11, .81, 0, 41, 4)), "linear"), (.53, r1, "snap"), (.68, kn, "out"),
            (.75, P(r1, **B((0, -.10, -.53), (-44, -8), (4, -22)), **AIM(.27, .00, .72, 0, 56, 0)), "snap"), (.96, P(kn, pelvis=(0, 0, -.47)), "out"), (1.20, P(CN, **B((0, .02, -.26), (-38, 6), (6, 6)), **AIM(.25, .08, .92, 4, 14, 6)), "smooth")]
    return skill(CN, keys, .46, 1.48, angry(.3, 1.48, .8))


# ================================================================================================ azure: long knight sword in the right hand, free left hand
KN = P(GUARD, **B((0, 0, -.11), (-30, 3), (-10, 4)), **FEET((-.15, .24), (.17, -.22), -12, -46), **W(.32, .06, .98, -34, -14, 90), elbow_r=(.8, -.8, -.5), **HL(-.18, .32, 1.06))


def clip_knight_basic():
    th = P(KN, **B((-.01, .16, -.27), (36, 11), (34, 18)), **LUNGE, **W(-.20, .38, .80, 64, -38, 110), elbow_r=(.8, .6, -.4), clav_r=(0, 14), **HL(-.42, -.16, 1.04, (-.8, -.7, -.2)))
    a1 = [(.14, P(KN, **B((.01, -.05, -.08), (-46, -2), (-32, -8)), **W(.28, -.06, 1.50, -70, 108, 110), clav_r=(22, -6), elbow_r=(1, -.3, .1), **HL(-.10, .42, 1.14)), "smooth"),
          (.20, P(KN, **B((0, .08, -.18), (-6, 5), (-4, 8)), **LUNGE, **W(.24, .38, 1.34, -30, 52, 115), elbow_r=(1, 0, -.2), clav_r=(12, 8), **HL(-.30, .20, 1.10)), "in"),
          (.25, P(KN, **B((0, .16, -.26), (14, 10), (14, 16)), **LUNGE, **W(.06, .56, 1.02, 2, 2, 120), elbow_r=(1, 0, -.4), clav_r=(0, 18), **HL(-.42, -.02, 1.08, (-.8, -.6, -.3))), "linear"),
          (.34, th, "out"), (.43, P(th, **W(-.20, .36, .80, 70, -38, 110)), "smooth")]
    th2 = P(KN, **B((.02, .15, -.14), (-32, 2), (-36, -4), 4), **STEP, **W(.40, .16, 1.42, -88, 34, 30), elbow_r=(.9, -.4, -.3), clav_r=(8, -4), **HL(-.34, .18, 1.06, (-.8, -.6, -.4)))
    a2 = [(.13, P(KN, **B((-.01, .00, -.22), (34, 10), (34, 16)), **FEET((-.16, .12), (.17, .02), 0, 0), **W(-.22, .26, .88, 128, -22, 30), elbow_r=(.7, .8, -.4), clav_r=(0, 18), **HL(-.28, .18, 1.10)), "smooth"),
          (.23, P(KN, **B((0, .16, -.24), (-8, 9), (-6, 10)), **STEP, **W(.10, .58, 1.06, 4, 6, 24), elbow_r=(1, 0, -.4), clav_r=(0, 14), **HL(-.40, .00, 1.06, (-.8, -.6, -.3))), "in"),
          (.33, th2, "out"), (.42, P(th2, **W(.40, .12, 1.44, -98, 34, 30)), "smooth")]
    # 3: over the head in both directions: a full moulinet ending in a straight cut
    a3 = [(.12, P(KN, **B((0, -.03, -.06), (-10, 0), (6, -4)), **W(-.06, .26, 1.48, 70, 96, 60), clav_r=(22, 6), elbow_r=(1, .3, 0), **HL(-.26, .22, 1.10)), "smooth"),
          (.22, P(KN, **B((0, -.04, -.01), (-28, -6), (-18, -18)), **FEET((-.14, .22), (.17, -.14), -10, -40, 8), **W(.18, .04, 1.62, -10, 136, 90), clav_r=(28, 0), elbow_r=(1, 0, .1), **HL(-.14, .42, 1.20)), "smooth"),
          (.31, P(KN, **B((0, .20, -.35), (12, 18), (14, 28)), **DEEP, **W(.08, .52, .66, 0, -8, 92), elbow_r=(1, 0, -.3), clav_r=(0, 14), **HL(-.42, -.14, .98, (-.8, -.6, -.2))), "in"),
          (.46, P(KN, **B((0, .20, -.33), (12, 18), (14, 26)), **DEEP, **W(.08, .51, .66, 0, -10, 92), elbow_r=(1, 0, -.3), clav_r=(0, 18), **HL(-.42, -.14, .98, (-.8, -.6, -.2))), "out")]
    return combo(KN, (a1, .25, .66), (a2, .23, .66), (a3, .31, .80))


def clip_knight_thrust():
    coil = P(KN, **B((.01, -.09, -.22), (-54, 6), (-32, 6)), **FEET((-.15, .28), (.18, -.30), -14, -58, 4), **W(.32, -.14, 1.12, 4, 2, 60), elbow_r=(.7, -1, 0), clav_r=(4, -12), **HL(-.04, .46, 1.14, (-.7, 0, -1), .1, .6))
    hit = P(KN, **B((0, .22, -.28), (16, 11), (38, 14)), **DEEP, **W(.10, .70, .86, 2, 0, 80), elbow_r=(1, 0, -.3), clav_r=(0, 20), **HL(-.44, -.12, 1.10, (-.8, -.7, -.1)))
    keys = [(.18, coil, "smooth"), (.23, P(coil, pelvis=(.01, -.11, -.25)), "smooth"), (.30, hit, "in"), (.50, P(hit, pelvis=(0, .24, -.30)), "linear"),
            (.66, P(KN, **B((0, .14, -.18), (4, 6), (4, 6)), **LUNGE, **W(.24, .40, 1.04, -20, 10, 90), **HL(-.28, .16, 1.06)), "out")]
    return skill(KN, keys, .30, .96)


def clip_knight_judgement():
    # the sword salutes the sky with both hands, then is driven into the ground on one knee
    up = P(KN, **B((0, -.01, .00), (-8, -4), (-4, -14)), **FEET((-.13, .16), (.14, -.08), -6, -34), **W(.04, .22, 1.56, 0, 88, 90))
    up.update(clav_r=(24, 4), clav_l=(22, 4), elbow_r=(1, .1, -.2), elbow_l=(-1, .1, -.2), two=-.12, two_w=1.0, fist_l=1.0, spread_l=0.0)
    back = P(up, **B((0, -.05, .02), (-10, -6), (-6, -20)), **W(.05, .06, 1.62, 0, 128, 90))
    down = P(up, **B((0, .16, -.44), (6, 20), (8, 34)), **FEET((-.18, .46), (.19, -.32, .02), -8, -24, 56), knee_r=(.3, 1, -.8), **W(.03, .42, .54, 0, -18, 90))
    down.update(clav_r=(0, 18), clav_l=(0, 18), elbow_r=(1, 0, -.2), elbow_l=(-1, 0, -.2))
    g = P(KN, two=-.12, two_w=0.0)
    keys = [(.20, up, "smooth"), (.34, P(up, pelvis=(0, -.01, .02)), "linear"), (.44, back, "smooth"), (.54, down, "in"), (.86, P(down, pelvis=(0, .15, -.42)), "out"),
            (1.08, P(g, **B((0, .06, -.2), (-14, 6), (-4, 8)), **W(.24, .32, .90, -14, -14, 90)), "smooth")]
    return skill(g, keys, .54, 1.34, angry(.2, 1.34, .4))


# ================================================================================================ shogun: two-handed odachi
OD = P(GUARD, **B((0, 0, -.14), (-38, 3), (-14, 4)), **FEET((-.16, .30), (.18, -.28), -12, -54), two=-.16, two_w=1.0, **W(.20, .14, 1.24, 10, -8, 60))
OD.update(elbow_r=(1, -.4, -.1), elbow_l=(-.4, .2, -1), clav_r=(8, 0))


def clip_odachi_basic():
    th = P(OD, **B((-.01, .16, -.27), (30, 11), (32, 18)), **LUNGE, **W(-.16, .38, .78, 62, -34, 112)); th.update(elbow_r=(.8, .6, -.4), elbow_l=(-.8, -.5, -.6), clav_r=(0, 14))
    a1 = [(.15, P(OD, **B((.01, -.05, -.09), (-46, -2), (-26, -8)), **W(.22, .02, 1.48, -50, 112, 105), clav_r=(22, 0), clav_l=(14, 10), elbow_r=(1, -.1, .1), elbow_l=(-.8, .4, -.2)), "smooth"),
          (.21, P(OD, **B((0, .08, -.18), (-8, 5), (-4, 8)), **LUNGE, **W(.18, .38, 1.28, -22, 48, 112), elbow_r=(1, 0, -.2), elbow_l=(-1, 0, -.4)), "in"),
          (.26, P(OD, **B((0, .16, -.26), (12, 10), (14, 16)), **LUNGE, **W(.05, .54, 1.00, 2, 0, 118), elbow_r=(1, 0, -.4), elbow_l=(-1, 0, -.5), clav_r=(0, 16)), "linear"),
          (.35, th, "out"), (.44, P(th, **W(-.16, .36, .78, 68, -34, 112)), "smooth")]
    th2 = P(OD, **B((.02, .15, -.12), (-30, 1), (-34, -6), 4), **STEP, **W(.28, .22, 1.46, -74, 40, 24)); th2.update(elbow_r=(.9, -.4, -.3), elbow_l=(-.8, .4, -.4), clav_r=(8, 0), clav_l=(8, 14))
    a2 = [(.15, P(OD, **B((-.01, .00, -.25), (36, 10), (34, 18)), **FEET((-.16, .12), (.17, .02), 0, 0), **W(-.18, .30, .84, 122, -24, 30), elbow_r=(.7, .8, -.4), clav_r=(0, 18)), "smooth"),
          (.24, P(OD, **B((0, .15, -.22), (-8, 8), (-6, 8)), **STEP, **W(.07, .54, 1.06, 4, 8, 22), elbow_r=(1, 0, -.4), clav_r=(0, 14)), "in"),
          (.34, th2, "out"), (.43, P(th2, **W(.28, .18, 1.48, -84, 40, 24)), "smooth")]
    top = P(OD, **B((0, -.05, .01), (-16, -6), (-10, -18)), **FEET((-.14, .22), (.17, -.14), -10, -40, 8), **W(.06, .08, 1.60, 0, 138, 90)); top.update(clav_r=(26, 0), clav_l=(26, 0), elbow_r=(1, .2, .1), elbow_l=(-1, .2, .1))
    cut = P(OD, **B((0, .18, -.36), (6, 18), (8, 30)), **DEEP, **W(.03, .46, .70, 0, 0, 90)); cut.update(clav_r=(0, 16), clav_l=(0, 16), elbow_r=(1, 0, -.3), elbow_l=(-1, 0, -.3))
    a3 = [(.11, P(OD, **B((0, -.02, -.07), (-30, 0), (-14, -4)), **W(.16, .22, 1.36, 0, 60, 80)), "smooth"), (.21, top, "smooth"), (.25, top, "smooth"), (.33, cut, "in"), (.48, P(cut, **dict(W(.03, .45, .72, 0, 4, 90), pelvis=(0, .18, -.34))), "out")]
    return combo(OD, (a1, .26, .70), (a2, .24, .68), (a3, .33, .80))


def clip_odachi_draw():
    # iaido: the sword sleeps at the left hip, one breath, then a single level cut through the target; the free hand flies back
    sheath = P(OD, **B((-.01, -.05, -.30), (26, 14), (24, 20)), **FEET((-.17, -.26), (.17, .24), 24, 6, 0, 14), **W(-.12, .32, .88, 158, -8, 40)); sheath.update(elbow_r=(.6, .6, -.6), clav_r=(0, 18), two_w=0.0, hand_l=(-.26, .16, .86), elbow_l=(-.8, -.7, -.3))
    cut = P(OD, **B((.01, .18, -.34), (-8, 13), (-16, 10)), **FEET((-.19, -.36, .03), (.17, .46), 6, 6, 0, 46), **W(.12, .80, 1.02, -6, 2, 14))
    cut.update(elbow_r=(1, 0, -.4), clav_r=(0, 14), two_w=0.0, hand_l=(-.36, .06, .92), elbow_l=(-.8, -.7, -.2))
    th = P(cut, **B((.02, .19, -.32), (-22, 11), (-44, 4), 4), **W(.50, .30, 1.20, -98, 18, 20)); th.update(elbow_r=(.8, -.5, -.4), hand_l=(-.36, .16, 1.00))
    keys = [(.18, sheath, "smooth"), (.26, P(sheath, pelvis=(-.01, -.06, -.33)), "linear"), (.32, cut, "in"), (.42, th, "out"), (.62, P(th, pelvis=(.02, .17, -.30)), "linear"),
            (.80, P(OD, **B((0, .08, -.18), (-28, 4), (-14, 4)), **dict(W(.28, .24, 1.16, -20, 30, 60), two_w=.6)), "smooth")]
    return skill(OD, keys, .32, 1.00)


def clip_odachi_dragon():
    # leap: Hit = take-off (the engine carries her for 0.36 s); the cut lands 0.43 s later
    coil = P(OD, **B((0, -.04, -.36), (-16, 14), (-14, 22)), **FEET((-.18, .18), (.19, -.14), -6, -26), **W(.20, .14, 1.02, -14, 96, 90)); coil.update(elbow_r=(1, -.6, -.1), elbow_l=(-1, -.2, -.5), clav_l=(0, 12))
    fly = P(OD, **B((0, .06, .24), (-10, -6), (-6, -18)), **W(.08, .20, 1.86, 0, 112, 90))
    fly.update(foot_l=(-.14, .18, A + .24), foot_r=(.15, -.16, A + .14), footrot_l=(0, 40, 0), footrot_r=(0, 56, 0), knee_l=(-.2, 1, .4), clav_r=(26, 0), clav_l=(26, 0), elbow_r=(1, .2, 0), elbow_l=(-1, .2, 0))
    apex = P(fly, **B((0, .12, .78), (-8, -10), (-4, -26)), **W(.05, .02, 2.40, 0, 148, 90)); apex.update(foot_l=(-.15, .24, 1.06), foot_r=(.15, -.26, .88), knee_r=(.2, 1, 0))
    cut = P(OD, **B((0, .16, -.44), (6, 22), (6, 36)), **FEET((-.20, .46), (.21, -.34, .03), -6, -22, 48), **W(.03, .44, .54, 0, -8, 90)); cut.update(clav_r=(0, 18), clav_l=(0, 18), elbow_r=(1, 0, -.2), elbow_l=(-1, 0, -.2))
    keys = [(.22, coil, "smooth"), (.30, fly, "snap"), (.50, apex, "out"), (.65, P(apex, **B((0, .16, .28), (0, 4), (0, 14)), **dict(W(.04, .40, 1.86, 0, 84, 90), foot_l=(-.18, .34, A + .34), foot_r=(.18, -.20, A + .30))), "in"), (.73, cut, "in"),
            (1.02, P(cut, **dict(W(.03, .43, .57, 0, -4, 90), pelvis=(0, .16, -.41))), "out")]
    return skill(OD, keys, .30, 1.40, angry(.2, 1.40, .8), extra=[("Impact", .73)])


def clip_odachi_cuts():
    # a storm of cuts on the spot: three crossing strokes while turning, then the blade is flicked clean
    f = FEET((-.20, .28), (.21, -.22), -4, -30, 10)
    a = P(OD, **B((0, .04, -.22), (24, 8), (30, 12)), **f, **W(-.15, .40, .84, 62, -26, 112)); a.update(elbow_r=(.8, .6, -.4), elbow_l=(-.8, -.5, -.6))
    b = P(OD, **B((0, .04, -.20), (-28, 6), (-32, 6)), **f, **W(.30, .28, 1.22, -76, 18, 40)); b.update(elbow_r=(.9, -.4, -.3), clav_l=(6, 12))
    m = lambda roll, yaw, u, ry=0: P(OD, **B((0, .06, -.22), (-2, 8), (0, 10)), **f, **dict(W(.05, .50, u, yaw, 2, roll), elbow_r=(1, 0, -.4), root_yaw=ry))
    keys = [(.14, P(OD, **B((.01, -.04, -.14), (-44, 2), (-26, 0)), **dict(W(.28, .04, 1.36, -80, 60, 110), clav_r=(16, 0), elbow_r=(1, -.2, 0))), "smooth"), (.21, m(125, 0, 1.08), "in"), (.28, a, "out"),
            (.36, m(40, 0, 1.06), "in"), (.43, b, "out"), (.53, m(80, -14, 1.04, 60), "smooth"), (.64, m(100, -8, 1.00, 215), "linear"), (.79, P(a, root_yaw=360), "smooth"),
            (.92, P(a, **dict(W(-.14, .38, .86, 58, -22, 110), root_yaw=360, pelvis=(0, .03, -.20))), "smooth")]
    return skill(OD, keys, .21, 1.24, angry(.1, 1.24, .6), end=P(OD, root_yaw=360))


# ================================================================================================ sylvan / glacia: bow in the left hand, right hand on the string
BW = P(GUARD, **B((0, 0, -.11), (-50, 2), (-10, 4)), **FEET((-.14, .28), (.16, -.24), -24, -70), **AIM(-.20, .34, 1.00, 6, -36, -26, "l"), **AIM(.06, .16, .96, 20, -34, 40))
BW.update(elbow_l=(-.7, -.3, -.8), fist_l=1.0, spread_l=0.0, elbow_r=(.8, -.8, -.6), fist_r=.8)


def bow_shot(pitch=0.0, cant=8.0, pel=(0, 0, -.13), feet=None, chest=(-30, 0), raise_t=.11, draw_t=.15, hold=.03, u=1.24):
    """nock on the way up, draw with the back, release (Hit), right hand springs back, bow rocks forward"""
    c, s_ = math.cos(math.radians(pitch)), math.sin(math.radians(pitch)); at = lambda d, rr, du=0.0: (rr, d * c - du * s_, u + pel[2] + .13 + d * s_ + du * c)
    feet = feet or FEET((-.15, .32), (.17, -.28), -26, -76); lean = -pitch * .30
    bow = lambda d, rr=-.05, cnt=cant: dict(grip_l=at(d, rr), aim_l=(0, pitch, cnt)); hand = lambda d, rr: dict(grip_r=at(d, rr, .01), aim_r=(0, pitch, -10))
    body = lambda f, hy, sy, du=0.0: B((pel[0], pel[1] + f, pel[2] + du), (hy, 2 + lean * .4), (sy, chest[1] + lean))
    nock = P(BW, **body(.02, -56, chest[0] * .4), **feet, **bow(.46), **hand(.20, -.02)); nock.update(elbow_r=(.9, -.3, -.3), elbow_l=(-.8, 0, -.8), clav_l=(0, 8))
    full = P(nock, **body(0, -62, chest[0]), **bow(.52), **hand(-.04, .08)); full.update(elbow_r=(.9, -1, .25), clav_l=(0, 14), clav_r=(2, -16))
    loose = P(full, **body(.02, -62, chest[0] - 4), **bow(.53, -.05, cant + 4)); loose.update(grip_r=at(-.14, .20, -.02), aim_r=(-30, pitch, -10), fist_r=.25, spread_r=.6, clav_r=(0, -22))
    after = P(loose, **body(.01, -60, chest[0] * .8), **bow(.50, -.06, cant + 22)); after.update(grip_r=at(-.16, .24, -.08))
    t = raise_t + draw_t
    return [(raise_t, nock, "smooth"), (t, full, "out"), (t + hold, full, "linear"), (t + hold + .035, loose, "snap"), (t + hold + .15, after, "out")], round(t + hold + .035, 3)


def clip_bow_basic():
    a1, h1 = bow_shot(); a2, h2 = bow_shot(cant=34, pel=(0, .04, -.24), feet=FEET((-.16, .40), (.18, -.32, .01), -24, -70, 12), raise_t=.10, draw_t=.14)
    a3, h3 = bow_shot(pitch=4, cant=0, pel=(0, -.03, -.08), chest=(-38, -4), feet=FEET((-.15, .34), (.17, -.28), -26, -76, 6), raise_t=.12, draw_t=.19, hold=.06)
    return combo(BW, (a1, h1, .64), (a2, h2, .62), (a3, h3, .78))


def clip_bow_skill():
    k, h = bow_shot(pitch=2, cant=14, pel=(0, -.02, -.26), chest=(-40, 2), feet=FEET((-.17, .44), (.19, -.40), -26, -78), raise_t=.19, draw_t=.17, hold=.06)
    first = (.09, P(BW, **B((0, .02, -.30), (-40, 10), (4, 16)), **FEET((-.16, .34), (.18, -.32), -26, -74), **AIM(-.10, .38, .86, 0, -50, 60, "l"), **AIM(.04, .24, .80, 20, -50, 40)), "smooth")
    return skill(BW, [first] + k + [(h + .30, P(k[-1][1], pelvis=(0, -.01, -.22)), "smooth")], h, 1.04)


def clip_bow_ult():
    # a low sweep with the bow, a springing half-step back, the arrow goes to the sky and the string sings
    low = P(BW, **B((-.01, .06, -.36), (-34, 14), (20, 26)), **FEET((-.17, .38), (.19, -.34), -24, -70, 10), **AIM(.06, .42, .74, -10, -50, 66, "l"), **AIM(.12, .26, .72, 20, -50, 40))
    hop = P(BW, **B((0, -.02, .08), (-56, -4), (-14, -10)), **FEET((-.14, .26, .12), (.16, -.20, .10), -26, -74, 34, 34), **AIM(-.10, .40, 1.46, 0, 40, 16, "l"), **AIM(.02, .16, 1.28, 10, 40, 0)); hop.update(clav_l=(8, 6))
    k, h = bow_shot(pitch=56, cant=8, pel=(0, -.04, -.20), chest=(-34, -6), feet=FEET((-.17, .40), (.19, -.38), -26, -78), raise_t=.50, draw_t=.18, hold=.07, u=1.22)
    keys = [(.18, low, "smooth"), (.36, hop, "out")] + k + [(h + .42, P(k[-1][1], pelvis=(0, -.03, -.18)), "smooth")]
    return skill(BW, keys, h, 1.50, angry(.4, 1.50, .3))


# ================================================================================================ nightshade: one straight blade in each hand (both blades on the thumb side)
TB = P(GUARD, **B((0, 0, -.20), (-30, 8), (-8, 12)), **FEET((-.17, .30), (.18, -.28), -14, -46, 14), **W(.26, .08, .98, -10, 10, 90), elbow_r=(.8, -.8, -.5), **W(-.14, .38, 1.08, 24, 34, -90, "l"), elbow_l=(-.6, -.2, -1))


def clip_twin_basic():
    h1 = P(TB, **B((0, .17, -.26), (14, 10), (16, 14)), **LUNGE, **W(.06, .56, 1.02, 4, 4, 140), **W(-.36, .10, 1.00, 60, 20, -90, "l")); h1.update(elbow_r=(1, 0, -.4), clav_r=(0, 16), elbow_l=(-.8, -.7, -.4))
    t1 = P(h1, **B((0, .17, -.26), (34, 10), (32, 14)), **W(-.22, .40, .82, 66, -34, 120)); t1.update(elbow_r=(.8, .6, -.4))
    a1 = [(.11, P(TB, **B((.01, -.05, -.21), (-46, 4), (-32, 2)), **dict(W(.38, -.08, 1.28, -100, 60, 120), elbow_r=(1, -.4, -.1), clav_r=(8, -8))), "smooth"), (.18, h1, "in"), (.26, t1, "out"), (.33, P(t1, **W(-.22, .38, .82, 72, -34, 120)), "smooth")]
    h2 = P(TB, **B((0, .18, -.26), (-10, 10), (-14, 13)), **STEP, **W(-.05, .56, 1.04, -4, 4, -140, "l"), **W(.34, .04, 1.00, -50, 10, 90)); h2.update(elbow_l=(-1, 0, -.4), clav_l=(0, 16), elbow_r=(.8, -.8, -.3))
    t2 = P(h2, **B((0, .18, -.25), (-30, 9), (-34, 12)), **W(.22, .40, .84, -66, -34, -120, "l")); t2.update(elbow_l=(-.8, .6, -.4))
    a2 = [(.12, P(TB, **B((-.01, .02, -.21), (30, 6), (32, 4)), **dict(W(-.38, .02, 1.28, 96, 60, -120, "l"), elbow_l=(-1, -.4, -.1), clav_l=(8, -8)), **W(.22, .24, .98, -10, 16, 90)), "smooth"), (.19, h2, "in"), (.27, t2, "out"), (.34, P(t2, **W(.22, .38, .84, -72, -34, -120, "l")), "smooth")]
    wide, x = twin_cross(); xl = P(x, **W(-.16, .42, .80, 82, -22, 130), **W(.16, .38, .88, -82, -22, -130, "l"))
    return combo(TB, (a1, .18, .56), (a2, .19, .58), ([(.16, wide, "smooth"), (.25, x, "in"), (.34, xl, "out"), (.42, P(xl, pelvis=(0, .19, -.30)), "smooth")], .25, .72))


def twin_cross():
    wide = P(TB, **B((0, -.03, -.08), (-4, -4), (0, -14)), **FEET((-.16, .26), (.17, -.18), -10, -34, 10), **W(.34, .08, 1.46, -50, 78, 110), **W(-.34, .10, 1.46, 50, 78, -110, "l")); wide.update(clav_r=(16, 0), elbow_r=(1, -.3, 0), clav_l=(16, 0), elbow_l=(-1, -.3, 0))
    x = P(TB, **B((0, .20, -.32), (6, 16), (4, 24)), **DEEP, **W(.06, .56, .98, 14, -2, 120), **W(-.06, .52, 1.06, -14, -2, -120, "l")); x.update(elbow_r=(1, 0, -.3), elbow_l=(-1, 0, -.3), clav_r=(0, 16), clav_l=(0, 16))
    return wide, x


def clip_twin_dash():
    coil = P(TB, **B((0, -.08, -.34), (-34, 16), (-10, 22)), **FEET((-.17, .28), (.18, -.34), -14, -50, 24), **W(.36, .00, .94, -84, 4, 90), **W(-.36, .04, .94, 84, 4, -90, "l")); coil.update(elbow_r=(.7, -1, 0), elbow_l=(-.7, -1, 0))
    hit = P(TB, **B((0, .27, -.34), (0, 22), (4, 18)), **DEEP, **W(.12, .68, 1.02, 6, 2, 70), **W(-.14, .64, .94, -6, 2, -70, "l")); hit.update(elbow_r=(1, 0, -.3), elbow_l=(-1, 0, -.3), clav_r=(0, 20), clav_l=(0, 20))
    out = P(hit, **B((0, .26, -.32), (0, 18), (0, 8)), **W(.48, .30, 1.04, -86, 6, 40), **W(-.48, .30, 1.00, 86, 6, -40, "l")); out.update(elbow_r=(.9, -.5, -.3), elbow_l=(-.9, -.5, -.3), clav_r=(0, 0), clav_l=(0, 0))
    return skill(TB, [(.14, coil, "smooth"), (.18, P(coil, pelvis=(0, -.10, -.36)), "smooth"), (.24, hit, "in"), (.34, out, "out"), (.50, P(out, pelvis=(0, .24, -.30)), "linear")], .24, .82)


def clip_twin_ult():
    # crossed blades, one low turn with both edges out, a last crossing cut
    cr = P(TB, **B((0, -.04, -.26), (-10, 10), (-4, 18)), **W(-.10, .34, 1.14, 40, 60, 90), **W(.10, .30, 1.12, -40, 60, -90, "l")); cr.update(elbow_r=(1, 0, -.6), elbow_l=(-1, 0, -.6))
    sp = P(TB, **B((0, .02, -.20), (0, 4), (0, 4), 6), **W(.44, .20, 1.08, -74, 2, 170), **W(-.44, .08, 1.04, 110, 2, 10, "l"))
    sp.update(foot_l=(-.07, .05, A), footrot_l=(0, 16, 0), foot_r=(.24, -.06, A + .07), footrot_r=(-8, 26, 0), elbow_r=(.9, -.3, -.4), elbow_l=(-.9, -.3, -.4))
    wide, x = twin_cross(); wide = P(wide, root_yaw=360); x = P(x, **B((0, .20, -.38), (6, 18), (4, 28)), **W(-.14, .44, .80, 78, -22, 130), **W(.14, .40, .86, -78, -22, -130, "l")); x["root_yaw"] = 360
    keys = [(.16, cr, "smooth"), (.27, P(sp, root_yaw=50), "smooth"), (.43, P(sp, root_yaw=180), "linear"), (.60, P(sp, root_yaw=315), "linear"), (.74, wide, "out"), (.85, x, "in"), (1.06, P(x, pelvis=(0, .19, -.35)), "out")]
    return skill(TB, keys, .25, 1.36, angry(.1, 1.36), end=P(TB, root_yaw=360), extra=[("Finish", .85)])


# ================================================================================================ tigra: claws worn on open hands, low feral stance
TG = P(GUARD, punch=0.0, **B((0, 0, -.22), (-26, 12), (-6, 18)), **FEET((-.21, .28), (.22, -.26), -10, -40, 16), hand_l=(-.16, .42, 1.02), hand_r=(.22, .28, 1.00))
TG.update(elbow_l=(-.9, -.3, -.4), elbow_r=(.9, -.4, -.4), fist_l=.42, fist_r=.42, spread_l=.9, spread_r=.9)


def clip_tiger_basic():
    h1 = P(TG, **B((0, .19, -.28), (20, 14), (22, 20)), **LUNGE, hand_r=(.06, .66, 1.04), elbow_r=(1, 0, -.1), clav_r=(0, 18), hand_l=(-.36, .06, .94), elbow_l=(-.9, -.8, -.1))
    t1 = P(h1, **B((0, .19, -.29), (36, 14), (36, 22)), hand_r=(-.20, .50, .80), elbow_r=(.8, .6, 0))
    a1 = [(.10, P(TG, **B((.01, -.05, -.20), (-42, 6), (-30, 4)), hand_r=(.40, -.06, 1.34), elbow_r=(1, -.5, .1), clav_r=(10, -8)), "smooth"), (.17, h1, "in"), (.24, t1, "out"), (.31, t1, "smooth")]
    h2 = P(TG, **B((0, .20, -.28), (-16, 14), (-18, 20)), **STEP, hand_l=(-.05, .66, 1.04), elbow_l=(-1, 0, -.1), clav_l=(0, 18), hand_r=(.38, .04, .94), elbow_r=(.9, -.8, -.1))
    t2 = P(h2, **B((0, .20, -.28), (-32, 14), (-34, 22)), hand_l=(.26, .40, .80), elbow_l=(-.8, .6, 0))
    a2 = [(.11, P(TG, **B((-.01, .02, -.20), (26, 6), (30, 4)), hand_l=(-.42, .00, 1.34), elbow_l=(-1, -.5, .1), clav_l=(10, -8)), "smooth"), (.18, h2, "in"), (.25, t2, "out"), (.32, t2, "smooth")]
    low = P(TG, **B((0, .04, -.40), (-8, 18), (-4, 32)), **FEET((-.22, .32), (.22, -.26), -10, -36, 20), hand_l=(-.32, -.04, .62), hand_r=(.32, -.04, .62), elbow_l=(-.9, -.8, .1), elbow_r=(.9, -.8, .1))
    rip = P(TG, **B((0, .20, -.10), (0, -2), (2, -6)), **LUNGE, hand_l=(-.12, .56, 1.34), hand_r=(.12, .58, 1.34), elbow_l=(-1, 0, -.6), elbow_r=(1, 0, -.6), clav_l=(10, 14), clav_r=(10, 14))
    top = P(rip, **B((0, .18, .00), (0, -8), (2, -18)), hand_l=(-.36, .20, 1.66), hand_r=(.36, .20, 1.66), elbow_l=(-1, -.2, -.2), elbow_r=(1, -.2, -.2), clav_l=(18, 0), clav_r=(18, 0))
    a3 = [(.14, low, "smooth"), (.22, rip, "in"), (.31, top, "out"), (.40, P(top, pelvis=(0, .16, -.03)), "smooth")]
    return combo(TG, (a1, .17, .55), (a2, .18, .56), (a3, .22, .70))


def clip_tiger_pounce():
    crouch = P(TG, **B((0, -.10, -.44), (-6, 24), (0, 34)), **FEET((-.22, .24), (.23, -.28), -6, -30, 30, 10), hand_l=(-.20, .40, .40), hand_r=(.22, .36, .40), elbow_l=(-1, -.2, .3), elbow_r=(1, -.2, .3))
    leap = P(TG, **B((0, .22, .04), (0, 34), (0, 4)), foot_l=(-.15, -.12, A + .30), foot_r=(.16, -.40, A + .22), footrot_l=(0, 50, 0), footrot_r=(0, 64, 0), knee_l=(-.4, 1, .4), hand_l=(-.21, .74, 1.36), hand_r=(.21, .76, 1.36), elbow_l=(-1, 0, 0), elbow_r=(1, 0, 0), clav_l=(10, 18), clav_r=(10, 18))
    land = P(TG, **B((0, .20, -.42), (0, 20), (0, 34)), **FEET((-.22, .42), (.23, -.22, .03), -6, -24, 34), hand_l=(-.19, .72, .54), hand_r=(.21, .68, .52), elbow_l=(-1, 0, .1), elbow_r=(1, 0, .1), clav_l=(0, 16), clav_r=(0, 16))
    return skill(TG, [(.17, crouch, "smooth"), (.25, leap, "snap"), (.38, P(leap, **B((0, .24, .02), (0, 26), (0, 14)), hand_l=(-.21, .72, 1.12), hand_r=(.21, .74, 1.12), foot_l=(-.17, .16, A + .22)), "linear"), (.47, land, "in"), (.62, P(land, pelvis=(0, .19, -.39)), "out")], .25, .94)


def clip_tiger_ult():
    # the beast wakes: folds, roars with the claws open to the sky, then four rakes and a double rip
    fold = P(TG, **B((0, -.04, -.40), (0, 18), (0, 36)), **FEET((-.24, .18), (.24, -.14), 0, -24, 10), hand_l=(-.19, .42, .86), hand_r=(.19, .44, .86), elbow_l=(-1, -.1, -.2), elbow_r=(1, -.1, -.2))
    roar = P(TG, **B((0, .04, -.16), (0, -4), (0, -22)), **FEET((-.26, .20), (.26, -.14), 4, -26), hand_l=(-.46, .22, 1.30), hand_r=(.46, .22, 1.30), elbow_l=(-1, -.5, -.6), elbow_r=(1, -.5, -.6), clav_l=(8, -4), clav_r=(8, -4))
    roar.update(fist_l=.3, fist_r=.3, spread_l=1.0, spread_r=1.0)
    R = P(TG, **B((0, .14, -.28), (22, 12), (26, 20)), **LUNGE, hand_r=(-.14, .58, .94), elbow_r=(1, .3, -.1), clav_r=(0, 18), hand_l=(-.40, .12, 1.22), elbow_l=(-1, -.5, 0))
    L = P(TG, **B((0, .14, -.28), (-20, 12), (-24, 20)), **LUNGE, hand_l=(.14, .58, .94), elbow_l=(-1, .3, -.1), clav_l=(0, 18), hand_r=(.40, .12, 1.22), elbow_r=(1, -.5, 0))
    top = P(TG, **B((0, .02, -.06), (0, -6), (0, -20)), **FEET((-.18, .34), (.19, -.24), -8, -24, 20), hand_l=(-.30, .16, 1.64), hand_r=(.30, .16, 1.64), elbow_l=(-1, -.2, 0), elbow_r=(1, -.2, 0), clav_l=(20, 0), clav_r=(20, 0))
    rip = P(TG, **B((0, .20, -.42), (0, 20), (0, 36)), **DEEP, hand_l=(-.20, .70, .60), hand_r=(.21, .68, .60), elbow_l=(-1, 0, .1), elbow_r=(1, 0, .1), clav_l=(0, 16), clav_r=(0, 16))
    keys = [(.16, fold, "smooth"), (.26, roar, "snap"), (.42, P(roar, pelvis=(0, .04, -.18)), "linear"), (.52, R, "in"), (.61, L, "smooth"), (.70, R, "smooth"), (.79, L, "smooth"), (.89, top, "smooth"), (.97, rip, "in"), (1.14, P(rip, pelvis=(0, .19, -.39)), "out")]
    return skill(TG, keys, .26, 1.42, angry(.16, 1.42, 1.0), extra=[("Finish", .97)])


# ================================================================================================ maverick: a revolver in each hand
RV = P(GUARD, **B((0, 0, -.06), (-18, 0), (-6, 0)), **FEET((-.17, .16), (.17, -.14), 2, -38), **AIM(.28, .10, .94, -4, -40, 6), elbow_r=(.7, -1, -.5), **AIM(-.27, .16, .96, 4, -30, -6, "l"), elbow_l=(-.7, -1, -.5))


def fire(aim, s, t, kick=.07, lift=26):
    """one revolver shot: the muzzle climbs, the elbow gives"""
    r, f, u = aim["grip_" + s]; y, p, c = aim["aim_" + s]; rec = P(aim, **{"grip_" + s: (r, f - kick, u + kick * .6), "aim_" + s: (y, p + lift, c)}); rec["spine"] = (aim["spine"][0], aim["spine"][1] - 4, aim["spine"][2])
    return [(t, aim, "snap"), (t + .06, rec, "snap")]


def clip_pistol_basic():
    r = P(RV, **B((0, .04, -.10), (18, 3), (30, 2)), **FEET((-.17, .18), (.17, -.16), -2, -28, 12), **AIM(.10, .52, 1.26, 0, 0, 0), **AIM(-.28, .10, .98, 6, -34, -6, "l")); r.update(elbow_r=(.8, 0, -.8), clav_r=(2, 14))
    a1 = [(.10, P(RV, **B((0, -.01, -.08), (-24, 0), (-14, 0)), **AIM(.22, .18, 1.16, 0, 30, 0)), "smooth")] + fire(r, "r", .17) + [(.36, P(r, **AIM(.12, .48, 1.24, 0, 6, 0)), "out")]
    l = P(RV, **B((0, .05, -.11), (-36, 3), (-30, 2)), **FEET((-.17, .20), (.17, -.16), -16, -44), **AIM(-.06, .54, 1.26, 0, 0, 0, "l"), **AIM(.28, .04, .98, -6, -34, 6)); l.update(elbow_l=(-.8, 0, -.8), clav_l=(2, 14))
    a2 = [(.10, P(RV, **B((0, -.01, -.08), (-6, 0), (10, 0)), **AIM(-.22, .22, 1.16, 0, 30, 0, "l")), "smooth")] + fire(l, "l", .17) + [(.36, P(l, **AIM(-.08, .50, 1.24, 0, 6, 0, "l")), "out")]
    b = P(RV, **B((0, .06, -.15), (-10, 5), (-2, 4)), **FEET((-.18, .26), (.18, -.22), -6, -36, 8), **AIM(.11, .50, 1.22, 0, 0, 12), **AIM(-.11, .52, 1.22, 0, 0, -12, "l")); b.update(elbow_r=(.9, 0, -.7), elbow_l=(-.9, 0, -.7), clav_r=(2, 14), clav_l=(2, 14))
    rec = P(fire(b, "r", .20)[1][1], grip_l=(-.11, .45, 1.26), aim_l=(0, 26, -12), pelvis=(0, .02, -.16))
    a3 = [(.12, P(RV, **B((0, -.02, -.08), (-12, -2), (0, -6)), **AIM(.18, .20, 1.36, 0, 62, 0), **AIM(-.18, .22, 1.36, 0, 62, 0, "l"), clav_r=(8, 0), clav_l=(8, 0)), "smooth"), (.20, b, "snap"), (.27, rec, "snap"), (.42, P(b, pelvis=(0, .04, -.13)), "out")]
    return combo(RV, (a1, .17, .58), (a2, .17, .58), (a3, .20, .70))


def clip_pistol_fan():
    # drops low and crosses the guns: right, left, right, left, then flicks the smoke away
    x = P(RV, **B((0, .08, -.30), (-18, 10), (0, 10)), **FEET((-.21, .34), (.21, -.30), -8, -42, 14), **AIM(.07, .54, 1.06, 0, 0, 30), **AIM(-.07, .56, 1.04, 0, 0, -30, "l")); x.update(elbow_r=(1, 0, -.3), elbow_l=(-1, 0, -.3), clav_r=(0, 16), clav_l=(0, 16))
    kr = P(x, **dict(AIM(.09, .46, 1.11, -2, 24, 30), pelvis=(.01, .06, -.31))); kl = P(x, **dict(AIM(-.09, .48, 1.09, 2, 24, -30, "l"), pelvis=(-.01, .06, -.31)))
    keys = [(.12, P(RV, **B((0, -.04, -.22), (-24, 6), (-4, 8)), **AIM(.30, .02, .92, -10, 10, 20), **AIM(-.30, .06, .92, 10, 10, -20, "l")), "smooth"), (.20, x, "snap"), (.25, kr, "snap"), (.31, kl, "smooth"), (.37, kr, "smooth"), (.43, kl, "smooth"),
            (.58, P(RV, **B((0, .02, -.12), (-18, 0), (-2, -4)), **AIM(.18, .24, 1.30, 0, 66, 0), **AIM(-.18, .26, 1.30, 0, 66, 0, "l")), "out")]
    return skill(RV, keys, .20, .86)


def clip_pistol_ult():
    # bullet storm: arms open, one full turn firing outwards, then both guns on the last target
    op = P(RV, **B((0, 0, -.12), (0, 0), (0, -4)), **AIM(.46, .16, 1.20, -74, 2, 0), **AIM(-.46, .16, 1.20, 74, 2, 0, "l"))
    op.update(foot_l=(-.07, .05, A), footrot_l=(0, 14, 0), foot_r=(.20, -.06, A + .05), footrot_r=(-8, 24, 0), elbow_r=(.8, -.5, -.6), elbow_l=(-.8, -.5, -.6), clav_r=(4, 0), clav_l=(4, 0))
    k = lambda y, s: P(op, root_yaw=y, **({"grip_r": (.40, .16, 1.26), "aim_r": (-74, 26, 0)} if s else {"grip_l": (-.40, .16, 1.26), "aim_l": (74, 26, 0)}))
    b = P(RV, **B((0, .08, -.20), (-14, 6), (-2, 6)), **FEET((-.19, .32), (.19, -.28), -6, -40, 10), **AIM(.08, .54, 1.18, 0, 0, 14), **AIM(-.08, .56, 1.18, 0, 0, -14, "l")); b.update(root_yaw=360, elbow_r=(.9, 0, -.6), elbow_l=(-.9, 0, -.6), clav_r=(0, 16), clav_l=(0, 16))
    rec = P(b, **B((0, .00, -.24), (-16, -2), (-2, -8)), **AIM(.12, .40, 1.30, 0, 44, 14), **AIM(-.12, .42, 1.30, 0, 44, -14, "l"))
    c = P(RV, **B((0, -.02, -.20), (-30, 6), (-12, 8)), **AIM(-.06, .30, 1.12, 40, 40, 0), **AIM(.06, .34, 1.10, -40, 40, 0, "l")); c.update(root_yaw=-20, elbow_r=(1, 0, -.6), elbow_l=(-1, 0, -.6))
    keys = [(.16, c, "smooth"), (.26, P(op, root_yaw=30), "snap"), (.33, k(95, 1), "linear"), (.40, k(160, 0), "linear"), (.47, k(225, 1), "linear"), (.54, k(290, 0), "linear"), (.66, b, "out"), (.78, b, "linear"), (.84, rec, "snap"), (1.02, P(b, pelvis=(0, .05, -.18)), "out")]
    return skill(RV, keys, .26, 1.34, angry(.16, 1.34), end=P(RV, root_yaw=360), extra=[("Finish", .78)])


# ================================================================================================ pulsar: plasma rifle, shoulder weapon
RF = P(GUARD, **B((0, 0, -.06), (-30, 1), (2, 1)), **FEET((-.12, .22), (.13, -.18), -12, -44), rifle=1.0, fore=(.30, .11), elbow_r=(.9, -.8, -.6), elbow_l=(-.7, -.2, -1), **AIM(.17, .12, 1.02, 26, -26, 4))
RA = P(RF, **B((0, .03, -.10), (-42, 4), (8, 5)), **FEET((-.14, .30), (.16, -.26), -12, -50), **AIM(.12, .14, 1.13, 0, 0, 0)); RA.update(clav_r=(2, 4), clav_l=(2, 12))


def clip_rifle_basic():
    rd = P(RA, **dict(AIM(.14, .13, 1.09, 8, -8, 2), pelvis=(0, .01, -.08)))
    sh = lambda aim, t, k, l, b: [(t - .07, rd, "smooth")] + shoot(aim, k, l, b, t)
    lo = P(RA, **B((0, .04, -.16), (-42, 6), (10, 7)), **AIM(.12, .14, 1.07, 0, 0, 0))
    return combo(RF, (sh(RA, .17, .05, 6, .03), .17, .58), (sh(lo, .17, .05, 7, .03), .17, .58), (sh(P(lo, **FEET((-.15, .38), (.17, -.32), -12, -50)), .22, .08, 12, .07), .22, .70))


def clip_rifle_skill():
    ch = P(RA, **B((0, .00, -.22), (-44, 8), (10, 8)), **FEET((-.16, .38), (.18, -.34), -12, -52), **AIM(.13, .10, 1.00, 0, 2, 0))
    keys = [(.14, P(ch, **dict(AIM(.15, .06, 1.00, 0, 12, 6), pelvis=(0, -.04, -.20))), "smooth"), (.24, ch, "smooth")] + shoot(P(ch, pelvis=(0, .05, -.23), grip_r=(.13, .15, 1.00)), .11, 18, .11, .30) + [(.66, P(ch, pelvis=(0, .01, -.16)), "smooth")]
    return skill(RF, keys, .30, .92)


def clip_rifle_ult():
    # drops on one knee, charges against the shoulder, holds a long beam that pushes her back, muzzle up at the end
    kn = P(RA, **B((0, .04, -.44), (-40, 6), (8, 8)), **FEET((-.15, .38), (.18, -.26, .02), -10, -46, 62), knee_r=(.3, 1, -1.0), **AIM(.12, .16, .80, 0, 0, 0))
    s = lambda dy, dz, a: P(kn, **dict(AIM(.12 + .003 * a, .15 + dy, .80 + dz, .6 * a, 1.5 + a, 0), pelvis=(.004 * a, .04 + dy, -.45 + dz)))
    keys = [(.22, P(kn, **dict(AIM(.14, .12, .94, 0, 22, 4), pelvis=(0, .02, -.34))), "smooth"), (.36, kn, "smooth"), (.44, P(kn, pelvis=(0, .06, -.45)), "smooth"), (.50, s(-.05, .0, 1), "snap"), (.56, s(-.03, .0, -1), "linear"), (.62, s(-.05, .005, 1), "linear"),
            (.68, s(-.035, 0, -1), "linear"), (.74, s(-.055, .005, 1), "linear"), (.80, s(-.04, 0, 0), "linear"), (.92, P(kn, **B((0, -.04, -.42), (-42, -2), (6, -4)), **AIM(.15, .08, .86, 0, 34, 4)), "out"), (1.14, P(RF, **B((0, .02, -.2), (-34, 4), (4, 4)), **AIM(.15, .13, .98, 10, 0, 4)), "smooth")]
    return skill(RF, keys, .44, 1.44, angry(.3, 1.44, .3))


# ================================================================================================ stella / ember: wand or short staff in the right hand, the left hand shapes the spell
WD = P(GUARD, **B((0, 0, -.05), (-22, 0), (-8, 0)), **FEET((-.08, .20), (.09, -.14), -8, -42), **W(.27, .18, 1.06, -8, 52, 90), elbow_r=(.5, -.7, -1), **HL(-.22, .28, 1.04, (-.7, -.3, -1), .15, .6))
IDLE_EMBER = P(WD, **B((.02, 0, -.06), (-28, 0), (-2, -3), 3), **FEET((-.16, .18), (.09, -.12), 4, -48), **W(.30, .10, 1.02, -30, 66, 90), **HL(-.26, .16, 1.10, (-.9, -.5, -.6), .1, .7))


def clip_wand_basic():
    h1 = P(WD, **B((0, .13, -.16), (14, 5), (22, 7)), **LUNGE, **W(.10, .54, 1.12, 2, 18, 110), **HL(-.40, -.04, 1.10, (-.8, -.6, -.4), .1, .7)); h1.update(elbow_r=(.8, 0, -.8), clav_r=(0, 16))
    a1 = [(.13, P(WD, **B((.01, -.05, -.08), (-40, -2), (-28, -5)), **dict(W(.30, .00, 1.34, -30, 106, 100), clav_r=(12, -6), elbow_r=(.9, -.5, -.4)), **HL(-.10, .42, 1.14, (-.7, 0, -1), .1, .7)), "smooth"), (.22, h1, "in"), (.36, P(h1, **dict(W(.08, .53, 1.10, 8, 8, 110), pelvis=(0, .12, -.14))), "out")]
    h2 = P(WD, **B((0, .12, -.14), (-18, 4), (-12, 2)), **STEP, **W(.18, .52, 1.18, -8, 22, 30), **HL(-.38, .06, 1.02, (-.8, -.6, -.4), .1, .7)); h2.update(elbow_r=(.9, 0, -.6), clav_r=(4, 8))
    a2 = [(.14, P(WD, **B((-.01, .00, -.12), (24, 3), (28, 6)), **FEET((-.11, .14), (.12, .04), 0, -8), **dict(W(-.16, .28, 1.06, 96, 14, 40), elbow_r=(.7, .6, -.7), clav_r=(0, 16)), **HL(-.26, .18, 1.16, (-.8, -.4, -.8), .1, .7)), "smooth"),
          (.23, h2, "in"), (.33, P(h2, **B((.01, .11, -.12), (-28, 2), (-24, -2)), **W(.36, .28, 1.26, -60, 34, 30)), "out")]
    up = P(WD, **B((0, -.03, .02), (-14, -4), (-8, -14)), **FEET((-.08, .16), (.09, -.10), -6, -36, 10), **W(.14, .16, 1.58, 0, 100, 90), **HL(-.18, .22, 1.50, (-1, 0, -.2), .05, .9)); up.update(clav_r=(22, 0), elbow_r=(1, 0, -.2), clav_l=(16, 0))
    dn = P(WD, **B((0, .16, -.26), (6, 13), (8, 18)), **LUNGE, **W(.09, .56, 1.00, 0, 8, 90), **HL(-.14, .54, 1.06, (-1, 0, -.5), .0, .9)); dn.update(elbow_r=(.9, 0, -.5), clav_r=(0, 16), clav_l=(0, 14))
    a3 = [(.17, up, "smooth"), (.21, up, "smooth"), (.29, dn, "in"), (.44, P(dn, pelvis=(0, .15, -.24)), "out")]
    return combo(WD, (a1, .22, .64), (a2, .23, .64), (a3, .29, .78))


def clip_wand_skill():
    # draws a circle in front of her, both hands close on it and push it out
    c1 = P(WD, **B((.01, -.04, -.08), (-34, -1), (-20, -3)), **W(.34, .18, 1.40, -40, 70, 60), clav_r=(12, 0), **HL(-.14, .40, 1.10, (-.8, 0, -1), .05, .9))
    c2 = P(WD, **B((0, -.04, -.18), (-6, 5), (6, 8)), **W(-.04, .34, .98, 60, 40, 90), **HL(-.28, .22, 1.22, (-1, -.2, -.5), .05, .9)); c2.update(elbow_r=(1, .1, -.6), clav_r=(0, 12))
    out = P(WD, **B((0, .17, -.20), (2, 8), (6, 10)), **LUNGE, **W(.12, .60, 1.14, 0, 26, 90), **HL(-.10, .62, 1.14, (-1, 0, -.6), 0, 1.0)); out.update(elbow_r=(.9, 0, -.6), clav_r=(0, 18), clav_l=(0, 18))
    return skill(WD, [(.14, c1, "smooth"), (.24, c2, "smooth"), (.34, out, "in"), (.56, P(out, pelvis=(0, .18, -.21)), "linear")], .34, .94)


def clip_wand_ult():
    # rises on her toes with the wand in both hands, arches back, and brings the sky down
    gat = P(WD, **B((0, -.02, -.22), (-6, 8), (-2, 18)), **FEET((-.10, .16), (.11, -.10), -6, -34), **W(.06, .34, .94, 0, 74, 90)); gat.update(elbow_r=(1, 0, -.5), two=-.11, two_w=1.0, fist_l=1.0, spread_l=0.0, elbow_l=(-1, 0, -.5))
    up = P(gat, **B((0, .00, .06), (-4, -4), (0, -16)), **FEET((-.08, .12, .03), (.09, -.07, .03), -4, -30, 32, 30), **W(.03, .20, 1.64, 0, 94, 90)); up.update(clav_r=(26, 0), clav_l=(26, 0), elbow_r=(1, .1, -.1), elbow_l=(-1, .1, -.1))
    dn = P(gat, **B((0, .16, -.36), (4, 16), (4, 28)), **DEEP, **W(.03, .56, .84, 0, 6, 90)); dn.update(clav_r=(0, 18), clav_l=(0, 18), elbow_r=(1, 0, -.3), elbow_l=(-1, 0, -.3))
    g = P(WD, two=-.11, two_w=0.0)
    keys = [(.18, gat, "smooth"), (.36, up, "out"), (.50, P(up, **B((0, -.02, .07), (-4, -5), (0, -20)), **W(.03, .14, 1.64, 0, 106, 90)), "smooth"), (.59, dn, "in"), (.88, P(dn, pelvis=(0, .15, -.33)), "out"), (1.06, P(g, **B((0, .06, -.14), (-14, 4), (-4, 6)), **W(.18, .36, 1.00, -4, 34, 90)), "smooth")]
    return skill(g, keys, .59, 1.34, angry(.3, 1.34, .4))


# ================================================================================================ jade: orb staff, calm dancer
JD = P(GUARD, **B((0, 0, -.04), (-20, 0), (-6, 0)), **FEET((-.09, .18), (.10, -.12), -6, -42), **W(.30, .20, 1.08, 4, 76, 90), elbow_r=(.4, -.7, -1), **HL(-.14, .30, 1.12, (-.8, -.1, -1), .1, .5))


def clip_spirit_basic():
    h1 = P(JD, **B((0, .11, -.14), (12, 4), (20, 6)), **LUNGE, **W(.14, .52, 1.14, 4, 30, 130), **HL(-.42, .02, 1.16, (-.8, -.5, -.4), .1, .6)); h1.update(elbow_r=(.8, 0, -.8), clav_r=(0, 14))
    a1 = [(.14, P(JD, **B((.01, -.04, -.08), (-36, 0), (-28, -2)), **dict(W(.40, .00, 1.14, -96, 42, 130), elbow_r=(.8, -.6, -.6)), **HL(-.06, .42, 1.16, (-.7, 0, -1), .1, .6)), "smooth"), (.24, h1, "in"), (.36, P(h1, **B((0, .11, -.13), (22, 4), (28, 6)), **W(-.04, .50, 1.16, 38, 34, 140)), "out")]
    h2 = P(JD, **B((0, .10, -.12), (-20, 3), (-10, 2)), **STEP, **HL(-.02, .58, 1.18, (-1, 0, -.7), .0, .8), **W(.36, .10, 1.10, -40, 60, 90)); h2.update(clav_l=(2, 16), elbow_r=(.7, -.7, -.6))
    a2 = [(.14, P(JD, **B((-.01, -.02, -.12), (14, 2), (20, 4)), **HL(-.32, .10, 1.06, (-.7, -.9, -.4), .3, .4), **W(.24, .32, 1.12, 14, 66, 90)), "smooth"), (.23, h2, "in"), (.38, P(h2, pelvis=(0, .10, -.10)), "linear")]
    pl = P(JD, **B((0, .14, -.22), (4, 10), (6, 12)), **LUNGE, **W(.14, .50, .94, 0, 64, 90), **HL(-.40, .24, 1.22, (-1, -.2, -.5), .0, .9)); pl.update(elbow_r=(.9, 0, -.5), clav_r=(0, 14))
    up = P(JD, **B((0, -.02, .01), (-14, -3), (-6, -10)), **FEET((-.08, .16), (.09, -.08), -6, -36, 8), **W(.18, .22, 1.46, 0, 84, 90), **HL(-.26, .26, 1.40, (-1, 0, -.4), .0, .8)); up.update(clav_r=(20, 0), elbow_r=(1, 0, -.3), clav_l=(12, 0))
    return combo(JD, (a1, .24, .68), (a2, .23, .64), ([(.17, up, "smooth"), (.27, pl, "in"), (.44, P(pl, pelvis=(0, .13, -.20)), "out")], .27, .80))


def clip_spirit_skill():
    # a slow half circle of the staff, the free hand gathers and opens towards the friends
    g = P(JD, **B((0, -.03, -.16), (-28, 4), (-14, 8)), **W(.36, .16, 1.06, -60, 50, 100), **HL(-.02, .28, .98, (-1, 0, -.5), .3, .4))
    o = P(JD, **B((0, .08, -.06), (2, -1), (6, -10)), **FEET((-.12, .28), (.13, -.16), -6, -34, 14), **W(.24, .40, 1.28, 0, 78, 90), **HL(-.36, .40, 1.34, (-1, -.1, -.6), .0, 1.0)); o.update(elbow_r=(.9, 0, -.6), clav_r=(10, 8), clav_l=(10, 6))
    return skill(JD, [(.18, g, "smooth"), (.34, o, "out"), (.62, P(o, pelvis=(0, .08, -.07)), "linear")], .32, .98, [(0.0, {}), (.3, {"Fcl_ALL_Joy": .5}), (.7, {"Fcl_ALL_Joy": .5}), (.98, {})])


def clip_spirit_ult():
    # turns once with the staff out, lifts it high, plants it, arms open: the spirits answer
    sp = P(JD, **B((0, 0, -.12), (0, 2), (0, 2), 4), **W(.42, .18, 1.12, -70, 20, 140), **HL(-.44, .10, 1.16, (-.8, -.4, -.5), .05, .8)); sp.update(foot_l=(-.06, .05, A), footrot_l=(0, 14, 0), foot_r=(.16, -.06, A + .05), footrot_r=(-8, 24, 0), elbow_r=(.7, -.4, -.8))
    up = P(JD, **B((0, .00, .04), (-8, -4), (-2, -14)), **FEET((-.09, .14, .02), (.10, -.08, .02), -4, -32, 26, 22), **W(.14, .26, 1.60, 0, 88, 90), **HL(-.18, .30, 1.54, (-1, 0, -.2), .0, 1.0)); up.update(root_yaw=360, clav_r=(24, 4), elbow_r=(1, 0, -.2), clav_l=(20, 4))
    pl = P(JD, **B((0, .06, -.24), (0, 8), (0, 12)), **FEET((-.17, .24), (.18, -.14), -2, -30, 8), **W(.16, .44, .92, 0, 88, 90), **HL(-.34, .34, 1.06, (-1, -.2, -.4), .1, .8)); pl.update(root_yaw=360, elbow_r=(1, 0, -.4), clav_r=(0, 12))
    op = P(pl, **B((0, .04, -.14), (0, 0), (0, -12)), **W(.24, .40, 1.00, 0, 88, 90), **HL(-.46, .20, 1.40, (-1, -.3, -.5), .0, 1.0)); op.update(clav_l=(12, 0))
    keys = [(.12, P(JD, root_yaw=-24, **B((0, -.02, -.16), (-30, 4), (-16, 6)), **W(.38, .06, 1.08, -100, 30, 130)), "smooth"), (.23, P(sp, root_yaw=80), "smooth"), (.35, P(sp, root_yaw=235), "linear"), (.47, up, "out"), (.54, up, "linear"), (.62, pl, "in"), (.78, op, "out"), (1.08, P(op, pelvis=(0, .04, -.12)), "linear")]
    return skill(JD, keys, .62, 1.44, [(0.0, {}), (.4, {"Fcl_ALL_Joy": .4}), (1.1, {"Fcl_ALL_Joy": .4}), (1.44, {})], end=P(JD, root_yaw=360))


# ================================================================================================ raven: spear, right hand at the rear, left hand leads towards the point
SP = P(GUARD, **B((0, 0, -.16), (-44, 5), (-10, 6)), **FEET((-.17, .32), (.18, -.28), -18, -62), two=.40, two_w=1.0, **W(.30, -.08, .90, 16, -3, 90), elbow_r=(.6, -1, -.7), elbow_l=(-.7, -.1, -1))


def clip_spear_basic():
    # the fists never turn over on the shaft: it slides through the leading hand, the hips and the rear elbow do the work
    dr = P(SP, **B((.01, -.09, -.19), (-56, 4), (-24, 4)), **W(.30, -.24, 1.00, 14, -1, 90), clav_r=(0, -10))
    hit = P(SP, **B((0, .17, -.26), (-18, 10), (0, 12)), **LUNGE, **W(.20, .26, 1.00, 10, 2, 90)); hit.update(elbow_r=(1, -.6, -.2), clav_r=(0, 14), clav_l=(0, 12))
    a1 = [(.12, dr, "smooth"), (.21, hit, "smooth"), (.30, P(hit, pelvis=(0, .19, -.27)), "out"), (.42, P(SP, **B((0, .06, -.19), (-38, 6), (-6, 7)), **W(.26, .02, .98, 12, -2, 90)), "smooth")]
    # 2: sweep from the right with the head, hips first
    c = P(SP, **B((.01, -.04, -.18), (-56, 3), (-34, 2)), **W(.30, -.14, 1.04, -30, 10, 90)); c.update(elbow_r=(.8, -.7, -.3))
    s1 = P(SP, **B((0, .13, -.24), (4, 8), (6, 12)), **LUNGE, **W(.20, .20, 1.00, 10, 0, 90)); s1.update(elbow_r=(1, -.4, -.3), clav_r=(0, 10))
    s2 = P(s1, **B((-.01, .13, -.23), (26, 7), (30, 10)), **W(.10, .32, 1.02, 54, -4, 90)); s2.update(elbow_r=(1, -.1, -.3))
    a2 = [(.14, c, "smooth"), (.25, s1, "smooth"), (.35, s2, "out"), (.43, P(s2, **W(.10, .30, 1.03, 58, -2, 90)), "smooth")]
    # 3: the point goes up past the shoulder and is driven down with the whole weight
    top = P(SP, **B((0, -.04, .00), (-32, -4), (-20, -12)), **FEET((-.15, .26), (.17, -.16), -14, -52, 8), **W(.26, .00, 1.14, 10, 56, 90)); top.update(clav_r=(6, 0), clav_l=(16, 0), elbow_r=(1, -.5, -.3), elbow_l=(-1, .1, -.3))
    dn = P(SP, **B((0, .18, -.34), (-12, 15), (2, 22)), **DEEP, **W(.22, .12, .80, 10, -8, 90)); dn.update(elbow_r=(.8, -1, 0), clav_r=(0, 6), clav_l=(0, 14))
    a3 = [(.17, top, "smooth"), (.20, top, "smooth"), (.31, dn, "smooth"), (.45, P(dn, **dict(W(.22, .11, .82, 10, -4, 90), pelvis=(0, .18, -.31))), "out")]
    return combo(SP, (a1, .21, .60), (a2, .25, .68), (a3, .31, .78))


def clip_spear_sweep():
    # the spear stays out in front of the hips, the whole body carries it round once; a thrust ends the turn
    lv = P(SP, **B((0, .02, -.22), (-24, 6), (-10, 10), 6), **W(.26, .08, .98, 4, -3, 90)); lv.update(foot_l=(-.07, .06, A), footrot_l=(0, 14, 0), foot_r=(.26, -.08, A + .05), footrot_r=(-10, 26, 0), elbow_r=(1, -.6, -.3))
    dr = P(SP, **B((.01, -.06, -.22), (-54, 5), (-22, 6)), **W(.30, -.20, .98, 12, 0, 90)); dr.update(root_yaw=360, clav_r=(0, -8))
    th = P(SP, **B((0, .18, -.28), (-18, 11), (0, 13)), **LUNGE, **W(.20, .26, .98, 10, 2, 90)); th.update(root_yaw=360, elbow_r=(1, -.6, -.2), clav_r=(0, 14))
    c = P(SP, **B((.01, -.05, -.24), (-54, 6), (-32, 8)), **W(.30, -.14, 1.00, -26, 6, 90)); c.update(root_yaw=-24, elbow_r=(.8, -.7, -.3))
    keys = [(.14, c, "smooth"), (.25, P(lv, root_yaw=60), "in"), (.37, P(lv, root_yaw=205), "linear"), (.48, P(lv, root_yaw=330), "linear"), (.57, dr, "out"), (.66, th, "smooth"), (.78, P(th, pelvis=(0, .19, -.28)), "linear")]
    return skill(SP, keys, .26, 1.08, end=P(SP, root_yaw=360), extra=[("Finish", .66)])


def clip_spear_ult():
    # both hands lift the spear crosswise above her head, one slow turn (ravens gather), then the point is driven into the ground
    hi = P(SP, **B((0, .0, .02), (-10, -3), (-4, -8)), **FEET((-.15, .20), (.16, -.12), -8, -40), **W(.20, .20, 1.50, 66, 4, 180)); hi.update(clav_r=(20, 0), clav_l=(20, 0), elbow_r=(1, -.1, -.4), elbow_l=(-1, 0, -.4))
    st = P(SP, **B((0, -.02, .02), (-34, -4), (-16, -12)), **FEET((-.15, .24), (.16, -.14), -8, -44, 12), **W(.26, .00, 1.24, 16, 40, 120)); st.update(root_yaw=360, clav_r=(10, 0), clav_l=(16, 0), elbow_r=(1, -.5, -.3), elbow_l=(-1, .1, -.3))
    dn = P(SP, **B((0, .16, -.46), (-10, 18), (0, 32)), **FEET((-.19, .48), (.20, -.34, .03), -10, -30, 54), **W(.22, .12, .72, 10, -26, 90)); dn.update(root_yaw=360, elbow_r=(.8, -1, .1), clav_r=(0, 6), clav_l=(0, 14))
    keys = [(.18, P(hi, root_yaw=20), "smooth"), (.32, P(hi, root_yaw=170), "linear"), (.43, P(hi, root_yaw=290), "linear"), (.54, st, "out"), (.65, dn, "smooth"), (.94, P(dn, pelvis=(0, .15, -.43)), "out"), (1.14, P(SP, root_yaw=360, **B((0, .05, -.22), (-34, 7), (-6, 10)), **W(.26, .04, .96, 12, -8, 90)), "smooth")]
    return skill(SP, keys, .65, 1.42, angry(.2, 1.42, .6), end=P(SP, root_yaw=360))


# ================================================================================================ long-gun carry: walk and run for the two heroes whose hands both stay on the weapon
def carry_loco(run):
    import k54_author_gun_clips as G54
    src = (G54.clip_gun_run if run else G54.clip_gun_walk)()["keys"]; keys = []
    for (t, p, e), sway in zip(src, (1, 0, -1, 0, 1)):
        q = {k: v for k, v in p.items() if k not in ("hand_r", "hand_l", "wrist_r", "wrist_l")}; bob = p["pelvis"][2]
        q.update(rifle=1.0, fore=(.30, .10), two_w=1.0, fist_r=1.0, fist_l=.9, elbow_r=(.9, -.9, -.5), elbow_l=(-.8, -.2, -1), **AIM(.18 + .012 * sway, .14, 1.07 + bob * .8, 30 + (5 if run else 3) * sway, 12 if run else -6, 4 + 3 * sway)); keys.append((t, q, e))
    return dict(keys=keys, notifies=[], loop=True)


IDLE = {
    "reaper": (SC, 1.3, .026, .02), "vanguard": (MF, 1.2, .028, .028), "havoc": (P(CN, **AIM(.25, .04, .96, 20, -18, 10)), 1.5, .018, .016),
    "azure": (P(KN, **B((0, 0, -.09), (-28, 2), (-10, 2)), **W(.34, .02, .96, -40, -20, 90)), 1.5, .016, .016), "shogun": (OD, 1.4, .022, .016),
    "sylvan": (BW, 1.4, .020, .018), "glacia": (P(BW, **B((0, 0, -.08), (-44, 0), (-12, 2)), **FEET((-.10, .24), (.12, -.18), -20, -64), **AIM(-.22, .26, .98, 10, -52, 30, "l"), **AIM(.16, .20, 1.02, 30, -20, 20)), 1.6, .014, .016),
    "nightshade": (TB, 1.2, .024, .020), "tigra": (TG, 1.0, .034, .034), "maverick": (RV, 1.6, .012, .018), "pulsar": (RF, 1.6, .012, .014),
    "stella": (WD, 1.7, .010, .020), "ember": (IDLE_EMBER, 1.5, .014, .022), "jade": (JD, 1.8, .010, .018), "raven": (SP, 1.3, .024, .018),
}


def new_idle(cid):
    """kb_clips.idle(); hands that share one long weapon move as one piece (the off hand follows through `two` / `fore`)"""
    b, beat, bob, hands = IDLE[cid]; b = dict(b)
    if "two" in b or "fore" in b: b["grip_l"] = b["grip_r"]
    return idle(b, beat, bob, hands)


CLIPS = {"Kachi_Idle_" + c: (lambda c=c: new_idle(c)) for c in IDLE}
CLIPS.update({
    "Kachi_ScytheBasic": clip_scythe_basic, "Kachi_ScytheSpin": clip_scythe_spin, "Kachi_ScytheReap": clip_scythe_reap,
    "Kachi_MechBasic": clip_mech_basic, "Kachi_MechRush": clip_mech_rush, "Kachi_MechSlam": clip_mech_slam, "Kachi_MechMelt": clip_mech_melt,
    "Kachi_CannonBasic": clip_cannon_basic, "Kachi_CannonSkill": clip_cannon_skill, "Kachi_CannonUlt": clip_cannon_ult,
    "Kachi_KnightBasic": clip_knight_basic, "Kachi_KnightThrust": clip_knight_thrust, "Kachi_KnightJudgement": clip_knight_judgement,
    "Kachi_OdachiBasic": clip_odachi_basic, "Kachi_OdachiDraw": clip_odachi_draw, "Kachi_OdachiDragon": clip_odachi_dragon, "Kachi_OdachiCuts": clip_odachi_cuts,
    "Kachi_BowBasic": clip_bow_basic, "Kachi_BowSkill": clip_bow_skill, "Kachi_BowUlt": clip_bow_ult,
    "Kachi_TwinBasic": clip_twin_basic, "Kachi_TwinDash": clip_twin_dash, "Kachi_TwinUlt": clip_twin_ult,
    "Kachi_TigerBasic": clip_tiger_basic, "Kachi_TigerPounce": clip_tiger_pounce, "Kachi_TigerUlt": clip_tiger_ult,
    "Kachi_PistolBasic": clip_pistol_basic, "Kachi_PistolFan": clip_pistol_fan, "Kachi_PistolUlt": clip_pistol_ult,
    "Kachi_RifleBasic": clip_rifle_basic, "Kachi_RifleSkill": clip_rifle_skill, "Kachi_RifleUlt": clip_rifle_ult,
    "Kachi_WandBasic": clip_wand_basic, "Kachi_WandSkill": clip_wand_skill, "Kachi_WandUlt": clip_wand_ult,
    "Kachi_SpiritBasic": clip_spirit_basic, "Kachi_SpiritSkill": clip_spirit_skill, "Kachi_SpiritUlt": clip_spirit_ult,
    "Kachi_SpearBasic": clip_spear_basic, "Kachi_SpearSweep": clip_spear_sweep, "Kachi_SpearUlt": clip_spear_ult,
    "Kachi_LongGun_Walk": lambda: carry_loco(False), "Kachi_LongGun_Run": lambda: carry_loco(True),
})
HERO_OF = dict(Scythe="reaper", Mech="vanguard", Cannon="havoc", Knight="azure", Odachi="shogun", Bow="sylvan", Twin="nightshade", Tiger="tigra", Pistol="maverick", Rifle="pulsar", Wand="stella", Spirit="jade", Spear="raven", LongGun="pulsar")


def hero_of(clip):
    n = clip[6:]
    return n[5:] if n.startswith("Idle_") else next(v for k, v in HERO_OF.items() if n.startswith(k))


# kb_relax options: shaft = points along a long weapon (metres from the right fist) that stay out of the body, slide = how freely the off hand slides along the handle
RELAX = dict(reaper=dict(shaft=(-.40, -.15, .30, .60, .90), bend=55), shogun=dict(shaft=(.30, .60, .90)), raven=dict(shaft=(-.55, -.30, .20, .60), slide=.07, roll=3.0, plain=True, bend=52), pulsar=dict(aim=7.0, bend=47), havoc=dict(aim=7.0, bend=52), maverick=dict(aim=9.0), sylvan=dict(aim=9.0), glacia=dict(aim=9.0), azure=dict(shaft=(.30, .60)), stella=dict(shaft=(-.30, .30)), ember=dict(shaft=(-.30, .30)), jade=dict(shaft=(-.40, .40)))


RELAX_CLIP = {"Kachi_KnightThrust": dict(aim=9.0)}       # a thrust keeps its line while the arm is out


def relax_opts(clip): return {**RELAX.get(hero_of(clip), {}), **RELAX_CLIP.get(clip, {}), "loop": "idle" if "_Idle_" in clip else "cycle" if "LongGun" in clip else ""}
