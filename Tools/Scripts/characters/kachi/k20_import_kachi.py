# Kachi step 2 (Unreal, headless): textures + master material + material instances + SKM_Kachi/SK_Kachi import.
# Input: Kachi Wars\UnrealRig\Kachi\SKM_Kachi.fbx (from blender/k10 + k12) and the VRM (for textures/material table).
# Re-runnable: reimports SKM_Kachi in place (keeps SK_Kachi), rebuilds the materials.
import unreal, os, sys, json
sys.path.insert(0, os.path.dirname(__file__))
import kachi_vrm

ROOT = "/Game/KachiWars/Characters/Kachi"
TEX = ROOT + "/Textures"
MAT = ROOT + "/Materials"
FBX = os.path.join(kachi_vrm.WORK, "SKM_Kachi.fbx")
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()

def log(*a): print("KW", *a)

# ------------------------------------------------------------------ textures
pngs = kachi_vrm.extract_textures(os.path.join(kachi_vrm.WORK, "textures_all"))
mtab = kachi_vrm.material_table()
normal_imgs = {v["normal"] for v in mtab.values() if v["normal"]}
tasks = []
for img, path in pngs.items():
    t = unreal.AssetImportTask()
    t.filename = path
    t.destination_path = TEX
    t.automated = True
    t.replace_existing = True
    t.save = False
    tasks.append(t)
at.import_asset_tasks(tasks)
texasset = {}
for img, path in pngs.items():
    name = os.path.splitext(os.path.basename(path))[0]
    tx = unreal.load_asset(TEX + "/" + name)
    if not tx:
        log("missing texture", name); continue
    if img in normal_imgs:
        tx.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        tx.set_editor_property("srgb", False)
        tx.set_editor_property("flip_green_channel", True)   # Unity (OpenGL) -> Unreal (DirectX)
    tx.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_CHARACTER)
    eal.save_asset(tx.get_path_name())
    texasset[img] = tx
log("textures", len(texasset))

# ------------------------------------------------------------------ master material
MASTER = MAT + "/M_Kachi_Character"
if eal.does_asset_exist(MASTER):
    eal.delete_asset(MASTER)
