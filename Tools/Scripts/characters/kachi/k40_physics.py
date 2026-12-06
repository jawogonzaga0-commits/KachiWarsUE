# Kachi step 4 (Unreal): PHYS_Kachi — hand-sized capsule bodies for the body + an 8-body ponytail chain with
# limited swing/twist constraints and damping (gameplay simulates everything below ponytail_01).
import unreal, json, os, sys, math
sys.path.insert(0, os.path.dirname(__file__))
import kachi_vrm

ROOT = "/Game/KachiWars/Characters/Kachi"
SKM = ROOT + "/SKM_Kachi"
PA = ROOT + "/PHYS_Kachi"
eal = unreal.EditorAssetLibrary
def log(*a): print("KW", *a)

T = unreal.get_default_object(unreal.PhysicsAssetToolset)
def tool(name, *args):
    return T.call_method(name, args)

skm = unreal.load_asset(SKM)
skel = {b["name"]: b for b in json.load(open(os.path.join(kachi_vrm.WORK, "ue_kachi_skeleton.json")))}
for b in skel.values():
    if b["parent"] in ("None", "", None): b["parent"] = None
children = {}
for n, b in skel.items():
    children.setdefault(b["parent"], []).append(n)

# ------------------------------------------------------------------ (re)create
tmp = ROOT + "/SKM_Kachi_PhysicsAsset"
if eal.does_asset_exist(tmp):
    eal.delete_asset(tmp)
if not eal.does_asset_exist(PA):
    pa = tool("CreateFromMesh", SKM, False)
    eal.save_asset(pa.get_path_name())
    eal.rename_asset(pa.get_path_name().split(".")[0], PA)
pa = unreal.load_asset(PA)
for n in list(tool("GetBodyNames", pa)):
    tool("RemoveBody", pa, n)
log("physics asset", pa.get_path_name())

# ------------------------------------------------------------------ bodies
# (bone, child used for length/direction or None, radius cm, length override, mass scale)
BODIES = [
    ("pelvis", "spine_02", 11.0, None, 1.0),
    ("spine_02", "spine_04", 10.5, None, 1.0),
    ("spine_04", "neck_01", 11.0, None, 1.0),
    ("head", None, 10.5, None, 1.0),
]
for s in "lr":
    BODIES += [("upperarm_" + s, "lowerarm_" + s, 4.2, None, 1.0), ("lowerarm_" + s, "hand_" + s, 3.6, None, 1.0),
               ("hand_" + s, "middle_01_" + s, 3.2, None, 1.0),
               ("thigh_" + s, "calf_" + s, 6.8, None, 1.0), ("calf_" + s, "foot_" + s, 4.8, None, 1.0),
               ("foot_" + s, "ball_" + s, 4.0, None, 1.0)]
PONY = sorted([n for n in skel if n.startswith("ponytail_")])
for i, n in enumerate(PONY):
    nxt = PONY[i + 1] if i + 1 < len(PONY) else None
    r = 4.6 - 2.0 * i / max(1, len(PONY) - 1)          # thick at the tie, thinner at the tip
    BODIES.append((n, nxt, r, 10.0 if nxt is None else None, 0.35))

def gpos(n): return unreal.Vector(*skel[n]["t"])
def grot(n):
    q = skel[n]["q"]; return unreal.Quat(q[0], q[1], q[2], q[3])

for bone, child, radius, length_ovr, mass in BODIES:
    tool("AddBody", pa, bone)
    if child is None and bone == "head":
        tool("SetSphere", pa, bone, "head", unreal.Vector(9.0, 1.5, 0.0), radius)
    else:
        if child:
            # child offset in this bone's local frame
            d = grot(bone).unrotate_vector(gpos(child) - gpos(bone))
        else:
            prev = skel[bone]["parent"]
            d = grot(bone).unrotate_vector(gpos(bone) - gpos(prev))
            d = d * (length_ovr / max(1e-3, d.length()))
        L = d.length()
        dirv = d * (1.0 / max(1e-3, L))
        # capsule Z axis -> bone direction
        rot = unreal.MathLibrary.make_rot_from_z(dirv)
        seg = max(0.5, L - 2 * radius * (0.6 if bone.startswith("ponytail") else 0.9))
        center = d * 0.5
        tool("SetCapsule", pa, bone, bone, center, rot, radius, seg)
    tool("SetBodyMassScale", pa, bone, mass)
log("bodies", list(tool("GetBodyNames", pa)))

# ------------------------------------------------------------------ constraints
def constraint_templates():
    return [o for o in unreal.ObjectIterator(unreal.Object)
            if o.get_outer() == pa and o.get_class().get_name() == "PhysicsConstraintTemplate"]
