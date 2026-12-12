# Kachi's authored martial-arts clips (key poses).  Character space: r = right, f = forward, u = up (metres), degrees.
# Each clip: keys = [(time_s, pose, ease_into_this_key)], notifies = [(name, time_s)], face = [(time_s, {morph: weight})].
# Timing notes (gameplay, KWAbilities.cpp): skills play at rate 1.2 (PowerSmash archetype = R at 1.6); the ability applies its
# effect on the "Hit" PlayMontageNotify; Q/W dash and R leap start on Hit (R lands 0.36 s game time later = 0.576 s anim time).
A = 0.096          # ankle height at rest


def P(base, **kw):
    d = dict(base); d.update(kw); return d


GUARD = {
    "root_yaw": 0.0,
    "pelvis": (0.0, 0.0, -0.09), "pelvis_rot": (-20, 2, 0),
    "spine": (14, 2, 0), "head": (6, -6, 0),
    "foot_l": (-0.13, 0.15, A), "foot_r": (0.16, -0.17, A),
    "footrot_l": (-12, 0, 0), "footrot_r": (35, 0, 0),
    "knee_l": (-0.3, 1, 0), "knee_r": (0.4, 1, 0),
    "hand_l": (-0.08, 0.30, 1.28), "hand_r": (0.07, 0.20, 1.26),
    "elbow_l": (-0.7, 0.1, -1), "elbow_r": (0.8, 0.0, -1),
    "fist_l": 1.0, "fist_r": 1.0, "spread_l": 0.0, "spread_r": 0.0,
    "clav_l": (0, 0), "clav_r": (0, 0), "toe_l": 0.0, "toe_r": 0.0,
}

# ------------------------------------------------------------------------------------------------ basic attack A1/A2/A3
def jab(t0=0.0):
    return [
        (t0 + 0.00, GUARD, "smooth"),
        (t0 + 0.09, P(GUARD, pelvis=(0, -0.02, -0.11), pelvis_rot=(-28, 6, 0), hand_l=(-0.09, 0.22, 1.27)), "smooth"),
        (t0 + 0.19, P(GUARD, pelvis=(0, 0.06, -0.10), pelvis_rot=(-30, 9, 0), spine=(-10, 10, 0), head=(32, -4, 0),
                      hand_l=(-0.02, 0.60, 1.34), elbow_l=(-1, 0, -0.3), clav_l=(0, 14), foot_l=(-0.12, 0.25, A),
                      hand_r=(0.06, 0.22, 1.30)), "snap"),
        (t0 + 0.29, P(GUARD, pelvis=(0, 0.06, -0.10), pelvis_rot=(-30, 9, 0), spine=(-10, 10, 0), head=(32, -4, 0),
                      hand_l=(-0.03, 0.55, 1.33), elbow_l=(-1, 0, -0.4), clav_l=(0, 10), foot_l=(-0.12, 0.25, A),
                      hand_r=(0.06, 0.22, 1.30)), "out"),
        (t0 + 0.55, GUARD, "smooth"),
    ], [("Hit", t0 + 0.19)]


def cross(t0=0.0):
    hit = P(GUARD, pelvis=(0, 0.08, -0.11), pelvis_rot=(22, 10, 0), spine=(22, 12, -4), head=(-38, -6, 0),
            hand_r=(0.02, 0.64, 1.33), elbow_r=(1, 0, -0.3), clav_r=(0, 16), hand_l=(-0.12, 0.16, 1.32),
            foot_r=(0.15, -0.14, A + 0.03), footrot_r=(15, 35, 0), foot_l=(-0.12, 0.22, A))
    return [
        (t0 + 0.00, GUARD, "smooth"),
        (t0 + 0.11, P(GUARD, pelvis=(0, -0.02, -0.12), pelvis_rot=(-32, 4, 0), spine=(-6, 8, 0), head=(36, -4, 0),
                      hand_r=(0.13, 0.10, 1.26)), "smooth"),
        (t0 + 0.23, hit, "snap"),
        (t0 + 0.33, P(hit, hand_r=(0.03, 0.58, 1.32), clav_r=(0, 12)), "out"),
        (t0 + 0.60, GUARD, "smooth"),
    ], [("Hit", t0 + 0.23)]


def roundhouse(t0=0.0):
    chamber = P(GUARD, pelvis=(-0.03, 0.02, -0.05), pelvis_rot=(35, 0, -10), spine=(-15, 0, 6), head=(-20, 0, 0),
                foot_r=(0.18, 0.22, 0.58), knee_r=(0.5, 1, 0.8), footrot_r=(30, 70, 0), footrot_l=(20, 0, 0),
                hand_r=(0.20, 0.10, 1.15), hand_l=(-0.10, 0.26, 1.30))
    hit = P(GUARD, pelvis=(-0.07, 0.0, -0.03), pelvis_rot=(80, -6, -28), spine=(-25, -4, 14), head=(-50, 0, 14),
            foot_r=(0.02, 0.72, 1.06), knee_r=(-0.6, 0.2, 1), footrot_r=(80, 80, 0), footrot_l=(60, 15, 0),
            foot_l=(-0.06, 0.10, A), hand_l=(-0.16, 0.20, 1.30), hand_r=(0.38, -0.20, 1.02), elbow_r=(1, -0.5, 0))
    return [
        (t0 + 0.00, GUARD, "smooth"),
        (t0 + 0.13, chamber, "smooth"),
        (t0 + 0.27, hit, "snap"),
        (t0 + 0.40, P(hit, pelvis_rot=(100, -6, -24), foot_r=(-0.28, 0.55, 0.88), hand_r=(0.32, -0.10, 1.05)), "out"),
        (t0 + 0.56, P(chamber, pelvis_rot=(40, 0, -6), foot_r=(0.12, 0.08, 0.42)), "smooth"),
        (t0 + 0.80, GUARD, "smooth"),
    ], [("Hit", t0 + 0.27)]


def basic_attack():
    k1, n1 = jab(0.0)
    k2, n2 = cross(0.55)
    k3, n3 = roundhouse(1.15)
    return dict(keys=k1 + k2[1:] + k3[1:], notifies=n1 + n2 + n3, sections=[("A1", 0.0), ("A2", 0.55), ("A3", 1.15)])


