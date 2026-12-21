# Ignis's greatsword and Raven's spear clips from the owner's mocaps (WORK/Mocap/Ignis_RGBMocap_HugeSword.fbx, 100 frames; Raven_RGBMocap_Spear.fbx, 1958 frames; UE Manny) -> Kachi_<clip>.json.
#   blender -b --factory-startup --python-exit-code 1 -P k66_ignis_raven_mocap_clips.py -- <ignis|raven> <folder with the hand-made jsons, for fists and lengths> <out folder> [preview folder [clips...]]
# Import: Greatsword* with ../k62_build_str_melee_anims.py "keys Kachi_GreatswordBasic Kachi_GreatswordSlam Kachi_GreatswordSpin"; Spear* with ../k63_build_new_hero_anims.py "SpearBasic SpearTalon ...".
# Lengths, sections and Hit times equal the hand-made clips each one replaces, so gameplay timing does not change. Same method as k65.
import bpy, json, os, sys, math
from mathutils import Matrix, Quaternion, Vector
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kb_common import WORK
M3 = Matrix.Diagonal((1, -1, 1)); FEET = ("foot_l", "foot_r", "ball_l", "ball_r")
GS, SP = "Gear/fbx/SM_KachiGear_ignis_MagmaGreatsword.fbx", "Gear/weapons/SM_KachiWeapon_RavenSpear.fbx"
# hero: (mocap, frames, weapon, {clip: (hand-made clip it is timed like, [([(clip frame, mocap frame)...], attack direction in the mocap, degrees)...one per section])})
HEROES = {
    "ignis": ("Ignis_RGBMocap_HugeSword.fbx", 100, GS, {
        "GreatswordBasic": ("GreatswordBasic", [([(0, 18), (7.8, 26.4), (12, 28.5), (26, 31)], 165),              # A1 chop from over the head
                                                ([(27, 31), (34.5, 39.7), (39, 42), (51, 44.5)], -160),             # A2 turning cut
                                                ([(52, 44.5), (64.2, 52.6), (67.5, 56), (80, 68)], 180)]),          # A3 full spin into a deep lunge
        "GreatswordSlam": ("GreatswordSlam", [([(0, 12), (6, 18), (15, 26.4), (20, 28.3), (31, 30.5)], 165)]),      # W D R F: from the shoulder, over the head
        "GreatswordSpin": ("GreatswordSpin", [([(0, 32), (8.4, 39.7), (19, 52.6), (22.5, 56), (29, 63)], -175)]),   # Q E: two cuts in one double turn
    }),
    "raven": ("Raven_RGBMocap_Spear.fbx", 1958, SP, {
        "SpearBasic": ("SpearBasic", [([(0, 1026), (6, 1033.8), (9, 1036), (18, 1041)], 115),                      # A1 turning sweep
                                      ([(19, 1067), (26, 1074), (29, 1076.5), (39, 1081)], 70),                      # A2 low sweep
                                      ([(40, 979), (49, 987), (53, 990), (63, 1002)], 50)]),                         # A3 chop from over the head into a lunge
        "SpearTalon": ("SpearSweep", [([(0, 888.5), (8, 897.2), (20, 907.4), (24, 910), (32, 919)], 175)]),          # Q chop, then thrust on one knee
        "SpearStorm": ("SpearSweep", [([(0, 113.5), (8, 121.2), (20, 133.6), (27, 146), (32, 150)], 180)]),          # W whirl over the head, two sweeping cuts
        "SpearWing": ("SpearSweep", [([(0, 459), (8, 470), (20, 487), (27, 497), (32, 502)], 170)]),                 # E somersault over the spear
        "SpearHex": ("SpearSweep", [([(0, 1080), (8, 1086.8), (13, 1090), (32, 1104)], -175)]),                      # D spear held out upright, the curse
        "SpearMurder": ("SpearUlt", [([(0, 231), (20, 247.6), (24, 251), (43, 266)], 150)]),                         # R leap, spear down, crouch
        "SpearKing": ("SpearUlt", [([(0, 1046), (20, 1064), (25, 1070), (33, 1075.5), (43, 1081)], 110)]),           # F turning jump, slam, sweep
        "SpearVictory": (None, [([(0, 1140), (148, 1288)], 110)]),                                                    # whirl over the head, crouch, stands with the spear at rest
    }),
}
a = sys.argv[sys.argv.index("--") + 1:]; hero, old_dir, out_dir = a[:3]; pic = a[3] if len(a) > 3 else None; show = a[4:]; MOCAP, END, WEAPON, PLAN = HEROES[hero]
hand = lambda n: json.load(open(os.path.join(old_dir, "Kachi_%s.json" % n))); old = hand("GreatswordBasic" if hero == "ignis" else "SpearBasic"); FBX = WORK + "/Mocap/" + MOCAP
bpy.ops.wm.open_mainfile(filepath=WORK + "/Kachi_rig.blend"); b0 = bpy.data.objects["Armature"].data.bones
names = [b.name for b in b0]; parent = {b.name: b.parent.name if b.parent else None for b in b0}; rest = {b.name: b.matrix_local.copy() for b in b0}
if pic: bpy.ops.wm.open_mainfile(filepath=WORK + "/Classes/Kachi_%s.blend" % hero)
before = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=FBX); new = [o for o in bpy.data.objects if o not in before]; src = next(o for o in new if o.type == "ARMATURE"); W = src.matrix_world.copy()
bone = lambda n: W @ src.data.bones[n].matrix_local; k = rest["thigh_l"].translation.z / bone("thigh_l").translation.z; hips0 = bone("pelvis").translation
finger = lambda n: n.startswith(("thumb", "index", "middle", "ring", "pinky"))
FIST = {n: Quaternion([old["tracks"][n]["q"][0][i] for i in (3, 0, 1, 2)]) for n in names if finger(n)}     # the mocap hands are open: fingers closed round the handle, from the hand-made clip
G = []
for f in range(1, END + 1):                                    # both skeletons use the same bone axes (Unreal mannequin): world rotations are copied, the game bone lengths kept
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
for clip, (like, parts) in PLAN.items():
    if show and clip not in show: continue
    S = []
    for key, head in parts:
        lo, hi = max(1, int(key[0][1]) - 8), min(END - 1, int(key[-1][1]) + 8); near = sorted(low[max(0, lo - 60):hi + 60]); base = near[len(near) // 4]; win = low[lo - 1:hi]      # floor: the soles around the clip, never below it
        dz = [base] * len(G); dz[lo - 1:hi] = [base + x for x in smooth([min(l - base, 0) for l in win], 1.2)]
        F = {i: local(i, -math.pi / 2 - math.radians(head), dz) for i in range(lo - 1, hi + 1)}
        for f in range(key[0][0], key[-1][0] + 1):
            (fa, sa), (fb, sb) = next((p, q) for p, q in zip(key, key[1:]) if f <= q[0]); S.append(at(F, sa + (sb - sa) * (f - fa) / (fb - fa)))
        print("K66", clip, "floor %.1f cm" % (base * 100), "lowest foot %.1f, highest %.0f cm" % (100 * (min(win) - base), 100 * (max(win) - base)))
    h = hand(like) if like else dict(frames=len(S), notifies=[], sections=[]); assert h["frames"] == len(S), (clip, h["frames"], len(S))
    n = len(S); tr = {}
    for b in names:
        T, R, last = [], [], None
        for s in S:                                        # Blender local -> Unreal local (see kb_anim.sample_ue)
            t, q = s[b]; q = (M3 @ q.to_matrix() @ M3).to_quaternion(); q = -q if last and q.dot(last) < 0 else q
            last = q; T.append([t.x * 100, -t.y * 100, t.z * 100]); R.append([q.x, q.y, q.z, q.w])
        tr[b] = {"t": T, "q": R}
    js = dict(name="Kachi_" + clip, fps=30, frames=n, loop=False, notifies=h["notifies"], sections=h["sections"], source="mocap " + MOCAP, curves={}, tracks=tr)
    if not show: json.dump(js, open(os.path.join(out_dir, "Kachi_%s.json" % clip), "w"))
    done[clip] = S; print("K66 clip", clip, n, js["notifies"], js["sections"])

if pic:
    arm = bpy.data.objects["Armature"]; arm.data.pose_position = "POSE"; sc = bpy.context.scene; os.makedirs(pic, exist_ok=True)
    was = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=WORK + "/" + WEAPON); o = next(o for o in bpy.data.objects if o not in was and o.type == "MESH")
    o.data.transform(Matrix.Translation((-.57451, .023384, 1.297153)) @ o.matrix_world); o.parent = None; o.matrix_world = Matrix(); o.vertex_groups.clear(); o.vertex_groups.new(name="hand_r").add(range(len(o.data.vertices)), 1, "REPLACE"); o.modifiers.new("A", "ARMATURE").object = arm
    for m in o.data.materials: m.diffuse_color = (.9, .05, .1, 1)
    for c in [c for c in bpy.data.objects if c.type == "CAMERA"]: bpy.data.objects.remove(c)
    sc.render.engine = "BLENDER_WORKBENCH"; sc.display.shading.light = "STUDIO"; sc.display.shading.color_type = "MATERIAL"; sc.render.resolution_x, sc.render.resolution_y = 220, 220; sc.render.film_transparent = False
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam; cam.data.type = "ORTHO"; cam.data.ortho_scale = 3.6; t = Vector((0, 0, 1.0))
    for clip, S in done.items():
        if show and clip not in show: continue
        for f in range(0, len(S), 2):
            for b in arm.pose.bones:
                if b.name not in S[f]: continue
                R = rest[parent[b.name]].inverted() @ rest[b.name] if parent[b.name] else rest[b.name]; tt, q = S[f][b.name]; D = R.inverted() @ (Matrix.Translation(tt) @ q.to_matrix().to_4x4())
                b.rotation_mode = "QUATERNION"; b.rotation_quaternion = D.to_quaternion(); b.location = D.translation if b.name == "pelvis" else (0, 0, 0)
            for v, d in (("a", (-2.4, -3.6, .9)), ("b", (-4.5, 0, .5))):
                cam.location = t + Vector(d); cam.rotation_euler = (t - cam.location).to_track_quat("-Z", "Y").to_euler(); sc.render.filepath = "%s/%s_%s_%03d.png" % (pic, clip, v, f); bpy.ops.render.render(write_still=True)
