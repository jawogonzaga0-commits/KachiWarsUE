# Kurogane's six skill clips from the owner's kata mocap (WORK/Mocap/Kurogane_RGBMocap_Kata.fbx, UE Manny, 953 frames) -> Kachi_Katana<name>.json, imported by ../k63_build_new_hero_anims.py.
#   blender -b --factory-startup --python-exit-code 1 -P k65_kurogane_kata_clips.py -- <hand-made Kachi_KatanaBasic.json, for the fists> <out folder> [preview folder [clips...]]
# Hit times equal those of the shared AM_Kachi_Q..F montages the skills used before, so gameplay timing does not change. Same method as k64; leaps and the backflip keep their height.
import bpy, json, os, sys, math
from mathutils import Matrix, Quaternion, Vector
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kb_common import WORK
FBX = WORK + "/Mocap/Kurogane_RGBMocap_Kata.fbx"; M3 = Matrix.Diagonal((1, -1, 1)); FEET = ("foot_l", "foot_r", "ball_l", "ball_r")
# clip: ([(clip frame, mocap frame)...], frames whose hip travel is the attack direction, or one frame whose facing is, Hit time)
PLAN = {
    "KatanaGround": ([(0, 321), (7.5, 330), (13, 334), (26, 338)], (315, 327), .25),                              # Q low running draw cut
    "KatanaDance": ([(0, 37), (7.5, 42.5), (17, 58), (28, 75.5), (33, 79), (39, 86)], (39, 75), .25),              # W cut, two leaping turns, landing cut
    "KatanaCleave": ([(0, 799), (12, 809.5), (17, 812), (31, 822)], (799, 809), .4),                             # E cleave from over the head
    "KatanaPhase": ([(0, 749), (6, 754), (13.5, 767), (18, 770), (30, 782)], (751, 767), .45),                   # D two cuts in one pass
    "KatanaCutter": ([(0, 550), (9.6, 562.5), (13, 566), (21, 572), (39, 592)], 541, .32),                       # R leaping cut
    "KatanaBoundary": ([(0, 386), (16.5, 397), (31, 411), (47, 428)], 386, .55),                                 # F cut into the ground, backflip
}
a = sys.argv[sys.argv.index("--") + 1:]; old = json.load(open(a[0])); out_dir = a[1]; pic = a[2] if len(a) > 2 else None; show = a[3:]
bpy.ops.wm.open_mainfile(filepath=WORK + "/Kachi_rig.blend"); b0 = bpy.data.objects["Armature"].data.bones
names = [b.name for b in b0]; parent = {b.name: b.parent.name if b.parent else None for b in b0}; rest = {b.name: b.matrix_local.copy() for b in b0}
if pic: bpy.ops.wm.open_mainfile(filepath=WORK + "/Classes/Kachi_ryuji.blend")
before = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=FBX); new = [o for o in bpy.data.objects if o not in before]; src = next(o for o in new if o.type == "ARMATURE"); W = src.matrix_world.copy()
bone = lambda n: W @ src.data.bones[n].matrix_local; k = rest["thigh_l"].translation.z / bone("thigh_l").translation.z; hips0 = bone("pelvis").translation
finger = lambda n: n.startswith(("thumb", "index", "middle", "ring", "pinky"))
FIST = {n: Quaternion([old["tracks"][n]["q"][0][i] for i in (3, 0, 1, 2)]) for n in names if finger(n)}     # the mocap hands are open: fingers closed round the handle, from the hand-made clip
G = []
for f in range(1, 954):                                    # both skeletons use the same bone axes (Unreal mannequin): world rotations are copied, the game bone lengths kept
    bpy.context.scene.frame_set(f); now = src.matrix_world.copy(); g = {}          # the travel is on the armature object, not on the hips
    for n in names:
        m = g[parent[n]] @ rest[parent[n]].inverted() @ rest[n] if parent[n] else rest[n].copy()
        if finger(n): m = Matrix.Translation(m.translation) @ (g[parent[n]].to_quaternion() @ (M3 @ FIST[n].to_matrix() @ M3).to_quaternion()).to_matrix().to_4x4()
        elif n in src.pose.bones:
            s = now @ src.pose.bones[n].matrix
            if n == "pelvis": m.translation = rest[n].translation + (s.translation - hips0) * k
            m = Matrix.Translation(m.translation) @ s.to_quaternion().to_matrix().to_4x4()
        g[n] = m
    G.append(g)
for o in new: bpy.data.objects.remove(o)


def smooth(v, s):
    r = int(3 * s); w = [math.exp(-(i / s) ** 2 / 2) for i in range(-r, r + 1)]; return [sum(w[i + r] * v[min(max(j + i, 0), len(v) - 1)] for i in range(-r, r + 1)) / sum(w) for j in range(len(v))]


low = [min(g[b].translation.z - rest[b].translation.z for b in FEET) for g in G]
hip = [g["pelvis"].translation - rest["pelvis"].translation for g in G]; X, Y = (smooth([p[i] for p in hip], 4) for i in (0, 1))


