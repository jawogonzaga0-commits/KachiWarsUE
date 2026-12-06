"""GPU monster (mechanical panther) procedural animation set. Pure python: returns Pose dicts per time."""
import math
from animkit import *

TAIL = ['tail_01', 'tail_02', 'tail_03', 'tail_04', 'tail_05']

def tail_wave(p, t, freq, yaw_amp, pitch_base, pitch_amp, lag=0.55):
    for i, b in enumerate(TAIL):
        k = (i + 1) / len(TAIL)
        p.add(b, rot=(0, pitch_base * (1 - 0.5 * k) + pitch_amp * math.sin(TAU * freq * t - i * lag),
                      yaw_amp * (0.4 + 0.6 * k) * math.sin(TAU * freq * t - i * lag)))

def leg(p, kind, side, swing, lift, amp, lift_deg):
    if kind == 'front':
        p.add('upperarm_' + side, rot=(0, amp * swing + 0.25 * lift_deg * lift, 0))
        p.add('lowerarm_' + side, rot=(0, -lift_deg * lift, 0))
        p.add('hand_' + side, rot=(0, -amp * swing * 0.6 + 0.9 * lift_deg * lift, 0))
    else:
        p.add('thigh_' + side, rot=(0, amp * swing + 0.2 * lift_deg * lift, 0))
        p.add('calf_' + side, rot=(0, -lift_deg * lift, 0))
        p.add('foot_' + side, rot=(0, -amp * swing * 0.7 + 0.8 * lift_deg * lift, 0))

def gait(t, cycle, phases, stance, amp_f, amp_h, lift_f, lift_h, bob, lean, flex, tail_amp):
    p = Pose(); ph = TAU * t / cycle
    for (kind, side), off in phases.items():
        swing, lift = gait_leg(t / cycle + off, stance)
        leg(p, kind, side, swing, lift, amp_f if kind == 'front' else amp_h, lift_f if kind == 'front' else lift_h)
    p.add('pelvis', loc=(0, 0, bob * math.cos(2 * ph)), rot=(2.5 * math.sin(ph), lean, 3.5 * math.sin(ph)))
    p.add('spine_01', rot=(-1.2 * math.sin(ph), flex * math.sin(2 * ph), -2 * math.sin(ph)))
    p.add('spine_02', rot=(-1.2 * math.sin(ph), -flex * math.sin(2 * ph + 0.5), -2 * math.sin(ph)))
    # head stays stable (counter the body) and looks slightly down the lane
    p.add('neck', rot=(1.5 * math.sin(ph), -lean - 3 + 0.6 * flex * math.sin(2 * ph + 1.2), 3 * math.sin(ph + 0.4)))
    p.add('jaw', rot=(0, -4 - 3 * max(0, math.sin(2 * ph)), 0))
    tail_wave(p, t, 1.0 / cycle, tail_amp, 4, 6)
    return p

def walk(t, L=0.88):
    return gait(t, L, {('hind', 'l'): 0.0, ('front', 'l'): 0.25, ('hind', 'r'): 0.5, ('front', 'r'): 0.75},
                0.68, 22, 20, 32, 28, 1.5, -1.5, 2.0, 11)
def run(t, L=16 / 30):
    return gait(t, L, {('front', 'l'): 0.0, ('hind', 'r'): 0.06, ('front', 'r'): 0.5, ('hind', 'l'): 0.56},
                0.52, 34, 32, 54, 48, 3.4, -3.5, 4.5, 17)

def idle(t, L=4.0):
    p = Pose(); ph = TAU * t / L
    br = math.sin(2 * ph)                      # breathing, 2 per loop
    p.add('pelvis', loc=(0.8 * math.sin(ph), 0, 0.6 * br), rot=(1.2 * math.sin(ph), 0, 0))
    p.add('spine_01', loc=(0, 0, 0.6 * br), rot=(0, 1.2 * br, 0))
    p.add('spine_02', loc=(0, 0, 0.5 * br), rot=(0, -0.8 * br, 0))
    p.add('neck', rot=(3 * math.sin(ph + 0.3), 3 * math.sin(2 * ph + 1.4), 14 * math.sin(ph) + 3 * math.sin(3 * ph)))
    p.add('head', rot=(4 * math.sin(ph + 0.8), -2 * math.sin(2 * ph), 4 * math.sin(ph)))
    growl = max(0.0, math.sin(ph - 0.6)) ** 4
    p.add('jaw', rot=(0, -3 - 14 * growl + 2.5 * math.sin(14 * ph) * growl, 0))
    for s in 'lr':
        p.add('upperarm_' + s, rot=(0, 0.8 * br, 0)); p.add('hand_' + s, rot=(0, -0.8 * br, 0))
    tail_wave(p, t, 2.0 / L, 9, 8, 5, 0.7)
    return p