old_templates = set(o.get_name() for o in constraint_templates())
cons = {(str(c.bone1_name), str(c.bone2_name)) for c in tool("GetConstraints", pa)}
body_names = set(str(n) for n in tool("GetBodyNames", pa))
def body_parent(n):
    p = skel[n]["parent"]
    while p and p not in body_names:
        p = skel[p]["parent"]
    return p
LIM = unreal.ConstraintMotion if hasattr(unreal, "ConstraintMotion") else None
for bone, *_ in BODIES:
    p = body_parent(bone)
    if not p: continue
    if (bone, p) not in cons:
        tool("AddConstraint", pa, bone, p)
    info = unreal.PhysicsConstraintInfo()
    info.bone1_name = bone; info.bone2_name = p
    if bone.startswith("ponytail"):
        k = PONY.index(bone)
        sw = 18.0 if k == 0 else 26.0
        info.swing1_motion = unreal.ConstraintMotion.LIMITED; info.swing1_limit_degrees = sw
        info.swing2_motion = unreal.ConstraintMotion.LIMITED; info.swing2_limit_degrees = sw
        info.twist_motion = unreal.ConstraintMotion.LIMITED; info.twist_limit_degrees = 8.0
    else:
        info.swing1_motion = unreal.ConstraintMotion.LIMITED; info.swing1_limit_degrees = 35.0
        info.swing2_motion = unreal.ConstraintMotion.LIMITED; info.swing2_limit_degrees = 35.0
        info.twist_motion = unreal.ConstraintMotion.LIMITED; info.twist_limit_degrees = 20.0
    tool("SetConstraintLimits", pa, info)
log("constraints", len(tool("GetConstraints", pa)))

# ------------------------------------------------------------------ constraint frames
# The toolset's AddConstraint leaves both joint frames at the bone origins (parent frame wrong => bodies collapse onto the
# parent).  Set Frame1 = child bone origin (identity) and Frame2 = the child's reference transform in the parent body's
# frame, like the Physics Asset editor does, via the SET console command (FConstraintInstance is not exposed to Python).
ref = unreal.AnimPoseExtensions.get_reference_pose(skm.get_editor_property("skeleton"))
def world(b):
    return unreal.AnimPoseExtensions.get_bone_pose(ref, b, unreal.AnimPoseSpaces.WORLD)
def v(x):
    return "(X=%.6f,Y=%.6f,Z=%.6f)" % (x.x, x.y, x.z)
nfix = 0
import re
num = lambda o: int((re.findall(r"\d+$", o.get_name()) or ["-1"])[0])
cts = sorted([o for o in constraint_templates() if o.get_name() not in old_templates], key=num)   # creation order
live = list(tool("GetConstraints", pa))
log("new constraint templates", len(cts), "live", len(live))
for ct, info in zip(cts, live):
    b1 = str(info.bone1_name); b2 = str(info.bone2_name)
    rel = unreal.MathLibrary.make_relative_transform(world(b1), world(b2))
    r = rel.rotation
    val = "(Pos1=(X=0,Y=0,Z=0),PriAxis1=(X=1,Y=0,Z=0),SecAxis1=(X=0,Y=1,Z=0),Pos2=%s,PriAxis2=%s,SecAxis2=%s)" % (
        v(rel.translation), v(r.rotate_vector(unreal.Vector(1, 0, 0))), v(r.rotate_vector(unreal.Vector(0, 1, 0))))
    unreal.SystemLibrary.execute_console_command(None, "SET %s DefaultInstance %s" % (ct.get_path_name(), val))
    nfix += 1
    if b1 in ("ponytail_02", "spine_02"):
        log("frame", ct.get_name(), b1, "->", b2, "pos2", rel.translation)
log("constraint frames set", nfix)
for sh in tool("GetBodyShapes", pa, "ponytail_03") if True else []:
    log("pony3 shape", sh)

# ------------------------------------------------------------------ damping on the hair bodies
n_damped = 0
for bs in unreal.ObjectIterator(unreal.BodySetup):
    if bs.get_outer() != pa:
        continue
    bn = str(bs.get_editor_property("bone_name"))
    bi = bs.get_editor_property("default_instance")
    if bn.startswith("ponytail"):
        bi.set_editor_property("linear_damping", 0.6)
        bi.set_editor_property("angular_damping", 2.5)
        n_damped += 1
    bs.set_editor_property("default_instance", bi)
log("damped", n_damped)

skm.set_editor_property("physics_asset", pa)
eal.save_asset(PA)
eal.save_asset(SKM)
log("done")
