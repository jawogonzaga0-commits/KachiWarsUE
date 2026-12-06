"""Minion robot (tripod mech) procedural animation set. Pure python: returns Pose dicts per time."""
import math
from animkit import *

LEGS = {'l': -1, 'r': 1}     # y side sign (robot left = -Y, right = +Y)


def legs_cycle(p, t, cycle, yaw_amp, pitch_amp, lift_deg, phases, stance=0.58):
    """Ground-hugging tripod gait matched to MinionRobot's splayed 3-leg geometry.
    Front legs (l/r) splay forward-outward (~45 deg): sweeping thigh YAW drives horizontal
    forward/back travel parallel to the ground plane (zero floor penetration), while knee/roll
    cleanly picks the foot up during swing and keeps the foot pad level on the deck during stance.
    Back leg (b) points rear-down: thigh pitch pushes back while calf counter-extends to hold
    constant ground height through stance, then folds up sharply on swing."""
    for leg, ph in phases.items():
        swing, lift = gait_leg(t / cycle + ph, stance)
        if leg == 'b':
            # Back leg points rear-down (dx=-35, dz=-26.5):
            # -pitch lifts (-X) UP; +pitch swings (-Z) forward (+X) while dipping (-X) down.
            # Pair thigh_b (+swing) with negative calf_b bend to keep foot_b right at deck level across stance,
            # then lift sharply (-pitch on thigh_b + fold on calf_b) during swing.
            th_p = pitch_amp * 0.80 * swing - lift_deg * 0.70 * lift
            cf_p = -pitch_amp * 1.15 * max(0.0, swing) + pitch_amp * 0.35 * max(0.0, -swing) - lift_deg * 0.65 * lift
            ft_p = -(th_p + cf_p) * 0.85
            p.add('thigh_b', rot=(0, th_p, 0))
            p.add('calf_b', rot=(0, cf_p, 0))
            p.add('foot_b', rot=(0, ft_p, 0))
        else:
            sgn = LEGS[leg]
            # Yaw sweep: for left leg (sgn=-1), +yaw moves foot +X (forward); for right leg (sgn=+1), -yaw moves +X.
            th_yaw = -sgn * yaw_amp * swing
            # Subtle forward pitch during stance balanced by knee; crisp roll+knee lift during swing.
            th_p = pitch_amp * 0.22 * swing + lift_deg * 0.20 * lift
            cf_p = -pitch_amp * 0.28 * swing - lift_deg * 0.55 * lift
            th_roll = -sgn * lift_deg * 0.90 * lift
            cf_roll = -sgn * lift_deg * 0.55 * lift
            ft_roll = sgn * lift_deg * 1.35 * lift
            ft_p = -(th_p + cf_p) * 0.85
            ft_yaw = -th_yaw * 0.65   # keep foot pad pointing forward down the lane
            p.add('thigh_' + leg, rot=(th_roll, th_p, th_yaw))
            p.add('calf_' + leg, rot=(cf_roll, cf_p, 0))
            p.add('foot_' + leg, rot=(ft_roll, ft_p, ft_yaw))


def idle(t, L=4.0):
    p = Pose(); ph = TAU * t / L
    p.add('spine_01', loc=(0, 0, 1.4 * math.sin(2 * ph)), rot=(1.2 * math.sin(ph), 2.0 * math.sin(2 * ph + 1.0),
          10 * math.sin(ph) + 2.5 * math.sin(3 * ph + 0.4)))
    p.add('pelvis', rot=(0.8 * math.sin(ph + 0.5), 0, -2.0 * math.sin(ph)))
    for s, o in (('l', 0.0), ('r', 1.7)):
        p.add('upperarm_' + s, rot=(0, 4.5 * math.sin(2 * ph + o), 2.0 * math.sin(ph + o)))
        p.add('lowerarm_' + s, rot=(0, 5.0 * math.sin(2 * ph + o + 0.7), 0))
        # servo micro-twitch of the claws (quick open/close bursts)
        tw = max(0.0, math.sin(4 * ph + o)) ** 6
        p.add('claw_upper_' + s, rot=(0, 3 + 10 * tw, 0)); p.add('claw_lower_' + s, rot=(0, -3 - 10 * tw, 0))
        p.add('hand_' + s, rot=(4 * math.sin(3 * ph + o), 0, 0))
    return p


