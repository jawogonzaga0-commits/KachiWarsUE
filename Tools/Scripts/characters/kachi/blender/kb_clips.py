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
    "footrot_l": (-12, 0, 0), "footrot_r": (-42, 0, 0),          # rear foot turned out with the hips
    "knee_l": (-0.3, 1, 0), "knee_r": (0.4, 1, 0),
    "hand_l": (-0.08, 0.30, 1.28), "hand_r": (0.07, 0.20, 1.26),
    "elbow_l": (-0.45, -0.2, -1), "elbow_r": (0.45, -0.3, -1),    # elbows down over the ribs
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


# ------------------------------------------------------------------------------------------------ Kachi Titan (ki brawler: open palms, gathered energy)
# Ready stance: side-on, left palm reaching out at shoulder height, right palm drawn back beside the chest, long split stance.
KI = P(GUARD, punch=1.0, pelvis=(0, 0, -0.14), pelvis_rot=(-36, 3, 0), spine=(-14, 6, 0), head=(46, -6, 0),
       foot_l=(-0.13, 0.36, A), foot_r=(0.13, -0.28, A), footrot_l=(-16, 0, 0), footrot_r=(-60, 10, 0),
       hand_l=(-0.02, 0.46, 1.22), elbow_l=(-0.45, -0.1, -1), hand_r=(0.30, -0.02, 1.16), elbow_r=(0.6, -1, -0.5),
       fist_l=0.12, fist_r=0.35, spread_l=0.5, spread_r=0.3)
# every blow: front knee drives over the toes, the rear foot slides back onto its ball
KI_LUNGE = dict(foot_l=(-0.15, 0.48, A), foot_r=(0.14, -0.42, A + 0.03), footrot_r=(-30, 44, 0))


def ki_cross(t0):
    # 1: the lead hand measures, then the rear fist goes through; the chest turns much further than the hips, lead elbow snaps back to the ribs
    ch = P(KI, pelvis=(0, -0.04, -0.17), pelvis_rot=(-50, 2, 0), spine=(-26, 2, 0), head=(70, -4, 0), hand_l=(0.02, 0.54, 1.24), hand_r=(0.36, -0.16, 1.12), clav_r=(0, -10), fist_r=1.0, spread_r=0.0)
    hit = P(KI, pelvis=(0, 0.17, -0.22), pelvis_rot=(-20, 6, 0), spine=(48, 8, 0), head=(-26, -10, 0), hand_r=(0.06, 0.74, 1.24), elbow_r=(1, 0, -0.5), clav_r=(0, 22), fist_r=1.0, spread_r=0.0,
            hand_l=(-0.32, 0.18, 1.10), elbow_l=(-0.8, -1, -0.2), fist_l=0.8, spread_l=0.0, **KI_LUNGE)
    back = P(hit, pelvis=(0, 0.15, -0.21), spine=(40, 8, 0), head=(-18, -10, 0), hand_r=(0.10, 0.44, 1.14), elbow_r=(0.8, -0.2, -1), clav_r=(0, 8))
    return [(t0, KI, "smooth"), (t0 + 0.15, ch, "smooth"), (t0 + 0.25, hit, "in"), (t0 + 0.33, P(hit, pelvis=(0, 0.18, -0.23)), "out"), (t0 + 0.45, back, "smooth"), (t0 + 0.66, KI, "smooth")], [("Hit", t0 + 0.25)]


def ki_straight(t0):
    # 2: both hands load at the chest, the lead fist drives out with the body fully side-on
    ch = P(KI, pelvis=(0, -0.05, -0.19), pelvis_rot=(-36, 5, 0), spine=(-2, 8, 0), head=(34, -10, 0), hand_l=(-0.10, 0.20, 1.14), elbow_l=(-0.8, -0.8, -0.6), hand_r=(0.20, 0.16, 1.18), fist_l=1.0, fist_r=0.8, spread_l=0.0)
    hit = P(KI, pelvis=(0, 0.17, -0.23), pelvis_rot=(-58, 3, 0), spine=(-24, 4, 0), head=(76, -6, 0), hand_l=(0.02, 0.76, 1.27), elbow_l=(-1, 0, -0.5), clav_l=(0, 22), fist_l=1.0, spread_l=0.0,
            hand_r=(0.30, 0.04, 1.12), elbow_r=(0.6, -1, -0.3), fist_r=0.8, **KI_LUNGE)
    back = P(hit, pelvis=(0, 0.14, -0.21), hand_l=(-0.04, 0.46, 1.10), elbow_l=(-0.6, -0.3, -1), clav_l=(0, 8))
    return [(t0, KI, "smooth"), (t0 + 0.15, ch, "smooth"), (t0 + 0.27, hit, "in"), (t0 + 0.35, P(hit, pelvis=(0, 0.18, -0.24)), "out"), (t0 + 0.48, back, "smooth"), (t0 + 0.70, KI, "smooth")], [("Hit", t0 + 0.27)]


def ki_rising(t0):
    # 3: sink right down behind the lead arm, drive the rear fist forward, carry it overhead and hold it there
    sink = P(KI, pelvis=(0, 0.02, -0.36), pelvis_rot=(-42, 14, 0), spine=(-6, 22, 0), head=(44, -28, 0), hand_r=(0.32, 0.02, 0.78), elbow_r=(0.6, -1, 0), clav_r=(-6, -8), hand_l=(0.02, 0.44, 1.06), fist_r=1.0, spread_r=0.0, foot_l=(-0.15, 0.40, A))
    hit = P(KI, pelvis=(0, 0.19, -0.20), pelvis_rot=(-22, 14, 0), spine=(40, 16, 0), head=(-14, -30, 0), hand_r=(0.12, 0.72, 1.32), elbow_r=(0.9, -0.2, -1), clav_r=(10, 20), fist_r=1.0, spread_r=0.0,
            hand_l=(-0.28, 0.26, 1.04), elbow_l=(-0.8, -1, -0.2), fist_l=0.8, spread_l=0.0, **KI_LUNGE)
    top = P(hit, pelvis=(0, 0.14, -0.07), pelvis_rot=(-8, -4, 0), spine=(32, -8, -4), head=(-22, -8, 0), hand_r=(0.16, 0.36, 1.86), elbow_r=(0.9, 0.5, -0.4), clav_r=(28, 8), hand_l=(-0.32, 0.08, 1.02), footrot_r=(-20, 55, 0), foot_r=(0.14, -0.36, A + 0.07))
    return [(t0, KI, "smooth"), (t0 + 0.18, sink, "smooth"), (t0 + 0.31, hit, "in"), (t0 + 0.40, top, "out"), (t0 + 0.54, P(top, pelvis=(0, 0.13, -0.09)), "smooth"), (t0 + 0.84, KI, "smooth")], [("Hit", t0 + 0.31)]


KI_GATHER = P(KI, pelvis=(0, -0.10, -0.28), pelvis_rot=(-46, 8, 0), spine=(-26, 14, 0), head=(66, -16, 0),        # energy ball held at the right hip
              hand_l=(0.20, 0.06, 1.02), elbow_l=(-0.5, 0.6, -0.8), hand_r=(0.27, -0.08, 0.90), elbow_r=(0.7, -1, 0), clav_l=(0, 14),
              foot_l=(-0.17, 0.36, A), foot_r=(0.19, -0.32, A), fist_l=0.3, fist_r=0.3)
KI_PUSH = P(KI, pelvis=(0, 0.20, -0.28), pelvis_rot=(4, 14, 0), spine=(0, 12, 0), head=(-4, -20, 0),                # both palms out, wrists together
            hand_l=(-0.09, 0.76, 1.18), hand_r=(0.09, 0.76, 1.12), elbow_l=(-1, 0, -0.6), elbow_r=(1, 0, -0.6), clav_l=(0, 20), clav_r=(0, 20),
            fist_l=0.0, fist_r=0.0, spread_l=1.0, spread_r=1.0, **KI_LUNGE)


def clip_titan_basic():
    k1, n1 = ki_cross(0.0)
    k2, n2 = ki_straight(0.66)
    k3, n3 = ki_rising(1.36)
    return dict(keys=k1 + k2[1:] + k3[1:], notifies=n1 + n2 + n3, sections=[("A1", 0.0), ("A2", 0.66), ("A3", 1.36)])


def _angry(t, end, mouth=0.0):
    return [(0.0, {}), (t, {"Fcl_ALL_Angry": 1.0, "Fcl_MTH_Large": mouth}), (end * 0.75, {"Fcl_ALL_Angry": 1.0, "Fcl_MTH_Large": mouth * 0.6}), (end, {})]


def clip_titan_kiwave():
    # Q: gather at the hip, dash behind a two-palm energy wave, hold the push, recoil back
    keys = [(0.00, KI, "smooth"), (0.16, KI_GATHER, "smooth"), (0.24, P(KI_GATHER, pelvis=(0, -0.12, -0.32)), "smooth"), (0.31, KI_PUSH, "in"),
            (0.50, P(KI_PUSH, pelvis=(0, 0.22, -0.30)), "linear"), (0.62, P(KI_PUSH, pelvis=(0, 0.06, -0.20), pelvis_rot=(0, -4, 0), spine=(0, -6, 0), head=(0, 2, 0), hand_l=(-0.12, 0.58, 1.30), hand_r=(0.12, 0.58, 1.26)), "out"),
            (0.98, KI, "smooth")]
    return dict(keys=keys, notifies=[("Hit", 0.31)], face=_angry(0.2, 0.98, 0.6))


