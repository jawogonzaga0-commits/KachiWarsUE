# Tigra's attack clips from the owner's mocap (RGB Mocap\Kachi_tigra_Animations.blend) -> Kachi_Tiger{Basic,Pounce,Ult}.json, imported by ../k63_build_new_hero_anims.py.
#   blender -b --factory-startup --python-exit-code 1 -P k57_tigra_mocap_clips.py -- <hand-made clip folder> <out folder>
# Lengths, sections, notifies and face curves come from the hand-made clips, so gameplay timing does not change; only the bone motion is replaced.
# NOTE: running k55_author_new_hero_clips.py for the Tiger clips writes the hand-made versions back.
import bpy, json, os, sys, math
from mathutils import Matrix, Quaternion, Vector
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kb_common import WORK
MOCAP = r"C:\Users\My PC\Documents\RGB Mocap\Kachi_tigra_Animations.blend"
T2, T1 = "Kachi_tigra_Train2_InPlace", "Kachi_tigra_Train_75-165_InPlace"
# clip -> pieces: (action, [(clip frame, mocap frame)...]); time runs linearly between the pairs, the strike sits on the Hit notify
PLAN = {
    "Kachi_TigerBasic": [(T2, [(0, 15.5), (5, 20.5), (17, 28.5)]),            # A1 left rake
                         (T1, [(18, 48.5), (23, 53.5), (35, 58)]),            # A2 right rake
                         (T2, [(36, 68), (43, 75), (57, 88)])],               # A3 both claws from above
    "Kachi_TigerPounce": [(T1, [(0, 60), (8, 69), (28, 87)])],                # leaping lunge
    "Kachi_TigerUlt": [(T1, [(0, 3), (8, 11), (29, 41), (43, 49)])],          # right, left, right, double rip (Finish)
}
src_dir, out_dir = sys.argv[sys.argv.index("--") + 1:][:2]
M3 = Matrix.Diagonal((1, -1, 1))

bpy.ops.wm.open_mainfile(filepath=os.path.join(WORK, "Kachi_rig.blend"))
b0 = bpy.data.objects["Armature"].data.bones
names = [b.name for b in b0]; parent = {b.name: b.parent.name if b.parent else None for b in b0}; rest = {b.name: b.matrix_local.copy() for b in b0}
bpy.ops.wm.open_mainfile(filepath=MOCAP)
arm = bpy.data.objects["Armature"]; scn = bpy.context.scene; mrest = {b.name: b.matrix_local.copy() for b in arm.data.bones}
ang = max(math.degrees(mrest[n].to_quaternion().rotation_difference(rest[n].to_quaternion()).angle) for n in mrest); print("K57 rest frames turn by at most %.2f deg | not in the mocap:" % ang, [n for n in names if n not in mrest]); assert ang < .5   # same bone frames; the body proportions differ by a few cm, so rotations are taken and the game bone lengths kept


def read(action):
    """every mocap frame as local transforms of the game skeleton, feet brought down to the floor"""
    act = bpy.data.actions[action]; arm.animation_data.action = act; arm.animation_data.action_slot = act.slots[0]; f0, f1 = (int(round(x)) for x in act.frame_range); G = []
    for f in range(f0, f1 + 1):
        scn.frame_set(f); g = {}
        for n in names:                                    # mocap rotation on the game skeleton; the ponytail (physics) stays at its bind pose
            m = g[parent[n]] @ rest[parent[n]].inverted() @ rest[n] if parent[n] else rest[n].copy()
            if n == "pelvis": m.translation = rest[n].translation + arm.pose.bones[n].matrix.translation - mrest[n].translation
            if n in mrest: m = Matrix.Translation(m.translation) @ (arm.pose.bones[n].matrix.to_quaternion() @ mrest[n].to_quaternion().inverted() @ rest[n].to_quaternion()).to_matrix().to_4x4()
            g[n] = m
        G.append(g)
    low = [min(g[b].translation.z - rest[b].translation.z for b in ("foot_l", "foot_r", "ball_l", "ball_r")) for g in G]; w = [math.exp(-(k / 1.5) ** 2 / 2) for k in range(-4, 5)]
    fix = [sum(w[k + 4] * low[min(max(i + k, 0), len(low) - 1)] for k in range(-4, 5)) / sum(w) for i in range(len(low))]
    print("K57 %s floor fix %.1f .. %.1f cm" % (action, min(fix) * 100, max(fix) * 100)); out = []
    for g, d in zip(G, fix):
        L = {}
        for n in names:
            m = g[n] if n == "root" else Matrix.Translation((0, 0, -d)) @ g[n]
            if parent[n]: p = g["root"] if parent[n] == "root" else Matrix.Translation((0, 0, -d)) @ g[parent[n]]; m = p.inverted() @ m
            L[n] = (m.to_translation(), m.to_quaternion())
        out.append(L)
    return f0, out


def at(mo, t):
    f0, F = mo; x = min(max(t - f0, 0), len(F) - 1); i = min(int(x), len(F) - 2); w = x - i; r = {}
    for n in names:
        (ta, qa), (tb, qb) = F[i][n], F[i + 1][n]
        if qa.dot(qb) < 0: qb = -qb
        r[n] = (ta.lerp(tb, w), qa.slerp(qb, w))
    return r


motion = {a: read(a) for a in (T1, T2)}; os.makedirs(out_dir, exist_ok=True)
for clip, pieces in PLAN.items():
    js = json.load(open(os.path.join(src_dir, clip + ".json"))); n = js["frames"]; S = []
    for a, k in pieces:
        for f in range(k[0][0], k[-1][0] + 1):
            (fa, sa), (fb, sb) = next((p, q) for p, q in zip(k, k[1:]) if f <= q[0]); S.append(at(motion[a], sa + (sb - sa) * (f - fa) / (fb - fa)))
    assert len(S) == n, (clip, len(S), n); tr = {}
    for b in names:
        T, R, last = [], [], None
        for s in S:                                        # Blender local -> Unreal local (see kb_anim.sample_ue)
            t, q = s[b]; q = (M3 @ q.to_matrix() @ M3).to_quaternion()
            if last and q.dot(last) < 0: q = -q
            last = q; T.append([t.x * 100, -t.y * 100, t.z * 100]); R.append([q.x, q.y, q.z, q.w])
        tr[b] = {"t": T, "q": R}
    js["tracks"] = tr; js["source"] = "mocap"; js.pop("key_times", None); json.dump(js, open(os.path.join(out_dir, clip + ".json"), "w")); print("K57 wrote", clip, n, js["notifies"], js.get("sections"), list(js["curves"]))
