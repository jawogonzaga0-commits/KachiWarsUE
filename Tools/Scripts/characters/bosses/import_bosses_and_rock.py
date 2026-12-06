"""Import Boss Jensen & Boss Lisa (Auto-Rig Pro FBXs + textures + materials + 5 animations +
1D locomotion BlendSpace + AnimMontages + AnimBlueprints) AND the PC Worth Rock Battle Music WAV
('Medyo Number 1 na PC Store') into Unreal Engine 5.8.

Usage: kw_run.ps1 py Tools/Scripts/characters/bosses/import_bosses_and_rock.py
"""
import os
import unreal

AT = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
AL = unreal.AnimationLibrary
MEL = unreal.MaterialEditingLibrary
BEL = unreal.BlueprintEditorLibrary

ROOT_SRC = r"C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\SourceArt"
ROCK_WAV = os.path.join(ROOT_SRC, "Audio", "Music", "SW_BGM_PCWorthRock.wav")
BOSS_SRC = os.path.join(ROOT_SRC, "Characters", "Bosses")
BOSS_UE_ROOT = "/Game/KachiWars/Characters/Bosses"
ABP_TEMPLATE = "/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"

BOSS_CONFIGS = [
    {
        "name": "BossJensen",
        "rim": (0.13, 0.88, 0.36, 1.0),   # Signature RTX Emerald Green rim glow
        "roughness": 0.40,                # Leather jacket sheen
        "rim_strength": 0.48,
    },
    {
        "name": "BossLisa",
        "rim": (0.96, 0.20, 0.24, 1.0),   # Signature Ryzen Crimson Red rim glow
        "roughness": 0.52,                # Executive blazer fabric
        "rim_strength": 0.48,
    },
]


def log(*args):
    unreal.log("KW_BOSS_IMPORT: " + " ".join(str(a) for a in args))


def safe_delete(asset_path):
    if EAL.does_asset_exist(asset_path):
        EAL.delete_asset(asset_path)


def save_asset(asset_path):
    EAL.save_asset(asset_path, only_if_is_dirty=False)