def clip_titan_quake():
    # W: left hand draws the energy down from overhead, then a kneeling right palm drives it into the floor
    draw = P(KI, pelvis=(0, -0.08, -0.12), pelvis_rot=(-40, -8, 0), spine=(-20, -12, 0), head=(56, 6, 0), hand_l=(-0.16, 0.26, 1.72), elbow_l=(-0.9, 0.2, -0.4), clav_l=(22, 0),
             hand_r=(0.34, -0.10, 1.02), elbow_r=(0.7, -1, 0))
    load = P(draw, pelvis=(0, -0.04, -0.10), hand_r=(0.26, 0.00, 1.62), elbow_r=(1, -0.4, 0.2), clav_r=(22, 0), hand_l=(-0.18, 0.40, 1.36), clav_l=(0, 8))
    slam = P(KI, pelvis=(0, 0.14, -0.52), pelvis_rot=(16, 26, 0), spine=(18, 40, 0), head=(-24, -34, 0), hand_r=(0.08, 0.58, 0.16), elbow_r=(1, -0.2, 0.5), clav_r=(0, 22),
             hand_l=(-0.46, -0.10, 0.92), elbow_l=(-0.7, -1, 0.4), foot_l=(-0.20, 0.46, A), foot_r=(0.18, -0.34, A + 0.04), footrot_r=(-5, 55, 0), knee_r=(0.3, 1, -0.8), fist_r=0.0, spread_r=1.0)
    keys = [(0.00, KI, "smooth"), (0.16, draw, "smooth"), (0.28, load, "smooth"), (0.38, slam, "in"), (0.46, P(slam, pelvis=(0, 0.14, -0.50)), "out"),
            (0.64, P(slam, pelvis=(0, 0.13, -0.49)), "linear"), (1.02, KI, "smooth")]
    return dict(keys=keys, notifies=[("Hit", 0.38)], face=_angry(0.24, 1.02, 0.6))


KI_X = P(HORSE, pelvis=(0, -0.02, -0.12), spine=(0, 4, 0), head=(0, -2, 0), foot_l=(-0.34, 0.06, A), foot_r=(0.34, 0.06, A),
         hand_l=(0.12, 0.30, 1.52), hand_r=(-0.12, 0.33, 1.48), elbow_l=(-0.8, 0, -1), elbow_r=(0.8, 0, -1), fist_l=0.2, fist_r=0.2)


def clip_titan_kifield():
    # E: wrists crossed before the face, then both arms sweep down and out: barrier up, enemies dragged in
    out = P(HORSE, pelvis=(0, 0.0, -0.22), spine=(0, -8, 0), head=(0, -6, 0), foot_l=(-0.38, 0.06, A), foot_r=(0.38, 0.06, A),
            hand_l=(-0.52, 0.16, 0.98), hand_r=(0.52, 0.16, 0.98), elbow_l=(-0.9, -0.4, 0.2), elbow_r=(0.9, -0.4, 0.2), fist_l=0.0, fist_r=0.0, spread_l=1.0, spread_r=1.0)
    pull = P(out, pelvis=(0, -0.04, -0.28), spine=(0, 10, 0), head=(0, -10, 0), hand_l=(-0.26, 0.20, 1.02), hand_r=(0.26, 0.20, 1.02), elbow_l=(-0.8, -1, -0.2), elbow_r=(0.8, -1, -0.2), fist_l=0.9, fist_r=0.9, spread_l=0.0, spread_r=0.0)
    keys = [(0.00, KI, "smooth"), (0.18, KI_X, "smooth"), (0.29, P(KI_X, pelvis=(0, -0.02, -0.16)), "smooth"), (0.38, out, "in"), (0.48, P(out, pelvis=(0, 0, -0.20)), "out"),
            (0.66, pull, "smooth"), (1.02, KI, "smooth")]
    return dict(keys=keys, notifies=[("Hit", 0.38)], face=_angry(0.24, 1.02))


def clip_titan_uppercut():
    # D: deep coil, then a rising right palm that carries the whole body off the floor
    coil = P(KI, pelvis=(0, -0.04, -0.40), pelvis_rot=(-44, 22, 0), spine=(-24, 26, 0), head=(62, -30, 0), hand_r=(0.28, 0.02, 0.58), elbow_r=(0.7, -1, 0.2), hand_l=(0.04, 0.34, 1.02),
             foot_l=(-0.22, 0.30, A), foot_r=(0.22, -0.26, A), knee_l=(-0.5, 1, 0), knee_r=(0.5, 1, 0))
    up = P(KI, pelvis=(0, 0.18, 0.18), pelvis_rot=(34, -14, 0), spine=(22, -22, -6), head=(-40, -6, 0), hand_r=(0.08, 0.44, 2.02), elbow_r=(0.9, 0.3, 0), clav_r=(32, 10), hand_l=(-0.40, -0.12, 0.96), elbow_l=(-0.9, -0.8, 0),
           foot_l=(-0.15, 0.30, A + 0.24), foot_r=(0.18, -0.14, A + 0.22), footrot_l=(0, 35, 0), footrot_r=(0, 55, 0), knee_l=(-0.2, 1, 0.4), fist_r=0.0, spread_r=1.0)
    land = P(KI, pelvis=(0, 0.14, -0.22), pelvis_rot=(6, 8, 0), spine=(4, 8, 0), head=(-8, -12, 0), hand_r=(0.18, 0.40, 1.46), hand_l=(-0.28, 0.16, 1.08), foot_l=(-0.18, 0.34, A), foot_r=(0.20, -0.22, A))
    keys = [(0.00, KI, "smooth"), (0.20, coil, "smooth"), (0.31, up, "snap"), (0.50, P(up, pelvis=(0, 0.18, 0.12)), "out"), (0.66, land, "in"), (0.98, KI, "smooth")]
    return dict(keys=keys, notifies=[("Hit", 0.31)], face=_angry(0.18, 0.98, 0.5))


def clip_titan_cataclysm():
    # R: arms circle the energy wide, leap with it overhead, both palms drive it into the ground
    circle = P(KI, pelvis=(0, -0.02, -0.16), pelvis_rot=(-30, -4, 0), spine=(-14, -8, 0), head=(42, 4, 0), hand_l=(-0.30, 0.46, 1.34), hand_r=(0.56, -0.24, 1.30), elbow_r=(0.6, -0.6, -0.8), fist_l=0.0, fist_r=0.0)
    coil = P(HORSE, pelvis=(0, -0.04, -0.36), pelvis_rot=(0, 14, 0), spine=(0, 28, 0), head=(0, -24, 0), hand_l=(-0.15, 0.30, 0.86), hand_r=(0.15, 0.30, 0.78), elbow_l=(-1, -0.3, 0), elbow_r=(1, -0.3, 0), fist_l=0.2, fist_r=0.2,
             foot_l=(-0.20, 0.14, A), foot_r=(0.20, -0.10, A))
    launch = P(coil, pelvis=(0, 0.06, 0.16), pelvis_rot=(0, -6, 0), spine=(0, -14, 0), head=(0, -6, 0), hand_l=(-0.16, 0.20, 1.96), hand_r=(0.16, 0.20, 1.96), clav_l=(24, 0), clav_r=(24, 0),
               foot_l=(-0.15, 0.14, A + 0.16), foot_r=(0.15, -0.08, A + 0.14), footrot_l=(0, 45, 0), footrot_r=(0, 50, 0))
    apex = P(launch, pelvis=(0, 0.12, 0.90), pelvis_rot=(0, -10, 0), spine=(0, -24, 0), head=(0, 10, 0), hand_l=(-0.14, 0.02, 2.62), hand_r=(0.14, 0.02, 2.62),
             foot_l=(-0.15, 0.16, 1.20), foot_r=(0.15, -0.20, 1.14), knee_l=(-0.2, 1, 0.4), knee_r=(0.2, 1, 0.2))
    slam = P(KI, pelvis=(0, 0.14, -0.50), pelvis_rot=(0, 28, 0), spine=(0, 38, 0), head=(0, -36, 0), hand_l=(-0.13, 0.62, 0.18), hand_r=(0.13, 0.62, 0.18), elbow_l=(-1, 0, 0.4), elbow_r=(1, 0, 0.4), clav_l=(0, 20), clav_r=(0, 20),
             foot_l=(-0.28, 0.30, A), foot_r=(0.26, -0.24, A), footrot_l=(15, 0, 0), footrot_r=(-20, 25, 0), knee_l=(-0.8, 1, 0), knee_r=(0.8, 1, 0), fist_l=0.0, fist_r=0.0, spread_l=1.0, spread_r=1.0)
    keys = [(0.00, KI, "smooth"), (0.12, circle, "smooth"), (0.25, coil, "smooth"), (0.32, launch, "snap"), (0.58, apex, "out"),
            (0.82, P(apex, pelvis=(0, 0.16, 0.30), spine=(0, 18, 0), head=(0, -12, 0), hand_l=(-0.13, 0.44, 1.85), hand_r=(0.13, 0.44, 1.85), foot_l=(-0.22, 0.24, 0.46), foot_r=(0.22, -0.10, 0.50)), "in"),
            (0.90, slam, "in"), (1.16, P(slam, pelvis=(0, 0.14, -0.47)), "out"), (1.52, KI, "smooth")]
    return dict(keys=keys, notifies=[("Hit", 0.32)], face=_angry(0.2, 1.52, 0.9))


