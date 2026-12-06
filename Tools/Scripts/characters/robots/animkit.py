"""Pure-python helpers for procedural keyframe authoring (no unreal import).
A pose is {bone: {'loc': (dx,dy,dz) cm offset from rest, 'rot': (roll, pitch, yaw) degrees}} in the bone's local
(= component-aligned, because every rest rotation is identity) frame.
Unreal conventions (verified): +pitch swings a hanging limb forward / raises a forward-pointing one;
+yaw turns +X toward +Y (robot's right); +roll moves a hanging limb toward -Y (robot's left)."""
import math
TAU = 2 * math.pi

def clamp(x, a=0.0, b=1.0): return max(a, min(b, x))
def smooth(x): x = clamp(x); return x * x * (3 - 2 * x)
def smoother(x): x = clamp(x); return x * x * x * (x * (x * 6 - 15) + 10)
def lerp(a, b, t): return a + (b - a) * t

def track(t, pts, mode='smooth'):
    """Interpolate scalar keyframes [(time, value), ...]. mode 'smooth' = ease-in/out per segment (servo-like),
    'cr' = Catmull-Rom (fluid)."""
    if t <= pts[0][0]: return pts[0][1]
    if t >= pts[-1][0]: return pts[-1][1]
    for i in range(len(pts) - 1):
        t0, v0 = pts[i]; t1, v1 = pts[i + 1]
        if t0 <= t <= t1:
            u = (t - t0) / (t1 - t0) if t1 > t0 else 1.0
            if mode == 'smooth': return lerp(v0, v1, smooth(u))
            if mode == 'linear': return lerp(v0, v1, u)
            vm = pts[i - 1][1] if i > 0 else v0
            vp = pts[i + 2][1] if i + 2 < len(pts) else v1
            u2, u3 = u * u, u * u * u
            return 0.5 * ((2 * v0) + (-vm + v1) * u + (2 * vm - 5 * v0 + 4 * v1 - vp) * u2 + (-vm + 3 * v0 - 3 * v1 + vp) * u3)
    return pts[-1][1]

def damped(t, t0, amp, freq, decay):
    """Damped oscillation starting at t0 (0 before)."""
    if t < t0: return 0.0
    x = t - t0
    return amp * math.exp(-decay * x) * math.sin(TAU * freq * x)

class Pose(dict):
    def add(self, bone, loc=(0, 0, 0), rot=(0, 0, 0)):
        e = self.setdefault(bone, {'loc': [0.0, 0.0, 0.0], 'rot': [0.0, 0.0, 0.0]})
        for i in range(3):
            e['loc'][i] += loc[i]; e['rot'][i] += rot[i]
        return self

def gait_leg(u, stance=0.6):
    """Leg cycle phase u in [0,1): returns (swing, lift). swing +1 = foot fully forward, -1 = fully back.
    Stance: foot travels +1 -> -1 linearly (planted); swing: -1 -> +1 eased with a lift arc."""
    u = u % 1.0
    if u < stance:
        return 1.0 - 2.0 * (u / stance), 0.0
    s = (u - stance) / (1.0 - stance)
    return -1.0 + 2.0 * smooth(s), math.sin(math.pi * s)