m = at.create_asset("M_Kachi_Character", MAT, unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
m.set_editor_property("opacity_mask_clip_value", 0.4)
m.set_editor_property("two_sided", False)
m.set_editor_property("used_with_skeletal_mesh", True)
m.set_editor_property("used_with_morph_targets", True)
E = lambda cls, x, y: mel.create_material_expression(m, cls, x, y)
C = mel.connect_material_expressions

base = E(unreal.MaterialExpressionTextureSampleParameter2D, -1400, -300)
base.set_editor_property("parameter_name", "BaseTex")
base.set_editor_property("texture", unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture"))
tint = E(unreal.MaterialExpressionVectorParameter, -1400, -60)
tint.set_editor_property("parameter_name", "Tint"); tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
mul_tint = E(unreal.MaterialExpressionMultiply, -1150, -250)
C(base, "RGB", mul_tint, "A"); C(tint, "RGB", mul_tint, "B")
# team tint (gameplay sets TeamColor + TeamTintAmount on the mesh; TeamTintMask is per material: cloth 1, skin/eyes 0)
team = E(unreal.MaterialExpressionVectorParameter, -1400, 120)
team.set_editor_property("parameter_name", "TeamColor"); team.set_editor_property("default_value", unreal.LinearColor(0.81, 0.08, 0.1, 1))
lum = E(unreal.MaterialExpressionDesaturation, -1150, 60)
C(mul_tint, "", lum, "")
mul_team = E(unreal.MaterialExpressionMultiply, -950, 100)
C(lum, "", mul_team, "A"); C(team, "RGB", mul_team, "B")
mul_team2 = E(unreal.MaterialExpressionMultiply, -800, 100)
two = E(unreal.MaterialExpressionConstant, -950, 220); two.set_editor_property("r", 1.6)
C(mul_team, "", mul_team2, "A"); C(two, "", mul_team2, "B")
amt = E(unreal.MaterialExpressionScalarParameter, -1150, 300)
amt.set_editor_property("parameter_name", "TeamTintAmount"); amt.set_editor_property("default_value", 0.0)
mask = E(unreal.MaterialExpressionScalarParameter, -1150, 400)
mask.set_editor_property("parameter_name", "TeamTintMask"); mask.set_editor_property("default_value", 0.0)
amt_m = E(unreal.MaterialExpressionMultiply, -950, 330)
C(amt, "", amt_m, "A"); C(mask, "", amt_m, "B")
lerp_team = E(unreal.MaterialExpressionLinearInterpolate, -650, -150)
C(mul_tint, "", lerp_team, "A"); C(mul_team2, "", lerp_team, "B"); C(amt_m, "", lerp_team, "Alpha")
mel.connect_material_property(lerp_team, "", unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(base, "A", unreal.MaterialProperty.MP_OPACITY_MASK)

# normal (static switch)
nt = E(unreal.MaterialExpressionTextureSampleParameter2D, -1000, 520)
nt.set_editor_property("parameter_name", "NormalTex")
nt.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
nt.set_editor_property("texture", unreal.load_asset("/Engine/EngineMaterials/DefaultNormal"))
flat = E(unreal.MaterialExpressionConstant3Vector, -1000, 760); flat.set_editor_property("constant", unreal.LinearColor(0, 0, 1, 0))
sw = E(unreal.MaterialExpressionStaticSwitchParameter, -700, 560)
sw.set_editor_property("parameter_name", "UseNormal"); sw.set_editor_property("default_value", False)
C(nt, "RGB", sw, "True"); C(flat, "", sw, "False")
mel.connect_material_property(sw, "", unreal.MaterialProperty.MP_NORMAL)

rough = E(unreal.MaterialExpressionScalarParameter, -500, 300)
rough.set_editor_property("parameter_name", "Roughness"); rough.set_editor_property("default_value", 0.65)
mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
spec = E(unreal.MaterialExpressionScalarParameter, -500, 400)
spec.set_editor_property("parameter_name", "Specular"); spec.set_editor_property("default_value", 0.35)
mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)

# emissive = base*SelfLight (anime flat lift)  +  rim (fresnel)  +  EmissiveTex*EmissiveColor*EmissiveStrength
self_l = E(unreal.MaterialExpressionScalarParameter, -650, 0)
self_l.set_editor_property("parameter_name", "SelfLight"); self_l.set_editor_property("default_value", 0.12)
e1 = E(unreal.MaterialExpressionMultiply, -450, -60); C(lerp_team, "", e1, "A"); C(self_l, "", e1, "B")
fres = E(unreal.MaterialExpressionFresnel, -650, 120); fres.set_editor_property("exponent", 3.0)
rim = E(unreal.MaterialExpressionScalarParameter, -650, 220)
rim.set_editor_property("parameter_name", "RimStrength"); rim.set_editor_property("default_value", 0.18)
rimc = E(unreal.MaterialExpressionVectorParameter, -650, 300)
rimc.set_editor_property("parameter_name", "RimColor"); rimc.set_editor_property("default_value", unreal.LinearColor(1.0, 0.85, 0.8, 1))
r1 = E(unreal.MaterialExpressionMultiply, -450, 140); C(fres, "", r1, "A"); C(rim, "", r1, "B")
r2 = E(unreal.MaterialExpressionMultiply, -300, 180); C(r1, "", r2, "A"); C(rimc, "RGB", r2, "B")
r3 = E(unreal.MaterialExpressionMultiply, -150, 180); C(r2, "", r3, "A"); C(lerp_team, "", r3, "B")
et = E(unreal.MaterialExpressionTextureSampleParameter2D, -650, 820)
et.set_editor_property("parameter_name", "EmissiveTex")
et.set_editor_property("texture", unreal.load_asset("/Engine/EngineResources/Black"))
ec = E(unreal.MaterialExpressionVectorParameter, -650, 1060)
ec.set_editor_property("parameter_name", "EmissiveColor"); ec.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
es = E(unreal.MaterialExpressionScalarParameter, -650, 1160)
es.set_editor_property("parameter_name", "EmissiveStrength"); es.set_editor_property("default_value", 0.0)
e2 = E(unreal.MaterialExpressionMultiply, -400, 880); C(et, "RGB", e2, "A"); C(ec, "RGB", e2, "B")
e3 = E(unreal.MaterialExpressionMultiply, -250, 900); C(e2, "", e3, "A"); C(es, "", e3, "B")
add1 = E(unreal.MaterialExpressionAdd, -100, 0); C(e1, "", add1, "A"); C(r3, "", add1, "B")
add2 = E(unreal.MaterialExpressionAdd, 50, 100); C(add1, "", add2, "A"); C(e3, "", add2, "B")
mel.connect_material_property(add2, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
mel.recompile_material(m)
eal.save_asset(MASTER)
log("master material ok")

# ------------------------------------------------------------------ material instances
PARAMS = {  # slot: (roughness, specular, selflight, rim, teammask)
    "Kachi_BodySkin": (0.55, 0.30, 0.06, 0.15, 0.0), "Kachi_FaceSkin": (0.55, 0.25, 0.10, 0.10, 0.0),
    "Kachi_FaceMouth": (0.5, 0.2, 0.08, 0.0, 0.0), "Kachi_EyeWhite": (0.35, 0.2, 0.25, 0.0, 0.0),
    "Kachi_EyeIris": (0.2, 0.5, 0.25, 0.0, 0.0), "Kachi_EyeHighlight": (0.2, 0.5, 0.8, 0.0, 0.0),
    "Kachi_Brow": (0.6, 0.2, 0.05, 0.0, 0.0), "Kachi_Eyeline": (0.6, 0.2, 0.0, 0.0, 0.0),
    "Kachi_Shirt": (0.8, 0.25, 0.04, 0.12, 0.0), "Kachi_Shorts": (0.75, 0.3, 0.05, 0.12, 1.0),
    "Kachi_Shoes": (0.6, 0.35, 0.05, 0.12, 1.0), "Kachi_Cloth01": (0.7, 0.3, 0.05, 0.12, 1.0),
    "Kachi_Cloth03": (0.7, 0.3, 0.05, 0.12, 1.0), "Kachi_Cloth04": (0.7, 0.3, 0.05, 0.12, 1.0),
    "Kachi_Hair": (0.42, 0.45, 0.06, 0.2, 0.0), "Kachi_HairBack": (0.45, 0.4, 0.06, 0.15, 0.0)}
mis = {}
for slot, info in mtab.items():
    name = "MI_" + slot
    path = MAT + "/" + name
    mi = unreal.load_asset(path) if eal.does_asset_exist(path) else \
        at.create_asset(name, MAT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, m)
    if info["main"] in texasset:
        mel.set_material_instance_texture_parameter_value(mi, "BaseTex", texasset[info["main"]])
    if info["normal"] in texasset:
        mel.set_material_instance_texture_parameter_value(mi, "NormalTex", texasset[info["normal"]])
        mel.set_material_instance_static_switch_parameter_value(mi, "UseNormal", True)
    else:
        mel.set_material_instance_static_switch_parameter_value(mi, "UseNormal", False)
    if info["emission"] in texasset:
        ecol = info["emission_color"]
        mel.set_material_instance_texture_parameter_value(mi, "EmissiveTex", texasset[info["emission"]])
        mel.set_material_instance_vector_parameter_value(mi, "EmissiveColor", unreal.LinearColor(ecol[0], ecol[1], ecol[2], 1))
        mel.set_material_instance_scalar_parameter_value(mi, "EmissiveStrength", 0.35)
    r, s, sl, rimv, tm = PARAMS.get(slot, (0.65, 0.35, 0.12, 0.15, 0.0))
    mel.set_material_instance_scalar_parameter_value(mi, "Roughness", r)
    mel.set_material_instance_scalar_parameter_value(mi, "Specular", s)
    mel.set_material_instance_scalar_parameter_value(mi, "SelfLight", sl)
    mel.set_material_instance_scalar_parameter_value(mi, "RimStrength", rimv)
    mel.set_material_instance_scalar_parameter_value(mi, "TeamTintMask", tm)
    ov = mi.get_editor_property("base_property_overrides")
    ov.set_editor_property("override_two_sided", True)
    ov.set_editor_property("two_sided", bool(info["cull_off"]) or slot in ("Kachi_Hair", "Kachi_HairBack", "Kachi_Shirt", "Kachi_Shorts"))
    ov.set_editor_property("override_opacity_mask_clip_value", True)
    ov.set_editor_property("opacity_mask_clip_value", 0.5 if info["blend"] == 1 else 0.3)
    mi.set_editor_property("base_property_overrides", ov)
    mel.update_material_instance(mi)
    eal.save_asset(path)
    mis[slot] = mi
log("material instances", len(mis))

# ------------------------------------------------------------------ skeletal mesh
SKM = ROOT + "/SKM_Kachi"
SK = ROOT + "/SK_Kachi"
ui = unreal.FbxImportUI()
ui.set_editor_property("import_mesh", True)
ui.set_editor_property("import_as_skeletal", True)
ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
ui.set_editor_property("import_materials", False)
ui.set_editor_property("import_textures", False)
ui.set_editor_property("import_animations", False)
ui.set_editor_property("create_physics_asset", False)
if eal.does_asset_exist(SK):
    ui.set_editor_property("skeleton", unreal.load_asset(SK))
sd = ui.get_editor_property("skeletal_mesh_import_data")
sd.set_editor_property("import_morph_targets", True)
sd.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
sd.set_editor_property("convert_scene", True)
sd.set_editor_property("force_front_x_axis", False)
sd.set_editor_property("update_skeleton_reference_pose", True)
sd.set_editor_property("use_t0_as_ref_pose", False)
t = unreal.AssetImportTask()
t.filename = FBX
t.destination_path = ROOT
t.destination_name = "SKM_Kachi"
t.automated = True
t.replace_existing = True
t.save = False
t.options = ui
at.import_asset_tasks([t])
log("imported", list(t.get_editor_property("imported_object_paths")))
skm = unreal.load_asset(SKM)
skel = skm.get_editor_property("skeleton")
log("skeleton", skel.get_path_name())
if skel.get_path_name().split(".")[0] != SK:
    eal.rename_asset(skel.get_path_name().split(".")[0], SK)
    skel = unreal.load_asset(SK)
# materials by slot name
mats = skm.get_editor_property("materials")
new = []
for sm in mats:
    slot = str(sm.get_editor_property("material_slot_name"))
    if slot in mis:
        sm.set_editor_property("material_interface", mis[slot])
    else:
        log("unmapped slot", slot)
    new.append(sm)
skm.set_editor_property("materials", new)
eal.save_asset(SKM)
eal.save_asset(SK)

# ------------------------------------------------------------------ dump skeleton for checks
smod = unreal.SkeletonModifier()
smod.set_skeletal_mesh(skm)
dump = []
for b in smod.get_all_bone_names():
    g = smod.get_bone_transform(b, True)
    r = g.rotation
    l = smod.get_bone_transform(b, False)
    dump.append({"name": str(b), "parent": str(smod.get_parent_name(b)), "t": [g.translation.x, g.translation.y, g.translation.z],
                 "q": [r.x, r.y, r.z, r.w], "s": [g.scale3d.x, g.scale3d.y, g.scale3d.z],
                 "lt": [l.translation.x, l.translation.y, l.translation.z], "ls": [l.scale3d.x, l.scale3d.y, l.scale3d.z]})
json.dump(dump, open(os.path.join(kachi_vrm.WORK, "ue_kachi_skeleton.json"), "w"), indent=1)
log("bone sample", [(d["name"], [round(x, 3) for x in d["lt"]], d["ls"]) for d in dump[:3]])
log("bones", len(dump), "morphs", len(skm.get_editor_property("morph_targets")))
bb = skm.get_bounds()
log("bounds origin", bb.origin, "extent", bb.box_extent)
del smod
import gc; gc.collect()