# ------------------------------------------------------------------------------------------------ Q: Fastest Fist
def clip_q():
    coil = P(GUARD, pelvis=(0, -0.06, -0.22), pelvis_rot=(-35, 15, 0), spine=(-10, 18, 0), head=(42, -20, 0),
             hand_r=(0.20, -0.08, 1.08), elbow_r=(1, -0.5, -0.5), hand_l=(-0.10, 0.32, 1.18),
             foot_l=(-0.14, 0.25, A), foot_r=(0.16, -0.30, A), footrot_r=(25, 25, 0), knee_l=(-0.3, 1, 0))
    lunge = P(GUARD, pelvis=(0, 0.26, -0.24), pelvis_rot=(22, 24, 0), spine=(14, 16, 0), head=(-34, -30, 0),
              hand_r=(0.02, 0.92, 1.10), elbow_r=(1, 0, -0.3), clav_r=(0, 18), hand_l=(-0.20, 0.02, 1.08),
              foot_l=(-0.13, 0.50, A), foot_r=(0.15, -0.42, A + 0.05), footrot_r=(10, 50, 0), knee_l=(-0.2, 1, 0))
    def jabL(p):
        return P(p, hand_l=(-0.03, 0.90, 1.16), elbow_l=(-1, 0, -0.3), clav_l=(0, 18), hand_r=(0.12, 0.42, 1.14), clav_r=(0, 0),
                 pelvis_rot=(-8, 24, 0), spine=(-6, 16, 0), head=(14, -30, 0))
    def jabR(p):
        return P(p, hand_r=(0.03, 0.92, 1.12), elbow_r=(1, 0, -0.3), clav_r=(0, 18), hand_l=(-0.12, 0.42, 1.16), clav_l=(0, 0),
                 pelvis_rot=(14, 24, 0), spine=(8, 16, 0), head=(-22, -30, 0))
    keys = [(0.00, GUARD, "smooth"), (0.18, coil, "smooth"), (0.25, lunge, "snap"),
            (0.31, jabL(lunge), "snap"), (0.37, jabR(lunge), "snap"), (0.43, jabL(lunge), "snap"), (0.49, jabR(lunge), "snap"),
            (0.56, jabL(lunge), "snap"),
            (0.68, P(lunge, pelvis=(0, 0.14, -0.14), hand_r=(0.10, 0.40, 1.22), hand_l=(-0.10, 0.40, 1.22), clav_r=(0, 0)), "out"),
            (0.92, GUARD, "smooth")]
    face = [(0.0, {}), (0.18, {"Fcl_ALL_Angry": 0.8}), (0.7, {"Fcl_ALL_Angry": 0.8}), (0.92, {"Fcl_ALL_Angry": 0.0})]
    return dict(keys=keys, notifies=[("Hit", 0.25)], face=face)


# ------------------------------------------------------------------------------------------------ W: Wind Cyclone
def clip_w():
    wind = P(GUARD, root_yaw=-50, pelvis=(0, 0, -0.17), pelvis_rot=(-20, 10, 0), spine=(-20, 12, 0), head=(20, 0, 0),
             hand_l=(0.10, 0.26, 1.16), hand_r=(-0.06, 0.24, 1.22), elbow_l=(-1, 0, -1), elbow_r=(1, 0, -1),
             foot_l=(-0.16, 0.10, A), foot_r=(0.18, -0.10, A), footrot_r=(0, 0, 0), footrot_l=(0, 0, 0))
    spin = P(GUARD, pelvis=(0.0, 0.0, -0.04), pelvis_rot=(0, 0, -22), spine=(0, -4, 10), head=(0, -6, 6),
             foot_l=(-0.03, 0.0, A + 0.02), footrot_l=(0, 25, 0), foot_r=(0.70, 0.12, 0.80), knee_r=(0, 0.3, 1), footrot_r=(0, 60, 0),
             hand_l=(-0.58, 0.06, 1.30), hand_r=(0.52, -0.06, 1.18), elbow_l=(-0.2, -0.3, -1), elbow_r=(0.2, -0.3, -1),
             fist_l=1.0, fist_r=1.0)
    keys = [(0.00, GUARD, "smooth"), (0.17, wind, "smooth"),
            (0.25, P(spin, root_yaw=40, foot_r=(0.45, 0.05, 0.55)), "in"),
            (0.40, P(spin, root_yaw=330), "linear"),
            (0.55, P(spin, root_yaw=620), "linear"),
            (0.66, P(spin, root_yaw=740, foot_r=(0.30, -0.05, 0.40)), "linear"),
            (0.78, P(GUARD, root_yaw=720, pelvis=(0, 0, -0.14)), "out"),
            (0.98, P(GUARD, root_yaw=720), "smooth")]
    face = [(0.0, {}), (0.2, {"Fcl_ALL_Fun": 0.6}), (0.8, {"Fcl_ALL_Fun": 0.6}), (0.98, {})]
    return dict(keys=keys, notifies=[("Hit", 0.25)], face=face)


# ------------------------------------------------------------------------------------------------ E: One-Hand Smash
def clip_e():
    rise = P(GUARD, pelvis=(0, -0.04, 0.03), pelvis_rot=(-15, -10, 0), spine=(-12, -22, 8), head=(20, -18, 0),
             hand_r=(0.14, -0.04, 1.80), elbow_r=(1, -0.3, 0.2), clav_r=(25, 0), hand_l=(-0.26, 0.32, 1.12), elbow_l=(-1, 0, -1),
             fist_l=0.3, spread_l=1.0, foot_l=(-0.15, 0.18, A + 0.02), foot_r=(0.17, -0.18, A + 0.04),
             footrot_l=(-12, 18, 0), footrot_r=(30, 25, 0))
    smash = P(GUARD, pelvis=(0, 0.10, -0.40), pelvis_rot=(15, 30, 0), spine=(10, 34, 0), head=(-10, -30, 0),
              hand_r=(0.05, 0.66, 0.28), elbow_r=(1, -0.2, 0.4), clav_r=(0, 20), hand_l=(-0.36, -0.04, 0.84), elbow_l=(-1, 0, -1),
              fist_l=0.6, spread_l=1.0, foot_l=(-0.19, 0.48, A), foot_r=(0.19, -0.36, A), footrot_r=(20, 40, 0), footrot_l=(-15, 0, 0),
              knee_l=(-0.4, 1, 0), knee_r=(0.3, 1, -0.6))
    keys = [(0.00, GUARD, "smooth"), (0.30, rise, "smooth"), (0.40, smash, "in"),
            (0.56, P(smash, pelvis=(0, 0.10, -0.37), hand_r=(0.05, 0.64, 0.32)), "out"),
            (0.98, GUARD, "smooth")]
    face = [(0.0, {}), (0.3, {"Fcl_ALL_Angry": 1.0}), (0.75, {"Fcl_ALL_Angry": 1.0}), (0.98, {})]
    return dict(keys=keys, notifies=[("Hit", 0.40)], face=face)