def import_rock_music():
    dest_dir = "/Game/KachiWars/Audio/Music"
    dest_name = "SW_BGM_PCWorthRock"
    dest_path = f"{dest_dir}/{dest_name}"
    assert os.path.isfile(ROCK_WAV), f"Missing rock WAV: {ROCK_WAV}"

    task = unreal.AssetImportTask()
    task.set_editor_property("filename", ROCK_WAV)
    task.set_editor_property("destination_path", dest_dir)
    task.set_editor_property("destination_name", dest_name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    AT.import_asset_tasks([task])

    sw = unreal.load_asset(dest_path)
    assert sw, f"Failed to import {dest_path}"
    sw.set_editor_property("looping", True)
    save_asset(dest_path)
    log(f"Imported PC Worth Rock BGM: {dest_path} (dur={sw.get_editor_property('duration'):.2f}s, looping=True)")
    return True


def build_master_boss_material():
    mat_path = f"{BOSS_UE_ROOT}/M_Boss_Base"
    safe_delete(mat_path)
    fac = unreal.MaterialFactoryNew()
    mat = AT.create_asset("M_Boss_Base", BOSS_UE_ROOT, unreal.Material, fac)
    assert mat, "Failed to create M_Boss_Base"

    # BaseTex -> BaseColor
    tex_node = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -560, -140)
    tex_node.set_editor_property("parameter_name", "BaseTex")
    MEL.connect_material_property(tex_node, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)

    # Roughness & Metallic
    rough_p = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -320, 40)
    rough_p.set_editor_property("parameter_name", "Roughness")
    rough_p.set_editor_property("default_value", 0.46)
    MEL.connect_material_property(rough_p, "", unreal.MaterialProperty.MP_ROUGHNESS)

    metal_p = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -320, 120)
    metal_p.set_editor_property("parameter_name", "Metallic")
    metal_p.set_editor_property("default_value", 0.06)
    MEL.connect_material_property(metal_p, "", unreal.MaterialProperty.MP_METALLIC)

    # Self-light fill (keeps dark leather jacket clearly readable under top-down MOBA camera!)
    self_p = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -380, -320)
    self_p.set_editor_property("parameter_name", "SelfLight")
    self_p.set_editor_property("default_value", 0.14)
    mul_self = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -180, -240)
    MEL.connect_material_expressions(tex_node, "RGB", mul_self, "A")
    MEL.connect_material_expressions(self_p, "", mul_self, "B")

    # Boss Signature Fresnel Rim Glow (pulsed by GlowBoost during attacks/laser!)
    fres = MEL.create_material_expression(mat, unreal.MaterialExpressionFresnel, -560, 240)
    fres.set_editor_property("exponent", 3.0)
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
    MEL.connect_material_expressions(rim_col, "RGB", mul_rim1, "B")

    mul_rim2 = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -180, 340)
    MEL.connect_material_expressions(mul_rim1, "", mul_rim2, "A")
    MEL.connect_material_expressions(add_str, "", mul_rim2, "B")

    add_em = MEL.create_material_expression(mat, unreal.MaterialExpressionAdd, -40, 120)
    MEL.connect_material_expressions(mul_self, "", add_em, "A")
    MEL.connect_material_expressions(mul_rim2, "", add_em, "B")
    MEL.connect_material_property(add_em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    MEL.recompile_material(mat)
    save_asset(mat_path)
    log("Built master boss material:", mat_path)
    return mat


def pin_by_name(node, name):
    for p in node.list_all_pins():
        if str(p.get_pin_name()) == name:
            return p
    return None


def import_boss(cfg, master_mat):
    name = cfg["name"]
    src_dir = os.path.join(BOSS_SRC, name)
    folder = f"{BOSS_UE_ROOT}/{name}"
    anim_folder = f"{folder}/Anims"

    # Clean previous assets in this boss folder if re-running
    if EAL.does_directory_exist(folder):
        for p in list(EAL.list_assets(folder, recursive=True)):
            EAL.delete_asset(p.split(".")[0])

    # 1. Import Base Texture PNG
    tex_src = os.path.join(src_dir, f"T_{name}_Base.png")
    assert os.path.isfile(tex_src), f"Missing boss texture: {tex_src}"
    t_task = unreal.AssetImportTask()
    t_task.set_editor_property("filename", tex_src)
    t_task.set_editor_property("destination_path", folder)
    t_task.set_editor_property("destination_name", f"T_{name}_Base")
    t_task.set_editor_property("automated", True)
    t_task.set_editor_property("replace_existing", True)
    t_task.set_editor_property("save", False)
    AT.import_asset_tasks([t_task])
    tex = unreal.load_asset(f"{folder}/T_{name}_Base")
    assert tex, f"Texture import failed for {name}"
    tex.set_editor_property("srgb", True)
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_CHARACTER)
    save_asset(f"{folder}/T_{name}_Base")

    # 2. Import SkeletalMesh FBX (Auto-Rig Pro deform skeleton + fx_mouth socket!)
    skm_src = os.path.join(src_dir, f"SKM_{name}.fbx")
    assert os.path.isfile(skm_src), f"Missing SKM FBX: {skm_src}"
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", True)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("import_animations", False)
    ui.set_editor_property("create_physics_asset", True)
    smd = ui.get_editor_property("skeletal_mesh_import_data")
    smd.set_editor_property("import_morph_targets", False)
    smd.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    smd.set_editor_property("convert_scene", True)
    smd.set_editor_property("use_t0_as_ref_pose", False)

    m_task = unreal.AssetImportTask()
    m_task.set_editor_property("filename", skm_src)
    m_task.set_editor_property("destination_path", folder)
    m_task.set_editor_property("destination_name", f"SKM_{name}")
    m_task.set_editor_property("automated", True)
    m_task.set_editor_property("replace_existing", True)
    m_task.set_editor_property("save", False)
    m_task.set_editor_property("options", ui)
    AT.import_asset_tasks([m_task])

    mesh = unreal.load_asset(f"{folder}/SKM_{name}")
    assert mesh, f"SkeletalMesh import failed for {name}"
    skel = mesh.get_editor_property("skeleton")
    assert skel, f"Skeleton missing for {name}"
    bounds = mesh.get_bounds()
    log(f"{name} SKM imported: bounds origin={bounds.origin} extent={bounds.box_extent}")

    # 3. Create Material Instance MI_<BossName> & assign to SkeletalMesh
    mi_path = f"{folder}/MI_{name}"
    mi_fac = unreal.MaterialInstanceConstantFactoryNew()
    mi = AT.create_asset(f"MI_{name}", folder, unreal.MaterialInstanceConstant, mi_fac)
    mi.set_editor_property("parent", master_mat)
    MEL.set_material_instance_texture_parameter_value(mi, "BaseTex", tex)
    r, g, b, a = cfg["rim"]
    MEL.set_material_instance_vector_parameter_value(mi, "RimColor", unreal.LinearColor(r, g, b, a))
    MEL.set_material_instance_scalar_parameter_value(mi, "RimStrength", float(cfg["rim_strength"]))
    MEL.set_material_instance_scalar_parameter_value(mi, "Roughness", float(cfg["roughness"]))
    MEL.update_material_instance(mi)
    save_asset(mi_path)

    mats = mesh.get_editor_property("materials")
    for idx in range(len(mats)):
        mats[idx].set_editor_property("material_interface", mi)
    mesh.set_editor_property("materials", mats)
    save_asset(f"{folder}/SKM_{name}")
    save_asset(skel.get_path_name().split(".")[0])

    # 4. Import all 5 ARP-baked animations
    seqs = {}
    for clip in ("Idle", "Walk", "Attack", "Laser", "Death"):
        anim_src = os.path.join(src_dir, f"A_{name}_{clip}.fbx")
        assert os.path.isfile(anim_src), f"Missing Anim FBX: {anim_src}"
        aui = unreal.FbxImportUI()
        aui.set_editor_property("import_mesh", False)
        aui.set_editor_property("import_as_skeletal", False)
        aui.set_editor_property("import_animations", True)
        aui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION)
        aui.set_editor_property("skeleton", skel)
        aid = aui.get_editor_property("anim_sequence_import_data")
        aid.set_editor_property("convert_scene", True)
        aid.set_editor_property("animation_length", unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
        aid.set_editor_property("import_bone_tracks", True)
        aid.set_editor_property("remove_redundant_keys", False)

        a_task = unreal.AssetImportTask()
        a_task.set_editor_property("filename", anim_src)
        a_task.set_editor_property("destination_path", anim_folder)
        a_task.set_editor_property("destination_name", f"A_{name}_{clip}")
        a_task.set_editor_property("automated", True)
        a_task.set_editor_property("replace_existing", True)
        a_task.set_editor_property("save", False)
        a_task.set_editor_property("options", aui)
        AT.import_asset_tasks([a_task])

        seq = unreal.load_asset(f"{anim_folder}/A_{name}_{clip}")
        assert seq, f"AnimSequence import failed: {anim_folder}/A_{name}_{clip}"
        save_asset(f"{anim_folder}/A_{name}_{clip}")
        seqs[clip] = seq
        log(f"{name} Anim {clip}: len={seq.get_play_length():.2f}s")

    # 5. Build 1D Locomotion BlendSpace (0 -> Idle, 260 -> Walk)
    bs_path = f"{anim_folder}/BS_{name}_Locomotion"
    bs_fac = unreal.BlendSpaceFactory1D()
    bs_fac.set_editor_property("target_skeleton", skel)
    bs = AT.create_asset(f"BS_{name}_Locomotion", anim_folder, unreal.BlendSpace1D, bs_fac)
    params = bs.get_editor_property("blend_parameters")
    p0 = params[0]
    p0.set_editor_property("display_name", "Speed")
    p0.set_editor_property("min", 0.0)
    p0.set_editor_property("max", 420.0)
    p0.set_editor_property("grid_num", 6)
    params[0] = p0
    bs.set_editor_property("blend_parameters", params)

    samples = []
    for clip, spd in (("Idle", 0.0), ("Walk", 260.0)):
        s = unreal.BlendSample()
        s.set_editor_property("animation", seqs[clip])
        s.set_editor_property("sample_value", unreal.Vector(spd, 0.0, 0.0))
        s.set_editor_property("rate_scale", 1.0)
        samples.append(s)
    bs.set_editor_property("sample_data", samples)
    if hasattr(unreal, "KWKachiAnimLibrary") and hasattr(unreal.KWKachiAnimLibrary, "resample_blend_space"):
        unreal.KWKachiAnimLibrary.resample_blend_space(bs)
    save_asset(bs_path)
    log(f"{name} BlendSpace saved: {bs_path}")

    # 6. Build AnimMontages (Attack with Hit notify, Laser, Death)
    def make_montage(clip, blend_out=0.20, auto_blend_out=True, hit_time=None):
        m_path = f"{folder}/AM_{name}_{clip}"
        fac = unreal.AnimMontageFactory()
        fac.set_editor_property("target_skeleton", skel)
        fac.set_editor_property("source_animation", seqs[clip])
        mon = AT.create_asset(f"AM_{name}_{clip}", folder, unreal.AnimMontage, fac)
        if hit_time is not None:
            try:
                AL.add_animation_notify_track(mon, "Gameplay")
            except Exception:
                pass
            n = AL.add_animation_notify_event(mon, "Gameplay", hit_time, unreal.AnimNotify_PlayMontageNotify)
            n.set_editor_property("notify_name", "Hit")
        bi = mon.get_editor_property("blend_in")
        bi.set_editor_property("blend_time", 0.10)
        mon.set_editor_property("blend_in", bi)
        bo = mon.get_editor_property("blend_out")
        bo.set_editor_property("blend_time", blend_out)
        mon.set_editor_property("blend_out", bo)
        mon.set_editor_property("enable_auto_blend_out", auto_blend_out)
        save_asset(m_path)
        log(f"{name} Montage saved: {m_path} (len={mon.get_play_length():.2f}s)")

    make_montage("Attack", blend_out=0.20, auto_blend_out=True, hit_time=0.45)
    make_montage("Laser", blend_out=0.18, auto_blend_out=True)
    make_montage("Death", blend_out=0.0, auto_blend_out=False)

    # 7. Duplicate & rewire ABP_Unarmed -> ABP_<BossName>
    abp_path = f"{folder}/ABP_{name}"
    abp = EAL.duplicate_asset(ABP_TEMPLATE, abp_path)
    assert abp, f"Failed to duplicate ABP template to {abp_path}"
    abp.set_editor_property("target_skeleton", skel)
    try:
        abp.set_editor_property("preview_skeletal_mesh", mesh)
    except Exception:
        pass

    for g in BEL.list_graphs(abp):
        ed = unreal.BlueprintGraphEditor.get_graph_editor(g)
        for n in list(ed.list_all_nodes()):
            cls = n.get_class().get_name()
            if cls == "AnimGraphNode_SequencePlayer":
                st = n.get_editor_property("node")
                st.set_editor_property("sequence", seqs["Idle"])
                n.set_editor_property("node", st)
            elif cls == "AnimGraphNode_BlendSpacePlayer":
                st = n.get_editor_property("node")
                st.set_editor_property("blend_space", bs)
                n.set_editor_property("node", st)
                x, y = pin_by_name(n, "X"), pin_by_name(n, "Y")
                src = None
                for c in (y.list_connected_pins() if y else []):
                    src = c
                for p in (x, y):
                    if p:
                        for c in list(p.list_connected_pins()):
                            c.break_single_pin_link(p)
                if src and x:
                    src.try_create_connection(x)
            elif cls == "AnimGraphNode_ControlRig":
                src_p = pin_by_name(n, "Source")
                out_p = pin_by_name(n, "Pose")
                upstream = list(src_p.list_connected_pins()) if src_p else []
                downstream = list(out_p.list_connected_pins()) if out_p else []
                ed.remove_nodes([n])
                for u in upstream:
                    for d in downstream:
                        u.try_create_connection(d)

    # Remove CurrentAcceleration gate so AI-driven boss locomotion blends smoothly!
    for g in BEL.list_graphs(abp):
        if g.get_name() != "EventGraph":
            continue
        ed = unreal.BlueprintGraphEditor.get_graph_editor(g)
        nodes = list(ed.list_all_nodes())
        title = lambda node: str(node.get_node_title()).replace("\n", " ")
        setm = next((n for n in nodes if n.get_class().get_name() == "K2Node_VariableSet" and title(n) == "Set ShouldMove"), None)
        gt = next((n for n in nodes if title(n) == "float > float"), None)
        if setm and gt:
            dst = pin_by_name(setm, "ShouldMove")
            src = pin_by_name(gt, "ReturnValue")
            for c in list(dst.list_connected_pins()):
                c.break_single_pin_link(dst)
            src.try_create_connection(dst)
            dead = [n for n in nodes if title(n) in ("AND Boolean", "Not Equal (Vector)", "GetCurrentAcceleration")]
            for n in nodes:
                if title(n) == "Get MovementComponent":
                    outs = [c for p in n.list_all_pins() for c in p.list_connected_pins()]
                    if outs and all(str(c.get_owning_node().get_node_title()) == "GetCurrentAcceleration" for c in outs):
                        dead.append(n)
            ed.remove_nodes(dead)

    for g in BEL.list_graphs(abp):
        if g.get_name() != "AnimGraph":
            continue
        ed = unreal.BlueprintGraphEditor.get_graph_editor(g)
        for n in list(ed.list_all_nodes()):
            if n.get_class().get_name().startswith("K2Node") and not any(p.list_connected_pins() for p in n.list_all_pins()):
                ed.remove_nodes([n])

    BEL.compile_blueprint(abp)
    save_asset(abp_path)
    errs = 0
    for g in BEL.list_graphs(abp):
        ed = unreal.BlueprintGraphEditor.get_graph_editor(g)
        errs += len(list(ed.list_nodes_with_errors()))
    log(f"{name} ABP compiled & saved: {abp_path} (errors={errs})")
    assert errs == 0, f"ABP_{name} compiled with {errs} errors!"
    return True


def main():
    rock_ok = 1 if import_rock_music() else 0
    master_mat = build_master_boss_material()
    boss_ok = 0
    for cfg in BOSS_CONFIGS:
        if import_boss(cfg, master_mat):
            boss_ok += 1
    log(f"IMPORT_BOSSES_AND_ROCK_DONE ok={boss_ok} rock={rock_ok} failed={len(BOSS_CONFIGS) - boss_ok}")


main()
