# Builds /Game/KachiWars/Characters/Test/L_KachiTest: lit stage + a line-up of Kachi poses (single-node anims at chosen
# frames) + Manny for scale.  Optional arg: name of a LINEUP preset.  Re-runnable (recreates the level).
import unreal, sys
LEVEL = "/Game/KachiWars/Characters/Test/L_KachiTest"
K = "/Game/KachiWars/Characters/Kachi"
R = K + "/Anims/Retargeted"
A = K + "/Anims/Authored"
X = K + "/Anims/Mixamo"
MANNY = "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"

KM = K + "/SKM_Kachi"
PHYS_TEST = "/Game/KachiWars/Characters/Test/PHYS_Kachi_HairTest"
# (label, mesh, anim or None, time, x, y, yaw[, "play"|"hair"]); time: legacy presets = fraction of length (<= 1), "skills" = 1 + seconds
PRESETS = {
    "mesh": [("Kachi ref", KM, None, 0, 0, 0, 0), ("Manny", MANNY, None, 0, 140, 0, 0),
             ("Kachi back", KM, None, 0, -140, 0, 180)],
    "retarget": [("Idle", KM, R + "/MM_Idle", 0.5, -360, 0, 0),
                 ("Jog", KM, R + "/MF_Unarmed_Jog_Fwd", 0.25, -240, 0, 0),
                 ("Walk", KM, R + "/MF_Unarmed_Walk_Fwd", 0.3, -120, 0, 0),
                 ("Atk1", KM, R + "/MM_Attack_01", 0.35, 0, 0, 0),
                 ("Atk3", KM, R + "/MM_Attack_03", 0.45, 120, 0, 0),
                 ("Mx Punch", KM, X + "/Kachi_Mixamo_Punch", 0.6, 240, 0, 0),
                 ("Manny Atk1", MANNY, "/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01", 0.35, 360, 0, 0)],
    # authored martial-arts clips at their key frames (front row) + universal actions (back row) + live ponytail physics
    "skills": [("A1 jab", KM, A + "/Kachi_BasicAttack", 1.19, -630, 0, 0), ("A2 cross", KM, A + "/Kachi_BasicAttack", 1.78, -490, 0, 0),
               ("A3 kick", KM, A + "/Kachi_BasicAttack", 2.42, -350, 0, 0), ("Q dash", KM, A + "/Kachi_Q_FastestFist", 1.31, -210, 0, 0),
               ("W spin", KM, A + "/Kachi_W_WindCyclone", 1.45, -70, 0, 0), ("E smash", KM, A + "/Kachi_E_OneHandSmash", 1.41, 70, 0, 0),
               ("R leap", KM, A + "/Kachi_R_MeteorStrike", 1.58, 210, 0, 0), ("R slam", KM, A + "/Kachi_R_MeteorStrike", 1.90, 350, 0, 0),
               ("D power", KM, A + "/Kachi_D_PowerEnhancement", 1.60, 490, 0, 0), ("F aura", KM, A + "/Kachi_F_SupercyanAura", 1.75, 630, 0, 0),
               ("Parry", KM, A + "/Kachi_Parry", 1.19, -630, -320, 0), ("Flash", KM, A + "/Kachi_FlashStep", 1.15, -490, -320, 0),
               ("HitReact", KM, A + "/Kachi_HitReact", 1.08, -350, -320, 0), ("Stun", KM, A + "/Kachi_Stun_Loop", 1.4, -210, -320, 0),
               ("Recall", KM, A + "/Kachi_Recall_Loop", 1.5, -70, -320, 0), ("Victory", KM, A + "/Kachi_Victory", 2.2, 70, -320, 0),
               ("Jog+hair", KM, R + "/MF_Unarmed_Jog_Fwd", 0.0, 210, -320, 0, "hair"),
               ("Spin+hair", KM, A + "/Kachi_W_WindCyclone", 0.0, 350, -320, 0, "hair"),
               ("Manny", MANNY, None, 0, 490, -320, 0), ("Idle", KM, R + "/MM_Idle", 1.0, 630, -320, 0, "play")],
}
preset = sys.argv[-1] if len(sys.argv) > 1 and sys.argv[-1] in PRESETS else "mesh"
for a in sys.argv[1:]:
    if a in PRESETS: preset = a

eal = unreal.EditorAssetLibrary
def hair_test_physics():
    """copy of PHYS_Kachi with every non-hair body kinematic, so a level actor can simulate only the ponytail"""
    if eal.does_asset_exist(PHYS_TEST):
        if not eal.delete_asset(PHYS_TEST):
            eal.delete_loaded_asset(unreal.load_asset(PHYS_TEST))
    if eal.does_asset_exist(PHYS_TEST):
        print("KW warning: could not delete", PHYS_TEST, "- updating the existing copy")
        pa = unreal.load_asset(PHYS_TEST)
    else:
        pa = eal.duplicate_asset(K + "/PHYS_Kachi", PHYS_TEST)
    T = unreal.get_default_object(unreal.PhysicsAssetToolset)
    for n in T.call_method("GetBodyNames", (pa,)):
        if not str(n).startswith("ponytail"):
            T.call_method("SetBodyPhysicsMode", (pa, n, unreal.BodyPhysicsMode.KINEMATIC))
    eal.save_asset(PHYS_TEST)
    return pa