# ------------------------------------------------------------------------------------------------ D: Power Enhancement
HORSE = P(GUARD, pelvis=(0, 0, -0.18), pelvis_rot=(0, 6, 0), spine=(0, 14, 0), head=(0, 18, 0),
          foot_l=(-0.31, 0.03, A), foot_r=(0.31, 0.03, A), footrot_l=(25, 0, 0), footrot_r=(-25, 0, 0),
          knee_l=(-1, 1, 0), knee_r=(1, 1, 0),
          hand_l=(-0.20, 0.04, 0.99), hand_r=(0.20, 0.04, 0.99), elbow_l=(-0.4, -1, 0), elbow_r=(0.4, -1, 0))


def clip_d():
    burst = P(HORSE, pelvis=(0, 0, -0.13), spine=(0, -16, 0), head=(0, -22, 0),
              hand_l=(-0.50, 0.14, 0.94), hand_r=(0.50, 0.14, 0.94), elbow_l=(-0.5, -0.2, -1), elbow_r=(0.5, -0.2, -1),
              clav_l=(-10, 0), clav_r=(-10, 0))
    keys = [(0.00, GUARD, "smooth"), (0.26, HORSE, "smooth"), (0.45, burst, "snap"),
            (0.60, P(burst, pelvis=(0, 0, -0.14), hand_l=(-0.48, 0.15, 0.96)), "smooth"),
            (0.75, P(burst, pelvis=(0, 0, -0.13), hand_r=(0.48, 0.15, 0.96)), "smooth"),
            (1.12, GUARD, "smooth")]
    face = [(0.0, {}), (0.26, {"Fcl_EYE_Close": 0.8}), (0.42, {"Fcl_ALL_Angry": 1.0, "Fcl_MTH_Large": 0.6}),
            (0.85, {"Fcl_ALL_Angry": 1.0, "Fcl_MTH_Large": 0.4}), (1.12, {})]
    return dict(keys=keys, notifies=[("Hit", 0.45)], face=face)


# ------------------------------------------------------------------------------------------------ R: Meteor Strike
def clip_r():
    crouch = P(GUARD, pelvis=(0, -0.02, -0.30), pelvis_rot=(0, 18, 0), spine=(0, 30, 0), head=(0, -24, 0),
               hand_l=(-0.30, -0.26, 0.78), hand_r=(0.30, -0.26, 0.78), elbow_l=(-0.5, -1, 0), elbow_r=(0.5, -1, 0),
               foot_l=(-0.15, 0.10, A), foot_r=(0.15, -0.08, A), footrot_l=(-10, 0, 0), footrot_r=(10, 0, 0))
    takeoff = P(crouch, pelvis=(0, 0.05, 0.06), pelvis_rot=(0, -4, 0), spine=(0, -10, 0), head=(0, -10, 0),
                hand_l=(-0.24, 0.16, 1.74), hand_r=(0.24, 0.16, 1.74), elbow_l=(-1, 0, 0), elbow_r=(1, 0, 0),
                clav_l=(20, 0), clav_r=(20, 0), foot_l=(-0.13, 0.12, A + 0.08), foot_r=(0.13, -0.06, A + 0.10),
                footrot_l=(-10, 45, 0), footrot_r=(10, 45, 0))
    apex = P(takeoff, pelvis=(0, 0.10, 0.80), pelvis_rot=(0, -12, 0), spine=(0, -22, 0), head=(0, 10, 0),
             hand_l=(-0.06, 0.08, 2.50), hand_r=(0.06, 0.08, 2.50), elbow_l=(-1, 0, 0), elbow_r=(1, 0, 0),
             foot_l=(-0.13, 0.10, 1.08), foot_r=(0.13, -0.04, 1.16), knee_l=(-0.2, 1, 0.3), knee_r=(0.2, 1, 0.3),
             footrot_l=(0, 40, 0), footrot_r=(0, 50, 0))
    fall = P(apex, pelvis=(0, 0.16, 0.30), spine=(0, 20, 0), head=(0, -10, 0),
             hand_l=(-0.05, 0.40, 1.95), hand_r=(0.05, 0.40, 1.95), foot_l=(-0.20, 0.20, 0.45), foot_r=(0.20, -0.02, 0.50),
             footrot_l=(0, 10, 0), footrot_r=(0, 10, 0))
    slam = P(GUARD, pelvis=(0, 0.14, -0.42), pelvis_rot=(0, 28, 0), spine=(0, 34, 0), head=(0, -30, 0),
             hand_l=(-0.12, 0.62, 0.28), hand_r=(0.12, 0.62, 0.28), elbow_l=(-1, 0, 0.3), elbow_r=(1, 0, 0.3), clav_l=(0, 18), clav_r=(0, 18),
             foot_l=(-0.27, 0.24, A), foot_r=(0.27, -0.10, A), footrot_l=(20, 0, 0), footrot_r=(-20, 0, 0),
             knee_l=(-0.8, 1, 0), knee_r=(0.8, 1, 0))
    keys = [(0.00, GUARD, "smooth"), (0.26, crouch, "smooth"), (0.32, takeoff, "snap"), (0.58, apex, "out"),
            (0.80, fall, "in"), (0.88, slam, "in"), (1.06, P(slam, pelvis=(0, 0.16, -0.41)), "out"), (1.46, GUARD, "smooth")]
    face = [(0.0, {}), (0.25, {"Fcl_ALL_Angry": 1.0}), (0.86, {"Fcl_ALL_Angry": 1.0, "Fcl_MTH_Large": 0.7}),
            (1.2, {"Fcl_ALL_Angry": 0.8}), (1.46, {})]
    return dict(keys=keys, notifies=[("Hit", 0.32)], face=face)


