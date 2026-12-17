# Kachi animation authoring kit (Blender 5.2, headless).
#
# A clean "animation rig" (bones point at their children, IK on arms and legs) is built from the exported skeleton
# (Kachi_rig.blend).  Clips are written as key poses in character space; each frame is evaluated with the IK and
# converted to Unreal local bone transforms of SK_Kachi (exact, since the export skeleton's frames are known):
#     M_export(pose) = M_anim(pose) @ M_anim(rest)^-1 @ M_export(rest)          (armature space, Blender)
#     Unreal:  position (x, -y, z) * 100,  rotation R_ue = M R_b M,  M = diag(1, -1, 1)
#
# Character space used in the pose dictionaries: (r, f, u) = (right, forward, up) in metres, ground at u = 0.
# Kachi faces -Y in Blender; right = -X.  Angles are degrees.
import bpy, mathutils, math, json, os, sys
import numpy as np
V = mathutils.Vector
Q = mathutils.Quaternion
Mtx = mathutils.Matrix
sys.path.insert(0, os.path.dirname(__file__))
from kb_common import WORK, render_views

FPS = 30
M3 = Mtx(((1, 0, 0), (0, -1, 0), (0, 0, 1)))

def cs(v):
    """character space (r, f, u) -> Blender world"""
    return V((-v[0], -v[1], v[2]))

# ------------------------------------------------------------------ easing
def ease(kind, t):
    t = max(0.0, min(1.0, t))
    if kind == "linear": return t
    if kind == "hold": return 0.0
    if kind == "in": return t * t * t                       # accelerate (wind-up into impact)
    if kind == "out": return 1 - (1 - t) ** 3               # decelerate (follow-through)
    if kind == "snap": return 1 - (1 - t) ** 5              # very fast strike
    if kind == "back":                                      # overshoot settle
        s = 1.70158; t -= 1; return t * t * ((s + 1) * t + s) + 1
    return t * t * (3 - 2 * t)                              # smooth

def lerp(a, b, w):
    if isinstance(a, (int, float)): return a + (b - a) * w
    return tuple(x + (y - x) * w for x, y in zip(a, b))

