# Tigra's clips from the owner's Meshy animation set (WORK/Mocap/Tigra_Meshy_AllAnims.fbx, all 10 actions) -> Kachi_Tiger*.json, imported by ../k63_build_new_hero_anims.py.
#   blender -b --factory-startup --python-exit-code 1 -P k58_tigra_meshy_clips.py -- <folder with the previous Tiger clips, for the face curves> <out folder> [preview folder [clips...]]
# Replaces k57 (RGB MoCap). The hit moments and the basic attack's sections are the same as before, so gameplay timing does not change.
import bpy, json, os, sys, math
from mathutils import Matrix, Vector
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kb_common import WORK
import kb_meshy
FBX = WORK + "/Mocap/Tigra_Meshy_AllAnims.fbx"; FPS = 30; HIT = 8
# clip: (action, pieces [[(clip frame, source frame)...]], yaw turned onto the target, face curves from, notifies {name: frames}, sections)
PLAN = {
    "TigerBasic": ("Punch_Combo_5", [[(0, 19), (5, 24.5), (17, 33)], [(18, 35.5), (23, 42), (35, 49)], [(36, 53), (43, 60.5), (57, 67)]], 0, "TigerBasic", {"Hit": (5, 23, 43)}, {"A1": 0, "A2": 18, "A3": 36}),
    "TigerPounce": ("Jump_Over_Obstacle_inplace", [[(0, 5), (8, 14.5), (17, 34), (36, 60)]], 0, "TigerPounce", {"Hit": (HIT,)}, {}),              # Q: leap, tumbles over in the air
    "TigerSpin": ("Axe_Spin_Attack", [[(0, 8), (8, 27), (14, 32), (35, 60)]], 0, "TigerUlt", {"Hit": (HIT,)}, {}),                               # W: whirling rake
    "TigerKick": ("Large_step_then_high_kick", [[(0, 28), (8, 46.5), (14, 51.5), (27, 60)]], 0, "TigerPounce", {"Hit": (HIT,)}, {}),                 # E: rising kick
    "TigerRoar": ("Charged_Spell_Cast", [[(0, 7), (8, 20), (14, 26), (20, 46), (28, 56), (34, 62), (47, 76)]], 0, "TigerUlt", {"Hit": (HIT,)}, {}),   # D: slams down, rises with both claws up
    "TigerRush": ("Lunge_Spin_Kick", [[(0, 11), (8, 20.5), (18, 36), (23, 41), (35, 49)]], 0, "TigerPounce", {"Hit": (HIT,)}, {}),               # R: lunges into the dash, spin kick at its end
    "TigerUlt": ("Kung_Fu_Punch", [[(0, 33), (8, 47), (14, 53), (28, 88), (36, 112), (50, 124), (55, 126)]], 90, "TigerUlt", {"Hit": (HIT,), "Finish": (36,)}, {}),   # F: slam, high kick, ground sweep
    "TigerVictory": ("Handstand_Flip", [[(0, 0), (99, 99)]], 0, None, {}, {}),
    "Tigra_Walk": ("Walking", [[(0, 0), (31, 31)]], 0, None, {}, {}), "Tigra_Run": ("Running", [[(0, 0), (19, 19)]], 0, None, {}, {}),
}
LOOP = ("Tigra_Walk", "Tigra_Run"); TRAVEL = ("Kung_Fu_Punch", "Handstand_Flip", "Large_step_then_high_kick", "Lunge_Spin_Kick")   # these walk through the room: the game moves the hero, so the clip stays on the spot
a = sys.argv[sys.argv.index("--") + 1:]; src_dir, out_dir = a[:2]; pic = a[2] if len(a) > 2 else None; show = a[3:]; M3 = Matrix.Diagonal((1, -1, 1))
bpy.ops.wm.open_mainfile(filepath=WORK + "/Kachi_rig.blend"); b0 = bpy.data.objects["Armature"].data.bones
names = [b.name for b in b0]; parent = {b.name: b.parent.name if b.parent else None for b in b0}; rest = {b.name: b.matrix_local.copy() for b in b0}
if pic: bpy.ops.wm.open_mainfile(filepath=WORK + "/Classes/Kachi_tigra.blend")
motion = kb_meshy.load(FBX, names, parent, rest); used = {p[0] for p in PLAN.values()}; assert used == set(motion), used ^ set(motion)