# ------------------------------------------------------------------------------------------------ F: Supercyan Aura
def clip_f():
    gather = P(HORSE, pelvis=(0, 0, -0.20), spine=(0, 26, 0), head=(0, 26, 0),
               hand_l=(0.12, 0.24, 1.28), hand_r=(-0.12, 0.27, 1.34), elbow_l=(-0.6, 0, -1), elbow_r=(0.6, 0, -1))
    release = P(HORSE, pelvis=(0, 0, -0.08), spine=(0, -26, 0), head=(0, -28, 0),
                hand_l=(-0.58, 0.12, 1.76), hand_r=(0.58, 0.12, 1.76), elbow_l=(-1, -0.2, -0.2), elbow_r=(1, -0.2, -0.2),
                clav_l=(22, 0), clav_r=(22, 0), fist_l=0.0, fist_r=0.0, spread_l=1.0, spread_r=1.0,
                footrot_l=(25, 15, 0), footrot_r=(-25, 15, 0))
    keys = [(0.00, GUARD, "smooth"), (0.36, gather, "smooth"), (0.55, release, "snap"),
            (0.80, P(release, pelvis=(0, 0, -0.05)), "out"), (1.05, P(release, pelvis=(0, 0, -0.07)), "smooth"),
            (1.30, P(HORSE, hand_l=(-0.22, 0.10, 1.05), hand_r=(0.22, 0.10, 1.05)), "smooth"),
            (1.55, GUARD, "smooth")]
    face = [(0.0, {}), (0.3, {"Fcl_EYE_Close": 1.0}), (0.5, {"Fcl_ALL_Angry": 1.0, "Fcl_MTH_Large": 1.0}),
            (1.1, {"Fcl_ALL_Angry": 1.0, "Fcl_MTH_Large": 0.6}), (1.55, {})]
    return dict(keys=keys, notifies=[("Hit", 0.55)], face=face)


# ------------------------------------------------------------------------------------------------ universal actions
def clip_flash():
    dash = P(GUARD, pelvis=(0, 0.10, -0.26), pelvis_rot=(0, 22, 0), spine=(0, 30, 0), head=(0, -30, 0),
             hand_l=(-0.26, -0.42, 1.00), hand_r=(0.26, -0.42, 1.00), elbow_l=(-1, 0, 0), elbow_r=(1, 0, 0),
             fist_l=0.0, fist_r=0.0, foot_l=(-0.10, 0.38, A), foot_r=(0.12, -0.42, A + 0.10), footrot_r=(0, 55, 0))
    return dict(keys=[(0.00, GUARD, "smooth"), (0.06, dash, "snap"), (0.22, P(dash, pelvis=(0, 0.10, -0.24)), "linear"),
                      (0.42, GUARD, "smooth")], notifies=[("Hit", 0.06)])


def clip_parry():
    block = P(GUARD, pelvis=(0, -0.05, -0.13), pelvis_rot=(-8, 2, 0), spine=(4, 10, 0), head=(4, 8, 0),
              hand_l=(0.04, 0.30, 1.47), hand_r=(-0.05, 0.31, 1.43), elbow_l=(-0.7, 0, -1), elbow_r=(0.7, 0, -1))
    deflect = P(block, pelvis_rot=(-28, 2, 0), spine=(-14, 6, 0), head=(30, 0, 0),
                hand_l=(-0.48, 0.34, 1.40), elbow_l=(-1, -0.2, -0.5), hand_r=(0.14, 0.14, 1.22), spread_l=1.0, fist_l=0.0)
    return dict(keys=[(0.00, GUARD, "smooth"), (0.08, block, "snap"), (0.19, deflect, "snap"), (0.30, deflect, "linear"),
                      (0.58, GUARD, "smooth")], notifies=[("Hit", 0.19)],
                face=[(0, {}), (0.08, {"Fcl_ALL_Angry": 0.7}), (0.4, {"Fcl_ALL_Angry": 0.7}), (0.58, {})])


def clip_recall():
    base = P(GUARD, pelvis=(0, 0, -0.03), pelvis_rot=(0, 0, 0), spine=(0, 4, 0), head=(0, 12, 0),
             foot_l=(-0.10, 0.02, A), foot_r=(0.10, 0.02, A), footrot_l=(8, 0, 0), footrot_r=(-8, 0, 0),
             knee_l=(-0.2, 1, 0), knee_r=(0.2, 1, 0),
             hand_l=(-0.025, 0.24, 1.24), hand_r=(0.025, 0.24, 1.24), elbow_l=(-1, -0.3, -0.6), elbow_r=(1, -0.3, -0.6),
             fist_l=0.0, fist_r=0.0, wrist_l=(-90, 0, 0), wrist_r=(90, 0, 0))
    up = P(base, pelvis=(0, 0, -0.015), spine=(0, 1, 0), head=(0, 8, 0), hand_l=(-0.025, 0.24, 1.26), hand_r=(0.025, 0.24, 1.26))
    return dict(keys=[(0.0, base, "smooth"), (1.2, up, "smooth"), (2.4, base, "smooth")], notifies=[], loop=True,
                face=[(0.0, {"Fcl_EYE_Close": 1.0}), (2.4, {"Fcl_EYE_Close": 1.0})])


def clip_hitreact():
    recoil = P(GUARD, pelvis=(0, -0.09, -0.11), pelvis_rot=(-10, -10, 4), spine=(12, -24, 6), head=(-12, -26, 12),
               hand_l=(-0.32, 0.14, 1.34), hand_r=(0.27, 0.04, 1.40), fist_l=0.4, fist_r=0.4,
               foot_l=(-0.13, 0.10, A))
    return dict(keys=[(0.00, GUARD, "smooth"), (0.07, recoil, "snap"), (0.16, P(recoil, pelvis=(0, -0.10, -0.13)), "out"),
                      (0.42, GUARD, "smooth")], notifies=[],
                face=[(0, {}), (0.06, {"Fcl_ALL_Sorrow": 0.6, "Fcl_EYE_Close": 0.7}), (0.25, {"Fcl_ALL_Sorrow": 0.5}), (0.42, {})])


def clip_stun():
    base = P(GUARD, pelvis=(0, 0, -0.07), pelvis_rot=(0, 2, 0), spine=(0, 14, 0), head=(0, 26, 0),
             foot_l=(-0.12, 0.04, A), foot_r=(0.12, -0.02, A), footrot_l=(10, 0, 0), footrot_r=(-10, 0, 0),
             hand_l=(-0.24, 0.08, 0.82), hand_r=(0.24, 0.08, 0.82), elbow_l=(-0.4, -1, 0), elbow_r=(0.4, -1, 0),
             fist_l=0.35, fist_r=0.35)
    def sway(dx, roll, hy):
        return P(base, pelvis=(dx, 0, -0.08), pelvis_rot=(0, 2, roll * 0.3), spine=(hy * 0.3, 14, roll), head=(hy, 24, roll * 1.6),
                 hand_l=(-0.24 + dx, 0.08, 0.82), hand_r=(0.24 + dx, 0.08, 0.82))
    keys = [(0.0, sway(0.03, 6, 10), "smooth"), (0.4, sway(0.0, 0, -12), "smooth"), (0.8, sway(-0.03, -6, -10), "smooth"),
            (1.2, sway(0.0, 0, 12), "smooth"), (1.6, sway(0.03, 6, 10), "smooth")]
    return dict(keys=keys, notifies=[], loop=True,
                face=[(0.0, {"Fcl_EYE_Close": 0.5, "Fcl_MTH_Sorrow": 0.6}), (1.6, {"Fcl_EYE_Close": 0.5, "Fcl_MTH_Sorrow": 0.6})])


