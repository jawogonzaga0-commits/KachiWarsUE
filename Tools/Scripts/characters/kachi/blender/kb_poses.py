# Key poses for Kachi (character space: r=right, f=forward, u=up, metres; angles in degrees).
# Lead (left) foot forward, orthodox guard.  Ankle height at rest ~0.096 m.
A = 0.096

def P(base, **kw):
    d = dict(base); d.update(kw); return d

STANCE = {
    "pelvis": (0.0, 0.0, -0.07), "pelvis_rot": (-18, 4, 0),
    "spine": (12, 6, 0), "head": (6, -6, 0),
    "foot_l": (-0.13, 0.14, A), "foot_r": (0.15, -0.16, A),
    "footrot_l": (-12, 0, 0), "footrot_r": (35, 0, 0),
    "knee_l": (-0.3, 1, 0), "knee_r": (0.4, 1, 0),
    "hand_l": (-0.07, 0.30, 1.29), "hand_r": (0.08, 0.20, 1.27),
    "elbow_l": (-0.7, 0.1, -1), "elbow_r": (0.8, 0.0, -1),
    "fist_l": 1.0, "fist_r": 1.0, "clav_l": (0, 0), "clav_r": (0, 0),
}

# straight right cross at full extension (for calibration)
CROSS = P(STANCE, pelvis_rot=(25, 8, 0), spine=(20, 6, 0), head=(-15, -4, 0),
          hand_r=(-0.02, 0.62, 1.30), elbow_r=(1, 0, -0.3), hand_l=(-0.12, 0.18, 1.30),
          footrot_r=(10, 25, 0), foot_r=(0.13, -0.12, A + 0.02), clav_r=(0, 12))

TPOSE = {}
