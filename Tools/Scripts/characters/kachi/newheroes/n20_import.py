# Unreal step (kw_run.ps1 py <this> -AllowRender -ScriptArgs "[ids...] [bodies] [weapons]"): new hero bodies + weapons, then refreshes DT_KachiClassGear.
import unreal, os, sys, json
H = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [H]
from newhero_defs import HEROES, WEAPONS, OUT, WOUT
K = "/Game/KachiWars/Characters/Kachi"; CL = K + "/Classes"; GW = K + "/Gear/Weapons"
eal = unreal.EditorAssetLibrary; mel = unreal.MaterialEditingLibrary; at = unreal.AssetToolsHelpers.get_asset_tools(); sms = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
ids = [a for a in sys.argv[1:] if a in HEROES] or list(HEROES); what = [a for a in sys.argv[1:] if a in ("bodies", "weapons", "table")] or ["bodies", "weapons", "table"]
skel = unreal.load_asset(K + "/SK_Kachi"); base = unreal.load_asset(K + "/SKM_Kachi"); master = unreal.load_asset(K + "/Materials/M_Kachi_Character")
socks = [base.get_socket_by_index(i) for i in range(base.num_sockets())]
assert not str(skel.get_outermost().get_name()).startswith("/Temp")


def task(fn, dest, name, opts=None):
    t = unreal.AssetImportTask()
    for k, v in dict(filename=fn, destination_path=dest, destination_name=name, automated=True, replace_existing=True, save=False).items(): t.set_editor_property(k, v)
    if opts: t.options = opts
    at.import_asset_tasks([t]); return unreal.load_asset(dest + "/" + name)


def texture(fn, dest, name, size):
    tx = task(fn, dest, name); tx.set_editor_property("srgb", True); tx.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_CHARACTER); tx.set_editor_property("max_texture_size", size)
    if not eal.save_asset(tx.get_path_name(), False): raise RuntimeError("NOT SAVED (file in use?): " + tx.get_path_name())
    return tx


