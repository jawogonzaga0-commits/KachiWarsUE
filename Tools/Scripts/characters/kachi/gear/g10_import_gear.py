# Kachi class gear - Unreal import (headless, through kw_run.ps1 py). Re-runnable.
# Input: Kachi Wars\UnrealRig\Kachi\Gear\gear_manifest.json + fbx\ + palette\ (from blender\kg_build.py)
# Output (/Game/KachiWars/Characters/Kachi/Gear):
#   Materials/M_KachiGear (opaque PBR, palette-driven), Materials/M_KachiGearEnergy (additive energy),
#   Textures/T_KachiGearPalette_<class>, <class>/MI_KachiGear_<class>, <class>/MI_KachiGearEnergy_<class>,
#   <class>/SKM_KachiGear_<class> (merged armour on SK_Kachi, LODs), <class>/SM_KachiGear_<class>_<piece> (weapons/ornaments/cloth),
#   DT_KachiClassGear (row struct FKWClassGearRow) and sockets weapon_r/weapon_l/shield_l/drone/back/hip_l on SKM_Kachi.
# Args: [materials] [meshes] [table] [sockets] (default all), and/or class ids to limit the mesh import.
import unreal, json, os, sys

MANIFEST = r"C:\Users\My PC\Documents\Kachi Wars\UnrealRig\Kachi\Gear\gear_manifest.json"
K = "/Game/KachiWars/Characters/Kachi"
G = K + "/Gear"
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
args = [a for a in sys.argv[1:]]
steps = [a for a in args if a in ("materials", "meshes", "table", "sockets")] or ["sockets", "materials", "meshes", "table"]
man = json.load(open(MANIFEST))
only = [a for a in args if a in man["classes"]] or list(man["classes"].keys())


def log(*a):
    print("KW", *a)


def ensure_dir(p):
    if not eal.does_directory_exist(p):
        eal.make_directory(p)


# ------------------------------------------------------------------------------------------------ sockets on SKM_Kachi
def do_sockets():
    skm = unreal.load_asset(K + "/SKM_Kachi")
    smod = unreal.SkeletonModifier()
    smod.set_skeletal_mesh(skm)
    smes = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    for name, (bone, pos) in man["sockets"].items():
        g = smod.get_bone_transform(bone, True)
        local = g.inverse_transform_location(unreal.Vector(*pos))
        s = skm.find_socket(name)
        if not s:
            s = unreal.new_object(unreal.SkeletalMeshSocket, outer=skm)
            s.set_socket_parent(skm, bone)
            before = {str(skm.get_socket_by_index(i).socket_name) for i in range(skm.num_sockets())}
            skm.add_socket(s, False)
            after = {str(skm.get_socket_by_index(i).socket_name) for i in range(skm.num_sockets())}
            added = list(after - before)
            if added:
                smes.rename_socket(skm, added[0], name)
            s = skm.find_socket(name)
        if s:
            s.set_socket_parent(skm, bone)
            t = unreal.Transform()
            t.translation = local
            s.set_socket_local_transform(t)
            log("socket", name, "->", bone, [round(local.x, 2), round(local.y, 2), round(local.z, 2)])
        else:
            log("WARNING socket not created", name)
    del smod
    eal.save_asset(K + "/SKM_Kachi")


# ------------------------------------------------------------------------------------------------ materials
def tex_sample(m, E, C, tex, u, row, x, y):
    vconst = E(unreal.MaterialExpressionConstant, x - 260, y + 40)
    vconst.set_editor_property("r", (row + 0.5) / 4.0)
    uv = E(unreal.MaterialExpressionAppendVector, x - 130, y)
    C(u, "", uv, "A")
    C(vconst, "", uv, "B")
    s = E(unreal.MaterialExpressionTextureSampleParameter2D, x, y)
    s.set_editor_property("parameter_name", "Palette")
    s.set_editor_property("texture", tex)
    s.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    C(uv, "", s, "UVs")
    return s