def clip_victory():
    prep = P(GUARD, pelvis=(0, 0, -0.14), hand_r=(0.20, 0.16, 1.02), hand_l=(-0.10, 0.25, 1.22))
    pump = P(GUARD, pelvis=(0, 0, 0.02), pelvis_rot=(10, -4, 0), spine=(-6, -10, 4), head=(0, -18, 0),
             hand_r=(0.34, 0.10, 1.74), elbow_r=(1, 0.2, 0), clav_r=(26, 0),
             hand_l=(-0.24, -0.01, 0.98), elbow_l=(-1, -0.3, 0), fist_l=0.5,
             foot_l=(-0.12, 0.08, A + 0.04), foot_r=(0.13, -0.08, A + 0.05), footrot_l=(-10, 30, 0), footrot_r=(10, 30, 0))
    land = P(pump, pelvis=(0, 0, -0.04), foot_l=(-0.12, 0.08, A), foot_r=(0.13, -0.08, A), footrot_l=(-10, 0, 0), footrot_r=(10, 0, 0))
    pose = P(land, hand_r=(0.32, 0.16, 1.72), head=(-8, -10, 4))
    keys = [(0.0, GUARD, "smooth"), (0.30, prep, "smooth"), (0.52, pump, "snap"), (0.72, land, "out"),
            (1.2, pose, "smooth"), (2.2, P(pose, pelvis=(0, 0, -0.03)), "smooth")]
    return dict(keys=keys, notifies=[],
                face=[(0, {}), (0.45, {"Fcl_ALL_Joy": 1.0}), (2.2, {"Fcl_ALL_Joy": 1.0})])


# ------------------------------------------------------------------------------------------------ Kachi Titan (Dual Hydraulic Power-Fists)
def titan_hook_l(t0=0.0):
    # Heavy wide left hydraulic piston hook swing
    wind = P(GUARD, pelvis=(0.02, -0.04, -0.15), pelvis_rot=(32, 8, 0), spine=(18, 10, 0), head=(-26, -6, 0),
             hand_l=(-0.44, -0.06, 1.18), elbow_l=(-1.0, -0.6, -0.5), clav_l=(0, -14),
             hand_r=(0.24, 0.20, 1.24), elbow_r=(0.9, 0.1, -0.8),
             foot_l=(-0.22, 0.18, A), foot_r=(0.24, -0.22, A))
    hit = P(GUARD, pelvis=(0.0, 0.12, -0.16), pelvis_rot=(-42, 14, -4), spine=(-26, 14, -4), head=(44, -10, 0),
            hand_l=(0.14, 0.68, 1.26), elbow_l=(-0.7, 0.6, -0.2), clav_l=(0, 22),
            hand_r=(0.30, -0.05, 1.12), elbow_r=(1.0, -0.4, -0.5),
            foot_l=(-0.18, 0.34, A), foot_r=(0.24, -0.24, A + 0.03), footrot_r=(20, 35, 0))
    return [
        (t0 + 0.00, GUARD, "smooth"),
        (t0 + 0.14, wind, "smooth"),
        (t0 + 0.25, hit, "snap"),
        (t0 + 0.38, P(hit, hand_l=(0.20, 0.56, 1.24), pelvis_rot=(-48, 12, -4)), "out"),
        (t0 + 0.66, GUARD, "smooth"),
    ], [("Hit", t0 + 0.25)]


def titan_haymaker_r(t0=0.0):
    # Massive coiled right hydraulic haymaker punch
    wind = P(GUARD, pelvis=(-0.03, -0.06, -0.18), pelvis_rot=(-38, 10, 0), spine=(-22, 12, 0), head=(34, -8, 0),
             hand_r=(0.48, -0.14, 1.14), elbow_r=(1.0, -0.8, -0.4), clav_r=(0, -16),
             hand_l=(-0.18, 0.28, 1.26), elbow_l=(-0.9, 0.2, -0.8),
             foot_l=(-0.22, 0.22, A), foot_r=(0.24, -0.26, A))
    hit = P(GUARD, pelvis=(0.02, 0.16, -0.17), pelvis_rot=(44, 16, 4), spine=(28, 16, 4), head=(-46, -12, 0),
            hand_r=(-0.06, 0.74, 1.26), elbow_r=(0.8, 0.5, -0.2), clav_r=(0, 24),
            hand_l=(-0.32, -0.06, 1.12), elbow_l=(-1.0, -0.5, -0.5),
            foot_l=(-0.18, 0.36, A), foot_r=(0.20, -0.22, A + 0.04), footrot_r=(12, 42, 0))
    return [
        (t0 + 0.00, GUARD, "smooth"),
        (t0 + 0.15, wind, "smooth"),
        (t0 + 0.27, hit, "snap"),
        (t0 + 0.40, P(hit, hand_r=(-0.12, 0.62, 1.24)), "out"),
        (t0 + 0.70, GUARD, "smooth"),
    ], [("Hit", t0 + 0.27)]


def titan_double_crush(t0=0.0):
    # Heavy A3 two-fisted overhead hydraulic crush slam
    raise_f = P(GUARD, pelvis=(0, -0.05, 0.02), pelvis_rot=(0, -10, 0), spine=(0, -20, 0), head=(0, -16, 0),
                hand_l=(-0.22, 0.04, 1.84), hand_r=(0.22, 0.04, 1.84), elbow_l=(-1, -0.2, 0.2), elbow_r=(1, -0.2, 0.2),
                clav_l=(24, 0), clav_r=(24, 0), foot_l=(-0.22, 0.16, A), foot_r=(0.22, -0.16, A))
    crush = P(GUARD, pelvis=(0, 0.14, -0.36), pelvis_rot=(0, 28, 0), spine=(0, 34, 0), head=(0, -28, 0),
              hand_l=(-0.14, 0.66, 0.42), hand_r=(0.14, 0.66, 0.42), elbow_l=(-1, 0, 0.3), elbow_r=(1, 0, 0.3),
              clav_l=(0, 20), clav_r=(0, 20), foot_l=(-0.26, 0.32, A), foot_r=(0.26, -0.20, A),
              knee_l=(-0.6, 1, 0), knee_r=(0.6, 1, 0))
    return [
        (t0 + 0.00, GUARD, "smooth"),
        (t0 + 0.18, raise_f, "smooth"),
        (t0 + 0.31, crush, "snap"),
        (t0 + 0.48, P(crush, pelvis=(0, 0.14, -0.33), hand_l=(-0.15, 0.64, 0.46), hand_r=(0.15, 0.64, 0.46)), "out"),
        (t0 + 0.84, GUARD, "smooth"),
    ], [("Hit", t0 + 0.31)]