def smooth(v, s):
    r = int(3 * s); w = [math.exp(-(k / s) ** 2 / 2) for k in range(-r, r + 1)]; return [sum(w[k + r] * v[min(max(i + k, 0), len(v) - 1)] for k in range(-r, r + 1)) / sum(w) for i in range(len(v))]


def ground(action):
    """moves whole frames: soles on the floor (never through it, jumps and handstands stay in the air) and, for travelling actions, the slow drift taken out"""
    G = motion[action]; low = [kb_meshy.low(g, rest) for g in G]; base = min(max(sorted(low)[len(low) // 5], -.04), .04); dz = smooth([min(l - base, 0) for l in low], 1.2)
    p = [g["pelvis"].translation - rest["pelvis"].translation for g in G]; X, Y = (smooth([q[i] for q in p], 5) if action in TRAVEL else [0] * len(p) for i in (0, 1)); out = []
    for g, d, x, y in zip(G, dz, X, Y):
        s = Matrix.Translation((-x, -y, -base - d)); out.append({n: g[n] if n == "root" else s @ g[n] for n in names})
    print("K58 %-28s floor %.1f cm, lift up to %.1f cm" % (action, -base * 100, -min(dz) * 100)); return out


def local(g):
    return {n: ((g[parent[n]].inverted() @ g[n]).decompose()[:2] if parent[n] else g[n].decompose()[:2]) for n in names}


def at(F, x):
    x = min(max(x, 0), len(F) - 1); i = min(int(x), len(F) - 2); w = x - i; r = {}
    for n in names:
        (ta, qa), (tb, qb) = F[i][n], F[i + 1][n]; qb = -qb if qa.dot(qb) < 0 else qb; r[n] = (ta.lerp(tb, w), qa.slerp(qb, w))
    return r


still = {act: ground(act) for act in motion}; os.makedirs(out_dir, exist_ok=True); done = {}
for clip, (act, pieces, turn, face, notes, secs) in PLAN.items():
    Z = Matrix.Rotation(math.radians(turn), 4, "Z"); F = [local({n: m if n == "root" else Z @ m for n, m in g.items()}) for g in still[act]]; S = []
    for k in pieces:
        assert k[0][0] == len(S), clip
        for f in range(k[0][0], k[-1][0] + 1):
            (fa, sa), (fb, sb) = next((p, q) for p, q in zip(k, k[1:]) if f <= q[0]); S.append(at(F, sa + (sb - sa) * (f - fa) / (fb - fa)))
    n = len(S); tr = {}
    if clip in LOOP: S[-1] = S[0]
    for b in names:
        T, R, last = [], [], None
        for s in S:                                        # Blender local -> Unreal local (see kb_anim.sample_ue)
            t, q = s[b]; q = (M3 @ q.to_matrix() @ M3).to_quaternion(); q = -q if last and q.dot(last) < 0 else q
            last = q; T.append([t.x * 100, -t.y * 100, t.z * 100]); R.append([q.x, q.y, q.z, q.w])
        tr[b] = {"t": T, "q": R}
    cur = {}
    if face:                                               # the face plays over the new length
        old = json.load(open(os.path.join(src_dir, "Kachi_%s.json" % face)))
        for c, v in old["curves"].items(): cur[c] = [v[round(i * (len(v) - 1) / (n - 1))] for i in range(n)]
    if clip == "TigerVictory": cur["Fcl_ALL_Joy"] = [min(1, max(0, (i - 60) / 20)) for i in range(n)]
    js = dict(name="Kachi_" + clip, fps=FPS, frames=n, loop=clip in LOOP, notifies=[[k, round(f / FPS, 4)] for k, fs in notes.items() for f in fs], sections=[[k, round(f / FPS, 4)] for k, f in secs.items()], source="meshy " + act, curves=cur, tracks=tr)
    if not show: json.dump(js, open(os.path.join(out_dir, "Kachi_%s.json" % clip), "w"))
    done[clip] = S; g = []
    for s in S:
        w = {}
        for b in names: m = Matrix.Translation(s[b][0]) @ s[b][1].to_matrix().to_4x4(); w[b] = w[parent[b]] @ m if parent[b] else m
        g.append(w)
    if clip in LOOP:                                       # speed of the planted foot = ground speed the clip was made for; most forward foot for the phase
        v = []
        for f in range(n - 1):
            lo = min(("ball_l", "ball_r"), key=lambda b: (g[f][b].translation.z + g[f + 1][b].translation.z)); v.append((g[f + 1][lo].translation.y - g[f][lo].translation.y) * FPS * 100)
        v = sorted(v); print("K58 SPEED", clip, "median %.0f cm/s" % v[len(v) // 2], "len %.3f" % ((n - 1) / FPS), "left foot most forward at %.2f of the cycle" % (min(range(n - 1), key=lambda f: g[f]["ball_l"].translation.y) / (n - 1)))
    print("K58 clip", clip, n, js["notifies"], "yaw", [round(kb_meshy.yaw(x, rest)) for x in g[::max(1, n // 12)]], "drift %.2f m" % max(math.hypot(x["pelvis"].translation.x, x["pelvis"].translation.y) for x in g))

if pic:
    arm = bpy.data.objects["Armature"]; arm.data.pose_position = "POSE"; sc = bpy.context.scene; os.makedirs(pic, exist_ok=True)
    for x, s in ((-.518, "R"), (.518, "L")):
        old = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=WORK + "/Gear/weapons/SM_KachiWeapon_TigerClaw_%s.fbx" % s); o = next(o for o in bpy.data.objects if o not in old)
        o.data.transform(Matrix.Translation((x, .023, 1.312)) @ o.matrix_world); o.matrix_world = Matrix(); o.vertex_groups.new(name="hand_" + s.lower()).add(range(len(o.data.vertices)), 1, "REPLACE"); o.modifiers.new("A", "ARMATURE").object = arm
        m = o.data.materials[0]; m.use_nodes = True; t = m.node_tree.nodes.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(WORK + "/Gear/weapons/T_KachiWeapon_TigerClaw_D.png", check_existing=True); m.node_tree.nodes.active = t
    for o in [o for o in bpy.data.objects if o.type == "CAMERA"]: bpy.data.objects.remove(o)
    sc.render.engine = "BLENDER_WORKBENCH"; sc.display.shading.light = "STUDIO"; sc.display.shading.color_type = "TEXTURE"; sc.render.resolution_x, sc.render.resolution_y = 200, 230; sc.render.film_transparent = True
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam; cam.data.type = "ORTHO"; cam.data.ortho_scale = 2.8; t = Vector((0, 0, 1.0)); cam.location = t + Vector((-2.4, -3.6, .9)); cam.rotation_euler = (t - cam.location).to_track_quat("-Z", "Y").to_euler()
    for clip, S in done.items():
        if show and clip not in show: continue
        n = len(S); pick = sorted({round(i * (n - 1) / 12) for i in range(13)} | {f for fs in PLAN[clip][4].values() for f in fs})
        for f in pick:
            for b in arm.pose.bones:
                if b.name not in S[f]: continue
                R = rest[parent[b.name]].inverted() @ rest[b.name] if parent[b.name] else rest[b.name]; tt, q = S[f][b.name]; D = R.inverted() @ (Matrix.Translation(tt) @ q.to_matrix().to_4x4())
                b.rotation_mode = "QUATERNION"; b.rotation_quaternion = D.to_quaternion(); b.location = D.translation if b.name == "pelvis" else (0, 0, 0)
            sc.render.filepath = "%s/%s_%03d.png" % (pic, clip, f); bpy.ops.render.render(write_still=True)