def clip_titan_kiburst():
    # F: fold low around the gathered energy, tremble, then burst upright with the arms thrown wide
    fold = P(HORSE, pelvis=(0, -0.06, -0.46), pelvis_rot=(0, 22, 0), spine=(0, 44, 0), head=(0, -10, 0), hand_l=(0.08, 0.26, 0.92), hand_r=(-0.08, 0.30, 0.86), elbow_l=(-1, 0.2, -0.3), elbow_r=(1, 0.2, -0.3), clav_l=(0, 14), clav_r=(0, 14),
             foot_l=(-0.26, 0.10, A), foot_r=(0.26, -0.02, A))
    burst = P(HORSE, pelvis=(0, 0.04, -0.02), pelvis_rot=(0, -10, 0), spine=(0, -30, 0), head=(0, -6, 0), hand_l=(-0.46, 0.10, 1.80), hand_r=(0.46, 0.10, 1.80), elbow_l=(-1, -0.2, -0.3), elbow_r=(1, -0.2, -0.3), clav_l=(24, 0), clav_r=(24, 0),
              foot_l=(-0.28, 0.10, A), foot_r=(0.28, -0.02, A), fist_l=0.0, fist_r=0.0, spread_l=1.0, spread_r=1.0)
    keys = [(0.00, KI, "smooth"), (0.22, fold, "smooth"), (0.30, P(fold, pelvis=(0.01, -0.06, -0.48)), "linear"), (0.36, P(fold, pelvis=(-0.01, -0.06, -0.47)), "linear"), (0.42, P(fold, pelvis=(0, -0.06, -0.49)), "linear"),
            (0.52, burst, "snap"), (0.90, P(burst, pelvis=(0, 0.04, -0.05)), "out"), (1.10, P(burst, pelvis=(0, 0.03, -0.04)), "smooth"), (1.50, KI, "smooth")]
    return dict(keys=keys, notifies=[("Hit", 0.52)], face=_angry(0.3, 1.5, 1.0))


# ------------------------------------------------------------------------------------------------ Kachi Brutus (Double-Bladed Plasma Greataxe)
# One-handed heavy weapon (Brutus' axe, Aegis' war hammer) with a shield on the other arm.  wrist_r aims the weapon: see "weapon classes" below.
BG = P(GUARD, pelvis=(0, 0, -0.14), footrot_r=(-42, 0, 0), hand_r=(0.30, 0.10, 1.04), wrist_r=(-30, 56, 90), elbow_r=(0.7, -0.9, -0.5), hand_l=(-0.20, 0.32, 1.08), elbow_l=(-0.8, -0.2, -0.7))


def brutus_axe_cleave_r(t0=0.0):
    # Wide right-to-left horizontal greataxe cleave sweep
    wind = P(BG, wrist_r=(-125, 25, 150), pelvis=(0.0, -0.04, -0.14), pelvis_rot=(-46, 10, 0), spine=(-26, 12, 0), head=(42, -6, 0),
             hand_r=(0.56, -0.12, 1.34), elbow_r=(1.0, -0.6, -0.2), clav_r=(8, -18),
             hand_l=(-0.22, 0.32, 1.24), elbow_l=(-0.9, 0.3, -0.8),
             foot_l=(-0.20, 0.20, A), foot_r=(0.24, -0.22, A))
    slash = P(BG, wrist_r=(25, 0, 180), pelvis=(0.0, 0.12, -0.18), pelvis_rot=(50, 14, 0), spine=(34, 16, 0), head=(-50, -10, 0),
              hand_r=(-0.44, 0.54, 1.18), elbow_r=(0.7, -0.1, -0.9), clav_r=(0, 26),
              hand_l=(-0.38, -0.12, 1.08), elbow_l=(-1.0, -0.5, -0.5),
              foot_l=(-0.18, 0.36, A), foot_r=(0.22, -0.24, A + 0.03), footrot_r=(15, 40, 0))
    return [
        (t0 + 0.00, BG, "smooth"),
        (t0 + 0.16, wind, "smooth"),
        (t0 + 0.28, slash, "snap"),
        (t0 + 0.42, P(slash, wrist_r=(75, 0, 180), hand_r=(-0.50, 0.40, 1.12), pelvis_rot=(56, 12, 0)), "out"),
        (t0 + 0.72, BG, "smooth"),
    ], [("Hit", t0 + 0.28)]


def brutus_backhand_ripper(t0=0.0):
    # Reverse backhand greataxe sweep + left ripper-claw slash follow-through
    wind = P(BG, wrist_r=(95, 10, 0), pelvis=(0.0, -0.02, -0.15), pelvis_rot=(42, 12, 0), spine=(24, 12, 0), head=(-36, -8, 0),
             hand_r=(-0.36, 0.34, 1.16), elbow_r=(0.7, 0.0, -0.9),
             hand_l=(-0.34, 0.12, 1.24), elbow_l=(-1.0, -0.4, -0.5),
             foot_l=(-0.20, 0.24, A), foot_r=(0.22, -0.20, A))
    sweep = P(BG, wrist_r=(-5, 5, 0), pelvis=(0.0, 0.14, -0.16), pelvis_rot=(-48, 14, 0), spine=(-30, 14, 0), head=(48, -10, 0),
              hand_r=(0.58, 0.32, 1.28), elbow_r=(1.0, 0.2, -0.2), clav_r=(4, 18),
              hand_l=(0.14, 0.64, 1.22), elbow_l=(-0.8, 0.0, -0.8), clav_l=(0, 22),
              foot_l=(-0.16, 0.36, A), foot_r=(0.24, -0.22, A))
    return [
        (t0 + 0.00, BG, "smooth"),
        (t0 + 0.15, wind, "smooth"),
        (t0 + 0.27, sweep, "snap"),
        (t0 + 0.40, P(sweep, wrist_r=(-60, 10, 0), hand_r=(0.60, 0.18, 1.26), hand_l=(0.20, 0.56, 1.20)), "out"),
        (t0 + 0.70, BG, "smooth"),
    ], [("Hit", t0 + 0.27)]


def brutus_overhead_chop(t0=0.0):
    # Brutal A3 vertical executioner overhead greataxe split
    lift = P(BG, wrist_r=(0, 150, 90), pelvis=(0, -0.06, 0.04), pelvis_rot=(-10, -14, 0), spine=(-8, -24, 0), head=(14, -18, 0),
             hand_r=(0.12, -0.10, 1.94), elbow_r=(1, -0.3, 0.3), clav_r=(32, 0),
             hand_l=(-0.08, 0.02, 1.82), elbow_l=(-1, -0.2, 0.2), clav_l=(26, 0),
             foot_l=(-0.22, 0.18, A), foot_r=(0.22, -0.18, A))
    chop = P(BG, wrist_r=(0, -16, 90), pelvis=(0, 0.18, -0.34), pelvis_rot=(18, 30, 0), spine=(14, 34, 0), head=(-20, -28, 0),
             hand_r=(0.04, 0.74, 0.46), elbow_r=(0.9, 0.2, 0.4), clav_r=(0, 24),
             hand_l=(-0.18, 0.46, 0.62), elbow_l=(-0.9, 0.2, 0.2),
             foot_l=(-0.22, 0.44, A), foot_r=(0.24, -0.30, A), knee_l=(-0.5, 1, 0), knee_r=(0.4, 1, 0))
    return [
        (t0 + 0.00, BG, "smooth"),
        (t0 + 0.19, lift, "smooth"),
        (t0 + 0.32, chop, "snap"),
        (t0 + 0.48, P(chop, hand_r=(0.04, 0.70, 0.50), pelvis=(0, 0.16, -0.31)), "out"),
        (t0 + 0.86, BG, "smooth"),
    ], [("Hit", t0 + 0.32)]


def clip_brutus_basic():
    k1, n1 = brutus_axe_cleave_r(0.0)
    k2, n2 = brutus_backhand_ripper(0.72)
    k3, n3 = brutus_overhead_chop(1.42)
    return dict(keys=k1 + k2[1:] + k3[1:], notifies=n1 + n2 + n3, sections=[("A1", 0.0), ("A2", 0.72), ("A3", 1.42)])


def clip_brutus_cleave():
    # Wide charging war-axe rend (Q / D)
    coil = P(BG, wrist_r=(-125, 25, 150), pelvis=(0, -0.08, -0.22), pelvis_rot=(-56, 16, 0), spine=(-32, 18, 0), head=(52, -16, 0),
             hand_r=(0.60, -0.22, 1.38), elbow_r=(1.0, -0.8, 0), clav_r=(12, -20),
             hand_l=(-0.16, 0.38, 1.18), foot_l=(-0.22, 0.28, A), foot_r=(0.24, -0.32, A))
    rend = P(BG, wrist_r=(20, 0, 180), pelvis=(0, 0.26, -0.26), pelvis_rot=(58, 24, 0), spine=(38, 22, 0), head=(-58, -22, 0),
             hand_r=(-0.52, 0.62, 1.06), elbow_r=(0.7, -0.1, -0.9), clav_r=(0, 28),
             hand_l=(-0.44, -0.18, 1.02), foot_l=(-0.20, 0.52, A), foot_r=(0.22, -0.40, A + 0.05), footrot_r=(12, 48, 0))
    keys = [(0.00, BG, "smooth"), (0.20, coil, "smooth"), (0.31, rend, "snap"),
            (0.52, P(rend, wrist_r=(70, 0, 180), hand_r=(-0.56, 0.44, 1.02), pelvis=(0, 0.22, -0.22)), "out"),
            (0.92, BG, "smooth")]
    face = [(0.0, {}), (0.18, {"Fcl_ALL_Angry": 1.0}), (0.72, {"Fcl_ALL_Angry": 1.0}), (0.92, {})]
    return dict(keys=keys, notifies=[("Hit", 0.31)], face=face)