def clip_titan_basic():
    k1, n1 = titan_hook_l(0.0)
    k2, n2 = titan_haymaker_r(0.66)
    k3, n3 = titan_double_crush(1.36)
    return dict(keys=k1 + k2[1:] + k3[1:], notifies=n1 + n2 + n3, sections=[("A1", 0.0), ("A2", 0.66), ("A3", 1.36)])


def clip_titan_uppercut():
    # Explosive deep crouch -> sky-shattering hydraulic piston uppercut (Q / D)
    crouch = P(GUARD, pelvis=(0, -0.06, -0.34), pelvis_rot=(-34, 24, 0), spine=(-18, 28, 0), head=(32, -24, 0),
               hand_r=(0.24, 0.08, 0.56), elbow_r=(0.8, -0.6, -0.4), hand_l=(-0.28, 0.24, 0.92),
               foot_l=(-0.24, 0.24, A), foot_r=(0.24, -0.24, A), knee_l=(-0.5, 1, 0), knee_r=(0.5, 1, 0))
    upper = P(GUARD, pelvis=(0, 0.18, 0.18), pelvis_rot=(32, -16, 0), spine=(18, -22, -6), head=(-30, -18, 0),
              hand_r=(0.06, 0.48, 2.08), elbow_r=(0.8, 0.3, 0.4), clav_r=(32, 16),
              hand_l=(-0.34, -0.14, 1.04), elbow_l=(-1, -0.4, -0.4),
              foot_l=(-0.18, 0.32, A + 0.22), foot_r=(0.20, -0.10, A + 0.30), footrot_l=(-10, 45, 0), footrot_r=(10, 50, 0))
    land = P(GUARD, pelvis=(0, 0.14, -0.18), pelvis_rot=(18, 6, 0), spine=(10, 6, 0),
             hand_r=(0.14, 0.40, 1.72), hand_l=(-0.24, 0.18, 1.18),
             foot_l=(-0.22, 0.26, A), foot_r=(0.22, -0.18, A))
    keys = [(0.00, GUARD, "smooth"), (0.20, crouch, "smooth"), (0.31, upper, "snap"),
            (0.52, P(upper, pelvis=(0, 0.18, 0.10), hand_r=(0.08, 0.44, 1.98)), "out"),
            (0.68, land, "in"), (0.98, GUARD, "smooth")]
    face = [(0.0, {}), (0.18, {"Fcl_ALL_Angry": 1.0}), (0.72, {"Fcl_ALL_Angry": 1.0}), (0.98, {})]
    return dict(keys=keys, notifies=[("Hit", 0.31)], face=face)


def clip_titan_quake():
    # Two-fisted seismic ground shatter pound + hydraulic pressure burst (W / E)
    charge = P(HORSE, pelvis=(0, -0.04, 0.04), spine=(0, -24, 0), head=(0, -20, 0),
               hand_l=(-0.44, 0.06, 1.88), hand_r=(0.44, 0.06, 1.88), elbow_l=(-1, -0.2, 0.1), elbow_r=(1, -0.2, 0.1),
               clav_l=(28, 0), clav_r=(28, 0))
    pound = P(HORSE, pelvis=(0, 0.14, -0.44), spine=(0, 38, 0), head=(0, -32, 0),
              hand_l=(-0.22, 0.62, 0.22), hand_r=(0.22, 0.62, 0.22), elbow_l=(-1, 0, 0.4), elbow_r=(1, 0, 0.4),
              clav_l=(0, 22), clav_r=(0, 22), foot_l=(-0.34, 0.22, A), foot_r=(0.34, 0.22, A))
    keys = [(0.00, GUARD, "smooth"), (0.26, charge, "smooth"), (0.38, pound, "in"),
            (0.60, P(pound, pelvis=(0, 0.14, -0.40)), "out"), (1.02, GUARD, "smooth")]
    face = [(0.0, {}), (0.22, {"Fcl_ALL_Angry": 1.0, "Fcl_MTH_Large": 0.7}), (0.76, {"Fcl_ALL_Angry": 1.0}), (1.02, {})]
    return dict(keys=keys, notifies=[("Hit", 0.38)], face=face)


def clip_titan_cataclysm():
    # Colossus sky piledriver leap slamming twin hydraulic gauntlets straight into the earth (R / F)
    coil = P(HORSE, pelvis=(0, -0.04, -0.34), spine=(0, 32, 0), head=(0, -22, 0),
             hand_l=(-0.42, -0.24, 0.72), hand_r=(0.42, -0.24, 0.72))
    launch = P(coil, pelvis=(0, 0.08, 0.20), spine=(0, -18, 0), head=(0, -14, 0),
               hand_l=(-0.38, 0.14, 1.98), hand_r=(0.38, 0.14, 1.98), clav_l=(28, 0), clav_r=(28, 0),
               foot_l=(-0.18, 0.10, A + 0.16), foot_r=(0.18, -0.06, A + 0.18))
    apex = P(launch, pelvis=(0, 0.14, 0.96), spine=(0, -26, 0), head=(0, 12, 0),
             hand_l=(-0.16, 0.18, 2.74), hand_r=(0.16, 0.18, 2.74),
             foot_l=(-0.18, 0.12, 1.24), foot_r=(0.18, -0.06, 1.32))
    impact = P(HORSE, pelvis=(0, 0.18, -0.46), spine=(0, 40, 0), head=(0, -34, 0),
               hand_l=(-0.20, 0.68, 0.20), hand_r=(0.20, 0.68, 0.20), elbow_l=(-1, 0, 0.4), elbow_r=(1, 0, 0.4),
               clav_l=(0, 24), clav_r=(0, 24), foot_l=(-0.36, 0.24, A), foot_r=(0.36, 0.24, A))
    keys = [(0.00, GUARD, "smooth"), (0.24, coil, "smooth"), (0.32, launch, "snap"), (0.58, apex, "out"),
            (0.84, P(apex, pelvis=(0, 0.18, 0.34), hand_l=(-0.18, 0.48, 1.95), hand_r=(0.18, 0.48, 1.95)), "in"),
            (0.92, impact, "in"), (1.16, P(impact, pelvis=(0, 0.18, -0.42)), "out"), (1.52, GUARD, "smooth")]
    face = [(0.0, {}), (0.24, {"Fcl_ALL_Angry": 1.0, "Fcl_MTH_Large": 0.9}), (1.20, {"Fcl_ALL_Angry": 0.9}), (1.52, {})]
    return dict(keys=keys, notifies=[("Hit", 0.32)], face=face)