ATTACK_HIT = 0.32
def attack(t):
    """Overclock lunge slam: rear up, lunge forward ~55 cm and slam both front paws + bite."""
    p = Pose(); K = lambda pts, m='smooth': track(t, pts, m)
    p.add('pelvis', loc=(K([(0, 0), (0.22, -16), (0.34, 55), (0.45, 48), (0.75, 0)]), 0, K([(0, 0), (0.22, 7), (0.34, -4), (0.45, -2), (0.75, 0)])),
          rot=(K([(0, 0), (0.34, 4), (0.5, -2), (0.75, 0)]), K([(0, 0), (0.22, 13), (0.34, -9), (0.48, -4), (0.75, 0)]), 0))
    p.add('spine_01', rot=(0, K([(0, 0), (0.22, 6), (0.34, -4), (0.75, 0)]), 0))
    p.add('spine_02', rot=(0, K([(0, 0), (0.22, 8), (0.34, -6), (0.75, 0)]), 0))
    p.add('neck', rot=(0, K([(0, 0), (0.22, 10), (0.33, -22), (0.45, -16), (0.75, 0)]), K([(0, 0), (0.33, 4), (0.75, 0)])))
    p.add('head', rot=(0, K([(0, 0), (0.22, 8), (0.33, -10), (0.75, 0)]), 0))
    p.add('jaw', rot=(0, K([(0, 0), (0.18, -30), (0.30, -34), (0.33, 0), (0.42, -6), (0.75, 0)]), 0))
    for s in 'lr':
        p.add('upperarm_' + s, rot=(0, K([(0, 0), (0.22, 52), (0.33, -10), (0.45, -6), (0.75, 0)]), 0))
        p.add('lowerarm_' + s, rot=(0, K([(0, 0), (0.22, 58), (0.33, 4), (0.75, 0)]), 0))
        p.add('hand_' + s, rot=(0, K([(0, 0), (0.22, -30), (0.33, 10), (0.4, 0), (0.75, 0)]), 0))
        p.add('thigh_' + s, rot=(0, K([(0, 0), (0.22, -14), (0.34, -38), (0.45, -30), (0.75, 0)]), 0))
        p.add('calf_' + s, rot=(0, K([(0, 0), (0.22, 10), (0.34, 6), (0.75, 0)]), 0))
        p.add('foot_' + s, rot=(0, K([(0, 0), (0.22, 4), (0.34, 30), (0.45, 24), (0.75, 0)]), 0))
    for i, b in enumerate(TAIL):
        k = (i + 1) / 5
        p.add(b, rot=(0, K([(0, 0), (0.22, 18), (0.34, -14), (0.75, 0)]) * (1 - 0.4 * k),
                      (K([(0, 0), (0.3, 0), (0.75, 0)]) + damped(t, 0.30, 26 * k, 2.6, 4.0 - 0.0 * i)) ))
    return p
ATTACK_LEN = 0.75
ATTACK_CURVE = [(0, 0), (0.22, 0.72), (0.32, 1.0), (0.5, 0.5), (0.75, 0)]