def clip_brutus_whirlwind():
    # 720-degree Executioner Greataxe Cyclone Spin (W / E)
    wind = P(BG, wrist_r=(-110, 15, 170), root_yaw=-55, pelvis=(0, 0, -0.20), pelvis_rot=(-24, 14, 0), spine=(-20, 14, 0), head=(24, -8, 0),
             hand_r=(0.54, -0.16, 1.24), hand_l=(-0.22, 0.30, 1.16),
             foot_l=(-0.22, 0.14, A), foot_r=(0.22, -0.14, A))
    spin = P(BG, wrist_r=(-70, 0, 180), pelvis=(0, 0, -0.18), pelvis_rot=(0, 16, 0), spine=(0, 14, 0), head=(0, -10, 0),
             hand_r=(0.68, 0.24, 1.18), elbow_r=(1.0, 0.2, 0.0), clav_r=(0, 14),
             hand_l=(-0.58, -0.10, 1.14), elbow_l=(-1.0, -0.2, 0.0),
             foot_l=(-0.26, 0.16, A + 0.04), foot_r=(0.26, -0.16, A + 0.04))
    keys = [(0.00, BG, "smooth"), (0.17, wind, "smooth"),
            (0.26, P(spin, root_yaw=50), "in"),
            (0.42, P(spin, root_yaw=340), "linear"),
            (0.58, P(spin, root_yaw=640), "linear"),
            (0.72, P(spin, root_yaw=745), "out"),
            (0.98, P(BG, root_yaw=720), "smooth")]
    face = [(0.0, {}), (0.18, {"Fcl_ALL_Angry": 1.0, "Fcl_MTH_Large": 0.7}), (0.78, {"Fcl_ALL_Angry": 1.0}), (0.98, {})]
    return dict(keys=keys, notifies=[("Hit", 0.26)], face=face)


def clip_brutus_guillotine():
    # Towering overhead greataxe leap -> devastating downward guillotine execution (R / F)
    crouch = P(BG, wrist_r=(-40, 10, 90), pelvis=(0, -0.04, -0.32), pelvis_rot=(0, 20, 0), spine=(0, 30, 0), head=(0, -22, 0),
               hand_r=(0.36, -0.24, 0.86), hand_l=(-0.34, -0.20, 0.84),
               foot_l=(-0.20, 0.12, A), foot_r=(0.20, -0.10, A))
    apex = P(crouch, wrist_r=(0, 150, 90), pelvis=(0, 0.12, 0.92), pelvis_rot=(0, -18, 0), spine=(0, -28, 0), head=(0, 10, 0),
             hand_r=(0.08, -0.12, 2.74), elbow_r=(1, -0.2, 0.3), clav_r=(34, 0),
             hand_l=(-0.08, -0.06, 2.62), elbow_l=(-1, -0.2, 0.3), clav_l=(28, 0),
             foot_l=(-0.18, 0.12, 1.20), foot_r=(0.18, -0.06, 1.28))
    cleave = P(BG, wrist_r=(0, -16, 90), pelvis=(0, 0.20, -0.44), pelvis_rot=(16, 34, 0), spine=(14, 38, 0), head=(-18, -32, 0),
               hand_r=(0.02, 0.82, 0.32), elbow_r=(0.8, 0.3, 0.4), clav_r=(0, 26),
               hand_l=(-0.24, 0.42, 0.56), elbow_l=(-0.9, 0.2, 0.2),
               foot_l=(-0.28, 0.40, A), foot_r=(0.28, -0.24, A), knee_l=(-0.7, 1, 0), knee_r=(0.6, 1, 0))
    keys = [(0.00, BG, "smooth"), (0.24, crouch, "smooth"), (0.32, P(crouch, wrist_r=(0, 115, 90), pelvis=(0, 0.06, 0.18), hand_r=(0.18, 0.04, 1.96), hand_l=(-0.18, 0.04, 1.88)), "snap"),
            (0.58, apex, "out"), (0.82, P(apex, wrist_r=(0, 120, 90), pelvis=(0, 0.18, 0.34), hand_r=(0.06, 0.42, 1.92)), "in"),
            (0.90, cleave, "in"), (1.14, P(cleave, pelvis=(0, 0.20, -0.40)), "out"), (1.50, BG, "smooth")]
    face = [(0.0, {}), (0.24, {"Fcl_ALL_Angry": 1.0, "Fcl_MTH_Large": 0.9}), (1.18, {"Fcl_ALL_Angry": 0.9}), (1.50, {})]
    return dict(keys=keys, notifies=[("Hit", 0.32)], face=face)


# ------------------------------------------------------------------------------------------------ weapon classes
# grip_<s> = handle position, wrist_<s> = (yaw, pitch, roll) of the blade: yaw 0 = at the target, + = left, pitch + = up;
# roll (right hand) 90 = edge down, 180 = edge left (forehand), 0 = edge right (backhand).
# The off hand of the greatsword is solved onto the handle in the engine (UKWGripMeshComponent).
GS = P(GUARD, pelvis=(0, -0.02, -0.12), pelvis_rot=(-26, 5, 0), spine=(-18, 14, 0), head=(38, -10, 0),
       foot_l=(-0.15, 0.22, A), foot_r=(0.18, -0.22, A), footrot_r=(-40, 0, 0), footrot_l=(-8, 0, 0),
       grip_r=(0.14, 0.24, 0.99), wrist_r=(-138, -6, 90), elbow_r=(0.8, -0.6, -0.5), hand_l=(0.02, 0.30, 0.98), elbow_l=(-0.8, 0.2, -1))


def gs_cleave(t0=0.0):
    # flat cleave out of the trailing guard: foot, hips, chest, hands, tip
    hit = P(GS, pelvis=(0, 0.16, -0.23), pelvis_rot=(18, 8, 0), spine=(8, 14, -4), head=(-20, -14, 0),
            grip_r=(0.05, 0.47, 1.10), wrist_r=(0, 4, 150), elbow_r=(1, 0.2, -0.5), clav_r=(0, 14),
            foot_l=(-0.16, 0.46, A), foot_r=(0.18, -0.24, A), footrot_r=(-10, 30, 0))
    through = P(hit, pelvis=(-0.02, 0.17, -0.21), pelvis_rot=(40, 6, 0), spine=(36, 8, -8), head=(-58, -8, 0),
                grip_r=(-0.20, 0.34, 1.22), wrist_r=(98, 14, 165), footrot_r=(10, 40, 0))
    return [
        (t0 + 0.00, GS, "smooth"),
        (t0 + 0.13, P(GS, pelvis=(0, -0.06, -0.17), pelvis_rot=(-36, 6, 0), spine=(-34, 16, 0), head=(62, -14, 0),
                      grip_r=(0.20, 0.14, 0.96), wrist_r=(-164, -10, 90)), "smooth"),
        (t0 + 0.20, P(hit, pelvis=(0, 0.05, -0.17), pelvis_rot=(2, 8, 0), spine=(-22, 14, 0), head=(16, -12, 0),
                      grip_r=(0.28, 0.34, 1.00), wrist_r=(-82, -4, 125)), "in"),
        (t0 + 0.26, hit, "linear"),
        (t0 + 0.36, through, "out"),
        (t0 + 0.46, P(through, wrist_r=(116, 18, 160), pelvis=(-0.02, 0.10, -0.11)), "smooth"),
        (t0 + 0.64, P(GS, pelvis=(0, 0.04, -0.08), pelvis_rot=(0, 2, 0), spine=(2, 2, 0), head=(0, -4, 0),
                      grip_r=(0.10, 0.24, 1.28), wrist_r=(176, 66, 110)), "smooth"),
        (t0 + 0.86, P(GS, wrist_r=(222, -6, 90)), "smooth"),
    ], [("Hit", t0 + 0.26)]


def gs_backhand(t0=0.0):
    # return sweep, left to right, travels through the centre line at chest height
    coil = P(GS, pelvis=(0, 0.00, -0.16), pelvis_rot=(34, 8, 0), spine=(38, 14, 0), head=(-58, -12, 0),
             grip_r=(-0.20, 0.28, 1.12), wrist_r=(136, 8, 60), elbow_r=(0.8, 0.8, -0.2), clav_r=(0, 18),
             foot_l=(-0.15, 0.14, A), foot_r=(0.18, 0.02, A), footrot_r=(0, 0, 0))
    hit = P(coil, pelvis=(0, 0.14, -0.16), pelvis_rot=(-8, 8, 0), spine=(-4, 14, 4), head=(10, -12, 0),
            grip_r=(0.06, 0.48, 1.08), wrist_r=(0, 2, 35), foot_r=(0.17, 0.32, A), foot_l=(-0.16, -0.10, A), footrot_l=(10, 25, 0))
    through = P(hit, pelvis=(0.02, 0.14, -0.14), pelvis_rot=(-30, 6, 0), spine=(-34, 8, 8), head=(52, -8, 0),
                grip_r=(0.34, 0.28, 1.10), wrist_r=(-100, 8, 50), elbow_r=(0.8, -0.6, -0.5), clav_r=(0, 0))
    return [
        (t0 + 0.00, P(coil, wrist_r=(112, 14, 90), pelvis_rot=(24, 6, 0), spine=(26, 10, 0), head=(-40, -8, 0)), "smooth"),
        (t0 + 0.13, coil, "smooth"),
        (t0 + 0.20, P(hit, pelvis_rot=(6, 8, 0), spine=(16, 14, 0), head=(-20, -12, 0), grip_r=(-0.10, 0.42, 1.10), wrist_r=(72, 4, 45)), "in"),
        (t0 + 0.25, hit, "linear"),
        (t0 + 0.36, through, "out"),
        (t0 + 0.48, P(through, wrist_r=(-118, 4, 70)), "smooth"),
        (t0 + 0.78, GS, "smooth"),
    ], [("Hit", t0 + 0.25)]


