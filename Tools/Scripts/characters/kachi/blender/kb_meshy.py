# Retarget a Meshy "mixamo, without skin, all animations" FBX onto the Kachi game skeleton (used by k58_tigra_meshy_clips.py).
# Both rigs rest in a T-pose, feet flat, facing -Y, so every bone gets the source's world rotation change; limbs are first turned onto the source's rest direction.
import bpy
from mathutils import Matrix, Vector
P = "mixamorig:"
MAP = {"pelvis": ("Hips", 1), "spine_01": ("Spine", 1), "spine_02": ("Spine", 1), "spine_03": ("Spine1", 1), "spine_04": ("Spine2", 1), "spine_05": ("Spine2", 1), "neck_01": ("Neck", 1), "neck_02": ("Neck", 1), "head": ("Head", 1)}
AIM = {}                                                     # game bone: (its next joint, source next joint)
for s, S in (("l", "Left"), ("r", "Right")):
    MAP.update({"clavicle_" + s: (S + "Shoulder", 1), "upperarm_" + s: (S + "Arm", 1), "lowerarm_" + s: (S + "ForeArm", 1), "hand_" + s: (S + "Hand", 1),
                "thigh_" + s: (S + "UpLeg", 1), "calf_" + s: (S + "Leg", 1), "foot_" + s: (S + "Foot", 1), "ball_" + s: (S + "ToeBase", 1)})
    AIM.update({"upperarm_" + s: ("lowerarm_" + s, S + "ForeArm"), "lowerarm_" + s: ("hand_" + s, S + "Hand"), "thigh_" + s: ("calf_" + s, S + "Leg"), "calf_" + s: ("foot_" + s, S + "Foot")})
FEET = ("foot_l", "foot_r", "ball_l", "ball_r")


def load(fbx, names, parent, rest):
    """{action: [frame -> {bone: game skeleton matrix, armature space, metres}]}; the hips keep their full travel, the caller decides what stays in place"""
    before = set(bpy.data.actions); old = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=fbx); arm = next(o for o in bpy.data.objects if o not in old and o.type == "ARMATURE")
    W = arm.matrix_world.copy(); wq = W.to_quaternion(); sr = {b.name: W @ b.matrix_local for b in arm.data.bones}; J = lambda n: sr[P + n].translation
    k = rest["thigh_l"].translation.z / J("LeftUpLeg").z; aim = {}
    for b, (c, sc) in AIM.items(): aim[b] = (rest[c].translation - rest[b].translation).rotation_difference(J(sc) - J(MAP[b][0]))
    out = {}; scn = bpy.context.scene
    if not arm.animation_data: arm.animation_data_create()
    for act in [a for a in bpy.data.actions if a not in before]:
        arm.animation_data.action = act; arm.animation_data.action_slot = act.slots[0]; f0, f1 = (int(round(x)) for x in act.frame_range); G = []
        for f in range(f0, f1 + 1):
            scn.frame_set(f); g = {}
            for n in names:
                m = g[parent[n]] @ rest[parent[n]].inverted() @ rest[n] if parent[n] else rest[n].copy()
                if n == "pelvis": m.translation = rest[n].translation + ((W @ arm.pose.bones[P + "Hips"].matrix).translation - J("Hips")) * k
                if n in MAP:
                    s = P + MAP[n][0]; d = (W @ arm.pose.bones[s].matrix).to_quaternion() @ sr[s].to_quaternion().inverted()
                    m = Matrix.Translation(m.translation) @ (d @ aim[n] @ rest[n].to_quaternion() if n in aim else d @ rest[n].to_quaternion()).to_matrix().to_4x4()
                g[n] = m
            G.append(g)
        out[act.name.split("|")[1]] = G
    bpy.data.objects.remove(arm); return out


def low(g, rest): return min(g[b].translation.z - rest[b].translation.z for b in FEET)


def yaw(g, rest):                                            # which way the hips face, 0 = forward (-Y), positive = turned to her left
    import math; v = (g["pelvis"].to_quaternion() @ rest["pelvis"].to_quaternion().inverted()) @ Vector((0, -1, 0)); return math.degrees(math.atan2(v.x, -v.y))
