# Kachi step 3 (Unreal): IK Rigs + IK Retargeter, batch-retarget Epic's mannequin/combat animations and the ABP,
# import + retarget the web build's Mixamo clips.  Re-runnable (recreates its own outputs).
import unreal, os, sys
sys.path.insert(0, os.path.dirname(__file__))

ROOT = "/Game/KachiWars/Characters/Kachi"
RIG = ROOT + "/Rig"
ANIMS = ROOT + "/Anims"
RET = ANIMS + "/Retargeted"
MIX = ANIMS + "/Mixamo"
MIXSRC = ROOT + "/MixamoSource"
MIXAMO_DIR = r"C:\Users\My PC\Documents\Simso Project\PCWorthMobaArena\public\assets\animations\mixamo"
eal = unreal.EditorAssetLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
SRC = unreal.RetargetSourceOrTarget.SOURCE
TGT = unreal.RetargetSourceOrTarget.TARGET
def log(*a): print("KW", *a)

def recreate(name, folder, cls, factory):
    p = folder + "/" + name
    if eal.does_asset_exist(p):
        eal.delete_asset(p)
    return at.create_asset(name, folder, cls, factory)

def get_or_create(name, folder, cls, factory):
    p = folder + "/" + name
    if eal.does_asset_exist(p):
        return unreal.load_asset(p)
    return at.create_asset(name, folder, cls, factory)

def make_ikrig(name, mesh):
    rig = get_or_create(name, RIG, unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
    c = unreal.IKRigController.get_controller(rig)
    for i in reversed(range(c.get_num_solvers())):
        c.remove_solver(i)
    for ch in list(c.get_retarget_chains()):
        c.remove_retarget_chain(ch.chain_name)
    for g in list(c.get_all_goals()):
        c.remove_goal(g.get_editor_property("goal_name"))
    c.set_skeletal_mesh(mesh)
    ok = c.apply_auto_generated_retarget_definition()
    ok2 = c.apply_auto_fbik()
    try:
        chains = [ch.to_dict() for ch in c.get_retarget_chains()]
    except Exception as e:
        chains = str(e)
    log(name, "auto retarget def", ok, "fbik", ok2, "root", c.get_retarget_root(), chains)
    eal.save_asset(rig.get_path_name())
    return rig

def make_rtg(name, src_rig, tgt_rig, src_mesh, tgt_mesh):
    rtg = get_or_create(name, RIG, unreal.IKRetargeter, unreal.IKRetargetFactory())
    c = unreal.IKRetargeterController.get_controller(rtg)
    c.remove_all_ops()
    c.set_ik_rig(SRC, src_rig)
    c.set_ik_rig(TGT, tgt_rig)
    c.set_preview_mesh(SRC, src_mesh)
    c.set_preview_mesh(TGT, tgt_mesh)
    c.add_default_ops()
    c.assign_ik_rig_to_all_ops(SRC, src_rig)
    c.assign_ik_rig_to_all_ops(TGT, tgt_rig)
    c.auto_map_chains(unreal.AutoMapChainType.FUZZY, True)
    # Kachi is bound in a T pose; align her retarget pose to the source's reference pose
    c.auto_align_all_bones(TGT, unreal.RetargetAutoAlignMethod.CHAIN_TO_CHAIN)
    for i in range(c.get_num_retarget_ops()):
        log(name, "op", i, c.get_op_name(i))
    eal.save_asset(rtg.get_path_name())
    return rtg

manny = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
kachi = unreal.load_asset(ROOT + "/SKM_Kachi")
rig_m = make_ikrig("IKRig_Manny", manny)
rig_k = make_ikrig("IKRig_Kachi", kachi)
rtg = make_rtg("RTG_Manny_to_Kachi", rig_m, rig_k, manny, kachi)

# ------------------------------------------------------------------ batch retarget Epic's animations
if eal.does_asset_exist(ROOT + "/ABP_Kachi"):
    log("delete old ABP", eal.delete_asset(ROOT + "/ABP_Kachi"))
if eal.does_directory_exist(RET):
    log("delete old retargeted", eal.delete_directory(RET))
eal.make_directory(RET)

ar = unreal.AssetRegistryHelpers.get_asset_registry()
def ad(path):
    a = ar.get_asset_by_object_path(path + "." + path.split("/")[-1])
    if not a.is_valid():
        log("missing", path)
    return a
U = "/Game/Characters/Mannequins/Anims/Unarmed"
D = "/Game/Characters/Mannequins/Anims/Death"
sources = [
    "/Game/Variant_Combat/Anims/ABP_Manny_Combat",       # brings BS_Idle_Walk_Run, MM_Idle, walk/jog, jump/fall/land
    "/Game/Variant_Combat/Anims/AM_ComboAttack", "/Game/Variant_Combat/Anims/AM_ChargedAttack",
    U + "/MM_Idle", U + "/Walk/MF_Unarmed_Walk_Fwd", U + "/Jog/MF_Unarmed_Jog_Fwd",
    U + "/Jump/MM_Jump", U + "/Jump/MM_Fall_Loop", U + "/Jump/MM_Land", U + "/Jump/MM_Dash",
    U + "/Attack/MM_Attack_01", U + "/Attack/MM_Attack_02", U + "/Attack/MM_Attack_03", U + "/Attack/MM_ChargedAttack",
    D + "/MM_Death_Front_01", D + "/MM_Death_Front_02", D + "/MM_Death_Front_03", D + "/MM_Death_Back_01",
    D + "/MM_Death_Left_01", D + "/MM_Death_Right_01",
]
assets = [ad(p) for p in sources]
assets = [a for a in assets if a.is_valid()]
out = unreal.IKRetargetBatchOperation.duplicate_and_retarget(
    assets, manny, kachi, rtg, "", "", "", "", RET, False, True, True)
log("retargeted", len(out))
for a in out:
    log("  ->", a.package_name, a.asset_class_path.asset_name if hasattr(a, "asset_class_path") else "")
# move the anim blueprint to the contract path
if eal.does_asset_exist(RET + "/ABP_Manny_Combat"):
    eal.rename_asset(RET + "/ABP_Manny_Combat", ROOT + "/ABP_Kachi")
    log("ABP ->", ROOT + "/ABP_Kachi")
eal.save_directory(ROOT)

# ------------------------------------------------------------------ Mixamo (web build clips)
for folder in (MIX, MIXSRC):
    if eal.does_directory_exist(folder):
        eal.delete_directory(folder)
    eal.make_directory(folder)
def fbx_task(fn, dest, name, skeleton=None, mesh=True):
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", mesh)
    ui.set_editor_property("import_as_skeletal", True)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH if mesh else unreal.FBXImportType.FBXIT_ANIMATION)
    ui.set_editor_property("import_animations", True)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("create_physics_asset", False)
    if skeleton:
        ui.set_editor_property("skeleton", skeleton)
    ad_ = ui.get_editor_property("anim_sequence_import_data")
    ad_.set_editor_property("import_bone_tracks", True)
    ad_.set_editor_property("remove_redundant_keys", False)
    t = unreal.AssetImportTask()
    t.filename = fn; t.destination_path = dest; t.destination_name = name
    t.automated = True; t.replace_existing = True; t.save = False; t.options = ui
    return t