def gs_chop(t0=0.0, lift_t=0.22, hold=0.06):
    lift = P(GS, pelvis=(0, -0.08, -0.02), pelvis_rot=(-14, -8, 0), spine=(-10, -20, 0), head=(22, -10, 0),
             grip_r=(0.08, 0.12, 1.70), wrist_r=(0, 138, 90), elbow_r=(1, 0.1, 0.1), clav_r=(28, 0), hand_l=(0.0, 0.2, 1.6), elbow_l=(-1, 0.2, 0.1), clav_l=(24, 0))
    chop = P(GS, pelvis=(0, 0.16, -0.30), pelvis_rot=(6, 26, 0), spine=(6, 34, 0), head=(-12, -34, 0),
             grip_r=(0.02, 0.55, 0.80), wrist_r=(0, -16, 90), elbow_r=(1, 0, -0.2), clav_r=(0, 16), clav_l=(0, 16), elbow_l=(-1, 0, -0.2),
             foot_l=(-0.20, 0.10, A), foot_r=(0.20, 0.40, A), footrot_r=(-8, 0, 0), footrot_l=(20, 35, 0), knee_r=(0.4, 1, 0))
    a, b = t0 + lift_t, t0 + lift_t + hold
    return [
        (t0 + 0.00, GS, "smooth"),
        (t0 + lift_t * 0.5, P(GS, pelvis=(0, -0.05, -0.08), spine=(-20, 0, 0), grip_r=(0.24, 0.16, 1.28), wrist_r=(-96, 62, 90)), "smooth"),
        (a, P(lift, wrist_r=(-12, 128, 90)), "smooth"),
        (b, lift, "smooth"),
        (b + 0.08, P(lift, pelvis=(0, 0.06, -0.12), pelvis_rot=(-2, 12, 0), spine=(0, 10, 0), head=(0, -20, 0),
                     grip_r=(0.06, 0.42, 1.56), wrist_r=(0, 74, 90), foot_r=(0.20, 0.16, A + 0.08)), "in"),
        (b + 0.14, chop, "linear"),
        (b + 0.28, P(chop, pelvis=(0, 0.16, -0.27), wrist_r=(0, -11, 90), grip_r=(0.02, 0.54, 0.84)), "out"),
        (b + 0.44, P(chop, pelvis=(0, 0.08, -0.16), pelvis_rot=(-10, 12, 0), spine=(-8, 20, 0), grip_r=(0.12, 0.42, 0.94), wrist_r=(-60, -14, 90)), "smooth"),
        (b + 0.68, GS, "smooth"),
    ], [("Hit", b + 0.14)]


def clip_gs_basic():
    k1, n1 = gs_cleave(0.0)
    k2, n2 = gs_backhand(0.90)
    k3, n3 = gs_chop(1.72)
    return dict(keys=k1 + k2 + k3, notifies=n1 + n2 + n3, sections=[("A1", 0.0), ("A2", 0.90), ("A3", 1.72)])


def clip_gs_slam():
    k, n = gs_chop(0.0, lift_t=0.28, hold=0.08)
    face = [(0.0, {}), (0.28, {"Fcl_ALL_Angry": 1.0, "Fcl_MTH_Large": 0.7}), (0.75, {"Fcl_ALL_Angry": 0.8}), (1.04, {})]
    return dict(keys=k, notifies=n, face=face)


def clip_gs_spin():
    # full turn on the left foot, blade level at the waist, body leaning away from it
    spin = P(GS, pelvis=(0, 0, -0.14), pelvis_rot=(0, 4, 8), spine=(-6, 4, 8), head=(14, -4, 0),
             grip_r=(0.20, 0.42, 1.04), wrist_r=(-40, 2, 150), elbow_r=(1, 0, -0.4), clav_r=(0, 10),
             foot_l=(-0.12, 0.04, A), foot_r=(0.26, -0.06, A + 0.06), footrot_l=(0, 12, 0), footrot_r=(-10, 30, 0))
    keys = [(0.00, GS, "smooth"),
            (0.17, P(GS, root_yaw=-30, pelvis=(0, -0.04, -0.20), spine=(-34, 18, 0), head=(56, -12, 0), grip_r=(0.22, 0.14, 0.98), wrist_r=(-160, -6, 100)), "smooth"),
            (0.26, P(spin, root_yaw=50, wrist_r=(-70, 0, 140)), "in"),
            (0.38, P(spin, root_yaw=200), "linear"),
            (0.50, P(spin, root_yaw=350), "linear"),
            (0.62, P(spin, root_yaw=405, pelvis=(0, 0, -0.18), wrist_r=(20, 4, 160)), "out"),
            (0.96, P(GS, root_yaw=360), "smooth")]
    face = [(0.0, {}), (0.2, {"Fcl_ALL_Angry": 0.9}), (0.7, {"Fcl_ALL_Angry": 0.9}), (0.96, {})]
    return dict(keys=keys, notifies=[("Hit", 0.28)], face=face)


# twin karambits, ring on the index finger, blade out of the little-finger side.  wrist: pitch 90 = thumb up (blade down);
# the hook points where the fingers point: wrist_r yaw 90 / wrist_l yaw -90 = forward, r 180 / l -180 = across the body.
KG = P(GUARD, pelvis=(0, 0.02, -0.14), pelvis_rot=(-24, 8, 0), spine=(-4, 10, 0), head=(26, -14, 0),
       foot_l=(-0.13, 0.22, A), foot_r=(0.16, -0.22, A), footrot_r=(-35, 15, 0),
       grip_l=(-0.15, 0.36, 1.14), wrist_l=(-105, 70, 0), elbow_l=(-0.3, -0.2, -1), grip_r=(0.15, 0.25, 1.08), wrist_r=(105, 70, 0), elbow_r=(0.3, -0.2, -1))


def mir(p):
    """left/right mirrored pose"""
    q = {}
    for k, v in p.items():
        n = k[:-2] + {"_l": "_r", "_r": "_l"}[k[-2:]] if k[-2:] in ("_l", "_r") else k
        if k == "root_yaw": v = -v
        elif k in ("pelvis_rot", "spine", "head") or k.startswith(("wrist", "footrot")): v = (-v[0], v[1], -v[2])
        elif k.startswith(("grip", "hand", "foot", "knee", "elbow")) or k == "pelvis": v = (-v[0], v[1], v[2])
        q[n] = v
    return q


def kb_slash(t0, left):
    # outward hook: fist chambers at the opposite shoulder, the tip leads the arc
    ch = P(KG, pelvis=(0, -0.05, -0.20), pelvis_rot=(-44, 8, 0), spine=(-32, 12, 0), head=(68, -14, 0),
           grip_l=(0.14, 0.27, 1.12), wrist_l=(-185, 78, 0), elbow_l=(-0.5, 0.5, -1), clav_l=(0, 14))
    hit = P(KG, pelvis=(0, 0.18, -0.24), pelvis_rot=(8, 10, 0), spine=(10, 14, 0), head=(-14, -16, 0),
            grip_l=(-0.10, 0.56, 1.12), wrist_l=(-95, 72, 0), elbow_l=(-1, 0, -0.4), clav_l=(0, 16), foot_l=(-0.14, 0.48, A), foot_r=(0.16, -0.26, A), footrot_r=(-15, 35, 0))
    th = P(hit, pelvis=(0, 0.17, -0.22), pelvis_rot=(38, 8, 0), spine=(34, 8, 0), head=(-60, -10, 0),
           grip_l=(-0.48, 0.20, 1.06), wrist_l=(-5, 66, 0), elbow_l=(-0.6, -0.8, -0.4), clav_l=(0, 0), grip_r=(0.13, 0.28, 1.06))
    f = (lambda p: p) if left else mir
    return [(t0, KG, "smooth"), (t0 + 0.10, f(ch), "smooth"), (t0 + 0.17, f(hit), "in"), (t0 + 0.26, f(th), "out"),
            (t0 + 0.32, f(P(th, wrist_l=(8, 60, 0))), "smooth"), (t0 + 0.52, KG, "smooth")], [("Hit", t0 + 0.17)]


