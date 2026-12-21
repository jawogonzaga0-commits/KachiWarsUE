# Shogun's jump attack from the owner's Meshy clip (WORK/Mocap/Shogun_Meshy_JumpAttack.fbx) -> section A3 (combo finisher) of Kachi_OdachiBasic.json, imported by ../k63_build_new_hero_anims.py.
#   blender -b --factory-startup --python-exit-code 1 -P k59_shogun_meshy_clips.py -- <hand-made Kachi_OdachiBasic.json> <out json> [preview folder]
# A1 and A2 stay hand-made. Section start, length and hit moment are unchanged, so gameplay timing does not change.
import bpy, json, os, sys, math
from mathutils import Matrix, Vector, Quaternion
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kb_common import WORK
import kb_meshy
FBX = WORK + "/Mocap/Shogun_Meshy_JumpAttack.fbx"; START, HIT = 43, 10
KEYS = [(0, 48), (2, 53), (5, 63), (7, 69), (10, 75.5), (14, 84), (24, 110)]     # (section frame, source frame): crouch, take-off, top, blade over the head, blade lands, crouch, rises
LIFT = .42                                                                        # the source leaps 1.7 m; a basic attack only hops
a = sys.argv[sys.argv.index("--") + 1:]; old = json.load(open(a[0])); pic = a[2] if len(a) > 2 else None; M3 = Matrix.Diagonal((1, -1, 1)); N = old["frames"]
assert START + KEYS[-1][0] == N - 1 and any(abs(t * 30 - START - HIT) < .1 for _, t in old["notifies"])
bpy.ops.wm.open_mainfile(filepath=WORK + "/Kachi_rig.blend"); b0 = bpy.data.objects["Armature"].data.bones
names = [b.name for b in b0]; parent = {b.name: b.parent.name if b.parent else None for b in b0}; rest = {b.name: b.matrix_local.copy() for b in b0}
if pic: bpy.ops.wm.open_mainfile(filepath=WORK + "/Classes/Kachi_shogun.blend")
G = next(iter(kb_meshy.load(FBX, names, parent, rest).values()))


def smooth(v, s):
    r = int(3 * s); w = [math.exp(-(k / s) ** 2 / 2) for k in range(-r, r + 1)]; return [sum(w[k + r] * v[min(max(i + k, 0), len(v) - 1)] for k in range(-r, r + 1)) / sum(w) for i in range(len(v))]


low = [kb_meshy.low(g, rest) for g in G]; base = sorted(low)[len(low) // 5]; p = [g["pelvis"].translation - rest["pelvis"].translation for g in G]; X, Y = (smooth([q[i] for q in p], 4) for i in (0, 1)); F = []
for g, l, x, y in zip(G, low, X, Y):                       # on the spot (the game moves the hero), soles on the floor, lower hop
    s = Matrix.Translation((-x, -y, -base - max(l - base, 0) * (1 - LIFT) - min(l - base, 0))); w = {n: g[n] if n == "root" else s @ g[n] for n in names}
    F.append({n: ((w[parent[n]].inverted() @ w[n]) if parent[n] else w[n]).decompose()[:2] for n in names})
print("K59 floor %.1f cm, source leap %.0f cm -> %.0f cm" % (base * 100, (max(low) - base) * 100, (max(low) - base) * 100 * LIFT))


def at(x):
    x -= 1; i = int(x); w = x - i; r = {}                  # source frames count from 1
    for n in names:
        (ta, qa), (tb, qb) = F[i][n], F[i + 1][n]; qb = -qb if qa.dot(qb) < 0 else qb; r[n] = (ta.lerp(tb, w), qa.slerp(qb, w))
    return r


for f in range(KEYS[-1][0] + 1):
    (fa, sa), (fb, sb) = next((u, v) for u, v in zip(KEYS, KEYS[1:]) if f <= v[0]); s = at(sa + (sb - sa) * (f - fa) / (fb - fa))
    for b, tr in old["tracks"].items():
        t, q = s[b]; q = (M3 @ q.to_matrix() @ M3).to_quaternion(); last = Quaternion([tr["q"][START + f - 1][k] for k in (3, 0, 1, 2)]); q = -q if q.dot(last) < 0 else q
        if b == "pelvis" or not parent[b]: tr["t"][START + f] = [t.x * 100, -t.y * 100, t.z * 100]        # other bones keep the rig's own lengths
        else: tr["t"][START + f] = list(tr["t"][0])
        tr["q"][START + f] = [q.x, q.y, q.z, q.w]
old["source"] = "A3: meshy Jump_Attack"; json.dump(old, open(a[1], "w")); print("K59 wrote", a[1], N, old["sections"], old["notifies"])

if pic:
    arm = bpy.data.objects["Armature"]; arm.data.pose_position = "POSE"; sc = bpy.context.scene; os.makedirs(pic, exist_ok=True); fist = json.load(open(WORK + "/Classes/Kachi_shogun_fit.json"))["fist"]["_r"]
    [bpy.data.objects.remove(x) for x in list(bpy.data.objects) if x.type == "MESH" and x.name != "SKM_Kachi_shogun"]
    was = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=WORK + "/Gear/weapons/SM_KachiWeapon_DragonOdachi.fbx"); o = next(o for o in bpy.data.objects if o not in was)
    o.data.transform(Matrix.Translation(fist) @ o.matrix_world); o.matrix_world = Matrix(); o.vertex_groups.new(name="hand_r").add(range(len(o.data.vertices)), 1, "REPLACE"); o.modifiers.new("A", "ARMATURE").object = arm
    sc.render.engine = "BLENDER_WORKBENCH"; sc.display.shading.light = "STUDIO"; sc.display.shading.color_type = "TEXTURE"; sc.render.resolution_x, sc.render.resolution_y = 260, 300
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam; cam.data.type = "ORTHO"; cam.data.ortho_scale = 3.6; t = Vector((0, -.3, 1.25)); cam.location = t + Vector((-6, -2.5, .8)); cam.rotation_euler = (t - cam.location).to_track_quat("-Z", "Y").to_euler()
    for f in [0, 8, 29, 42] + list(range(START, N, 2)) + [START + HIT - 1]:
        for b in arm.pose.bones:
            tr = old["tracks"].get(b.name)
            if not tr: continue
            x, y, z, w = tr["q"][f]; q = (M3 @ Quaternion((w, x, y, z)).to_matrix() @ M3).to_quaternion(); tt = Vector((tr["t"][f][0], -tr["t"][f][1], tr["t"][f][2])) / 100
            R = rest[parent[b.name]].inverted() @ rest[b.name] if parent[b.name] else rest[b.name]; D = R.inverted() @ (Matrix.Translation(tt) @ q.to_matrix().to_4x4())
            b.rotation_mode = "QUATERNION"; b.rotation_quaternion = D.to_quaternion(); b.location = D.translation if b.name == "pelvis" else (0, 0, 0)
        sc.render.filepath = "%s/f_%03d.png" % (pic, f); bpy.ops.render.render(write_still=True)
