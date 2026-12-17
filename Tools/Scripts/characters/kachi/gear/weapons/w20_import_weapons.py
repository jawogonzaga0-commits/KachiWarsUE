# Unreal step (kw_run.ps1 py <this> -AllowRender; the material needs a renderer to compile): imports the weapons built by w10 -> /Game/KachiWars/Characters/Kachi/Gear/Weapons and refreshes DT_KachiClassGear.
import unreal, os, sys, json
H = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [H, os.path.join(H, "..")]
from weapon_defs import WEAPONS, OUT
R = "/Game/KachiWars/Characters/Kachi/Gear/Weapons"; eal = unreal.EditorAssetLibrary; mel = unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools(); man = json.load(open(OUT + "/weapons.json")); MP = unreal.MaterialProperty
only = [a for a in sys.argv[1:] if a in WEAPONS] or list(WEAPONS)
LOOK = {"WarHammer": dict(MetalScale=.5, SelfLight=.12), "Grimoire": dict(Glow=1.6, MetalScale=.2, SelfLight=.12), "EnergyRifle": dict(Glow=2.5), "Battleaxe": dict(MetalScale=.55), "RoundShield": dict(MetalScale=.5), "KiteShield": dict(MetalScale=.4, SelfLight=.12), "Karambit": dict(MetalScale=.5, SelfLight=.14), "CelestialClaw": dict(SelfLight=.1), "TreasureBlade": dict(SelfLight=.22)}


def task(fn, name, opts=None):
    t = unreal.AssetImportTask()
    for k, v in dict(filename=fn, destination_path=R, destination_name=name, automated=True, replace_existing=True, save=False).items(): t.set_editor_property(k, v)
    if opts: t.options = opts
    at.import_asset_tasks([t]); return unreal.load_asset(R + "/" + name)


def texture(fn, name, kind):
    tx = task(fn, name)
    if kind == "N":
        tx.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP); tx.set_editor_property("flip_green_channel", True)
    if kind == "MR": tx.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    tx.set_editor_property("srgb", kind == "D"); tx.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_CHARACTER)
    eal.save_asset(tx.get_path_name(), False); return tx


def master(d, mr, n):
    p = R + "/M_KachiWeapon"
    if eal.does_asset_exist(p): return unreal.load_asset(p)
    m = at.create_asset("M_KachiWeapon", R, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED); m.set_editor_property("two_sided", True); m.set_editor_property("opacity_mask_clip_value", 0.35)
    E = lambda c, x, y, **k: (lambda e: ([e.set_editor_property(a, b) for a, b in k.items()], e)[1])(mel.create_material_expression(m, getattr(unreal, "MaterialExpression" + c), x, y))
    C = mel.connect_material_expressions; out = mel.connect_material_property; S = unreal.MaterialSamplerType
    tex = lambda nm, t, s, y: E("TextureSampleParameter2D", -900, y, parameter_name=nm, texture=t, sampler_type=s)
    sc = lambda nm, v, x, y: E("ScalarParameter", x, y, parameter_name=nm, default_value=v)
    def mul(a, ao, b, bo, x, y): e = E("Multiply", x, y); C(a, ao, e, "A"); C(b, bo, e, "B"); return e
    b = tex("BaseTex", d, S.SAMPLERTYPE_COLOR, -300); o = tex("MRTex", mr, S.SAMPLERTYPE_MASKS, 100); nt = tex("NormalTex", n, S.SAMPLERTYPE_NORMAL, 500)
    sw = lambda nm, y: E("StaticSwitchParameter", -300, y, parameter_name=nm, default_value=False)
    out(b, "RGB", MP.MP_BASE_COLOR); out(b, "A", MP.MP_OPACITY_MASK)
    s1 = sw("UseMR", 100); C(mul(o, "B", sc("MetalScale", .5, -700, 260), "", -500, 160), "", s1, "True"); C(sc("Metallic", .25, -700, 330), "", s1, "False"); out(s1, "", MP.MP_METALLIC)
    s2 = sw("UseMR", 300); C(o, "G", s2, "True"); C(sc("Roughness", .42, -500, 360), "", s2, "False"); out(s2, "", MP.MP_ROUGHNESS)
    flat = E("Constant3Vector", -500, 620, constant=unreal.LinearColor(0, 0, 1, 1)); s3 = sw("UseNormal", 520); C(nt, "RGB", s3, "True"); C(flat, "", s3, "False"); out(s3, "", MP.MP_NORMAL)
    # light strips: cyan texels glow when Glow > 0; a little self light keeps dark metal readable from the MOBA camera
    d1 = E("Subtract", -650, -500); C(b, "B", d1, "A"); C(b, "R", d1, "B"); d2 = E("Subtract", -540, -500, const_b=.30); C(d1, "", d2, "A")
    k = E("Multiply", -440, -500, const_b=4.0); C(d2, "", k, "A"); st = E("Saturate", -340, -500); C(k, "", st, "")
    g = mul(st, "", sc("Glow", 0.0, -440, -400), "", -240, -480); a = E("Add", -140, -450); C(g, "", a, "A"); C(sc("SelfLight", .06, -300, -380), "", a, "B")
    out(mul(b, "RGB", a, "", -40, -420), "", MP.MP_EMISSIVE_COLOR)
    mel.recompile_material(m); eal.save_asset(p, False); return m