LASER_FIRE = 0.45
LASER_LEN = 1.50
def laser(t):
    """Mouth laser cannon: brace paws wide, gather energy with jaw wide open, blast sustained laser with recoil."""
    p = Pose(); K = lambda pts, m='smooth': track(t, pts, m)
    # High-frequency recoil shudder during active beam emission (0.45 .. 1.05 s)
    beam_on = 1.0 if 0.45 <= t <= 1.05 else 0.0
    env = math.sin(math.pi * clamp((t - 0.45) / 0.60)) if beam_on > 0 else 0.0
    shudder = env * math.sin(TAU * 18.0 * t)
    # Pelvis crouches to brace, then kicks back under laser thrust
    p.add('pelvis',
          loc=(K([(0, 0), (0.35, -10), (0.45, -12), (0.52, -26), (1.02, -22), (1.50, 0)]),
               0,
               K([(0, 0), (0.35, -8), (0.52, -11), (1.02, -9), (1.50, 0)])),
          rot=(0.8 * shudder,
               K([(0, 0), (0.35, 9), (0.45, 12), (0.52, 15), (1.02, 13), (1.50, 0)]) + 1.2 * shudder,
               0))
    # Arch spine slightly so chest & head project straight ahead (+X)
    p.add('spine_01', rot=(0, K([(0, 0), (0.35, -4), (0.52, -6), (1.02, -5), (1.50, 0)]), 0))
    p.add('spine_02', rot=(0, K([(0, 0), (0.35, -5), (0.52, -8), (1.02, -6), (1.50, 0)]), 0))
    # Neck & head stay dead level along +X aimed at the target
    p.add('neck', rot=(1.2 * shudder, K([(0, 0), (0.35, -2), (0.45, 2), (0.52, 4), (1.02, 3), (1.50, 0)]) + 1.5 * shudder, 0))
    p.add('head', rot=(0, K([(0, 0), (0.35, 3), (0.52, 5), (1.02, 4), (1.50, 0)]) - 1.5 * shudder, 0))
    # Jaw cranks wide open during charge and locks wide during beam discharge
    p.add('jaw', rot=(0, K([(0, 0), (0.18, -22), (0.40, -38), (0.50, -44), (1.02, -42), (1.22, -8), (1.50, 0)]) + 2.5 * shudder, 0))
    # Front and hind legs dig firmly into the deck to resist beam recoil
    for s, sg in (('l', -1), ('r', 1)):
        p.add('upperarm_' + s, rot=(sg * K([(0, 0), (0.35, 10), (1.02, 12), (1.50, 0)]),
                                    K([(0, 0), (0.35, 20), (0.52, 30), (1.02, 26), (1.50, 0)]), 0))
        p.add('lowerarm_' + s, rot=(0, K([(0, 0), (0.35, -18), (0.52, -26), (1.02, -22), (1.50, 0)]), 0))
        p.add('hand_' + s, rot=(0, K([(0, 0), (0.35, -2), (0.52, -4), (1.02, -4), (1.50, 0)]), 0))
        p.add('thigh_' + s, rot=(sg * K([(0, 0), (0.35, 6), (1.02, 8), (1.50, 0)]),
                                 K([(0, 0), (0.35, -14), (0.52, -22), (1.02, -18), (1.50, 0)]), 0))
        p.add('calf_' + s, rot=(0, K([(0, 0), (0.35, 16), (0.52, 26), (1.02, 22), (1.50, 0)]), 0))
        p.add('foot_' + s, rot=(0, K([(0, 0), (0.35, -2), (0.52, -4), (1.02, -4), (1.50, 0)]), 0))
    # Tail bristles high during charge and whips back with high-energy vibration
    for i, b in enumerate(TAIL):
        k = (i + 1) / 5.0
        p.add(b, rot=(0,
                      K([(0, 0), (0.35, 14), (0.52, -10), (1.02, -8), (1.50, 0)]) * (1.0 - 0.25 * k) + 3.0 * k * shudder,
                      6.0 * k * env * math.sin(TAU * 12.0 * t - i * 0.5)))
    return p
LASER_CURVE = [(0, 0.0), (0.15, 0.35), (0.42, 0.95), (0.46, 1.0), (0.75, 0.92), (1.04, 0.95), (1.25, 0.25), (1.50, 0.0)]

def hitreact(t):
    p = Pose()
    h = track(t, [(0, 0), (0.07, 1.0), (0.2, 0.55), (0.45, 0)], 'cr')
    p.add('pelvis', loc=(-22 * h, 0, 2 * h), rot=(damped(t, 0.0, 7, 3.3, 7), 6 * h, 0))
    p.add('spine_02', rot=(0, 8 * h, 0))
    p.add('neck', rot=(0, 14 * h, damped(t, 0.02, 9, 3, 7)))
    p.add('jaw', rot=(0, -16 * h, 0))
    for s in 'lr':
        p.add('upperarm_' + s, rot=(0, 14 * h, 0)); p.add('lowerarm_' + s, rot=(0, 8 * h, 0)); p.add('hand_' + s, rot=(0, -14 * h, 0))
        p.add('thigh_' + s, rot=(0, 12 * h, 0)); p.add('foot_' + s, rot=(0, -12 * h, 0))
    for i, b in enumerate(TAIL):
        p.add(b, rot=(0, 16 * h * (1 - i * 0.15), damped(t, 0.05 + 0.03 * i, 10, 2.5, 5)))
    return p