first = fbx_task(os.path.join(MIXAMO_DIR, "mixamo_run.fbx"), MIXSRC, "SKM_MixamoSource")   # run/punch/block carry a mesh, walk does not
at.import_asset_tasks([first])
log("mixamo first", list(first.get_editor_property("imported_object_paths")))
mix_mesh = None
mix_skel = None
for p in first.get_editor_property("imported_object_paths"):
    o = unreal.load_asset(p)
    if isinstance(o, unreal.SkeletalMesh): mix_mesh = o
    if isinstance(o, unreal.Skeleton): mix_skel = o
if mix_mesh and not mix_skel:
    mix_skel = mix_mesh.get_editor_property("skeleton")
log("mixamo mesh", mix_mesh, "skel", mix_skel)
if mix_skel:
    tasks = []
    for clip in ("walk", "punch", "block"):
        tasks.append(fbx_task(os.path.join(MIXAMO_DIR, "mixamo_%s.fbx" % clip), MIXSRC, "Mixamo_%s" % clip.capitalize(), mix_skel, mesh=False))
    at.import_asset_tasks(tasks)
    mix_anims = []
    for t in tasks:
        for p in t.get_editor_property("imported_object_paths"):
            o = unreal.load_asset(p)
            if isinstance(o, unreal.AnimSequence): mix_anims.append(o)
    # also any anim imported with the mesh
    for a in eal.list_assets(MIXSRC, recursive=False):
        o = unreal.load_asset(a)
        if isinstance(o, unreal.AnimSequence) and o not in mix_anims: mix_anims.append(o)
    log("mixamo anims", [a.get_name() for a in mix_anims])
    if mix_mesh:
        rig_x = make_ikrig("IKRig_Mixamo", mix_mesh)
        rtg_x = make_rtg("RTG_Mixamo_to_Kachi", rig_x, rig_k, mix_mesh, kachi)
        outx = unreal.IKRetargetBatchOperation.duplicate_and_retarget(
            [ar.get_asset_by_object_path(a.get_path_name()) for a in mix_anims], mix_mesh, kachi, rtg_x, "Mixamo_", "Kachi_Mixamo_", "", "", MIX, False, False, True)
        log("mixamo retargeted", [str(a.package_name) for a in outx])
eal.save_directory(ROOT)
log("done")