def locomotion(t, cycle, yaw_amp, pitch_amp, lift_deg, lean, bob, arm):
    p = Pose(); ph = TAU * t / cycle
    legs_cycle(p, t, cycle, yaw_amp, pitch_amp, lift_deg, {'l': 0.0, 'r': 0.34, 'b': 0.67}, stance=0.58)
    stomp = abs(math.sin(3 * ph / 2))           # three heavy foot-plants per cycle
    # Weight shift & forward drive surge on each tripod stomp
    sway = math.sin(ph)
    pelvis_yaw = 5.5 * math.sin(ph + 0.5)
    p.add('pelvis',
          loc=(1.8 * math.cos(3 * ph), 1.4 * sway, -bob * 0.55 + bob * (1.0 - stomp)),
          rot=(3.2 * sway, 1.5 * math.sin(3 * ph), pelvis_yaw))
    # Upper chassis counter-twists so the glowing core eye stays locked straight ahead (+X)
    p.add('spine_01',
          loc=(0, 0, 0.55 * bob * math.sin(3 * ph)),
          rot=(-3.5 * sway, lean + 2.8 * math.sin(3 * ph + 0.7), -pelvis_yaw * 0.95 - 3.0 * sway))
    # Weaponized arms pump aggressively in counter-phase to the front legs
    for s, o, sg in (('l', math.pi, -1), ('r', 0.0, 1)):
        sw = math.sin(ph + o)
        p.add('upperarm_' + s, rot=(sg * (4.0 + 3.0 * sw), arm * sw - 4.0, -sg * 4.0 * sw))
        p.add('lowerarm_' + s, rot=(0, 0.65 * arm * math.sin(ph + o - 0.55) - 10.0, 0))
        p.add('hand_' + s, rot=(sg * 6.0 * sw, 0, 0))
        cl = 4.0 + 5.0 * max(0.0, sw)
        p.add('claw_upper_' + s, rot=(0, cl, 0)); p.add('claw_lower_' + s, rot=(0, -cl, 0))
    return p


def walk(t, L=22 / 30):  return locomotion(t, L, 24, 16, 22, -5.0, 2.4, 16)
def run(t, L=14 / 30):   return locomotion(t, L, 34, 24, 30, -10.5, 3.8, 28)

ATTACK_HIT = 0.30
def attack(t):
    p = Pose()
    K = lambda pts: track(t, pts)
    # right claw punch with torso twist; left arm guards
    yaw = K([(0, 0), (0.18, 26), (0.30, -32), (0.42, -26), (0.80, 0)])
    pitch = K([(0, 0), (0.18, 6), (0.30, -14), (0.45, -9), (0.80, 0)])
    p.add('spine_01', rot=(K([(0, 0), (0.18, -4), (0.30, 6), (0.8, 0)]), pitch, yaw))
    p.add('pelvis', loc=(K([(0, 0), (0.18, -4), (0.30, 9), (0.45, 7), (0.8, 0)]), 0, K([(0, 0), (0.18, 2), (0.30, -2), (0.8, 0)])),
          rot=(0, 0, 0.3 * yaw))
    p.add('upperarm_r', rot=(0, K([(0, 0), (0.18, -18), (0.30, 42), (0.42, 36), (0.8, 0)]), K([(0, 0), (0.18, 10), (0.30, -8), (0.8, 0)])))
    p.add('lowerarm_r', rot=(0, K([(0, 0), (0.18, 28), (0.30, -40), (0.42, -34), (0.8, 0)]), 0))
    p.add('hand_r', rot=(K([(0, 0), (0.18, -20), (0.30, 25), (0.36, 0), (0.8, 0)]), 0, 0))
    opn = K([(0, 0), (0.10, 28), (0.24, 30), (0.29, -4), (0.34, 0), (0.6, 4), (0.8, 0)])
    p.add('claw_upper_r', rot=(0, opn, 0)); p.add('claw_lower_r', rot=(0, -opn, 0))
    p.add('upperarm_l', rot=(0, K([(0, 0), (0.2, 14), (0.32, -10), (0.8, 0)]), 0))
    p.add('lowerarm_l', rot=(0, K([(0, 0), (0.2, 20), (0.32, 6), (0.8, 0)]), 0))
    # legs brace into the punch (back leg pushes)
    p.add('thigh_b', rot=(0, K([(0, 0), (0.18, 6), (0.30, -10), (0.8, 0)]), 0))
    p.add('thigh_l', rot=(0, K([(0, 0), (0.18, -6), (0.30, 8), (0.8, 0)]), 0))
    p.add('thigh_r', rot=(0, K([(0, 0), (0.18, -6), (0.30, 8), (0.8, 0)]), 0))
    return p
ATTACK_LEN = 0.80
ATTACK_CURVE = [(0, 0), (0.18, 0.35), (0.29, 1.0), (0.45, 0.6), (0.8, 0)]