T = {w: {k: texture(f, f"T_KachiWeapon_{w}_{k}", k) for k, f in man[w]["tex"].items()} for w in only}
full = next(t for t in T.values() if len(t) == 3) if not eal.does_asset_exist(R + "/M_KachiWeapon") else {"D": None, "MR": None, "N": None}
M = master(full["D"], full["MR"], full["N"])
for w in only:
    p = f"{R}/MI_KachiWeapon_{w}"
    mi = unreal.load_asset(p) if eal.does_asset_exist(p) else at.create_asset(f"MI_KachiWeapon_{w}", R, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, M); t = T[w]
    for k, nm in (("D", "BaseTex"), ("MR", "MRTex"), ("N", "NormalTex")):
        if k in t: mel.set_material_instance_texture_parameter_value(mi, nm, t[k])
    mel.set_material_instance_static_switch_parameter_value(mi, "UseMR", "MR" in t); mel.set_material_instance_static_switch_parameter_value(mi, "UseNormal", "N" in t)
    for k, v in LOOK.get(w, {}).items(): mel.set_material_instance_scalar_parameter_value(mi, k, v)
    mel.update_material_instance(mi); eal.save_asset(p, False)
    for e in man[w]["meshes"]:
        ui = unreal.FbxImportUI()
        for k, v in dict(import_mesh=True, import_materials=False, import_textures=False, import_animations=False, import_as_skeletal=False, mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH).items(): ui.set_editor_property(k, v)
        sd = ui.get_editor_property("static_mesh_import_data")
        for k, v in dict(combine_meshes=True, auto_generate_collision=False, generate_lightmap_u_vs=False, transform_vertex_to_absolute=True, normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS,
                         convert_scene=True, force_front_x_axis=False).items(): sd.set_editor_property(k, v)
        sm = task(e["fbx"], e["asset"], ui); ms = list(sm.get_editor_property("static_materials"))
        for x in ms: x.set_editor_property("material_interface", mi)
        sm.set_editor_property("static_materials", ms)
        if sm.get_num_triangles(0) > 3000:
            sm.set_editor_property("lod_group", "SmallProp")          # the mesh editor subsystem is missing in commandlets, so use the engine's LOD preset
        eal.save_asset(sm.get_path_name(), False); b = sm.get_bounding_box()
        print("KWW", e["asset"], "tris", sm.get_num_triangles(0), "lods", sm.get_num_lods(), "lo", [round(getattr(b.min, k)) for k in "xyz"], "hi", [round(getattr(b.max, k)) for k in "xyz"])
sys.argv = [sys.argv[0], "table"]; G10 = os.path.join(H, "..", "g10_import_gear.py"); exec(compile(open(G10, encoding="utf-8").read(), G10, "exec"))