HIT_LEN = 0.45

def death(t):
    p = Pose(); K = lambda pts, m='smooth': track(t, pts, m)
    # stagger + roar, legs buckle, body drops and topples onto its left side
    p.add('pelvis', loc=(K([(0, 0), (0.3, -18), (1.0, -6), (1.8, -6)]), K([(0, 0), (1.0, -10), (1.8, -10)]),
                         K([(0, 0), (0.3, 6), (0.8, -42), (0.92, -36), (1.05, -40), (1.8, -40)])),
          rot=(K([(0, 0), (0.3, 6), (0.75, -14), (1.05, -62), (1.15, -55), (1.3, -60), (1.8, -60)]),
               K([(0, 0), (0.3, 12), (0.8, -8), (1.8, -6)]), K([(0, 0), (0.3, 10), (1.8, 14)])))
    p.add('neck', rot=(K([(0, 0), (0.3, 6), (1.8, -10)]), K([(0, 0), (0.25, 30), (0.5, 22), (1.0, -26), (1.15, -18), (1.8, -24)]),
                       K([(0, 0), (0.3, -14), (1.8, 12)]) + damped(t, 0.05, 8, 5, 5)))
    p.add('jaw', rot=(0, K([(0, 0), (0.2, -38), (0.6, -30), (1.1, -12), (1.8, -14)]), 0))
    p.add('spine_01', rot=(0, K([(0, 0), (0.9, -6), (1.8, -6)]), 0)); p.add('spine_02', rot=(0, K([(0, 0), (0.3, 8), (0.9, -8), (1.8, -8)]), 0))
    for s, sg in (('l', -1), ('r', 1)):
        p.add('upperarm_' + s, rot=(sg * K([(0, 0), (1.0, -14), (1.8, -14)]), K([(0, 0), (0.3, 30), (0.85, -32), (1.8, -30)]), 0))
        p.add('lowerarm_' + s, rot=(0, K([(0, 0), (0.3, 20), (0.85, 70), (1.8, 66)]), 0))
        p.add('hand_' + s, rot=(0, K([(0, 0), (0.85, -40), (1.8, -40)]), 0))
        p.add('thigh_' + s, rot=(sg * K([(0, 0), (1.0, -10), (1.8, -10)]), K([(0, 0), (0.3, -10), (0.9, 46), (1.8, 44)]), 0))
        p.add('calf_' + s, rot=(0, K([(0, 0), (0.9, -86), (1.8, -84)]), 0))
        p.add('foot_' + s, rot=(0, K([(0, 0), (0.9, 38), (1.8, 38)]), 0))
    for i, b in enumerate(TAIL):
        p.add(b, rot=(0, K([(0, 0), (0.3, 20), (1.0, -16), (1.8, -14)]) * (1 - 0.15 * i), K([(0, 0), (0.6, 0), (1.8, 8 + 4 * i)]) + damped(t, 0.2, 12, 2, 3)))
    return p
DEATH_LEN = 1.8
DEATH_CURVE = [(0, 0), (0.1, 1.0), (0.2, 0.2), (0.32, 1.0), (0.45, 0.0), (0.6, 0.8), (0.72, -0.1), (0.9, 0.5), (1.2, -0.34), (1.8, -0.34)]
DEATH_EXPLODE = 1.3

ANIMS = {
    'Idle': (idle, 4.0, True, 0),
    'Walk': (walk, 0.88, True, 180),
    'Run': (run, 16 / 30, True, 375),
    'Attack': (attack, ATTACK_LEN, False, 0),
    'Laser': (laser, LASER_LEN, False, 0),
    'HitReact': (hitreact, HIT_LEN, False, 0),
    'Death': (death, DEATH_LEN, False, 0),
}
CURVES = {'Attack': ATTACK_CURVE, 'Laser': LASER_CURVE, 'Death': DEATH_CURVE}
NOTIFIES = {'Attack': [('Hit', ATTACK_HIT)], 'Laser': [('Fire', LASER_FIRE)], 'Death': [('Explode', DEATH_EXPLODE)]}
