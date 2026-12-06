"""Kachi Wars VFX — build the VFX test map /Game/KachiWars/VFX/Test/L_VFXTest.

Dark floor, dim moonlight, fixed exposure; every slice system on its own pad in a labelled grid.
One-shot systems use their looping test copies (Test/<name>_TL); *_Loop systems are placed directly.
Run:  kw_run.ps1 py <this file>     Shots: see Docs/Handoff/vfx.md (PAD positions printed below).
"""
import unreal

ROOT = "/Game/KachiWars/VFX"
TEST = f"{ROOT}/Test"
LEVEL = f"{TEST}/L_VFXTest"
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()

ORDER = [
    # row 0: combat feedback
    "NS_HitImpact", "NS_CritImpact", "NS_BasicProjectile", "NS_MinionShot", "NS_MoveClick", "NS_AttackClick", "NS_FlashStep",
    # row 1: Kachi skills
    "NS_FistFlurry", "NS_CycloneVortex", "NS_GroundSmash", "NS_MeteorCrash", "NS_PowerEnhancement", "NS_SupercyanAura_Loop", "NS_Parry",
    # row 2: hero states
    "NS_LevelUp", "NS_Death", "NS_Respawn", "NS_Recall_Loop", "NS_Shield", "NS_Stun_Loop", "NS_Heal_Loop",
    # row 3: map / objectives
    "NS_RuneHaste_Loop", "NS_RuneDoubleDamage_Loop", "NS_BossTelegraph_Circle", "NS_PillarBreak", "NS_CoreExplosion",
]
COLS = 7
SPACING = 1600.0
import sys
USE_TL = "SHIP" not in sys.argv[1:]   # default: delayed test copies (start 1.0 s after BeginPlay)
RAISED = {"NS_HitImpact": 110.0, "NS_CritImpact": 110.0}   # hit sparks happen at body height
TARGETED = {"NS_BasicProjectile", "NS_MinionShot", "NS_FlashStep", "NS_FistFlurry"}


def pad(i):
    r, c = divmod(i, COLS)
    return unreal.Vector(c * SPACING, r * SPACING * 1.3, 0.0)


def floor_material():
    p = f"{TEST}/M_KW_TestFloor"
    if EAL.does_asset_exist(p):
        EAL.delete_asset(p)
    m = AT.create_asset("M_KW_TestFloor", TEST, unreal.Material, unreal.MaterialFactoryNew())
    code = """
float2 g = abs(frac(WP.xy / 400.0) - 0.5);
float l1 = step(0.485, max(g.x, g.y));
float2 g2 = abs(frac(WP.xy / 1600.0) - 0.5);
float l2 = step(0.4955, max(g2.x, g2.y));
return float3(0.035, 0.037, 0.042) + l1 * 0.02 + l2 * 0.05;
"""
    wp = MEL.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -600, 0)
    c = MEL.create_material_expression(m, unreal.MaterialExpressionCustom, -300, 0)
    c.set_editor_property("code", code)
    c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ci = unreal.CustomInput()
    ci.set_editor_property("input_name", "WP")
    c.set_editor_property("inputs", [ci])
    MEL.connect_material_expressions(wp, "", c, "WP")
    MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = MEL.create_material_expression(m, unreal.MaterialExpressionConstant, -300, 200)
    rough.set_editor_property("r", 0.55)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.recompile_material(m)
    EAL.save_asset(p)
    return m


def label_material():
    """Unlit masked text material so the pad labels read on the dark floor (the default text material is lit)."""
    p = f"{TEST}/M_KW_TestLabel"
    if EAL.does_asset_exist(p):   # rebuild in place (the level references it)
        m = unreal.load_asset(p)
        MEL.delete_all_material_expressions(m)
    else:
        m = AT.create_asset("M_KW_TestLabel", TEST, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("opacity_mask_clip_value", 0.5)
    f = MEL.create_material_expression(m, unreal.MaterialExpressionFontSampleParameter, -500, 0)
    f.set_editor_property("parameter_name", "Font")
    try:
        f.set_editor_property("font", unreal.load_asset("/Engine/EngineFonts/RobotoDistanceField"))
    except Exception as e:
        print("[kwvfx] label font", e)
    c = MEL.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -300, -200)
    c.set_editor_property("constant", unreal.LinearColor(0.55, 0.62, 0.7, 1.0))
    MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(f, "R", unreal.MaterialProperty.MP_OPACITY_MASK)   # glyph coverage is in R
    MEL.recompile_material(m)
    EAL.save_asset(p)
    return m


def spawn(cls, loc, rot=unreal.Rotator(0, 0, 0)):
    return unreal.get_editor_subsystem(unreal.EditorActorSubsystem).spawn_actor_from_class(cls, loc, rot)