# built before the level is (re)loaded, so nothing references the old copy when it is replaced
HAIR_PA = hair_test_physics() if any(len(r) > 7 and r[7] == "hair" for r in PRESETS[preset]) else None

EXPO = 1.3
EXPO_BIAS = 0.0   # EV100 (project uses the extended luminance range)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
eal = unreal.EditorAssetLibrary
if eal.does_asset_exist(LEVEL):
    les.load_level(LEVEL)
    for a in eas.get_all_level_actors():
        if not isinstance(a, (unreal.WorldSettings,)):
            eas.destroy_actor(a)
else:
    les.new_level(LEVEL)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
ws = world.get_world_settings()
ws.set_editor_property("default_game_mode", unreal.GameModeBase)

def spawn(cls, loc=(0, 0, 0), rot=(0, 0, 0)):
    return eas.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(roll=rot[0], pitch=rot[1], yaw=rot[2]))

# stage
floor = spawn(unreal.StaticMeshActor, (0, 0, 0))
floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Game/LevelPrototyping/Meshes/SM_Plane"))
floor.set_actor_scale3d(unreal.Vector(40, 40, 1))
floor.static_mesh_component.set_material(0, unreal.load_asset("/Game/LevelPrototyping/Materials/MI_PrototypeGrid_Gray"))
sun = spawn(unreal.DirectionalLight, (0, 0, 800), (0, -42, -60))
sun.light_component.set_editor_property("intensity", 6.0)
sun.light_component.set_editor_property("atmosphere_sun_light", True)
sky = spawn(unreal.SkyLight, (0, 0, 300))
sky.light_component.set_editor_property("real_time_capture", True)
spawn(unreal.SkyAtmosphere)
spawn(unreal.ExponentialHeightFog, (0, 0, -100))
pp = spawn(unreal.PostProcessVolume)
pp.set_editor_property("unbound", True)
s = pp.get_editor_property("settings")
# auto exposure, but clamped so shots are comparable between runs
s.set_editor_property("override_auto_exposure_min_brightness", True)
s.set_editor_property("auto_exposure_min_brightness", EXPO)
s.set_editor_property("override_auto_exposure_max_brightness", True)
s.set_editor_property("auto_exposure_max_brightness", EXPO)
s.set_editor_property("override_auto_exposure_bias", True)
s.set_editor_property("auto_exposure_bias", EXPO_BIAS)
pp.set_editor_property("settings", s)
chk = pp.get_editor_property("settings")
print("KW pp", pp.get_editor_property("unbound"), chk.get_editor_property("override_auto_exposure_min_brightness"), chk.get_editor_property("auto_exposure_min_brightness"), chk.get_editor_property("auto_exposure_method"))
# key light from the front for faces (soft rect light)
key = spawn(unreal.RectLight, (0, 450, 260), (0, -20, -90))
key.light_component.set_editor_property("intensity", 4.0)
key.light_component.set_editor_property("source_width", 300.0)
key.light_component.set_editor_property("source_height", 300.0)
key.light_component.set_editor_property("attenuation_radius", 2000.0)
ps = spawn(unreal.PlayerStart, (0, 9000, 100))   # default pawn (a sphere) stays out of every test camera

hair_pa = HAIR_PA
for row in PRESETS[preset]:
    label, mesh, anim, t, x, y, yaw = row[:7]
    flag = row[7] if len(row) > 7 else ""
    a = spawn(unreal.SkeletalMeshActor, (x, y, 0), (0, 0, yaw))
    a.set_actor_label("KW_" + label)
    c = a.skeletal_mesh_component
    c.set_skinned_asset_and_update(unreal.load_asset(mesh))
    if anim:
        an = unreal.load_asset(anim)
        c.set_editor_property("animation_mode", unreal.AnimationMode.ANIMATION_SINGLE_NODE)
        d = unreal.SingleAnimationPlayData()
        d.set_editor_property("anim_to_play", an)
        pos = float(t) * an.get_play_length() if (preset in ("mesh", "retarget") and t <= 1.0) else float(t) - 1.0 if t >= 1.0 else float(t)
        d.set_editor_property("saved_position", max(0.0, pos))
        live = flag in ("play", "hair")
        d.set_editor_property("saved_playing", live)
        d.set_editor_property("saved_looping", True)
        d.set_editor_property("saved_play_rate", 1.0 if live else 0.0)
        c.set_editor_property("animation_data", d)
    if flag == "hair":
        hair_pa = hair_pa or hair_test_physics()
        c.set_editor_property("physics_asset_override", hair_pa)
        c.set_collision_enabled(unreal.CollisionEnabled.PHYSICS_ONLY)
        bi = c.get_editor_property("body_instance")
        bi.set_editor_property("simulate_physics", True)
        c.set_editor_property("body_instance", bi)
    tr = spawn(unreal.TextRenderActor, (x, y + 40, 195), (0, 0, 90))
    tr.text_render.set_editor_property("text", label)
    tr.text_render.set_editor_property("world_size", 14.0)
    tr.text_render.set_editor_property("horizontal_alignment", unreal.HorizTextAligment.EHTA_CENTER)
    tr.text_render.set_editor_property("text_render_color", unreal.Color(20, 20, 20, 255))
print("KW save", les.save_current_level())
print("KW test map", preset, "saved")