# ------------------------------------------------------------------------------------------------ Kachi Brutus (Double-Bladed Plasma Greataxe)
def brutus_axe_cleave_r(t0=0.0):
    # Wide right-to-left horizontal greataxe cleave sweep
    wind = P(GUARD, pelvis=(0.0, -0.04, -0.14), pelvis_rot=(-46, 10, 0), spine=(-26, 12, 0), head=(42, -6, 0),
             hand_r=(0.56, -0.12, 1.34), elbow_r=(1.0, -0.6, -0.2), clav_r=(8, -18),
             hand_l=(-0.22, 0.32, 1.24), elbow_l=(-0.9, 0.3, -0.8),
             foot_l=(-0.20, 0.20, A), foot_r=(0.24, -0.22, A))
    slash = P(GUARD, pelvis=(0.0, 0.12, -0.18), pelvis_rot=(50, 14, 0), spine=(34, 16, 0), head=(-50, -10, 0),
              hand_r=(-0.44, 0.54, 1.18), elbow_r=(0.4, 0.9, -0.3), clav_r=(0, 26),
              hand_l=(-0.38, -0.12, 1.08), elbow_l=(-1.0, -0.5, -0.5),
              foot_l=(-0.18, 0.36, A), foot_r=(0.22, -0.24, A + 0.03), footrot_r=(15, 40, 0))
    return [
        (t0 + 0.00, GUARD, "smooth"),
        (t0 + 0.16, wind, "smooth"),
        (t0 + 0.28, slash, "snap"),
        (t0 + 0.42, P(slash, hand_r=(-0.50, 0.40, 1.12), pelvis_rot=(56, 12, 0)), "out"),
        (t0 + 0.72, GUARD, "smooth"),
    ], [("Hit", t0 + 0.28)]


def brutus_backhand_ripper(t0=0.0):
    # Reverse backhand greataxe sweep + left ripper-claw slash follow-through
    wind = P(GUARD, pelvis=(0.0, -0.02, -0.15), pelvis_rot=(42, 12, 0), spine=(24, 12, 0), head=(-36, -8, 0),
             hand_r=(-0.36, 0.34, 1.16), elbow_r=(0.3, 0.8, -0.4),
             hand_l=(-0.34, 0.12, 1.24), elbow_l=(-1.0, -0.4, -0.5),
             foot_l=(-0.20, 0.24, A), foot_r=(0.22, -0.20, A))
    sweep = P(GUARD, pelvis=(0.0, 0.14, -0.16), pelvis_rot=(-48, 14, 0), spine=(-30, 14, 0), head=(48, -10, 0),
              hand_r=(0.58, 0.32, 1.28), elbow_r=(1.0, 0.2, -0.2), clav_r=(4, 18),
              hand_l=(0.14, 0.64, 1.22), elbow_l=(-0.6, 0.7, -0.2), clav_l=(0, 22),
              foot_l=(-0.16, 0.36, A), foot_r=(0.24, -0.22, A))
    return [
        (t0 + 0.00, GUARD, "smooth"),
        (t0 + 0.15, wind, "smooth"),
        (t0 + 0.27, sweep, "snap"),
        (t0 + 0.40, P(sweep, hand_r=(0.60, 0.18, 1.26), hand_l=(0.20, 0.56, 1.20)), "out"),
        (t0 + 0.70, GUARD, "smooth"),
    ], [("Hit", t0 + 0.27)]


def brutus_overhead_chop(t0=0.0):
    # Brutal A3 vertical executioner overhead greataxe split
    lift = P(GUARD, pelvis=(0, -0.06, 0.04), pelvis_rot=(-10, -14, 0), spine=(-8, -24, 0), head=(14, -18, 0),
             hand_r=(0.12, -0.10, 1.94), elbow_r=(1, -0.3, 0.3), clav_r=(32, 0),
             hand_l=(-0.08, 0.02, 1.82), elbow_l=(-1, -0.2, 0.2), clav_l=(26, 0),
             foot_l=(-0.22, 0.18, A), foot_r=(0.22, -0.18, A))
    chop = P(GUARD, pelvis=(0, 0.18, -0.34), pelvis_rot=(18, 30, 0), spine=(14, 34, 0), head=(-20, -28, 0),
             hand_r=(0.04, 0.74, 0.46), elbow_r=(0.9, 0.2, 0.4), clav_r=(0, 24),
             hand_l=(-0.18, 0.46, 0.62), elbow_l=(-0.9, 0.2, 0.2),
             foot_l=(-0.22, 0.44, A), foot_r=(0.24, -0.30, A), knee_l=(-0.5, 1, 0), knee_r=(0.4, 1, 0))
    return [
        (t0 + 0.00, GUARD, "smooth"),
        (t0 + 0.19, lift, "smooth"),
        (t0 + 0.32, chop, "snap"),
        (t0 + 0.48, P(chop, hand_r=(0.04, 0.70, 0.50), pelvis=(0, 0.16, -0.31)), "out"),
        (t0 + 0.86, GUARD, "smooth"),
    ], [("Hit", t0 + 0.32)]


def clip_brutus_basic():
    k1, n1 = brutus_axe_cleave_r(0.0)
    k2, n2 = brutus_backhand_ripper(0.72)
    k3, n3 = brutus_overhead_chop(1.42)
    return dict(keys=k1 + k2[1:] + k3[1:], notifies=n1 + n2 + n3, sections=[("A1", 0.0), ("A2", 0.72), ("A3", 1.42)])


