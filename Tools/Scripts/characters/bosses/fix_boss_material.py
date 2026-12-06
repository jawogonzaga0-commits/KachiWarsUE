"""Fix M_Boss_Base & MI_BossJensen/MI_BossLisa using exact UE 5.8 Python material API
(in-place graph rebuild, '' output pin on VectorParameter, set_material_instance_parent,
and rebuilt FSkeletalMaterial list assigned back to SKM_BossJensen & SKM_BossLisa).
"""
import unreal

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()

ROOT = "/Game/KachiWars/Characters/Bosses"
mat_path = f"{ROOT}/M_Boss_Base"
tex_j = unreal.load_asset(f"{ROOT}/BossJensen/T_BossJensen_Base")
tex_l = unreal.load_asset(f"{ROOT}/BossLisa/T_BossLisa_Base")
assert tex_j and tex_l, "Boss textures missing"

mat = unreal.load_asset(mat_path) if EAL.does_asset_exist(mat_path) else AT.create_asset("M_Boss_Base", ROOT, unreal.Material, unreal.MaterialFactoryNew())
MEL.delete_all_material_expressions(mat)
mat.set_editor_property("used_with_skeletal_mesh", True)

tex_node = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -560, -140)
tex_node.set_editor_property("parameter_name", "BaseTex")
tex_node.set_editor_property("texture", tex_j)
MEL.connect_material_property(tex_node, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)

rough_p = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -320, 40)
rough_p.set_editor_property("parameter_name", "Roughness")
rough_p.set_editor_property("default_value", 0.45)
MEL.connect_material_property(rough_p, "", unreal.MaterialProperty.MP_ROUGHNESS)

metal_p = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -320, 120)
metal_p.set_editor_property("parameter_name", "Metallic")
metal_p.set_editor_property("default_value", 0.05)
MEL.connect_material_property(metal_p, "", unreal.MaterialProperty.MP_METALLIC)

# Crisp SelfLight fill so facial features, glasses, black leather jacket & crimson blazer pop cleanly!
self_p = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -380, -320)
self_p.set_editor_property("parameter_name", "SelfLight")
self_p.set_editor_property("default_value", 0.34)
mul_self = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -180, -240)
MEL.connect_material_expressions(tex_node, "RGB", mul_self, "A")
MEL.connect_material_expressions(self_p, "", mul_self, "B")

fres = MEL.create_material_expression(mat, unreal.MaterialExpressionFresnel, -560, 240)
fres.set_editor_property("exponent", 3.2)
fres.set_editor_property("base_reflect_fraction", 0.04)

rim_col = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -560, 380)
rim_col.set_editor_property("parameter_name", "RimColor")
rim_col.set_editor_property("default_value", unreal.LinearColor(0.2, 0.9, 0.4, 1.0))

rim_str = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -560, 560)
rim_str.set_editor_property("parameter_name", "RimStrength")
rim_str.set_editor_property("default_value", 0.45)

glow_boost = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -560, 640)
glow_boost.set_editor_property("parameter_name", "GlowBoost")
glow_boost.set_editor_property("default_value", 0.0)

add_str = MEL.create_material_expression(mat, unreal.MaterialExpressionAdd, -360, 580)
MEL.connect_material_expressions(rim_str, "", add_str, "A")
MEL.connect_material_expressions(glow_boost, "", add_str, "B")

mul_rim1 = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -340, 300)
MEL.connect_material_expressions(fres, "", mul_rim1, "A")
MEL.connect_material_expressions(rim_col, "", mul_rim1, "B")  # VectorParameter output pin is ""!

mul_rim2 = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -180, 340)
MEL.connect_material_expressions(mul_rim1, "", mul_rim2, "A")
MEL.connect_material_expressions(add_str, "", mul_rim2, "B")

add_em = MEL.create_material_expression(mat, unreal.MaterialExpressionAdd, -40, 120)
MEL.connect_material_expressions(mul_self, "", add_em, "A")
MEL.connect_material_expressions(mul_rim2, "", add_em, "B")
MEL.connect_material_property(add_em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

MEL.recompile_material(mat)
EAL.save_asset(mat_path, only_if_is_dirty=False)

for name, tex, rim, rough in (
    ("BossJensen", tex_j, (0.13, 0.92, 0.38, 1.0), 0.38),
    ("BossLisa",   tex_l, (0.98, 0.22, 0.26, 1.0), 0.50),
):
    mi_path = f"{ROOT}/{name}/MI_{name}"
    mi = unreal.load_asset(mi_path) if EAL.does_asset_exist(mi_path) else AT.create_asset(f"MI_{name}", f"{ROOT}/{name}", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, mat)
    MEL.set_material_instance_texture_parameter_value(mi, "BaseTex", tex)
    MEL.set_material_instance_vector_parameter_value(mi, "RimColor", unreal.LinearColor(*rim))
    MEL.set_material_instance_scalar_parameter_value(mi, "RimStrength", 0.45)
    MEL.set_material_instance_scalar_parameter_value(mi, "Roughness", rough)
    MEL.set_material_instance_scalar_parameter_value(mi, "SelfLight", 0.35)
    MEL.update_material_instance(mi)
    EAL.save_asset(mi_path, only_if_is_dirty=False)

    skm_path = f"{ROOT}/{name}/SKM_{name}"
    skm = unreal.load_asset(skm_path)
    mats = []
    for sm in skm.get_editor_property("materials"):
        sm.set_editor_property("material_interface", mi)
        mats.append(sm)
    skm.set_editor_property("materials", mats)
    actual = skm.get_editor_property("materials")[0].get_editor_property("material_interface").get_path_name()
    unreal.log(f"KW_BOSS_MAT: {name} slot0 -> {actual}")
    EAL.save_asset(skm_path, only_if_is_dirty=False)

unreal.log("KW_BOSS_MAT_FIXED ok=2")