def local(i, turn, dz):
    """on the spot (the game moves the hero), soles on the floor, turned so that the attack goes forward (-Y)"""
    c = rest["pelvis"].translation; s = Matrix.Translation((c.x, c.y, 0)) @ Matrix.Rotation(turn, 4, "Z") @ Matrix.Translation((-c.x - X[i], -c.y - Y[i], -dz[i])); w = {n: m if n == "root" else s @ m for n, m in G[i].items()}
    return {n: ((w[parent[n]].inverted() @ w[n]) if parent[n] else w[n]).decompose()[:2] for n in names}


def facing(i): v = (G[i]["pelvis"].to_quaternion() @ rest["pelvis"].to_quaternion().inverted()) @ Vector((0, -1, 0)); return math.atan2(v.y, v.x)


def at(F, x):
    x -= 1; i = int(x); w = x - i; r = {}
    for n in names:
        (ta, qa), (tb, qb) = F[i][n], F[i + 1][n]; qb = -qb if qa.dot(qb) < 0 else qb; r[n] = (ta.lerp(tb, w), qa.slerp(qb, w))
    return r


done = {}
for clip, (key, way, hit) in PLAN.items():
    if show and clip not in show: continue
    lo, hi = int(key[0][1]) - 8, int(key[-1][1]) + 8; win = low[lo - 1:hi]; base = sorted(win)[len(win) // 5]; dz = [base] * len(G); dz[lo - 1:hi] = [base + x for x in smooth([min(l - base, 0) for l in win], 1.2)]   # floor, never below it
    head = facing(way - 1) if isinstance(way, int) else math.atan2(Y[way[1] - 1] - Y[way[0] - 1], X[way[1] - 1] - X[way[0] - 1])
    F = {i: local(i, -math.pi / 2 - head, dz) for i in range(lo - 1, hi)}; S = []
    for f in range(key[-1][0] + 1):
        (fa, sa), (fb, sb) = next((p, q) for p, q in zip(key, key[1:]) if f <= q[0]); S.append(at(F, sa + (sb - sa) * (f - fa) / (fb - fa)))
    print("K65", clip, "floor %.1f cm" % (base * 100), "heading %.0f, faces %.0f" % (math.degrees(head), math.degrees(facing(int(key[1][1]) - 1))), "highest foot %.0f cm" % (100 * (max(win) - base)))
    n = len(S); tr = {}
    for b in names:
        T, R, last = [], [], None
        for s in S:                                        # Blender local -> Unreal local (see kb_anim.sample_ue)
            t, q = s[b]; q = (M3 @ q.to_matrix() @ M3).to_quaternion(); q = -q if last and q.dot(last) < 0 else q
            last = q; T.append([t.x * 100, -t.y * 100, t.z * 100]); R.append([q.x, q.y, q.z, q.w])
        tr[b] = {"t": T, "q": R}
    js = dict(name="Kachi_" + clip, fps=30, frames=n, loop=False, notifies=[["Hit", hit]], sections=[], source="mocap kata", curves={}, tracks=tr)
    if not show: json.dump(js, open(os.path.join(out_dir, "Kachi_%s.json" % clip), "w"))
    done[clip] = S; print("K65 clip", clip, n, js["notifies"], js["sections"])

if pic:
    arm = bpy.data.objects["Armature"]; arm.data.pose_position = "POSE"; sc = bpy.context.scene; os.makedirs(pic, exist_ok=True)
    was = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=WORK + "/Gear/weapons/SM_KachiWeapon_NinjaBlade.fbx"); o = next(o for o in bpy.data.objects if o not in was and o.type == "MESH")
    o.data.transform(Matrix.Translation((-.57451, .023384, 1.297153)) @ o.matrix_world); o.parent = None; o.matrix_world = Matrix(); o.vertex_groups.clear(); o.vertex_groups.new(name="hand_r").add(range(len(o.data.vertices)), 1, "REPLACE"); o.modifiers.new("A", "ARMATURE").object = arm
    for m in o.data.materials: m.diffuse_color = (.9, .05, .1, 1)
    for c in [c for c in bpy.data.objects if c.type == "CAMERA"]: bpy.data.objects.remove(c)
    sc.render.engine = "BLENDER_WORKBENCH"; sc.display.shading.light = "STUDIO"; sc.display.shading.color_type = "MATERIAL"; sc.render.resolution_x, sc.render.resolution_y = 220, 220; sc.render.film_transparent = False
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam; cam.data.type = "ORTHO"; cam.data.ortho_scale = 3.0; t = Vector((0, 0, 1.0))
    for clip, S in done.items():
        if show and clip not in show: continue
        for f in range(0, len(S), 2):
            for b in arm.pose.bones:
                if b.name not in S[f]: continue
                R = rest[parent[b.name]].inverted() @ rest[b.name] if parent[b.name] else rest[b.name]; tt, q = S[f][b.name]; D = R.inverted() @ (Matrix.Translation(tt) @ q.to_matrix().to_4x4())
                b.rotation_mode = "QUATERNION"; b.rotation_quaternion = D.to_quaternion(); b.location = D.translation if b.name == "pelvis" else (0, 0, 0)
            for v, d in (("a", (-2.4, -3.6, .9)), ("b", (-4.5, 0, .5))):
                cam.location = t + Vector(d); cam.rotation_euler = (t - cam.location).to_track_quat("-Z", "Y").to_euler(); sc.render.filepath = "%s/%s_%s_%03d.png" % (pic, clip, v, f); bpy.ops.render.render(write_still=True)