# ------------------------------------------------------------------ rig
class AnimRig:
    ARM_BONES = ("clavicle", "upperarm", "lowerarm", "hand")
    def __init__(self):
        bpy.ops.wm.open_mainfile(filepath=os.path.join(WORK, "Kachi_rig.blend"))
        self.exp = bpy.data.objects["Armature"]
        self.meshes = [o for o in bpy.data.objects if o.type == 'MESH']
        ed = self.exp.data
        self.names = [b.name for b in ed.bones]
        self.parent = {b.name: (b.parent.name if b.parent else None) for b in ed.bones}
        self.rest_exp = {b.name: b.matrix_local.copy() for b in ed.bones}
        self.head = {b.name: b.head_local.copy() for b in ed.bones}
        self._build_anim_rig()

    def _child_tail(self, n):
        P = self.head
        CH = {"pelvis": "spine_01", "spine_05": "neck_01", "neck_02": "head"}
        for s in "lr":
            CH.update({"clavicle_" + s: "upperarm_" + s, "upperarm_" + s: "lowerarm_" + s, "lowerarm_" + s: "hand_" + s,
                       "hand_" + s: "middle_01_" + s, "thigh_" + s: "calf_" + s, "calf_" + s: "foot_" + s, "foot_" + s: "ball_" + s})
        if n in CH: return P[CH[n]]
        kids = [k for k in self.names if self.parent[k] == n]
        if n == "root": return V((0, -0.2, 0))
        if n == "head": return P[n] + V((0, 0, 0.2))
        if n.startswith("ball"): return P[n] + V((0, -0.07, 0))
        if len(kids) == 1: return P[kids[0]]
        par = self.parent[n]
        return P[n] + (P[n] - P[par]).normalized() * 0.03 if par else P[n] + V((0, 0, 0.1))

    def _build_anim_rig(self):
        ad = bpy.data.armatures.new("AnimRig")
        self.arm = bpy.data.objects.new("AnimRig", ad)
        bpy.context.scene.collection.objects.link(self.arm)
        bpy.context.view_layer.objects.active = self.arm
        for o in bpy.data.objects: o.select_set(o == self.arm)
        bpy.ops.object.mode_set(mode='EDIT')
        for n in self.names:
            b = ad.edit_bones.new(n)
            b.head = self.head[n]
            t = self._child_tail(n)
            if (t - b.head).length < 0.005: t = b.head + V((0, 0, 0.03))
            b.tail = t
        for n in self.names:
            if self.parent[n]: ad.edit_bones[n].parent = ad.edit_bones[self.parent[n]]
        for b in ad.edit_bones:
            d = (b.tail - b.head).normalized()
            # arms/legs: Z forward (-Y) so the elbow/knee bend plane is predictable
            b.align_roll(V((0, -1, 0)) if abs(d.y) < 0.8 else V((0, 0, 1)))
        bpy.ops.object.mode_set(mode='OBJECT')
        self.rest_anim = {b.name: b.matrix_local.copy() for b in ad.bones}
        # IK controls
        self.ctrl = {}
        def empty(name):
            e = bpy.data.objects.new(name, None); bpy.context.scene.collection.objects.link(e); self.ctrl[name] = e; return e
        pb = self.arm.pose.bones
        for s in "lr":
            for limb, mid, end in (("hand", "lowerarm", "hand"), ("foot", "calf", "foot")):
                tgt = empty("IK_%s_%s" % (limb, s)); pole = empty("PL_%s_%s" % (limb, s))
                c = pb["%s_%s" % (mid, s)].constraints.new('IK')
                c.target = tgt; c.pole_target = pole; c.chain_count = 2; c.pole_angle = math.radians(90 if limb == "foot" else -90)   # Z-forward rolls: the knee points along +Z, the elbow along -Z (+90 on the arms wrings them by 180 degrees)
                c.use_tail = False
                # place the IK target at the END bone's head (wrist/ankle): use_tail False => constraint on mid bone
                # drives mid bone's tail (= end bone head) to the target
                c.use_tail = True
                rot = empty("ROT_%s_%s" % (limb, s))
                cr = pb["%s_%s" % (end, s)].constraints.new('COPY_ROTATION'); cr.target = rot; cr.influence = 0.0
                self.ctrl["CR_%s_%s" % (limb, s)] = cr
        self.pb = pb
        self.Rroot = Mtx.Identity(3)

    # ------------------------------------------------------------------ pose helpers
    def reset(self):
        for b in self.pb:
            b.matrix_basis = Mtx()
        bpy.context.view_layer.update()

    def rot_world(self, name, axis_cs, deg, pivot=None):
        """rotate a pose bone (and its children) about a character-space axis (after root yaw) through its head"""
        b = self.pb[name]
        m = b.matrix.copy()
        R = Mtx.Rotation(math.radians(deg), 4, (self.Rroot @ cs(axis_cs)).normalized())
        p = m.to_translation() if pivot is None else pivot
        b.matrix = Mtx.Translation(p) @ R @ Mtx.Translation(-p) @ m
        bpy.context.view_layer.update()

    def ypr(self, name, yaw=0, pitch=0, roll=0):
        # yaw: turn left (+) around up; pitch: lean/bend forward (+) around right axis; roll: tilt to the right (+)
        if yaw: self.rot_world(name, (0, 0, 1), yaw)
        if pitch: self.rot_world(name, (1, 0, 0), -pitch)   # cs right axis: + rotation leans back, so negate
        if roll: self.rot_world(name, (0, 1, 0), roll)

    def roll_arm(self, s, deg, share):
        """turn the hand around the forearm axis; `share` of it already happens in the forearm (there are no twist bones)"""
        pb = self.pb; ax = (pb["hand_" + s].matrix.to_translation() - pb["lowerarm_" + s].matrix.to_translation()).normalized()
        for n, w in (("lowerarm_", share), ("hand_", 1 - share)):
            m = pb[n + s].matrix.copy(); t = m.to_translation()
            pb[n + s].matrix = Mtx.Translation(t) @ Mtx.Rotation(math.radians(deg * w), 4, ax) @ Mtx.Translation(-t) @ m
            bpy.context.view_layer.update()

    def _twist(self, M, MP, b, p):
        """turn of bone b around its own length against its parent p, in degrees from the bind pose"""
        q = (self.rest_anim[p].to_3x3().inverted() @ self.rest_anim[b].to_3x3()).to_quaternion().inverted() @ (MP.inverted() @ M).to_quaternion()
        return (math.degrees(2 * math.atan2(q.y, q.w)) + 180) % 360 - 180

    PHI = list(range(-110, 111, 10))
    def elbow_costs(self, P, s):
        """cost of swinging the elbow by each PHI around the shoulder-hand line: shoulder twist past 75, wrist twist past 75, distance from the authored elbow"""
        pb = self.pb; S, E, H = (pb[n + s].matrix.to_translation() for n in ("upperarm_", "lowerarm_", "hand_")); ax = (H - S).normalized(); bulge = E - S; bulge -= ax * bulge.dot(ax)
        if "hand_" + s not in P or bulge.length < 1e-4: return [abs(f) * .02 for f in self.PHI]
        clav = pb["clavicle_" + s].matrix.to_3x3(); hand = pb["hand_" + s].matrix.to_3x3(); fixed = P.get("wrist_" + s) is not None; res = []
        over = lambda v, lim: max(0.0, abs(v) - lim)
        for f in self.PHI:
            e = S + ax * (E - S).dot(ax) + Mtx.Rotation(math.radians(f), 3, ax) @ bulge; out = (e - S) - ax * (e - S).dot(ax)
            def frame(y):
                y = y.normalized(); z = -(out - y * out.dot(y)).normalized(); x = y.cross(z); return Mtx((x, y, z)).transposed()
            U, L = frame(e - S), frame(H - e)
            c = (over(self._twist(U, clav, "upperarm_" + s, "clavicle_" + s), 75) / 15) ** 2 + (f / 55) ** 2
            if fixed: c += (over(self._twist(hand, L, "hand_" + s, "lowerarm_" + s), 75) / 15) ** 2
            res.append(c)
        return res

    def apply(self, P):
        """Pose dictionary -> rig pose.  Channels (character space r,f,u metres; degrees):
           root_yaw (whole body turn, +left), pelvis (offset), pelvis_rot/spine/head (yaw,pitch,roll),
           clav_<s> (up, fwd), hand_<s> (IK target), elbow_<s> (pole dir), wrist_<s> (yaw,pitch,roll abs),
           fist_<s>, spread_<s>, foot_<s> (ankle target), knee_<s> (pole dir), footrot_<s> (yaw, heel-up pitch, roll), toe_<s>.
           Hand/foot targets are in the root-yawed character frame (hands_body=1: also follow pelvis+spine yaw)."""
        self.Rroot = Mtx.Rotation(math.radians(P.get("root_yaw", 0.0)), 3, V((0, 0, 1)))
        Rr4 = self.Rroot.to_4x4()
        self.reset()
        pb = self.pb
        # pelvis translation + root yaw (about the vertical through the origin) + rotation
        off = P.get("pelvis", (0, 0, 0))
        b = pb["pelvis"]
        m = b.matrix.copy(); m.translation = m.translation + cs(off); b.matrix = Rr4 @ m
        bpy.context.view_layer.update()
        self.ypr("pelvis", *P.get("pelvis_rot", (0, 0, 0)))
        sy, sp, sr = P.get("spine", (0, 0, 0))
        for n, w in (("spine_01", .15), ("spine_02", .2), ("spine_03", .2), ("spine_04", .2), ("spine_05", .25)):
            self.ypr(n, sy * w, sp * w, sr * w)
        hy, hp, hr = P.get("head", (0, 0, 0))
        for n, w in (("neck_01", .3), ("neck_02", .3), ("head", .4)):
            self.ypr(n, hy * w, hp * w, hr * w)
        for s, sign in (("l", 1), ("r", -1)):
            up, fwd = P.get("clav_" + s, (0, 0))
            if up: self.rot_world("clavicle_" + s, (0, 1, 0), up * sign)
            if fwd: self.rot_world("clavicle_" + s, (0, 0, 1), -fwd * sign)
            # fingers: local rotations (anim-rig finger bones: Y along the finger, Z forward) -> curl toward the palm
            fist = P.get("fist_" + s, 0.0)
            spread = P.get("spread_" + s, 0.0)
            sg = -1.0 if s == "l" else 1.0
            for f, sp_ in (("index", 8), ("middle", 0), ("ring", -7), ("pinky", -14)):
                for k, w in (("01", 80), ("02", 95), ("03", 65)):
                    bb = pb["%s_%s_%s" % (f, k, s)]
                    q = Q((0, 0, 1), math.radians(sg * w * fist))
                    if k == "01" and spread:
                        q = q @ Q((1, 0, 0), math.radians(sp_ * spread))
                    bb.rotation_mode = 'QUATERNION'; bb.rotation_quaternion = q
            # thumb folds across the front of the curled fingers (tuned with k52_thumb_probe.py); bone-local X is a
            # pseudo-vector under the L/R mirror, so X rotations keep their sign on both sides
            for k, w in (("01", -55), ("02", -30), ("03", -40)):
                bb = pb["thumb_%s_%s" % (k, s)]
                bb.rotation_mode = 'QUATERNION'; bb.rotation_quaternion = Q((1, 0, 0), math.radians(w * fist))
        yaw_body = (P.get("pelvis_rot", (0, 0, 0))[0] + sy) if P.get("hands_body") else 0.0
        Rb = self.Rroot @ Mtx.Rotation(math.radians(yaw_body), 3, V((0, 0, 1)))
        def W(v):            # character-space point -> world
            return self.Rroot @ cs(v)
        def body(v):
            return self.Rroot @ cs(off) + Rb @ cs(v) if P.get("hands_body") else W(v)
        for s in "lr":
            if "grip_" + s in P:      # weapon handle position: wrist_<s> orients it (forward axis = blade, fingers = cutting edge)
                w0, w1, w2 = P["wrist_" + s]
                Rg = Mtx.Rotation(math.radians(w0), 3, V((0, 0, 1))) @ Mtx.Rotation(math.radians(w1), 3, cs((1, 0, 0))) @ Mtx.Rotation(math.radians(w2), 3, cs((0, 1, 0)))
                fingers = Rg @ cs((1 if s == "r" else -1, 0, 0)); palm = Rg @ cs((0, 0, -1))
                g = cs(P["grip_" + s]) - fingers * 0.068 - palm * 0.018
                P = dict(P); P["hand_" + s] = (-g.x, -g.y, g.z)
            if "hand_" + s in P:
                self.ctrl["IK_hand_" + s].location = body(P["hand_" + s])
                pole = P.get("elbow_" + s, (1.0 if s == "r" else -1.0, -0.4, -1.0))
                T = body(P["hand_" + s]); d = Rb @ cs(pole)
                if P.get("phi_" + s): d = Mtx.Rotation(math.radians(P["phi_" + s]), 3, (T - pb["upperarm_" + s].matrix.to_translation()).normalized()) @ d
                self.ctrl["PL_hand_" + s].location = T + d * 0.6
                self.pb["lowerarm_" + s].constraints[0].influence = 1.0
            else:
                self.pb["lowerarm_" + s].constraints[0].influence = 0.0
            wr = P.get("wrist_" + s)
            cr = self.ctrl["CR_hand_" + s]
            if wr is not None:
                base = self.rest_anim["hand_" + s].to_quaternion()
                e = Rb @ Mtx.Rotation(math.radians(wr[0]), 3, V((0, 0, 1))) @ Mtx.Rotation(math.radians(wr[1]), 3, cs((1, 0, 0))) @ Mtx.Rotation(math.radians(wr[2]), 3, cs((0, 1, 0)))
                self.ctrl["ROT_hand_" + s].rotation_mode = 'QUATERNION'
                self.ctrl["ROT_hand_" + s].rotation_quaternion = e.to_quaternion() @ base
                cr.influence = 1.0
            else:
                cr.influence = 0.0
            # legs (always IK; default = rest ankle position)
            fp = P.get("foot_" + s)
            fr = list(P.get("footrot_" + s, (0, 0, 0))); knee = P.get("knee_" + s, (0.25 if s == "r" else -0.25, 1.0, 0.0))
            planted = 1.0 - ease("smooth", ((fp[2] if fp is not None else 0.1) - 0.20) / 0.14)        # raised legs (kicks, jumps) keep their authored knee
            if planted > 0 and not P.get("free_legs"):
                # a planted foot can only turn so far against the hips (outwards 42, inwards 18); the knee tracks over the toes
                out = 1.0 if s == "l" else -1.0; hip = P.get("pelvis_rot", (0, 0, 0))[0]
                rel = (fr[0] - hip) * out; fy = hip + out * max(-18.0, min(42.0, rel)); fr[0] += (fy - fr[0]) * planted
                ky = math.radians(fy * 0.8 + hip * 0.2); knee = lerp(knee, (-math.sin(ky), math.cos(ky), 0.0), planted)
            tgt = W(fp) if fp is not None else self.Rroot @ self.head["foot_" + s]
            self.ctrl["IK_foot_" + s].location = tgt
            self.ctrl["PL_foot_" + s].location = tgt + self.Rroot @ cs(knee) * 0.8 + V((0, 0, 0.45))
            self.pb["calf_" + s].constraints[0].influence = 1.0
            e = self.Rroot @ Mtx.Rotation(math.radians(fr[0]), 3, V((0, 0, 1))) @ Mtx.Rotation(math.radians(-fr[1]), 3, cs((1, 0, 0)))                 @ Mtx.Rotation(math.radians(fr[2] if len(fr) > 2 else 0), 3, cs((0, 1, 0)))
            self.ctrl["ROT_foot_" + s].rotation_mode = 'QUATERNION'
            self.ctrl["ROT_foot_" + s].rotation_quaternion = e.to_quaternion() @ self.rest_anim["foot_" + s].to_quaternion()
            self.ctrl["CR_foot_" + s].influence = 1.0
        bpy.context.view_layer.update()
        for s in "lr":                      # a hand held in a fixed direction (weapons): the forearm takes its part of the turn
            if P.get("wrist_" + s) is not None and "hand_" + s in P:
                t = self._twist(pb["hand_" + s].matrix.to_3x3(), pb["lowerarm_" + s].matrix.to_3x3(), "hand_" + s, "lowerarm_" + s)
                if abs(t) < 150:
                    m = pb["lowerarm_" + s].matrix.copy(); p0 = m.to_translation(); ax = (pb["hand_" + s].matrix.to_translation() - p0).normalized()
                    pb["lowerarm_" + s].matrix = Mtx.Translation(p0) @ Mtx.Rotation(math.radians(t * .4), 4, ax) @ Mtx.Translation(-p0) @ m
                    bpy.context.view_layer.update()
        for s in "lr":
            k = P.get("punch", 0.0)         # bare fists: thumb up in the guard, knuckles flat (palm down) as the arm reaches full length
            if k and P.get("wrist_" + s) is None and "hand_" + s in P:
                a, b, h = (pb[n + s].matrix.to_translation() for n in ("upperarm_", "lowerarm_", "hand_"))
                x = (h - a).length / ((b - a).length + (h - b).length); ax = (h - b).normalized()
                kn = [pb[f + "_01_" + s].matrix.to_translation() - h for f in ("index", "pinky")]
                palm = kn[0].cross(kn[1]) * (1 if s == "r" else -1); palm -= ax * palm.dot(ax); down = V((0, 0, -1)); down -= ax * down.dot(ax)
                deg = math.degrees(math.atan2(palm.cross(down).dot(ax), palm.dot(down))) if down.length > 0.2 else 0.0
                self.roll_arm(s, max(-75.0, min(75.0, deg)) * k * ease("smooth", (x - 0.80) / 0.17), .35)
        for s in "lr":
            tb = P.get("toe_" + s, 0.0)
            if tb: self.rot_world("ball_" + s, (1, 0, 0), tb)

    # ------------------------------------------------------------------ sampling + export
    def sample_ue(self):
        """current pose -> {bone: (t_cm, q_xyzw)} as Unreal LOCAL transforms of SK_Kachi"""
        G = {}
        for n in self.names:
            Ma = self.pb[n].matrix
            Me = Ma @ self.rest_anim[n].inverted() @ self.rest_exp[n]
            G[n] = Me
        out = {}
        def ue(m):
            R = M3 @ m.to_3x3().normalized() @ M3
            t = m.to_translation()
            return R, V((t.x, -t.y, t.z)) * 100.0
        UEG = {n: ue(G[n]) for n in self.names}
        for n in self.names:
            R, t = UEG[n]
            p = self.parent[n]
            if p:
                Rp, tp = UEG[p]
                Rl = Rp.transposed() @ R
                tl = Rp.transposed() @ (t - tp)
            else:
                Rl, tl = R, t
            q = Rl.to_quaternion()
            out[n] = ([tl.x, tl.y, tl.z], [q.x, q.y, q.z, q.w])
        return out