def kb_cross(t0):
    # both hooks sweep down and in, the rear hand a beat late
    wide = P(KG, pelvis=(0, -0.02, -0.06), pelvis_rot=(0, -4, 0), spine=(0, -12, 0), head=(0, -4, 0),
             grip_l=(-0.42, 0.16, 1.40), wrist_l=(-70, 100, 0), elbow_l=(-1, -0.4, -0.2), clav_l=(14, 0),
             grip_r=(0.42, 0.14, 1.42), wrist_r=(70, 100, 0), elbow_r=(1, -0.4, -0.2), clav_r=(14, 0))
    hit = P(KG, pelvis=(0, 0.16, -0.22), pelvis_rot=(8, 16, 0), spine=(4, 20, 0), head=(-10, -26, 0),
            grip_l=(-0.04, 0.50, 1.06), wrist_l=(-130, 70, 0), grip_r=(0.18, 0.48, 1.16), wrist_r=(110, 82, 0), elbow_l=(-1, 0, -0.2), elbow_r=(1, 0, -0.2),
            clav_l=(0, 14), clav_r=(0, 14), foot_l=(-0.15, 0.40, A), foot_r=(0.17, -0.16, A))
    low = P(hit, pelvis=(0, 0.14, -0.26), spine=(0, 30, 0), head=(0, -34, 0), grip_l=(0.20, 0.36, 0.86), wrist_l=(-175, 60, 0),
            grip_r=(-0.18, 0.40, 0.93), wrist_r=(172, 60, 0))
    return [(t0, KG, "smooth"), (t0 + 0.14, wide, "smooth"), (t0 + 0.22, hit, "in"), (t0 + 0.32, low, "out"),
            (t0 + 0.38, P(low, pelvis=(0, 0.12, -0.24)), "smooth"), (t0 + 0.64, KG, "smooth")], [("Hit", t0 + 0.22)]


def clip_kb_basic():
    k1, n1 = kb_slash(0.0, True)
    k2, n2 = kb_slash(0.55, False)
    k3, n3 = kb_cross(1.10)
    return dict(keys=k1 + k2 + k3, notifies=n1 + n2 + n3, sections=[("A1", 0.0), ("A2", 0.55), ("A3", 1.10)])


# staff + floating grimoire (the book and the hand under it are driven in the engine)
GR = P(GUARD, pelvis=(0, 0, -0.06), pelvis_rot=(-12, 0, 0), spine=(-6, 2, 0), head=(16, 0, 0), foot_l=(-0.13, 0.14, A), foot_r=(0.15, -0.14, A),
       grip_r=(0.26, 0.20, 1.08), wrist_r=(0, 72, 90), elbow_r=(0.15, -0.6, -1), hand_l=(-0.22, 0.28, 1.02), elbow_l=(-0.8, -0.2, -1), fist_l=0.15)


def gr_cast(t0, kind):
    cock = {0: dict(grip_r=(0.30, 0.06, 1.06), wrist_r=(-6, 100, 90)), 1: dict(grip_r=(0.30, 0.12, 1.42), wrist_r=(0, 112, 90)),
            2: dict(grip_r=(0.12, 0.32, 1.08), wrist_r=(64, 62, 90))}[kind]
    rel = {0: dict(grip_r=(0.18, 0.52, 1.10), wrist_r=(4, 34, 90)), 1: dict(grip_r=(0.17, 0.52, 1.05), wrist_r=(2, 22, 90)),
           2: dict(grip_r=(0.30, 0.46, 1.10), wrist_r=(-14, 30, 90))}[kind]
    c = P(GR, pelvis=(0, -0.06, -0.10), pelvis_rot=(-36, -2, 0), spine=(-32, -6, 0), head=(62, 2, 0), clav_r=(8, -8), **cock)
    r = P(GR, pelvis=(0, 0.12, -0.16), pelvis_rot=(20, 8, 0), spine=(26, 10, 0), head=(-42, -10, 0), elbow_r=(0.3, -0.2, -1), clav_r=(0, 16),
          foot_l=(-0.13, 0.34, A), foot_r=(0.15, -0.20, A), footrot_r=(10, 30, 0), **rel)
    return [(t0, GR, "smooth"), (t0 + 0.11, c, "smooth"), (t0 + 0.20, r, "snap"), (t0 + 0.34, P(r, pelvis=(0, 0.09, -0.10)), "smooth"),
            (t0 + 0.62, GR, "smooth")], [("Hit", t0 + 0.20)]


def clip_gr_basic():
    k, n = [], []
    for i in range(3):
        a, b = gr_cast(i * 0.66, i); k += a; n += b
    return dict(keys=k, notifies=n, sections=[("A1", 0.0), ("A2", 0.66), ("A3", 1.32)])


# ------------------------------------------------------------------------------------------------ class combos
# Timing and weight follow what measuring classic MMO class animation showed: the chest turns ~150 deg and the hips 60-100 deg
# through a strike, the free arm is thrown out as a counterweight, and the hit lands in a lunge on the front knee.

# one-handed ninja blade (swordsman)
KT = P(GUARD, pelvis=(0, 0, -0.13), pelvis_rot=(-30, 5, 0), spine=(-10, 8, 0), head=(38, -8, 0),
       foot_l=(-0.14, 0.24, A), foot_r=(0.17, -0.24, A), footrot_r=(-40, 0, 0),
       grip_r=(0.30, 0.14, 1.02), wrist_r=(10, 28, 90), elbow_r=(0.6, -0.5, -0.9), hand_l=(-0.12, 0.36, 1.10), elbow_l=(-0.6, 0, -1), fist_l=0.35)
LUNGE = dict(foot_l=(-0.14, 0.50, A), foot_r=(0.17, -0.32, A), footrot_r=(-15, 38, 0))


def kt_fore(t0):
    ch = P(KT, pelvis=(0, -0.05, -0.15), pelvis_rot=(-44, 2, 0), spine=(-34, 0, 0), head=(70, -6, 0),
           grip_r=(0.40, -0.12, 1.30), wrist_r=(-120, 40, 120), elbow_r=(0.9, -0.5, -0.2), hand_l=(-0.10, 0.42, 1.18), clav_r=(6, -10))
    hit = P(KT, pelvis=(0, 0.17, -0.25), pelvis_rot=(12, 10, 0), spine=(10, 14, 0), head=(-18, -16, 0),
            grip_r=(0.08, 0.56, 1.06), wrist_r=(6, 2, 165), elbow_r=(1, 0, -0.4), clav_r=(0, 16), hand_l=(-0.46, -0.06, 1.12), elbow_l=(-0.8, -0.6, -0.3), **LUNGE)
    th = P(hit, pelvis_rot=(36, 8, 0), spine=(34, 10, 0), head=(-60, -12, 0), grip_r=(-0.26, 0.36, 0.96), wrist_r=(104, -8, 175), hand_l=(-0.44, -0.22, 1.10))
    return [(t0, KT, "smooth"), (t0 + 0.12, ch, "smooth"), (t0 + 0.20, hit, "in"), (t0 + 0.29, th, "out"),
            (t0 + 0.37, P(th, wrist_r=(114, -6, 170)), "smooth"), (t0 + 0.62, KT, "smooth")], [("Hit", t0 + 0.20)]


def kt_back(t0):
    ch = P(KT, pelvis=(0, -0.02, -0.18), pelvis_rot=(34, 8, 0), spine=(34, 10, 0), head=(-56, -12, 0),
           grip_r=(-0.24, 0.28, 1.04), wrist_r=(128, 4, 20), elbow_r=(0.7, 0.7, -0.5), clav_r=(0, 18), hand_l=(-0.20, 0.20, 1.20),
           foot_l=(-0.15, 0.12, A), foot_r=(0.17, 0.02, A), footrot_r=(0, 0, 0))
    hit = P(ch, pelvis=(0, 0.17, -0.25), pelvis_rot=(-12, 10, 0), spine=(-8, 12, 0), head=(16, -16, 0),
            grip_r=(0.12, 0.56, 1.12), wrist_r=(2, 6, 20), elbow_r=(1, 0, -0.4), hand_l=(-0.44, -0.10, 1.10), elbow_l=(-0.8, -0.6, -0.3),
            foot_l=(-0.16, -0.30, A), foot_r=(0.15, 0.48, A), footrot_l=(15, 38, 0))
    th = P(hit, pelvis_rot=(-34, 6, 0), spine=(-34, 2, 0), head=(58, -8, 0), grip_r=(0.46, 0.12, 1.34), wrist_r=(-96, 26, 30), elbow_r=(0.8, -0.6, -0.4), clav_r=(4, -6))
    return [(t0, KT, "smooth"), (t0 + 0.13, ch, "smooth"), (t0 + 0.21, hit, "in"), (t0 + 0.30, th, "out"),
            (t0 + 0.38, P(th, wrist_r=(-104, 24, 40)), "smooth"), (t0 + 0.64, KT, "smooth")], [("Hit", t0 + 0.21)]


def kt_drop(t0):
    ch = P(KT, pelvis=(0, -0.04, -0.03), pelvis_rot=(-30, -6, 0), spine=(-20, -16, 0), head=(48, -2, 0),
           grip_r=(0.16, 0.06, 1.66), wrist_r=(-10, 128, 90), elbow_r=(1, 0, 0.1), clav_r=(26, 0), hand_l=(-0.14, 0.44, 1.24), foot_r=(0.17, -0.16, A))
    hit = P(KT, pelvis=(0, 0.20, -0.34), pelvis_rot=(10, 18, 0), spine=(12, 28, 0), head=(-22, -32, 0),
            grip_r=(0.06, 0.60, 0.86), wrist_r=(2, -8, 90), elbow_r=(1, 0, -0.3), clav_r=(0, 18), hand_l=(-0.42, -0.14, 1.00), elbow_l=(-0.8, -0.6, -0.2), **LUNGE)
    return [(t0, KT, "smooth"), (t0 + 0.15, ch, "smooth"), (t0 + 0.19, ch, "smooth"), (t0 + 0.27, hit, "in"),
            (t0 + 0.42, P(hit, pelvis=(0, 0.20, -0.32), wrist_r=(2, -12, 90)), "out"), (t0 + 0.74, KT, "smooth")], [("Hit", t0 + 0.27)]