def clip_brutus_cleave():
    # Wide charging war-axe rend (Q / D)
    coil = P(GUARD, pelvis=(0, -0.08, -0.22), pelvis_rot=(-56, 16, 0), spine=(-32, 18, 0), head=(52, -16, 0),
             hand_r=(0.60, -0.22, 1.38), elbow_r=(1.0, -0.8, 0), clav_r=(12, -20),
             hand_l=(-0.16, 0.38, 1.18), foot_l=(-0.22, 0.28, A), foot_r=(0.24, -0.32, A))
    rend = P(GUARD, pelvis=(0, 0.26, -0.26), pelvis_rot=(58, 24, 0), spine=(38, 22, 0), head=(-58, -22, 0),
             hand_r=(-0.52, 0.62, 1.06), elbow_r=(0.3, 0.9, -0.2), clav_r=(0, 28),
             hand_l=(-0.44, -0.18, 1.02), foot_l=(-0.20, 0.52, A), foot_r=(0.22, -0.40, A + 0.05), footrot_r=(12, 48, 0))
    keys = [(0.00, GUARD, "smooth"), (0.20, coil, "smooth"), (0.31, rend, "snap"),
            (0.52, P(rend, hand_r=(-0.56, 0.44, 1.02), pelvis=(0, 0.22, -0.22)), "out"),
            (0.92, GUARD, "smooth")]
    face = [(0.0, {}), (0.18, {"Fcl_ALL_Angry": 1.0}), (0.72, {"Fcl_ALL_Angry": 1.0}), (0.92, {})]
    return dict(keys=keys, notifies=[("Hit", 0.31)], face=face)


def clip_brutus_whirlwind():
    # 720-degree Executioner Greataxe Cyclone Spin (W / E)
    wind = P(GUARD, root_yaw=-55, pelvis=(0, 0, -0.20), pelvis_rot=(-24, 14, 0), spine=(-20, 14, 0), head=(24, -8, 0),
             hand_r=(0.54, -0.16, 1.24), hand_l=(-0.22, 0.30, 1.16),
             foot_l=(-0.22, 0.14, A), foot_r=(0.22, -0.14, A))
    spin = P(GUARD, pelvis=(0, 0, -0.18), pelvis_rot=(0, 16, 0), spine=(0, 14, 0), head=(0, -10, 0),
             hand_r=(0.68, 0.24, 1.18), elbow_r=(1.0, 0.2, 0.0), clav_r=(0, 14),
             hand_l=(-0.58, -0.10, 1.14), elbow_l=(-1.0, -0.2, 0.0),
             foot_l=(-0.26, 0.16, A + 0.04), foot_r=(0.26, -0.16, A + 0.04))
    keys = [(0.00, GUARD, "smooth"), (0.17, wind, "smooth"),
            (0.26, P(spin, root_yaw=50), "in"),
            (0.42, P(spin, root_yaw=340), "linear"),
            (0.58, P(spin, root_yaw=640), "linear"),
            (0.72, P(spin, root_yaw=745), "out"),
            (0.98, P(GUARD, root_yaw=720), "smooth")]
    face = [(0.0, {}), (0.18, {"Fcl_ALL_Angry": 1.0, "Fcl_MTH_Large": 0.7}), (0.78, {"Fcl_ALL_Angry": 1.0}), (0.98, {})]
    return dict(keys=keys, notifies=[("Hit", 0.26)], face=face)


def clip_brutus_guillotine():
    # Towering overhead greataxe leap -> devastating downward guillotine execution (R / F)
    crouch = P(GUARD, pelvis=(0, -0.04, -0.32), pelvis_rot=(0, 20, 0), spine=(0, 30, 0), head=(0, -22, 0),
               hand_r=(0.36, -0.24, 0.86), hand_l=(-0.34, -0.20, 0.84),
               foot_l=(-0.20, 0.12, A), foot_r=(0.20, -0.10, A))
    apex = P(crouch, pelvis=(0, 0.12, 0.92), pelvis_rot=(0, -18, 0), spine=(0, -28, 0), head=(0, 10, 0),
             hand_r=(0.08, -0.12, 2.74), elbow_r=(1, -0.2, 0.3), clav_r=(34, 0),
             hand_l=(-0.08, -0.06, 2.62), elbow_l=(-1, -0.2, 0.3), clav_l=(28, 0),
             foot_l=(-0.18, 0.12, 1.20), foot_r=(0.18, -0.06, 1.28))
    cleave = P(GUARD, pelvis=(0, 0.20, -0.44), pelvis_rot=(16, 34, 0), spine=(14, 38, 0), head=(-18, -32, 0),
               hand_r=(0.02, 0.82, 0.32), elbow_r=(0.8, 0.3, 0.4), clav_r=(0, 26),
               hand_l=(-0.24, 0.42, 0.56), elbow_l=(-0.9, 0.2, 0.2),
               foot_l=(-0.28, 0.40, A), foot_r=(0.28, -0.24, A), knee_l=(-0.7, 1, 0), knee_r=(0.6, 1, 0))
    keys = [(0.00, GUARD, "smooth"), (0.24, crouch, "smooth"), (0.32, P(crouch, pelvis=(0, 0.06, 0.18), hand_r=(0.18, 0.04, 1.96), hand_l=(-0.18, 0.04, 1.88)), "snap"),
            (0.58, apex, "out"), (0.82, P(apex, pelvis=(0, 0.18, 0.34), hand_r=(0.06, 0.42, 1.92)), "in"),
            (0.90, cleave, "in"), (1.14, P(cleave, pelvis=(0, 0.20, -0.40)), "out"), (1.50, GUARD, "smooth")]
    face = [(0.0, {}), (0.24, {"Fcl_ALL_Angry": 1.0, "Fcl_MTH_Large": 0.9}), (1.18, {"Fcl_ALL_Angry": 0.9}), (1.50, {})]
    return dict(keys=keys, notifies=[("Hit", 0.32)], face=face)


CLIPS = {
    "Kachi_BasicAttack": basic_attack,
    "Kachi_Q_FastestFist": clip_q,
    "Kachi_W_WindCyclone": clip_w,
    "Kachi_E_OneHandSmash": clip_e,
    "Kachi_D_PowerEnhancement": clip_d,
    "Kachi_R_MeteorStrike": clip_r,
    "Kachi_F_SupercyanAura": clip_f,
    "Kachi_FlashStep": clip_flash,
    "Kachi_Parry": clip_parry,
    "Kachi_Recall_Loop": clip_recall,
    "Kachi_HitReact": clip_hitreact,
    "Kachi_Stun_Loop": clip_stun,
    "Kachi_Victory": clip_victory,
    "Kachi_TitanBasic": clip_titan_basic,
    "Kachi_TitanUppercut": clip_titan_uppercut,
    "Kachi_TitanQuake": clip_titan_quake,
    "Kachi_TitanCataclysm": clip_titan_cataclysm,
    "Kachi_BrutusBasic": clip_brutus_basic,
    "Kachi_BrutusCleave": clip_brutus_cleave,
    "Kachi_BrutusWhirlwind": clip_brutus_whirlwind,
    "Kachi_BrutusGuillotine": clip_brutus_guillotine,
}