def build_clip(rig, keys, length=None, fps=FPS, face=None):
    """keys: list of (time, pose_dict, ease_into_this_key). Missing channels hold the previous value.
       Returns frames list of pose dicts (fully specified) and per-frame UE samples."""
    # fill channels forward
    full = []
    cur = {}
    for t, pose, e in keys:
        cur = dict(cur); cur.update(pose)
        full.append((t, cur, e))
    length = length or full[-1][0]
    n = int(round(length * fps))
    frames = []
    for i in range(n + 1):
        t = i / fps
        k = 0
        while k + 1 < len(full) and full[k + 1][0] <= t: k += 1
        if k + 1 >= len(full) or t <= full[0][0]:
            P = full[min(k, len(full) - 1)][1]
        else:
            t0, P0, _ = full[k]; t1, P1, e1 = full[k + 1]
            w = ease(e1, (t - t0) / max(1e-6, t1 - t0))
            P = {}
            for ch in set(P0) | set(P1):
                a = P0.get(ch, P1.get(ch)); b = P1.get(ch, a)
                P[ch] = lerp(a, b, w)
        frames.append(dict(P))
    cost = {"l": [], "r": []}
    for P in frames:
        rig.apply(P)
        for s in "lr": cost[s].append(rig.elbow_costs(P, s))
    for s in "lr":                          # smoothest elbow path that stays inside human shoulder and wrist limits
        ph = np.array(rig.PHI, float); C = np.array(cost[s]); move = ((ph[:, None] - ph[None]) / 18) ** 2; best = C[0]; back = []
        for row in C[1:]:
            t = best[:, None] + move; back.append(t.argmin(0)); best = t.min(0) + row
        k = [int(best.argmin())]
        for b in back[::-1]: k.append(int(b[k[-1]]))
        v = np.pad(ph[k[::-1]], 3, mode="edge"); v = np.convolve(v, np.array([1, 2, 3, 4, 3, 2, 1]) / 16, "valid")
        for P, x in zip(frames, v): P["phi_" + s] = float(x)
    samples = []
    for P in frames:
        rig.apply(P)
        samples.append(rig.sample_ue())
    curves = {}
    if face:
        # face: list of (time, {curve: value}) -> per-frame values (smooth)
        names = set(k for _, d in face for k in d)
        for cn in names:
            pts = [(t, d.get(cn, 0.0)) for t, d in face]
            vals = []
            for i in range(n + 1):
                t = i / fps
                if t <= pts[0][0]: vals.append(pts[0][1]); continue
                if t >= pts[-1][0]: vals.append(pts[-1][1]); continue
                j = max(k for k in range(len(pts)) if pts[k][0] <= t)
                (ta, va), (tb, vb) = pts[j], pts[j + 1]
                vals.append(va + (vb - va) * ease("smooth", (t - ta) / (tb - ta)))
            curves[cn] = vals
    return frames, samples, curves

def save_clip(name, samples, curves, notifies, out_dir, loop=False, fps=FPS, extra=None):
    os.makedirs(out_dir, exist_ok=True)
    bones = list(samples[0].keys())
    data = {"name": name, "fps": fps, "frames": len(samples), "loop": loop, "notifies": notifies, "curves": curves,
            "tracks": {b: {"t": [s[b][0] for s in samples], "q": [s[b][1] for s in samples]} for b in bones}}
    data.update(extra or {})
    json.dump(data, open(os.path.join(out_dir, name + ".json"), "w"))