def _join(parts):
    """[(fn, t0), ...] -> one combo clip with sections A1..A3"""
    k, n, sec = [], [], []
    for i, (fn, t0) in enumerate(parts):
        a, b = fn(t0); k += a; n += b; sec.append(("A%d" % (i + 1), t0))
    return dict(keys=k, notifies=n, sections=sec)


def clip_kt_basic():
    return _join([(kt_fore, 0.0), (kt_back, 0.66), (kt_drop, 1.34)])


# claw gauntlets (brawler): straight from the back hip, crossing rake, rising double
CG = P(GUARD, punch=1.0, pelvis=(0, 0, -0.14), pelvis_rot=(-28, 6, 0), spine=(-4, 8, 0), head=(30, -10, 0),
       foot_l=(-0.15, 0.24, A), foot_r=(0.18, -0.24, A), footrot_r=(-30, 0, 0),
       hand_l=(-0.09, 0.38, 1.21), hand_r=(0.13, 0.20, 1.19), elbow_l=(-0.35, -0.2, -1), elbow_r=(0.45, -0.3, -1))


def cg_straight(t0):
    ch = P(CG, pelvis=(0, -0.08, -0.17), pelvis_rot=(-46, 4, 0), spine=(-30, 4, 0), head=(68, -8, 0), hand_r=(0.30, -0.12, 0.92), elbow_r=(0.4, -1, -0.3), hand_l=(-0.10, 0.46, 1.02))
    hit = P(CG, pelvis=(0, 0.22, -0.26), pelvis_rot=(34, 10, 0), spine=(34, 14, 0), head=(-56, -18, 0), hand_r=(0.04, 0.74, 1.02), elbow_r=(0.5, 0, -1), clav_r=(0, 20),
            hand_l=(-0.36, -0.06, 1.02), elbow_l=(-0.7, -0.9, -0.2), **LUNGE)
    return [(t0, CG, "smooth"), (t0 + 0.11, ch, "smooth"), (t0 + 0.18, hit, "snap"), (t0 + 0.30, P(hit, pelvis=(0, 0.21, -0.25)), "smooth"), (t0 + 0.52, CG, "smooth")], [("Hit", t0 + 0.18)]


def cg_rake(t0):
    ch = P(CG, pelvis=(0, 0.02, -0.12), pelvis_rot=(26, 0, 0), spine=(32, -4, 0), head=(-48, -4, 0), hand_l=(-0.50, -0.02, 1.26), elbow_l=(-1, -0.5, -0.3), clav_l=(6, -10), hand_r=(0.18, 0.38, 0.98))
    hit = P(CG, pelvis=(0, 0.20, -0.25), pelvis_rot=(-18, 12, 0), spine=(-16, 18, 0), head=(26, -20, 0), hand_l=(-0.06, 0.62, 1.00), elbow_l=(-1, 0, -0.5), clav_l=(0, 18),
            hand_r=(0.38, -0.08, 1.04), elbow_r=(0.7, -0.9, -0.2), **LUNGE)
    th = P(hit, pelvis_rot=(-40, 12, 0), spine=(-32, 20, 0), head=(64, -20, 0), hand_l=(0.24, 0.36, 0.90))
    return [(t0, CG, "smooth"), (t0 + 0.12, ch, "smooth"), (t0 + 0.20, hit, "in"), (t0 + 0.28, th, "out"), (t0 + 0.34, th, "smooth"), (t0 + 0.56, CG, "smooth")], [("Hit", t0 + 0.20)]


def cg_rise(t0):
    ch = P(CG, pelvis=(0, 0.06, -0.36), pelvis_rot=(-34, 18, 0), spine=(-26, 24, 0), head=(58, -34, 0), hand_r=(0.34, -0.06, 0.72), elbow_r=(0.7, -0.8, 0), hand_l=(-0.22, 0.02, 0.74), elbow_l=(-0.7, -0.8, 0))
    hit = P(CG, pelvis=(0, 0.20, -0.06), pelvis_rot=(22, -6, 0), spine=(24, -10, 0), head=(-40, 4, 0), hand_r=(0.06, 0.52, 1.46), elbow_r=(0.7, 0.2, -1), clav_r=(16, 12),
            hand_l=(-0.16, 0.44, 1.28), elbow_l=(-0.7, 0.2, -1), clav_l=(8, 8), foot_l=(-0.14, 0.38, A), foot_r=(0.16, -0.10, A), footrot_r=(-10, 30, 0))
    th = P(hit, pelvis=(0, 0.20, -0.02), spine=(30, -16, 0), hand_r=(-0.06, 0.34, 1.74), hand_l=(-0.28, 0.30, 1.48))
    return [(t0, CG, "smooth"), (t0 + 0.15, ch, "smooth"), (t0 + 0.23, hit, "in"), (t0 + 0.31, th, "out"), (t0 + 0.40, th, "smooth"), (t0 + 0.68, CG, "smooth")], [("Hit", t0 + 0.23)]


def clip_cg_basic():
    return _join([(cg_straight, 0.0), (cg_rake, 0.56), (cg_rise, 1.16)])


# light staff (shaman): sweep, full turn, overhead call-down
ST = P(GUARD, pelvis=(0, 0, -0.07), pelvis_rot=(-22, 2, 0), spine=(-8, 4, 0), head=(28, -4, 0), foot_l=(-0.13, 0.18, A), foot_r=(0.16, -0.18, A), footrot_r=(-30, 0, 0),
       grip_r=(0.28, 0.16, 1.04), wrist_r=(0, 58, 90), elbow_r=(0.2, -0.6, -1), hand_l=(-0.16, 0.32, 1.10), elbow_l=(-0.6, 0, -1), fist_l=0.2)


def st_sweep(t0):
    ch = P(ST, pelvis=(0, -0.04, -0.10), pelvis_rot=(-40, 0, 0), spine=(-34, -4, 0), head=(68, -2, 0), grip_r=(0.40, -0.10, 1.12), wrist_r=(-110, 20, 130), elbow_r=(0.8, -0.6, -0.6), hand_l=(-0.10, 0.42, 1.18))
    hit = P(ST, pelvis=(0, 0.12, -0.17), pelvis_rot=(16, 6, 0), spine=(18, 8, 0), head=(-32, -10, 0), grip_r=(0.10, 0.54, 1.12), wrist_r=(4, 12, 160), elbow_r=(0.6, 0, -1), clav_r=(0, 16),
            hand_l=(-0.50, -0.12, 1.22), elbow_l=(-0.8, -0.6, -0.2), foot_l=(-0.14, 0.38, A), foot_r=(0.17, -0.24, A), footrot_r=(-15, 32, 0))
    return [(t0, ST, "smooth"), (t0 + 0.13, ch, "smooth"), (t0 + 0.23, hit, "in"), (t0 + 0.38, P(hit, pelvis_rot=(24, 6, 0), wrist_r=(26, 14, 165)), "out"), (t0 + 0.66, ST, "smooth")], [("Hit", t0 + 0.23)]


def st_turn(t0):
    # full turn on the front foot, staff level, ending in a point at the target
    lv = P(ST, pelvis=(0, 0.02, -0.14), pelvis_rot=(0, 2, 0), spine=(0, 2, 0), head=(0, -2, 0), grip_r=(0.40, 0.20, 1.10), wrist_r=(-70, 4, 150), elbow_r=(0.7, -0.4, -0.8),
           hand_l=(-0.48, 0.02, 1.16), elbow_l=(-0.8, -0.4, -0.4), foot_l=(-0.08, 0.08, A), foot_r=(0.16, -0.08, A + 0.05), footrot_l=(0, 14, 0))
    hit = P(ST, root_yaw=360, pelvis=(0, 0.14, -0.18), pelvis_rot=(14, 8, 0), spine=(18, 10, 0), head=(-30, -14, 0), grip_r=(0.12, 0.56, 1.14), wrist_r=(2, 8, 120), elbow_r=(0.6, 0, -1), clav_r=(0, 18),
            hand_l=(-0.48, -0.16, 1.24), elbow_l=(-0.8, -0.6, -0.2), foot_l=(-0.14, 0.40, A), foot_r=(0.17, -0.24, A), footrot_r=(-15, 32, 0))
    return [(t0, ST, "smooth"), (t0 + 0.08, P(ST, root_yaw=-16, pelvis=(0, -0.02, -0.14), spine=(-26, 6, 0), head=(44, -6, 0)), "smooth"), (t0 + 0.16, P(lv, root_yaw=110), "in"), (t0 + 0.23, P(lv, root_yaw=250), "linear"),
            (t0 + 0.31, hit, "out"), (t0 + 0.45, P(hit, pelvis=(0, 0.13, -0.16)), "smooth"), (t0 + 0.74, P(ST, root_yaw=360), "smooth")], [("Hit", t0 + 0.31)]