def hitreact(t):
    p = Pose()
    jolt = track(t, [(0, 0), (0.06, 1.0), (0.16, 0.55), (0.40, 0)], 'cr')
    p.add('spine_01', rot=(damped(t, 0.02, 7, 5, 9), 16 * jolt, damped(t, 0.0, 6, 4, 8)))
    p.add('pelvis', loc=(-7 * jolt, 0, 1.5 * jolt))
    for s, sg in (('l', -1), ('r', 1)):
        p.add('upperarm_' + s, rot=(sg * 8 * jolt, -16 * jolt, 0))
        p.add('lowerarm_' + s, rot=(0, 18 * jolt, 0))
        p.add('claw_upper_' + s, rot=(0, 20 * jolt, 0)); p.add('claw_lower_' + s, rot=(0, -20 * jolt, 0))
    return p
HIT_LEN = 0.40

def death(t):
    p = Pose()
    K = lambda pts, m='smooth': track(t, pts, m)
    # jolt back, sparks, then collapse forward onto the hip block; legs splay
    drop = K([(0, 0), (0.25, 3), (0.70, -27), (0.82, -23), (0.92, -26), (1.6, -26)])
    p.add('pelvis', loc=(K([(0, 0), (0.25, -6), (0.9, 4), (1.6, 4)]), 0, drop),
          rot=(K([(0, 0), (0.3, -5), (0.85, 9), (1.6, 9)]), K([(0, 0), (0.25, 6), (0.85, -6), (1.6, -6)]), K([(0, 0), (0.3, 12), (1.6, 10)])))
    p.add('spine_01', rot=(K([(0, 0), (0.2, 8), (0.9, 14), (1.6, 14)]) + damped(t, 0.05, 6, 9, 6),
                           K([(0, 0), (0.22, 20), (0.80, -42), (0.92, -36), (1.05, -40), (1.6, -40)]),
                           K([(0, 0), (0.22, -18), (0.9, 8), (1.6, 8)])))
    for s, sg in (('l', -1), ('r', 1)):
        p.add('thigh_' + s, rot=(sg * K([(0, 0), (0.3, -3), (0.85, -34), (1.6, -32)]), K([(0, 0), (0.85, 6), (1.6, 6)]), 0))
        p.add('calf_' + s, rot=(sg * K([(0, 0), (0.85, -18), (1.6, -18)]), 0, 0))
        p.add('foot_' + s, rot=(-sg * K([(0, 0), (0.85, -50), (1.6, -50)]), 0, 0))
        p.add('upperarm_' + s, rot=(sg * K([(0, 0), (0.2, 25), (0.8, -6), (1.6, -6)]), K([(0, 0), (0.2, -30), (0.85, 12), (1.6, 10)]), 0))
        p.add('lowerarm_' + s, rot=(0, K([(0, 0), (0.2, 30), (0.85, -38), (0.95, -30), (1.6, -34)]), 0))
        opn = K([(0, 0), (0.15, 35), (0.5, 10), (0.9, 26), (1.6, 26)])
        p.add('claw_upper_' + s, rot=(0, opn, 0)); p.add('claw_lower_' + s, rot=(0, -opn, 0))
    p.add('thigh_b', rot=(0, K([(0, 0), (0.85, 34), (1.6, 32)]), 0))
    p.add('calf_b', rot=(0, K([(0, 0), (0.85, -22), (1.6, -22)]), 0))
    p.add('foot_b', rot=(0, K([(0, 0), (0.85, -18), (1.6, -18)]), 0))
    return p
DEATH_LEN = 1.6
DEATH_CURVE = [(0, 0), (0.08, 1.0), (0.16, 0.1), (0.26, 0.9), (0.36, 0.0), (0.5, 0.7), (0.62, -0.1), (0.75, 0.4), (1.0, -0.34), (1.6, -0.34)]
DEATH_EXPLODE = 1.15

ANIMS = {
    # name: (fn, length, loop, authored ground speed cm/s)
    'Idle': (idle, 4.0, True, 0),
    'Walk': (walk, 22 / 30, True, 200),
    'Run': (run, 14 / 30, True, 415),
    'Attack': (attack, ATTACK_LEN, False, 0),
    'HitReact': (hitreact, HIT_LEN, False, 0),
    'Death': (death, DEATH_LEN, False, 0),
}
CURVES = {'Attack': ATTACK_CURVE, 'Death': DEATH_CURVE}
NOTIFIES = {'Attack': [('Hit', ATTACK_HIT)], 'Death': [('Explode', DEATH_EXPLODE)]}
