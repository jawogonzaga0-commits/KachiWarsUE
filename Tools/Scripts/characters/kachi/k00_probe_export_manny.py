# Kachi pipeline step 0: export Epic's mannequin (SKM_Manny_Simple + SK_Mannequin) to FBX and dump its
# reference skeleton (names, parents, local + component transforms) to JSON for the Blender rigging step.
# Also prints the available Python API surface we rely on (IK Rig / Retargeter / anim data).
import unreal, json, os

OUT_DIR = r"C:\Users\My PC\Documents\Kachi Wars\UnrealRig\Kachi\manny"
os.makedirs(OUT_DIR, exist_ok=True)

mesh = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
print("KW manny mesh", mesh)

# (FBX export of skeletal meshes crashes under -NullRHI, so only the skeleton is dumped as JSON.)

# ---- skeleton dump ----
skel = mesh.get_editor_property("skeleton")
ref = None
data = []
try:
    lib = unreal.SkeletalMeshEditorSubsystem
except Exception:
    pass
# Use AnimationLibrary / skeleton helpers
names = []
try:
    n = mesh.get_editor_property("skeleton")
except Exception as e:
    print(e)

# reference pose through SkeletonModifier (5.4+)
try:
    sm = unreal.SkeletonModifier()
    sm.set_skeletal_mesh(mesh)
    bones = sm.get_all_bone_names()
    for b in bones:
        p = sm.get_parent_name(b)
        t = sm.get_bone_transform(b, True)   # global?
        tl = sm.get_bone_transform(b, False)
        def tj(x):
            r = x.rotation
            return {"t": [x.translation.x, x.translation.y, x.translation.z], "q": [r.x, r.y, r.z, r.w],
                    "s": [x.scale3d.x, x.scale3d.y, x.scale3d.z]}
        data.append({"name": str(b), "parent": str(p), "global": tj(t), "local": tj(tl)})
    print("KW bones", len(data))
except Exception as e:
    print("KW skeleton modifier failed", e)

with open(os.path.join(OUT_DIR, "manny_skeleton.json"), "w") as f:
    json.dump(data, f, indent=1)

def dump(cls):
    try:
        c = getattr(unreal, cls)
        print("KW API", cls, [m for m in dir(c) if not m.startswith("_")])
    except Exception as e:
        print("KW API missing", cls, e)

for c in ["SkeletonModifier", "IKRigController", "IKRetargeterController", "IKRetargetBatchOperation",
          "AnimationDataController", "AnimationLibrary", "AnimMontage", "PhysicsAssetFactory", "SkeletalMeshEditorSubsystem",
          "IKRetargetEditorController", "RetargetChainSettings", "IKRetargetOpBase" , "AnimBlueprintFactory", "BlendSpaceFactory1D",
          "AnimGraphNode_SequencePlayer", "AnimationBlueprintLibrary", "PhysicsAssetEditorSubsystem", "SkeletalMeshEditorSubsystem"]:
    dump(c)
for s in sorted(dir(unreal)):
    if any(k in s for k in ["IKRetarget", "IKRig", "Retarget", "PhysicsAsset", "MontageNotify", "BlendSpace", "AnimBlueprint", "AnimGraph"]):
        print("KW SYM", s)
