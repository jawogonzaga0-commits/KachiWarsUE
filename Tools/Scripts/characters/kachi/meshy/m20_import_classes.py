# Unreal step (kw_run.ps1 py): import the rebound outfit bodies onto SK_Kachi -> /Game/KachiWars/Characters/Kachi/Classes.
import unreal, os, sys, json
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from meshy_classes import CLASSES, OUT
K = "/Game/KachiWars/Characters/Kachi"; ROOT = K + "/Classes"
eal = unreal.EditorAssetLibrary; mel = unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
info = json.load(open(OUT + "/classes.json"))
skel = unreal.load_asset(K + "/SK_Kachi"); base = unreal.load_asset(K + "/SKM_Kachi")
master = unreal.load_asset(K + "/Materials/M_Kachi_Character")
print("KW old modes", unreal.KWKachiAnimLibrary.setup_shared_proportions(skel, True)); eal.save_asset(K + "/SK_Kachi", False)
n_bones = None


def task(fn, name, opts=None):
    t = unreal.AssetImportTask()
    for k, v in dict(filename=fn, destination_path=ROOT, destination_name=name, automated=True, replace_existing=True, save=False).items():
        t.set_editor_property(k, v)
    if opts: t.options = opts
    at.import_asset_tasks([t]); return unreal.load_asset(ROOT + "/" + name)


def texture(fn, name, normal):
    tx = task(fn, name)
    if normal:
        tx.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        tx.set_editor_property("srgb", False); tx.set_editor_property("flip_green_channel", True)
    tx.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_CHARACTER)
    tx.set_editor_property("max_texture_size", 2048)
    eal.save_asset(tx.get_path_name()); return tx


def instance(name, tex, nrm, tint, rough, spec, rim, two_sided):
    p = ROOT + "/" + name
    mi = unreal.load_asset(p) if eal.does_asset_exist(p) else at.create_asset(name, ROOT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, master)
    mel.set_material_instance_texture_parameter_value(mi, "BaseTex", tex)
    if nrm: mel.set_material_instance_texture_parameter_value(mi, "NormalTex", nrm)
    mel.set_material_instance_static_switch_parameter_value(mi, "UseNormal", bool(nrm))
    for k, v in (("Roughness", rough), ("Specular", spec), ("SelfLight", 0.08), ("RimStrength", rim), ("TeamTintMask", 0.0), ("EmissiveStrength", 0.0)):
        mel.set_material_instance_scalar_parameter_value(mi, k, v)
    mel.set_material_instance_vector_parameter_value(mi, "Tint", unreal.LinearColor(tint[0], tint[1], tint[2], 1))
    ov = mi.get_editor_property("base_property_overrides")
    ov.set_editor_property("override_two_sided", True); ov.set_editor_property("two_sided", two_sided)
    mi.set_editor_property("base_property_overrides", ov)
    mel.update_material_instance(mi); eal.save_asset(p); return mi


shared = {str(m.get_editor_property("material_slot_name")): m.get_editor_property("material_interface") for m in base.get_editor_property("materials")}
facetex = mel.get_material_instance_texture_parameter_value(shared["Kachi_FaceSkin"], "BaseTex")
socks = [base.get_socket_by_index(i) for i in range(base.num_sockets())]
sms = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
only = [a for a in sys.argv[1:] if a in CLASSES]
for cid in only or CLASSES:
    d = info[cid]
    tx = texture(d["base"], f"T_KachiClass_{cid}_D", False)
    nr = texture(d["normal"], f"T_KachiClass_{cid}_N", True) if "normal" in d else None
    mats = {"ClassBody": instance(f"MI_KachiClass_{cid}", tx, nr, (1, 1, 1), 0.55, 0.28, 0.10, True)}
    if d.get("face"): mats["Kachi_FaceSkin"] = instance(f"MI_KachiClass_{cid}_Face", facetex, None, d["face"]["tint"], 0.55, 0.28, 0.10, False)
    ui = unreal.FbxImportUI()
    for k, v in dict(import_mesh=True, import_as_skeletal=True, mesh_type_to_import=unreal.FBXImportType.FBXIT_SKELETAL_MESH, import_materials=False,
                     import_textures=False, import_animations=False, create_physics_asset=False, skeleton=skel).items(): ui.set_editor_property(k, v)
    sd = ui.get_editor_property("skeletal_mesh_import_data")
    for k, v in dict(import_morph_targets=True, normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS, convert_scene=True,
                     force_front_x_axis=False, update_skeleton_reference_pose=False, use_t0_as_ref_pose=False).items(): sd.set_editor_property(k, v)
    m = task(f"{OUT}/SKM_Kachi_{cid}.fbx", f"SKM_Kachi_{cid}", ui)
    new, miss = [], []
    for sm in m.get_editor_property("materials"):
        s = str(sm.get_editor_property("material_slot_name")); mi = mats.get(s) or shared.get(s)
        if mi: sm.set_editor_property("material_interface", mi)
        else: miss.append(s)
        new.append(sm)
    m.set_editor_property("materials", new)
    for s in socks:
        nm = s.get_editor_property("socket_name")
        if m.find_socket(nm): continue
        names = lambda: {str(m.get_socket_by_index(i).socket_name) for i in range(m.num_sockets())}
        c = unreal.new_object(unreal.SkeletalMeshSocket, outer=m); bone = s.get_editor_property("bone_name")
        c.set_socket_parent(m, bone); old = names(); m.add_socket(c, False)
        for a in names() - old: sms.rename_socket(m, a, nm)
        c = m.find_socket(nm); c.set_socket_parent(m, bone); c.set_socket_local_transform(s.get_socket_local_transform())
    m.set_editor_property("physics_asset", unreal.load_asset(K + "/PHYS_Kachi"))   # its ponytail bodies are skipped (no such bones here)
    sms.remove_lods(m, [1, 2])   # a re-import keeps the old LODs' material map: Brutus' body then drew with the eyeline material from LOD 1 on
    try: sms.regenerate_lod(m, 3)
    except Exception as e: print("KW lod", e)
    eal.save_asset(m.get_path_name(), False)
    b = m.get_bounds()
    print("KW", cid, m.get_editor_property("skeleton").get_name(), "missing slots", miss, "morphs", len(m.get_editor_property("morph_targets")), "sockets", m.num_sockets(),
          "lods", sms.get_lod_count(m), "phys", bool(m.get_editor_property("physics_asset")), "h %.1f minz %.2f" % (b.box_extent.z * 2, b.origin.z - b.box_extent.z))