def srgb_to_lin(E, C, node, out, x, y):
    p = E(unreal.MaterialExpressionPower, x, y)
    c = E(unreal.MaterialExpressionConstant, x - 120, y + 60)
    c.set_editor_property("r", 2.2)
    C(node, out, p, "Base")
    C(c, "", p, "Exponent")
    return p


def build_master(name, energy):
    path = G + "/Materials/" + name
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    m = at.create_asset(name, G + "/Materials", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("used_with_skeletal_mesh", True)
    m.set_editor_property("used_with_static_lighting", False)
    if energy:
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
        m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
        m.set_editor_property("two_sided", True)
    E = lambda cls, x, y: mel.create_material_expression(m, cls, x, y)
    C = mel.connect_material_expressions
    tex = unreal.load_asset(G + "/Textures/T_KachiGearPalette_kachi")
    tc = E(unreal.MaterialExpressionTextureCoordinate, -1700, 0)
    tc.set_editor_property("coordinate_index", 1)
    u = E(unreal.MaterialExpressionComponentMask, -1550, 0)
    u.set_editor_property("r", True); u.set_editor_property("g", False); u.set_editor_property("b", False); u.set_editor_property("a", False)
    C(tc, "", u, "")
    s0 = tex_sample(m, E, C, tex, u, 0, -1200, -300)   # base colour (sRGB bytes)
    s1 = tex_sample(m, E, C, tex, u, 1, -1200, 100)    # metal, rough, emissive/32, team mix
    s2 = tex_sample(m, E, C, tex, u, 2, -1200, 500)    # emissive colour (sRGB bytes)
    team = E(unreal.MaterialExpressionVectorParameter, -900, 300)
    team.set_editor_property("parameter_name", "TeamColor")
    team.set_editor_property("default_value", unreal.LinearColor(0.62, 0.008, 0.01, 1))
    team.set_editor_property("use_custom_primitive_data", True)
    team.set_editor_property("primitive_data_index", 0)
    base = srgb_to_lin(E, C, s0, "RGB", -900, -300)
    col = E(unreal.MaterialExpressionLinearInterpolate, -600, -250)
    C(base, "", col, "A"); C(team, "RGB", col, "B"); C(s1, "A", col, "Alpha")
    ecol = srgb_to_lin(E, C, s2, "RGB", -900, 520)
    ecol2 = E(unreal.MaterialExpressionLinearInterpolate, -600, 520)
    C(ecol, "", ecol2, "A"); C(team, "RGB", ecol2, "B"); C(s1, "A", ecol2, "Alpha")
    k32 = E(unreal.MaterialExpressionConstant, -900, 200); k32.set_editor_property("r", 32.0)
    estr = E(unreal.MaterialExpressionMultiply, -750, 160); C(s1, "B", estr, "A"); C(k32, "", estr, "B")
    escale = E(unreal.MaterialExpressionScalarParameter, -750, 260)
    escale.set_editor_property("parameter_name", "EnergyScale" if energy else "EmissiveScale")
    escale.set_editor_property("default_value", 0.8 if energy else 1.0)
    # gentle per-entry pulse: 1 + 0.12 * sin(3.3 t + 40 u)
    tm = E(unreal.MaterialExpressionTime, -1100, 800)
    k33 = E(unreal.MaterialExpressionConstant, -1100, 880); k33.set_editor_property("r", 3.3)
    tm2 = E(unreal.MaterialExpressionMultiply, -950, 800); C(tm, "", tm2, "A"); C(k33, "", tm2, "B")
    k40 = E(unreal.MaterialExpressionConstant, -1100, 960); k40.set_editor_property("r", 40.0)
    u40 = E(unreal.MaterialExpressionMultiply, -950, 900); C(u, "", u40, "A"); C(k40, "", u40, "B")
    ph = E(unreal.MaterialExpressionAdd, -800, 850); C(tm2, "", ph, "A"); C(u40, "", ph, "B")
    sn = E(unreal.MaterialExpressionSine, -680, 850); C(ph, "", sn, "")
    sn.set_editor_property("period", 6.2831853)
    k12 = E(unreal.MaterialExpressionConstant, -680, 930); k12.set_editor_property("r", 0.12)
    am = E(unreal.MaterialExpressionMultiply, -560, 870); C(sn, "", am, "A"); C(k12, "", am, "B")
    one = E(unreal.MaterialExpressionConstant, -560, 950); one.set_editor_property("r", 1.0)
    pulse = E(unreal.MaterialExpressionAdd, -440, 880); C(am, "", pulse, "A"); C(one, "", pulse, "B")
    e1 = E(unreal.MaterialExpressionMultiply, -400, 400); C(ecol2, "", e1, "A"); C(estr, "", e1, "B")
    e2 = E(unreal.MaterialExpressionMultiply, -280, 420); C(e1, "", e2, "A"); C(escale, "", e2, "B")
    e3 = E(unreal.MaterialExpressionMultiply, -160, 440); C(e2, "", e3, "A"); C(pulse, "", e3, "B")
    if energy:
        fr = E(unreal.MaterialExpressionFresnel, -400, 600); fr.set_editor_property("exponent", 2.2)
        fk = E(unreal.MaterialExpressionConstant, -400, 680); fk.set_editor_property("r", 0.9)
        f1 = E(unreal.MaterialExpressionMultiply, -280, 620); C(fr, "", f1, "A"); C(fk, "", f1, "B")
        f0 = E(unreal.MaterialExpressionConstant, -280, 700); f0.set_editor_property("r", 0.3)
        f2 = E(unreal.MaterialExpressionAdd, -160, 640); C(f1, "", f2, "A"); C(f0, "", f2, "B")
        e4 = E(unreal.MaterialExpressionMultiply, -40, 500); C(e3, "", e4, "A"); C(f2, "", e4, "B")
        mel.connect_material_property(e4, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    else:
        mel.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
        mel.connect_material_property(s1, "R", unreal.MaterialProperty.MP_METALLIC)
        mel.connect_material_property(s1, "G", unreal.MaterialProperty.MP_ROUGHNESS)
        mel.connect_material_property(e3, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    eal.save_asset(path)
    log("material", path)
    return m


def import_palette(cid, png):
    t = unreal.AssetImportTask()
    t.filename = png
    t.destination_path = G + "/Textures"
    t.destination_name = "T_KachiGearPalette_" + cid
    t.automated = True
    t.replace_existing = True
    t.save = False
    at.import_asset_tasks([t])
    tx = unreal.load_asset(G + "/Textures/T_KachiGearPalette_" + cid)
    tx.set_editor_property("srgb", False)
    tx.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    tx.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
    tx.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tx.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_PIXELS2D)
    tx.set_editor_property("never_stream", True)
    eal.save_asset(tx.get_path_name())
    return tx


def do_materials():
    ensure_dir(G + "/Materials"); ensure_dir(G + "/Textures")
    mo_path = G + "/Materials/M_KachiGear"
    me_path = G + "/Materials/M_KachiGearEnergy"
    is_subset = len(only) < len(man["classes"])
    texs = {cid: import_palette(cid, man["classes"][cid]["palette"]) for cid in only}
    if is_subset and eal.does_asset_exist(mo_path) and eal.does_asset_exist(me_path):
        mo = unreal.load_asset(mo_path)
        me = unreal.load_asset(me_path)
    else:
        mo = build_master("M_KachiGear", False)
        me = build_master("M_KachiGearEnergy", True)
    for cid in only:
        ensure_dir(G + "/" + cid)
        for nm, parent in (("MI_KachiGear_" + cid, mo), ("MI_KachiGearEnergy_" + cid, me)):
            path = G + "/" + cid + "/" + nm
            mi = unreal.load_asset(path) if eal.does_asset_exist(path) else \
                at.create_asset(nm, G + "/" + cid, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
            mel.set_material_instance_parent(mi, parent)
            mel.set_material_instance_texture_parameter_value(mi, "Palette", texs[cid])
            mel.update_material_instance(mi)
            eal.save_asset(path)
    log("material instances done", only)


# ------------------------------------------------------------------------------------------------ meshes
def fbx_task(fbx, dest, name, skeletal):
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("import_animations", False)
    if skeletal:
        ui.set_editor_property("import_as_skeletal", True)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
        ui.set_editor_property("create_physics_asset", False)
        ui.set_editor_property("skeleton", unreal.load_asset(K + "/SK_Kachi"))
        sd = ui.get_editor_property("skeletal_mesh_import_data")
        sd.set_editor_property("import_morph_targets", False)
        sd.set_editor_property("update_skeleton_reference_pose", False)
        sd.set_editor_property("use_t0_as_ref_pose", False)
    else:
        ui.set_editor_property("import_as_skeletal", False)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
        sd = ui.get_editor_property("static_mesh_import_data")
        sd.set_editor_property("combine_meshes", True)
        sd.set_editor_property("auto_generate_collision", False)
        sd.set_editor_property("generate_lightmap_u_vs", False)
        sd.set_editor_property("transform_vertex_to_absolute", True)
    sd.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    sd.set_editor_property("convert_scene", True)
    sd.set_editor_property("force_front_x_axis", False)
    sd.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.IGNORE)
    t = unreal.AssetImportTask()
    t.filename = fbx
    t.destination_path = dest
    t.destination_name = name
    t.automated = True
    t.replace_existing = True
    t.save = False
    t.options = ui
    return t


def assign_mats(asset, cid, skeletal):
    gear = unreal.load_asset("%s/%s/MI_KachiGear_%s" % (G, cid, cid))
    energy = unreal.load_asset("%s/%s/MI_KachiGearEnergy_%s" % (G, cid, cid))
    if skeletal:
        mats = list(asset.get_editor_property("materials"))
        for sm in mats:
            slot = str(sm.get_editor_property("material_slot_name"))
            sm.set_editor_property("material_interface", energy if slot.startswith("Energy") else gear)
        asset.set_editor_property("materials", mats)
    else:
        mats = list(asset.get_editor_property("static_materials"))
        for sm in mats:
            slot = str(sm.get_editor_property("material_slot_name"))
            sm.set_editor_property("material_interface", energy if slot.startswith("Energy") else gear)
        asset.set_editor_property("static_materials", mats)


def do_meshes():
    sme = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    skes = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    for cid in only:
        e = man["classes"][cid]
        dest = G + "/" + cid
        ensure_dir(dest)
        name = "SKM_KachiGear_" + cid
        tasks = [fbx_task(e["armor_fbx"], dest, name, True)]
        statics = [(p["asset"], p["fbx"]) for p in e["pieces"]] + [(s["asset"], s["fbx"]) for c in e["chains"] for s in c["segments"]]
        tasks += [fbx_task(f, dest, a, False) for a, f in statics]
        at.import_asset_tasks(tasks)
        skm = unreal.load_asset(dest + "/" + name)
        if not skm:
            log("ERROR armour import failed", cid)
            continue
        assign_mats(skm, cid, True)
        try:
            ok = skes.regenerate_lod(skm, 3, False, False)
            log("armour LODs", cid, ok, skm.get_editor_property("lod_info").__len__() if hasattr(skm, "get_editor_property") else "")
        except Exception as ex:
            log("armour LOD n/a", ex)
        eal.save_asset(dest + "/" + name)
        opts = unreal.EditorScriptingMeshReductionOptions()
        opts.set_editor_property("reduction_settings", [
            unreal.EditorScriptingMeshReductionSettings(1.0, 1.0),
            unreal.EditorScriptingMeshReductionSettings(0.45, 0.25),
            unreal.EditorScriptingMeshReductionSettings(0.2, 0.1)])
        for a, f in statics:
            sm = unreal.load_asset(dest + "/" + a)
            if not sm:
                log("ERROR static import failed", a)
                continue
            assign_mats(sm, cid, False)
            try:
                sme.set_lods(sm, opts)
            except Exception as ex:
                log("static LOD n/a", a, ex)
            eal.save_asset(dest + "/" + a)
        b = skm.get_bounds()
        log("class", cid, "armour", name, "bounds", b.origin, b.box_extent, "statics", len(statics))


# ------------------------------------------------------------------------------------------------ data table
def vec(v):
    return "(X=%.4f,Y=%.4f,Z=%.4f)" % (v[0], v[1], v[2])


def col(h):
    c = unreal.LinearColor.from_srgb_color(unreal.Color(int(h[5:7], 16), int(h[3:5], 16), int(h[1:3], 16), 255)) if False else None
    h = h.lstrip("#")
    r, g, b = [int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4)]
    lin = lambda x: x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4
    return "(R=%.4f,G=%.4f,B=%.4f,A=1.0)" % (lin(r), lin(g), lin(b))


RIM_SLOTS = {"Kachi_Shirt": 0.32, "Kachi_Shorts": 0.3, "Kachi_Cloth01": 0.3, "Kachi_Cloth03": 0.3, "Kachi_Cloth04": 0.3,
             "Kachi_Hair": 0.28, "Kachi_HairBack": 0.24, "Kachi_BodySkin": 0.2, "Kachi_Shoes": 0.25}


def weapon_overrides():
    """User-supplied weapons (gear/weapons/weapon_defs.py) that replace some of the generated ones."""
    here = os.path.join(os.path.dirname(MANIFEST), "weapons", "weapons.json")
    if not os.path.exists(here):
        return
    for d in (os.path.dirname(os.path.abspath(sys.argv[0])) if sys.argv and sys.argv[0] else "", unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + "Tools/Scripts/characters/kachi/gear"):
        if os.path.isdir(os.path.join(d, "weapons")):
            sys.path.insert(0, os.path.join(d, "weapons"))
    from weapon_defs import HEROES, KEEP_TIP, WEAPONS
    built = json.load(open(here))
    for cid, (name, gone, new) in HEROES.items():
        e = man["classes"][cid]
        e["weapon_name"] = name
        old = {p["name"]: p for p in e["pieces"]}
        e["pieces"] = [p for p in e["pieces"] if p["name"] not in gone]
        for w in new:
            motion = {k: v for k, v in old.get(WEAPONS[w].get("like"), {}).items() if k.split("_")[0] in ("spin", "bob", "swing")}
            for m in built[w]["meshes"]:
                e["pieces"].append({**motion, "name": m["asset"][len("SM_KachiWeapon_"):], "path": G + "/Weapons/" + m["asset"], "socket": m["socket"],
                                    "pivot": m["pivot"], "weapon": True, "shadow": True})
        if cid not in KEEP_TIP:
            right = next((m for m in built[new[0]]["meshes"] if m["socket"].endswith("_r")), built[new[0]]["meshes"][0])
            e["weapon_tip"], e["weapon_socket"] = right["tip"], right["socket"]


def new_hero_rows():
    """The 15 heroes of 2026-12-17 (characters/kachi/newheroes): body and outfit are one mesh, only weapons here."""
    path = os.path.join(os.path.dirname(MANIFEST), "weapons", "newheroes.json")
    if not os.path.exists(path):
        return []
    sys.path.insert(0, unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + "Tools/Scripts/characters/kachi/newheroes")
    from newhero_defs import COLOR, NAME
    rows = []
    for w, d in json.load(open(path)).items():
        c, first = col(COLOR[d["hero"]]), d["meshes"][0]
        rows.append({"Name": d["hero"], "DisplayName": NAME[d["hero"]], "WeaponName": d["title"], "ArmorName": NAME[d["hero"]][6:] + " outfit", "Chains": [], "BodyParams": [], "PrimaryColor": c, "AccentColor": c,
                     "Pieces": [{"Name": m["asset"][len("SM_KachiWeapon_"):], "Mesh": "%s/Weapons/%s.%s" % (G, m["asset"], m["asset"]), "Socket": m["socket"], "Pivot": vec(m["pivot"]), "bWeapon": True, "bCastShadow": True} for m in d["meshes"]],
                     "WeaponSocket": first["socket"], "WeaponTip": vec(first["tip"])})
    return rows


def do_table():
    rows = []
    weapon_overrides()
    for cid, e in man["classes"].items():
        dest = G + "/" + cid
        sp = lambda a: "%s/%s.%s" % (dest, a, a)
        pieces = []
        for p in e["pieces"]:
            d = {"Name": p["name"], "Mesh": "%s.%s" % (p["path"], p["path"].rsplit("/", 1)[1]) if "path" in p else sp(p["asset"]), "Socket": p["socket"], "Pivot": vec(p["pivot"]),
                 "bWeapon": bool(p["weapon"]), "bCastShadow": bool(p["shadow"])}
            if "spin_axis" in p:
                d["SpinAxis"], d["SpinDegPerSec"] = vec(p["spin_axis"]), p["spin_deg"]
            if "bob_axis" in p:
                d["BobAxis"], d["BobAmplitude"], d["BobFrequency"] = vec(p["bob_axis"]), p["bob_amp"], p["bob_hz"]
            if "swing_axis" in p:
                d["SwingAxis"], d["SwingDeg"], d["SwingFrequency"] = vec(p["swing_axis"]), p["swing_deg"], p["swing_hz"]
            pieces.append(d)
        chains = []
        for c in e["chains"]:
            chains.append({"Name": c["name"], "Socket": c["socket"], "Segments": [sp(s["asset"]) for s in c["segments"]],
                           "Points": [vec(p) for p in c["points"]], "Stiffness": 0.06 if c["name"].startswith("Scarf") else 0.09,
                           "Damping": 0.08, "Gravity": 980.0, "ForwardLimit": 1.5, "Flutter": 2.5 if c["name"].startswith("Scarf") else 1.5})
        body = [{"Slot": "None", "Param": "RimColor", "bIsScalar": False, "Vector": col(e["accent"]), "Scalar": 0.0}]
        body += [{"Slot": s, "Param": "RimStrength", "bIsScalar": True, "Vector": "(R=1,G=1,B=1,A=1)", "Scalar": v} for s, v in RIM_SLOTS.items()]
        rows.append({"Name": cid, "DisplayName": e["name"], "WeaponName": e["weapon_name"], "ArmorName": e["armor_name"],
                     "ArmorMesh": sp("SKM_KachiGear_" + cid), "Pieces": pieces, "Chains": chains, "BodyParams": body,
                     "PrimaryColor": col(e["primary"]), "AccentColor": col(e["accent"]),
                     "WeaponSocket": e.get("weapon_socket", "weapon_r"), "WeaponTip": vec(e.get("weapon_tip", (0, 0, 0)))})
    rows += new_hero_rows()
    path = G + "/DT_KachiClassGear"
    struct = unreal.load_object(None, "/Script/KachiWars.KWClassGearRow")
    if not eal.does_asset_exist(path):
        f = unreal.DataTableFactory()
        f.set_editor_property("struct", struct)
        dt = at.create_asset("DT_KachiClassGear", G, unreal.DataTable, f)
    else:
        dt = unreal.load_asset(path)
    js = json.dumps(rows)
    ok = unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(dt, js)
    eal.save_asset(path)
    names = [str(n) for n in unreal.DataTableFunctionLibrary.get_data_table_row_names(dt)]
    log("data table", path, "fill", ok, "rows", names)
    out = unreal.DataTableFunctionLibrary.export_data_table_to_json_string(dt) if hasattr(unreal.DataTableFunctionLibrary, "export_data_table_to_json_string") else ""
    if out:
        back = json.loads(out)
        r0 = next(r for r in back if r.get("Name") == "seraphina")
        log("roundtrip seraphina pieces", len(r0.get("Pieces", [])), "chains", len(r0.get("Chains", [])), "first piece", json.dumps(r0["Pieces"][0])[:400])


if "sockets" in steps:
    do_sockets()
if "materials" in steps:
    do_materials()
if "meshes" in steps:
    do_meshes()
if "table" in steps:
    do_table()
log("DONE gear import", steps, only)
