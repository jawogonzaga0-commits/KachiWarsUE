# Imports the meshes of gen_arrows.py into /Game/KachiWars/VFX/Arrows and builds their two materials:  kw_run.ps1 py <this file>
import os, unreal
HERE = os.path.dirname(os.path.abspath(__file__)).replace("\\", "/"); ROOT = "/Game/KachiWars/VFX/Arrows"
tools = unreal.AssetToolsHelpers.get_asset_tools(); lib = unreal.EditorAssetLibrary; mel = unreal.MaterialEditingLibrary
def imp(f, factory=None):
    t = unreal.AssetImportTask(); t.filename, t.destination_path, t.automated, t.replace_existing, t.save = f"{HERE}/{f}", ROOT, True, True, False
    if factory: t.factory = factory
    tools.import_asset_tasks([t]); return unreal.load_asset(f"{ROOT}/{f.rsplit('.', 1)[0]}")
def material(name, tex, trail):
    if lib.does_asset_exist(f"{ROOT}/{name}"): lib.delete_asset(f"{ROOT}/{name}")
    m = tools.create_asset(name, ROOT, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT); m.set_editor_property("two_sided", True)
    if trail: m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    s = mel.create_material_expression(m, unreal.MaterialExpressionTextureSample, -500, 0); s.set_editor_property("texture", tex)
    k = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -500, 260); k.set_editor_property("r", 1.6 if trail else 1.25)
    x = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -250, 0)
    mel.connect_material_expressions(s, "RGB", x, "A"); mel.connect_material_expressions(k, "", x, "B")
    mel.connect_material_property(x, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    if trail: mel.connect_material_property(s, "A", unreal.MaterialProperty.MP_OPACITY)
    lib.save_loaded_asset(m, only_if_is_dirty=False); return m      # not compiled here: this commandlet has no renderer, the editor and the cooker compile it when they load it
bad = 0
for d in ("BowArrow", "IceArrow"):
    for trail in (False, True):
        n = d + ("Trail" if trail else "")
        t = imp(f"T_KW_{n}.png", unreal.TextureFactory())
        t.set_editor_property("srgb", True); t.set_editor_property("never_stream", True); t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT if trail else unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        t.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP); t.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
        if not trail: t.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST); t.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        lib.save_loaded_asset(t, only_if_is_dirty=False)
        s = imp(f"SM_KW_{n}.obj")
        if not isinstance(s, unreal.StaticMesh): print("MISSING", n, s); bad += 1; continue
        ns = s.get_editor_property("nanite_settings"); ns.set_editor_property("enabled", False); s.set_editor_property("nanite_settings", ns)      # Nanite cannot draw the additive trail
        s.set_material(0, material(f"M_KW_{n}", t, trail)); lib.save_loaded_asset(s, only_if_is_dirty=False)
        b = s.get_bounding_box(); print("ok", n, b.min, b.max, "materials", len(s.static_materials))
for a in lib.list_assets(ROOT):
    o = unreal.load_asset(a)
    if isinstance(o, (unreal.Material, unreal.MaterialInstanceConstant)) and not o.get_name().startswith("M_KW_"): print("extra", a); lib.delete_asset(a)
print("KWArrows:", bad, "problems")
