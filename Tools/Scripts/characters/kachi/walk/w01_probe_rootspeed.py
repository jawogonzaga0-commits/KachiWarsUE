# Probe (read-only): root-motion flags and natural root speed of the locomotion clips on SK_Kachi.
import unreal
ROOT = "/Game/KachiWars/Characters/Kachi"
AL = unreal.AnimationLibrary
def log(*a): print("KW", *a)
clips = ["Retargeted/MF_Unarmed_Walk_Fwd", "Retargeted/MF_Unarmed_Jog_Fwd", "Retargeted/MF_Unarmed_Walk_Left", "Retargeted/MF_Unarmed_Jog_Bwd",
         "Retargeted/MM_Idle", "Mixamo/Kachi_Mixamo_Walk", "Mixamo/SKM_MixamoSource_Anim"]
for c in clips:
    a = unreal.load_asset(ROOT + "/Anims/" + c)
    if not a:
        log("missing", c); continue
    L = a.get_play_length()
    flags = {}
    for k in ("enable_root_motion", "force_root_lock", "root_motion_root_lock", "use_normalized_root_motion_scale", "rate_scale", "interpolation"):
        try: flags[k] = a.get_editor_property(k)
        except Exception as e: flags[k] = "n/a"
    r0 = AL.get_bone_pose_for_time(a, "root", 0.0, False).translation
    r1 = AL.get_bone_pose_for_time(a, "root", L, False).translation
    p0 = AL.get_bone_pose_for_time(a, "pelvis", 0.0, False).translation
    p1 = AL.get_bone_pose_for_time(a, "pelvis", L, False).translation
    # sync markers
    try:
        markers = [(str(m.get_editor_property("marker_name")), round(m.get_editor_property("time"), 3)) for m in a.get_editor_property("authored_sync_markers")]
    except Exception as e:
        markers = "n/a %s" % e
    log("CLIP %s len %.3f root d=(%.1f,%.1f,%.1f) -> %.1f cm/s   pelvis d=(%.1f,%.1f,%.1f)  flags %s markers %s" % (
        c, L, r1.x - r0.x, r1.y - r0.y, r1.z - r0.z, (r1 - r0).length() / L, p1.x - p0.x, p1.y - p0.y, p1.z - p0.z, flags, markers))
    try:
        rm = AL.extract_root_motion(a, 0.0, L, False)
        log("   extract_root_motion", rm.translation, rm.rotation.rotator())
    except Exception as e:
        log("   extract_root_motion n/a", e)
mesh = unreal.load_asset(ROOT + "/SKM_Kachi")
b = mesh.get_bounds()
log("mesh bounds", b.origin, b.box_extent)