def main():
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if EAL.does_asset_exist(LEVEL):
        # re-use the level package (deleting a map package in the commandlet does not let it be re-saved)
        les.load_level(LEVEL)
        for a in eas.get_all_level_actors():
            if not isinstance(a, unreal.WorldSettings):
                eas.destroy_actor(a)
    else:
        les.new_level(LEVEL)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    try:
        world.get_world_settings().set_editor_property("default_game_mode", unreal.GameModeBase)
    except Exception as e:
        print("[kwvfx] gamemode override failed", e)

    fm = floor_material()
    lm = label_material()
    n = len(ORDER)
    rows = (n + COLS - 1) // COLS
    cx = (COLS - 1) * SPACING / 2
    cy = (rows - 1) * SPACING * 1.3 / 2
    floor = spawn(unreal.StaticMeshActor, unreal.Vector(cx, cy, 0))
    floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Plane"))
    floor.set_actor_scale3d(unreal.Vector(160, 120, 1))
    floor.static_mesh_component.set_material(0, fm)

    # default pawn high above the grid centre: Niagara distance culling uses the player view, and the shot camera
    # (-Cam) is only applied ~1 s before the screenshot, so the start view must already be near every pad
    ps_ = spawn(unreal.PlayerStart, unreal.Vector(cx, cy, 2600))
    sun = spawn(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(0, -65, 35))
    sun.light_component.set_editor_property("intensity", 3.0)
    sun.light_component.set_editor_property("light_color", unreal.Color(200, 215, 255, 255))
    spawn(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0))
    sky = spawn(unreal.SkyLight, unreal.Vector(0, 0, 500))
    sky.light_component.set_editor_property("real_time_capture", True)
    sky.light_component.set_editor_property("intensity", 0.6)

    ppv = spawn(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
    ppv.set_editor_property("unbound", True)
    ps = ppv.get_editor_property("settings")
    for k, v in [("override_auto_exposure_method", True), ("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL),
                 ("override_auto_exposure_bias", True), ("auto_exposure_bias", 0.0),
                 ("override_auto_exposure_apply_physical_camera_exposure", True),
                 ("auto_exposure_apply_physical_camera_exposure", False),
                 ("override_bloom_intensity", True), ("bloom_intensity", 0.8)]:
        try:
            ps.set_editor_property(k, v)
        except Exception as e:
            print("[kwvfx] pp", k, e)
    ppv.set_editor_property("settings", ps)

    placed = []
    for i, name in enumerate(ORDER):
        loop = name.endswith("_Loop")
        # Shipping assets by default: every system starts at BeginPlay, so shots at fixed -Seconds show a known
        # moment of each one-shot. Pass "TL" as script arg to use the looping test copies instead.
        asset = f"{ROOT}/{name}" if (loop or not USE_TL) else f"{TEST}/{name}_TL"
        p = pad(i)
        label = spawn(unreal.TextRenderActor, p + unreal.Vector(0, 620, 10), unreal.Rotator(0, 0, 90))
        tc = label.text_render
        tc.set_editor_property("text", name.replace("NS_", ""))
        tc.set_editor_property("world_size", 110.0)
        tc.set_editor_property("horizontal_alignment", unreal.HorizTextAligment.EHTA_CENTER)
        tc.set_editor_property("text_render_color", unreal.Color(255, 255, 255, 255))
        try:
            tc.set_editor_property("text_material", lm)
        except Exception as e:
            print("[kwvfx] label material", e)
        label.set_actor_label(f"Label_{name}")
        if not EAL.does_asset_exist(asset):
            tc.set_editor_property("text", name.replace("NS_", "") + " (missing)")
            tc.set_editor_property("text_render_color", unreal.Color(80, 80, 255, 255))
            continue
        sysasset = unreal.load_asset(asset)
        a = spawn(unreal.NiagaraActor, p + unreal.Vector(0, 0, RAISED.get(name, 0.0)))
        a.set_actor_label(f"FX_{name}")
        comp = a.niagara_component
        comp.set_asset(sysasset)
        if name in TARGETED:
            tgt = p + unreal.Vector(700, 300, 0)
            try:
                comp.set_variable_vec3("Target", tgt)
            except Exception as e:
                print("[kwvfx] target", e)
        placed.append(name)
    ok = les.save_current_level()
    print("[kwvfx] save_current_level ->", ok)
    print("[kwvfx] level saved with", len(placed), "systems:", placed)
    for i, name in enumerate(ORDER):
        p = pad(i)
        print(f"[kwvfx] PAD {name} {p.x:.0f},{p.y:.0f}")


main()