def mi(dest, name, parent): 
    p = dest + "/" + name; m = unreal.load_asset(p) if eal.does_asset_exist(p) else at.create_asset(name, dest, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(m, parent); return m


def body_mi(name, tex, rough, spec):
    m = mi(CL, name, master); mel.set_material_instance_texture_parameter_value(m, "BaseTex", tex); mel.set_material_instance_static_switch_parameter_value(m, "UseNormal", False)
    for k, v in (("Roughness", rough), ("Specular", spec), ("SelfLight", .08), ("RimStrength", .10), ("TeamTintMask", 0.), ("EmissiveStrength", 0.)): mel.set_material_instance_scalar_parameter_value(m, k, v)
    mel.set_material_instance_vector_parameter_value(m, "Tint", unreal.LinearColor(1, 1, 1, 1)); ov = m.get_editor_property("base_property_overrides")
    ov.set_editor_property("override_two_sided", True); ov.set_editor_property("two_sided", True); m.set_editor_property("base_property_overrides", ov); mel.update_material_instance(m); eal.save_asset(m.get_path_name()); return m


def fbx(skeletal):
    ui = unreal.FbxImportUI()
    for k, v in dict(import_mesh=True, import_as_skeletal=skeletal, mesh_type_to_import=unreal.FBXImportType.FBXIT_SKELETAL_MESH if skeletal else unreal.FBXImportType.FBXIT_STATIC_MESH, import_materials=False, import_textures=False, import_animations=False).items(): ui.set_editor_property(k, v)
    if skeletal: ui.set_editor_property("create_physics_asset", False); ui.set_editor_property("skeleton", skel)
    sd = ui.get_editor_property("skeletal_mesh_import_data" if skeletal else "static_mesh_import_data"); P = dict(normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS, convert_scene=True, force_front_x_axis=False)
    P.update(dict(import_morph_targets=False, update_skeleton_reference_pose=False, use_t0_as_ref_pose=False) if skeletal else dict(combine_meshes=True, auto_generate_collision=False, generate_lightmap_u_vs=False, transform_vertex_to_absolute=True))
    for k, v in P.items(): sd.set_editor_property(k, v)
    return ui


if "bodies" in what:
    headmi = unreal.load_asset(CL + "/MI_KachiClass_NewHead") if "head" not in sys.argv else body_mi("MI_KachiClass_NewHead", texture(OUT + "/T_KachiClass_NewHead_D.png", CL, "T_KachiClass_NewHead_D", 1024), .6, .25)
    for cid in ids:
        mats = {"ClassBody": body_mi(f"MI_KachiClass_{cid}", texture(f"{OUT}/T_KachiClass_{cid}_D.png", CL, f"T_KachiClass_{cid}_D", 1024), .5, .3), "Kachi_ClassHead": headmi}
        m = task(f"{OUT}/SKM_Kachi_{cid}.fbx", CL, f"SKM_Kachi_{cid}", fbx(True)); new = []
        for sm in m.get_editor_property("materials"): sm.set_editor_property("material_interface", mats[str(sm.get_editor_property("material_slot_name"))]); new.append(sm)
        m.set_editor_property("materials", new)
        for s in socks:
            nm = s.get_editor_property("socket_name"); bone = s.get_editor_property("bone_name")
            if m.find_socket(nm): continue
            names = lambda: {str(m.get_socket_by_index(i).socket_name) for i in range(m.num_sockets())}
            c = unreal.new_object(unreal.SkeletalMeshSocket, outer=m); c.set_socket_parent(m, bone); old = names(); m.add_socket(c, False)
            for a in names() - old: sms.rename_socket(m, a, nm)
            c = m.find_socket(nm); c.set_socket_parent(m, bone); c.set_socket_local_transform(s.get_socket_local_transform())
        m.set_editor_property("physics_asset", unreal.load_asset(K + "/PHYS_Kachi")); sms.remove_lods(m, [1, 2])
        try: sms.regenerate_lod(m, 3)
        except Exception as e: print("KW lod", e)
        if not eal.save_asset(m.get_path_name(), False): raise RuntimeError("NOT SAVED (file in use?): " + m.get_path_name())
        b = m.get_bounds()
        print("KW body", cid, m.get_editor_property("skeleton").get_name(), "slots", [str(x.get_editor_property("material_slot_name")) for x in new], "sockets", m.num_sockets(), "lods", sms.get_lod_count(m), "h %.1f minz %.2f" % (b.box_extent.z * 2, b.origin.z - b.box_extent.z))

if "weapons" in what:
    man = json.load(open(WOUT + "/newheroes.json")); wm = unreal.load_asset(GW + "/M_KachiWeapon")
    for w, d in man.items():
        if d["hero"] not in ids: continue
        m = mi(GW, f"MI_KachiWeapon_{w}", wm); mel.set_material_instance_texture_parameter_value(m, "BaseTex", texture(d["tex"], GW, f"T_KachiWeapon_{w}_D", 512))
        for k in ("UseMR", "UseNormal"): mel.set_material_instance_static_switch_parameter_value(m, k, False)
        for k, v in (("Metallic", .2), ("Roughness", .42), ("SelfLight", .12), ("Glow", d["glow"])): mel.set_material_instance_scalar_parameter_value(m, k, v)
        mel.update_material_instance(m); eal.save_asset(m.get_path_name(), False)
        for e in d["meshes"]:
            sm = task(e["fbx"], GW, e["asset"], fbx(False)); ms = list(sm.get_editor_property("static_materials"))
            for x in ms: x.set_editor_property("material_interface", m)
            sm.set_editor_property("static_materials", ms)
            if sm.get_num_triangles(0) > 3000: sm.set_editor_property("lod_group", "SmallProp")
            eal.save_asset(sm.get_path_name(), False); b = sm.get_bounding_box(); print("KW weapon", e["asset"], "tris", sm.get_num_triangles(0), "lods", sm.get_num_lods(), "lo", [round(getattr(b.min, k)) for k in "xyz"], "hi", [round(getattr(b.max, k)) for k in "xyz"])

if "table" in what:
    sys.argv = [sys.argv[0], "table"]; G10 = os.path.join(H, "..", "gear", "g10_import_gear.py"); exec(compile(open(G10, encoding="utf-8").read(), G10, "exec"))