def st_call(t0):
    up = P(ST, pelvis=(0, -0.03, 0.0), pelvis_rot=(-18, -6, 0), spine=(-10, -14, 0), head=(26, 10, 0), grip_r=(0.20, 0.14, 1.62), wrist_r=(0, 96, 90), elbow_r=(0.9, 0, -0.3), clav_r=(24, 0),
           hand_l=(-0.36, 0.20, 1.50), elbow_l=(-0.9, 0, -0.3), clav_l=(16, 0), foot_r=(0.16, -0.10, A))
    dn = P(ST, pelvis=(0, 0.14, -0.28), pelvis_rot=(8, 14, 0), spine=(10, 20, 0), head=(-18, -26, 0), grip_r=(0.12, 0.54, 0.98), wrist_r=(2, 14, 90), elbow_r=(0.8, 0, -0.8), clav_r=(0, 16),
           hand_l=(-0.46, -0.06, 1.06), elbow_l=(-0.8, -0.6, -0.2), foot_l=(-0.14, 0.42, A), foot_r=(0.17, -0.26, A), footrot_r=(-15, 34, 0))
    return [(t0, ST, "smooth"), (t0 + 0.16, up, "smooth"), (t0 + 0.21, up, "smooth"), (t0 + 0.30, dn, "in"), (t0 + 0.46, P(dn, pelvis=(0, 0.14, -0.26)), "out"), (t0 + 0.78, ST, "smooth")], [("Hit", t0 + 0.30)]


def clip_st_basic():
    d = _join([(st_sweep, 0.0), (st_turn, 0.70), (st_call, 1.48)])
    # the turn ends at 360 deg: stay there, so nothing unwinds at the section border
    d["keys"] = [(t, P(p, root_yaw=360) if t >= 1.48 else p, e) for t, p, e in d["keys"]]
    return d


# ------------------------------------------------------------------------------------------------ idle stances (one per weapon style)
def nudge(p, **d):
    """pose with small offsets added to the named channels"""
    q = dict(p)
    for k, v in d.items():
        q[k] = tuple(a + b for a, b in zip(q[k], v))
    return q


def idle(b, beat=1.4, bob=0.02, hands=0.015, sway=1.0):
    """Two breaths: the knees give, the chest folds a little and the hands follow late; the head scans on the second breath."""
    ch = [("grip_" if "grip_" + s in b else "hand_") + s for s in "lr"]
    import math
    def at(t):
        a = 2 * math.pi * t / beat                              # breath; the hands follow a little later
        d, h, w = (1 - math.cos(a)) / 2, (1 - math.cos(a - 0.7)) / 2, (1 - math.cos(a / 2)) / 2
        off = (0.005 * sway * w, 0, -bob * 0.5 * d - hands * h)
        return nudge(b, pelvis=(0.005 * sway * w, 0, -bob * d), spine=(0, 1.8 * sway * d, 0), head=(4 * sway * w, -1.3 * sway * d, 0), **{ch[0]: off, ch[1]: off})
    n = 24
    return dict(keys=[(2 * beat * i / n, at(2 * beat * i / n), "linear") for i in range(n + 1)], notifies=[], loop=True)


IDLE = {
    # boxer's guard: hips and chest half side-on, rear heel up, chin down, lead fist at cheek height, rear fist at the chin, elbows over the ribs
    "kachi": (P(CG, pelvis=(0, 0, -0.12), pelvis_rot=(-34, 4, 0), spine=(-6, 12, 0), head=(38, -4, 0), foot_l=(-0.14, 0.26, A), foot_r=(0.16, -0.24, A + 0.02), footrot_l=(-16, 0, 0), footrot_r=(-55, 16, 0),
                hand_l=(-0.09, 0.38, 1.21), hand_r=(0.13, 0.20, 1.19), elbow_l=(-0.35, -0.2, -1), elbow_r=(0.45, -0.3, -1)), 1.1, 0.032, 0.035),
    # sword low at the side, point forward and down, free hand measuring the distance
    "ryuji": (P(KT, pelvis=(0, 0, -0.13), pelvis_rot=(-34, 6, 0), spine=(-12, 8, 0), head=(44, -10, 0), foot_l=(-0.14, 0.30, A), foot_r=(0.16, -0.30, A),
                grip_r=(0.36, -0.08, 0.96), wrist_r=(-14, 4, 90), elbow_r=(0.7, -0.9, -0.6), hand_l=(-0.10, 0.38, 1.04)), 1.4, 0.030, 0.02),
    # shield shoulder first, weight sunk behind it
    "aegis": (P(GUARD, pelvis=(0, 0, -0.15), pelvis_rot=(-36, 6, 0), spine=(-14, 8, 0), head=(46, -10, 0), foot_l=(-0.18, 0.30, A), foot_r=(0.20, -0.28, A), footrot_r=(-45, 0, 0),
                hand_l=(-0.22, 0.34, 0.90), elbow_l=(-0.9, -0.3, -0.5), grip_r=(0.36, 0.06, 1.00), wrist_r=(-40, 58, 90), elbow_r=(0.7, -1, -0.4)), 1.4, 0.018, 0.012),
    # relaxed caster, staff upright at the side, free hand low and open
    "seraphina": (P(ST, pelvis=(0, 0, -0.04), pelvis_rot=(-18, 0, 0), spine=(-6, 0, 0), head=(24, 0, 0), foot_l=(-0.09, 0.20, A), foot_r=(0.08, -0.10, A), footrot_r=(-35, 0, 0),
                    grip_r=(0.30, 0.14, 1.06), wrist_r=(0, 74, 90), hand_l=(-0.20, 0.24, 1.02), elbow_l=(-0.7, -0.3, -1)), 1.7, 0.010, 0.02),
    # reading stance: weight on the rear leg, casting hand raised
    "vex": (P(GR, pelvis=(0, 0, -0.04), pelvis_rot=(-10, 0, 0), spine=(-4, 0, 0), head=(14, 2, 0), foot_l=(-0.18, 0.20, A), foot_r=(0.06, -0.06, A), footrot_l=(6, 0, 0), footrot_r=(-35, 0, 0),
              grip_r=(0.24, 0.24, 1.12), wrist_r=(0, 66, 90)), 1.7, 0.008, 0.025),
    # low assassin crouch, both blades up
    "kage": (P(KG, pelvis=(0, 0, -0.20), pelvis_rot=(-30, 10, 0), spine=(-8, 14, 0), head=(36, -20, 0), foot_l=(-0.20, 0.36, A), foot_r=(0.20, -0.30, A), footrot_r=(-45, 18, 0)), 1.2, 0.024, 0.02),
    # wand forward, feet crossed under her
    "freya": (P(GUARD, pelvis=(0, 0, -0.04), pelvis_rot=(-20, 0, 0), spine=(-8, 0, 0), head=(28, 0, 0), foot_l=(-0.06, 0.20, A), foot_r=(0.04, -0.12, A), footrot_r=(-35, 0, 0),
                hand_r=(0.26, 0.22, 1.08), elbow_r=(0.4, -0.6, -1), hand_l=(-0.22, 0.16, 1.04), elbow_l=(-0.7, -0.4, -1), fist_l=0.2, spread_l=0.4), 1.7, 0.010, 0.022),
    # two-handed sword trailing: deep bent knees, body coiled over the hilt (the game keeps both hands on the handle)
    "ignis": (P(GS, pelvis=(0, 0, -0.20), pelvis_rot=(-30, 8, 0), spine=(-18, 12, 0), head=(44, -14, 0), foot_l=(-0.18, 0.38, A), foot_r=(0.20, -0.30, A)), 1.2, 0.022, 0.015),
    "titan": (KI, 1.4, 0.022, 0.025),
    # axe carried low and wide, chest open
    "brutus": (P(GUARD, pelvis=(0, 0, -0.15), pelvis_rot=(-20, 6, 0), spine=(-8, 8, 0), head=(26, -10, 0), foot_l=(-0.26, 0.32, A), foot_r=(0.24, -0.30, A), footrot_l=(6, 0, 0), footrot_r=(-40, 0, 0),
                 hand_l=(-0.32, 0.28, 1.00), elbow_l=(-1, -0.4, -0.6), hand_r=(0.34, 0.06, 0.96), elbow_r=(0.8, -0.8, -0.6)), 1.4, 0.024, 0.015),
}


CLIPS = {
    "Kachi_Idle_kachi": lambda: idle(*IDLE["kachi"]),
    "Kachi_Idle_ryuji": lambda: idle(*IDLE["ryuji"]),
    "Kachi_Idle_aegis": lambda: idle(*IDLE["aegis"]),
    "Kachi_Idle_seraphina": lambda: idle(*IDLE["seraphina"]),
    "Kachi_Idle_vex": lambda: idle(*IDLE["vex"]),
    "Kachi_Idle_kage": lambda: idle(*IDLE["kage"]),
    "Kachi_Idle_freya": lambda: idle(*IDLE["freya"]),
    "Kachi_Idle_ignis": lambda: idle(*IDLE["ignis"]),
    "Kachi_Idle_titan": lambda: idle(*IDLE["titan"]),
    "Kachi_Idle_brutus": lambda: idle(*IDLE["brutus"]),
    "Kachi_TitanKiWave": clip_titan_kiwave,
    "Kachi_TitanKiField": clip_titan_kifield,
    "Kachi_TitanKiBurst": clip_titan_kiburst,
    "Kachi_KatanaBasic": clip_kt_basic,
    "Kachi_ClawBasic": clip_cg_basic,
    "Kachi_StaffBasic": clip_st_basic,
    "Kachi_GreatswordBasic": clip_gs_basic,
    "Kachi_GreatswordSlam": clip_gs_slam,
    "Kachi_GreatswordSpin": clip_gs_spin,
    "Kachi_KarambitBasic": clip_kb_basic,
    "Kachi_GrimoireBasic": clip_gr_basic,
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
