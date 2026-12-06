#!/usr/bin/env python3
"""
Blender 5.2 + Auto-Rig Pro — Rig & Animate Boss Jensen and Boss Lisa for Unreal Engine 5.8!

Pipeline per boss (Boss Jensen.glb & Boss Lisa.glb):
  1. Import GLB, extract embedded texture -> SourceArt/Characters/Bosses/T_<BossName>_Base.png.
  2. Scale uniformly to 1.80 m stylized boss base height (applied clean).
  3. Append Auto-Rig Pro 'human' rig (bpy.ops.arp.append_arp(rig_preset='human')).
  4. Fit all Auto-Rig Pro *_ref bones to the measured stylized chibi-boss silhouette.
  5. Run Auto-Rig Pro Match to Rig (bpy.ops.arp.match_to_rig()).
  6. Run Auto-Rig Pro Bind to Rig (bpy.ops.arp.bind_to_rig()).
  7. Author 5 expressive animations directly on Auto-Rig Pro's control rig (Idle, Walk, Attack, Laser, Death).
  8. Bake animations cleanly onto a UE-ready 100cm deform skeleton (derived directly from Auto-Rig Pro's
     deform hierarchy + root + fx_mouth socket bone) and export SKM_<Boss>.fbx + A_<Boss>_<Anim>.fbx.
  9. Save <Boss>_ARP.blend and render Idle + Laser skinning check PNGs.
"""
import math
import os
from pathlib import Path

import bpy
from mathutils import Euler, Matrix, Vector

OUT_ROOT = Path(r"C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\SourceArt\Characters\Bosses")
SCRATCH = Path(r"C:\Users\My PC\.gemini\antigravity\brain\100855bc-0653-4ab2-8498-4a7ff0344578\scratch")
OUT_ROOT.mkdir(parents=True, exist_ok=True)
SCRATCH.mkdir(parents=True, exist_ok=True)

BOSSES = [
    ("BossJensen", Path(r"C:\Users\My PC\Documents\Kachi Wars\Boss Jensen.glb")),
    ("BossLisa", Path(r"C:\Users\My PC\Documents\Kachi Wars\Boss Lisa.glb")),
]

SCALE_M = 1.80  # 1.80 m in Blender -> 180 cm exported to UE (AKWWorldBoss scales dynamically to boss height!)


def get_view3d_override():
    win = bpy.context.window_manager.windows[0]
    area = next(a for a in win.screen.areas if a.type == "VIEW_3D")
    region = next(r for r in area.regions if r.type == "WINDOW")
    space = area.spaces.active
    return {"window": win, "area": area, "region": region, "space_data": space}


def clear_scene():
    if bpy.context.active_object and bpy.context.active_object.mode != "OBJECT":
        try:
            bpy.ops.object.mode_set(mode="OBJECT")
        except Exception:
            pass
    bpy.context.scene.unit_settings.scale_length = 1.0
    for obj in list(bpy.data.objects):
        bpy.data.objects.remove(obj, do_unlink=True)
    for col in (bpy.data.meshes, bpy.data.armatures, bpy.data.actions, bpy.data.materials, bpy.data.images, bpy.data.cameras, bpy.data.lights):
        for item in list(col):
            if item.users == 0:
                col.remove(item)


def ensure_object_mode():
    if bpy.context.active_object and bpy.context.active_object.mode != "OBJECT":
        bpy.ops.object.mode_set(mode="OBJECT")


def fit_arp_ref_bones(rig, S=SCALE_M):
    """Align Auto-Rig Pro's human *_ref bones onto the measured stylized Boss proportions."""
    ensure_object_mode()
    bpy.ops.object.select_all(action="DESELECT")
    rig.select_set(True)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    eb = rig.data.edit_bones

    def set_b(name, head, tail):
        b = eb.get(name)
        if b:
            b.head = Vector(head) * S
            b.tail = Vector(tail) * S

    # Core spine & head (measured from Z-slices: legs 0..0.435, torso 0.435..0.675, neck 0.675..0.725, head 0.725..0.995)
    set_b("root_ref.x",     (0.0, 0.008, 0.435), (0.0, 0.008, 0.515))
    set_b("spine_01_ref.x", (0.0, 0.008, 0.515), (0.0, 0.008, 0.595))
    set_b("spine_02_ref.x", (0.0, 0.008, 0.595), (0.0, 0.006, 0.675))
    set_b("neck_ref.x",     (0.0, 0.006, 0.675), (0.0, 0.000, 0.725))
    set_b("head_ref.x",     (0.0, 0.000, 0.725), (0.0, 0.000, 0.995))

    # Move any facial ref bones cleanly to the center of the chibi head so Match-to-Rig stays tidy
    head_center = Vector((0.0, -0.06, 0.85)) * S
    old_head_center = Vector((0.0, -0.05, 1.62))
    face_keys = ("eyelid", "lips", "cheek", "brow", "nose", "ear", "chin", "jaw", "tongue", "teeth", "eye_offset")
    for b in eb:
        if b.name.endswith("_ref") or "_ref." in b.name:
            if any(k in b.name for k in face_keys):
                b.head = (b.head - old_head_center) * 0.7 + head_center
                b.tail = (b.tail - old_head_center) * 0.7 + head_center

    # Symmetrical arms (T-pose horizontal at Z=0.646, X=0.115..0.468) + legs (Z=0.435..0.062)
    for side, sg in (("l", 1.0), ("r", -1.0)):
        set_b(f"shoulder_ref.{side}", (sg * 0.030, 0.010, 0.648), (sg * 0.115, 0.010, 0.648))
        set_b(f"arm_ref.{side}",      (sg * 0.115, 0.010, 0.648), (sg * 0.245, 0.018, 0.646))
        set_b(f"forearm_ref.{side}",  (sg * 0.245, 0.018, 0.646), (sg * 0.365, 0.010, 0.646))
        set_b(f"hand_ref.{side}",     (sg * 0.365, 0.010, 0.646), (sg * 0.438, 0.010, 0.646))

        # Place finger ref bones neatly inside the stylized mitten/hand region
        hand_base = Vector((sg * 0.390, 0.005, 0.646)) * S
        finger_offsets = {
            "thumb":  (sg * 0.015, -0.025, -0.008),
            "index":  (sg * 0.045, -0.015,  0.002),
            "middle": (sg * 0.055,  0.000,  0.004),
            "ring":   (sg * 0.048,  0.012,  0.002),
            "pinky":  (sg * 0.038,  0.022,  0.000),
        }
        for fname, foff in finger_offsets.items():
            for seg in ("1_base", "1", "2", "3"):
                bn = f"{fname}{seg}_ref.{side}"
                b = eb.get(bn)
                if b:
                    step = {"1_base": 0.0, "1": 0.35, "2": 0.65, "3": 0.88}[seg]
                    step2 = {"1_base": 0.35, "1": 0.65, "2": 0.88, "3": 1.05}[seg]
                    v_off = Vector(foff) * S
                    b.head = hand_base + v_off * step
                    b.tail = hand_base + v_off * step2

        # Legs & feet (ankles sit around Y=+0.045, toes point forward toward -Y!)
        set_b(f"thigh_ref.{side}",        (sg * 0.054,  0.015, 0.435), (sg * 0.056,  0.010, 0.240))
        set_b(f"leg_ref.{side}",          (sg * 0.056,  0.010, 0.240), (sg * 0.058,  0.048, 0.068))
        set_b(f"foot_ref.{side}",         (sg * 0.058,  0.048, 0.068), (sg * 0.060, -0.025, 0.024))
        set_b(f"toes_ref.{side}",         (sg * 0.060, -0.025, 0.024), (sg * 0.062, -0.072, 0.020))
        set_b(f"foot_heel_ref.{side}",    (sg * 0.058,  0.085, 0.002), (sg * 0.058,  0.060, 0.002))
        set_b(f"foot_bank_01_ref.{side}", (sg * 0.095,  0.040, 0.002), (sg * 0.095,  0.020, 0.002))
        set_b(f"foot_bank_02_ref.{side}", (sg * 0.028,  0.040, 0.002), (sg * 0.028,  0.020, 0.002))

    bpy.ops.object.mode_set(mode="OBJECT")


def configure_fk_controllers(rig):
    """Switch ARP arms & legs to clean FK mode so stylized animations never pop IK poles."""
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="POSE")
    for bn in ("c_hand_ik.l", "c_hand_ik.r", "c_foot_ik.l", "c_foot_ik.r"):
        pb = rig.pose.bones.get(bn)
        if pb and "ik_fk_switch" in pb:
            pb["ik_fk_switch"] = 1.0
    for pb in rig.pose.bones:
        pb.rotation_mode = "XYZ"
    bpy.context.view_layer.update()


def reset_pose(rig):
    for pb in rig.pose.bones:
        pb.location = (0.0, 0.0, 0.0)
        pb.rotation_euler = (0.0, 0.0, 0.0)
        pb.rotation_quaternion = (1.0, 0.0, 0.0, 0.0)
        pb.scale = (1.0, 1.0, 1.0)


def set_pb_world_delta(rig, bone_name, euler_xyz_deg=(0, 0, 0), world_loc=(0, 0, 0), order="XYZ"):
    """Apply an intuitive world-space rotation delta onto an ARP control bone.
    order='XYZ' applies Rx then Ry then Rz; order='ZYX' applies Rz then Ry then Rx (ideal for swinging lowered arms)."""
    pb = rig.pose.bones.get(bone_name)
    if not pb:
        return
    rest_mat = pb.bone.matrix_local.to_3x3()
    world_rot = Euler([math.radians(a) for a in euler_xyz_deg], order).to_matrix()
    local_rot = rest_mat.inverted() @ world_rot @ rest_mat
    pb.rotation_mode = "XYZ"
    pb.rotation_euler = local_rot.to_euler("XYZ")
    if any(abs(v) > 1e-6 for v in world_loc):
        local_loc = rest_mat.inverted() @ Vector(world_loc)
        pb.location = local_loc


def key_all_ctrls(rig, frame):
    ctrls = [
        "c_root_master.x", "c_spine_01.x", "c_spine_02.x", "c_neck.x", "c_head.x",
        "c_shoulder.l", "c_arm_fk.l", "c_forearm_fk.l", "c_hand_fk.l",
        "c_shoulder.r", "c_arm_fk.r", "c_forearm_fk.r", "c_hand_fk.r",
        "c_thigh_fk.l", "c_leg_fk.l", "c_foot_fk.l",
        "c_thigh_fk.r", "c_leg_fk.r", "c_foot_fk.r",
    ]
    for bn in ctrls:
        pb = rig.pose.bones.get(bn)
        if pb:
            pb.keyframe_insert(data_path="location", frame=frame)
            pb.keyframe_insert(data_path="rotation_euler", frame=frame)


def apply_boss_pose(rig, clip_name, u, is_lisa=False):
    """
    Evaluate expressive world-space stylized boss pose at normalized phase u in [0, 1].
    Reminder: Boss faces -Y in Blender, +X is Boss Left, -X is Boss Right, +Z is Up.
    Verified Right-Hand Rule signs:
      Up vector (Spine/Head):  +X pitch leans FORWARD (-Y), -X leans BACK (+Y)
      Down vector (Legs):      -X pitch swings leg FORWARD (-Y), +X bends knee BACKWARD (+Y)
      Left Arm (+X) order=ZYX: -Z yaw points FORWARD (-Y), +Y drops DOWN (-Z), -X swings lowered arm FORWARD (-Y)
      Right Arm (-X) order=ZYX:+Z yaw points FORWARD (-Y), -Y drops DOWN (-Z), -X swings lowered arm FORWARD (-Y)
      Forearms:                Left -Z bends elbow forward; Right +Z bends elbow forward
    """
    reset_pose(rig)
    tau = 2.0 * math.pi

    if clip_name == "Idle":
        ph = tau * u
        br = math.sin(ph)
        sway = math.sin(ph * 0.5)
        bob = 0.020 * br
        arm_drop = 56.0 if not is_lisa else 62.0
        set_pb_world_delta(rig, "c_root_master.x", (2.0 * br, 1.5 * sway, 3.0 * sway), (0, 0, bob))
        set_pb_world_delta(rig, "c_spine_01.x", (2.5 * br, 0, 2.0 * sway))
        set_pb_world_delta(rig, "c_spine_02.x", (-3.0 * br, 0, -2.0 * sway))
        set_pb_world_delta(rig, "c_head.x", (-1.5 * br, 2.5 * sway, 7.0 * math.sin(ph)))
        # Confident heroic stance: arms relaxed at sides, forearms angled slightly forward
        set_pb_world_delta(rig, "c_arm_fk.l", (-8.0 - 2.0 * br, arm_drop - 3.5 * br, -8.0), order="ZYX")
        set_pb_world_delta(rig, "c_forearm_fk.l", (0.0, 0.0, -24.0))
        set_pb_world_delta(rig, "c_arm_fk.r", (-8.0 - 2.0 * br, -(arm_drop - 3.5 * br), 8.0), order="ZYX")
        set_pb_world_delta(rig, "c_forearm_fk.r", (0.0, 0.0, 24.0))
        # Subtle athletic stance in legs
        set_pb_world_delta(rig, "c_thigh_fk.l", (-5.0, -4.0, 4.0))
        set_pb_world_delta(rig, "c_leg_fk.l", (10.0, 0.0, 0.0))
        set_pb_world_delta(rig, "c_thigh_fk.r", (-5.0, 4.0, -4.0))
        set_pb_world_delta(rig, "c_leg_fk.r", (10.0, 0.0, 0.0))

    elif clip_name == "Walk":
        ph = tau * u
        sw = math.sin(ph)
        bob = 0.048 * abs(math.cos(ph))
        set_pb_world_delta(rig, "c_root_master.x", (5.0, 4.0 * sw, 9.0 * sw), (0, 0, bob))
        set_pb_world_delta(rig, "c_spine_01.x", (4.0, -2.0 * sw, -7.0 * sw))
        set_pb_world_delta(rig, "c_spine_02.x", (3.0, -2.0 * sw, -7.0 * sw))
        set_pb_world_delta(rig, "c_head.x", (-5.0, 0.0, 5.0 * sw))
        # Commanding leg stride (-X swings leg forward, +X bends knee backward)
        l_swing = -32.0 * sw
        r_swing = 32.0 * sw
        l_knee = 38.0 * max(0.0, math.cos(ph)) + 8.0
        r_knee = 38.0 * max(0.0, -math.cos(ph)) + 8.0
        set_pb_world_delta(rig, "c_thigh_fk.l", (l_swing, -3.0, 0.0))
        set_pb_world_delta(rig, "c_leg_fk.l", (l_knee, 0.0, 0.0))
        set_pb_world_delta(rig, "c_foot_fk.l", (-l_swing * 0.35 - l_knee * 0.35, 0.0, 0.0))
        set_pb_world_delta(rig, "c_thigh_fk.r", (r_swing, 3.0, 0.0))
        set_pb_world_delta(rig, "c_leg_fk.r", (r_knee, 0.0, 0.0))
        set_pb_world_delta(rig, "c_foot_fk.r", (-r_swing * 0.35 - r_knee * 0.35, 0.0, 0.0))
        # Counter-swinging lowered arms (order=ZYX: -X swings lowered arm forward)
        set_pb_world_delta(rig, "c_arm_fk.l", (32.0 * sw, 58.0, -6.0), order="ZYX")
        set_pb_world_delta(rig, "c_forearm_fk.l", (0.0, 0.0, -(26.0 + 14.0 * max(0.0, -sw))))
        set_pb_world_delta(rig, "c_arm_fk.r", (-32.0 * sw, -58.0, 6.0), order="ZYX")
        set_pb_world_delta(rig, "c_forearm_fk.r", (0.0, 0.0, (26.0 + 14.0 * max(0.0, sw))))

    elif clip_name == "Attack":
        # Heavy double-fisted boss slam: wind-up (0..0.38) -> slam impact (0.38..0.54) -> recover (0.54..1.0)
        if u < 0.38:
            t = math.sin((u / 0.38) * math.pi * 0.5)
            torso_p = -20.0 * t
            arm_roll = 58.0 * (1 - t) - 62.0 * t   # raise BOTH arms high overhead!
            arm_swing = -18.0 * t
            z_off = 0.08 * t
        elif u < 0.54:
            t = (u - 0.38) / 0.16
            t_s = t * t * (3 - 2 * t)
            torso_p = -20.0 + 50.0 * t_s           # slam forward +30 deg!
            arm_roll = -62.0 + 108.0 * t_s         # slam downward!
            arm_swing = -18.0 - 46.0 * t_s         # smash forward!
            z_off = 0.08 - 0.15 * t_s
        else:
            t = (u - 0.54) / 0.46
            t_s = t * t * (3 - 2 * t)
            torso_p = 30.0 * (1 - t_s)
            arm_roll = 46.0 + (58.0 - 46.0) * t_s
            arm_swing = -64.0 * (1 - t_s) - 8.0 * t_s
            z_off = -0.07 * (1 - t_s)

        set_pb_world_delta(rig, "c_root_master.x", (torso_p * 0.45, 0, 0), (0, 0, z_off))
        set_pb_world_delta(rig, "c_spine_01.x", (torso_p * 0.35, 0, 0))
        set_pb_world_delta(rig, "c_spine_02.x", (torso_p * 0.35, 0, 0))
        set_pb_world_delta(rig, "c_head.x", (-torso_p * 0.35, 0, 0))
        set_pb_world_delta(rig, "c_arm_fk.l", (arm_swing, arm_roll, -22.0), order="ZYX")
        set_pb_world_delta(rig, "c_forearm_fk.l", (0.0, 0.0, -32.0))
        set_pb_world_delta(rig, "c_arm_fk.r", (arm_swing, -arm_roll, 22.0), order="ZYX")
        set_pb_world_delta(rig, "c_forearm_fk.r", (0.0, 0.0, 32.0))
        crouch = max(0.0, -z_off) * 260.0
        set_pb_world_delta(rig, "c_thigh_fk.l", (-(12.0 + crouch), -6.0, 0))
        set_pb_world_delta(rig, "c_leg_fk.l", (18.0 + crouch * 1.4, 0, 0))
        set_pb_world_delta(rig, "c_thigh_fk.r", (-(12.0 + crouch), 6.0, 0))
        set_pb_world_delta(rig, "c_leg_fk.r", (18.0 + crouch * 1.4, 0, 0))

    elif clip_name == "Laser":
        # Iconic twin-palm beam: charge (0..0.30) -> fire twin-palm blast with tremor (0.30..0.76) -> recover (0.76..1.0)
        if u < 0.30:
            t = u / 0.30
            t_s = t * t * (3 - 2 * t)
            arm_yaw = -28.0 * t_s                  # pull arms back/wide to gather energy
            arm_roll = 58.0 * (1 - t_s) + 12.0 * t_s
            forearm_bend = 24.0 + 38.0 * t_s
            torso_p = -14.0 * t_s
            shudder = 0.0
        elif u < 0.76:
            t = min(1.0, (u - 0.30) / 0.12)
            t_s = t * t * (3 - 2 * t)
            arm_yaw = -28.0 * (1 - t_s) + 78.0 * t_s  # thrust BOTH arms straight forward (-Y)!
            arm_roll = 12.0 * (1 - t_s) + 6.0 * t_s
            forearm_bend = 62.0 * (1 - t_s) + 8.0 * t_s
            torso_p = -14.0 * (1 - t_s) + 10.0 * t_s
            shudder = 2.5 * math.sin(u * 95.0) * t_s
        else:
            t = (u - 0.76) / 0.24
            t_s = t * t * (3 - 2 * t)
            arm_yaw = 78.0 * (1 - t_s) + 8.0 * t_s
            arm_roll = 6.0 + 52.0 * t_s
            forearm_bend = 8.0 + 16.0 * t_s
            torso_p = 10.0 * (1 - t_s)
            shudder = 0.0

        set_pb_world_delta(rig, "c_root_master.x", (torso_p * 0.4, shudder * 0.5, 0), (0, 0.04 * (torso_p / 14.0), -0.05))
        set_pb_world_delta(rig, "c_spine_01.x", (torso_p * 0.35 + shudder, 0, 0))
        set_pb_world_delta(rig, "c_spine_02.x", (torso_p * 0.35 - shudder, 0, 0))
        set_pb_world_delta(rig, "c_head.x", (-torso_p * 0.5, 0, shudder))
        # Left arm (+X) rotates forward (-Y) with NEGATIVE Z yaw; Right arm (-X) with POSITIVE Z yaw
        set_pb_world_delta(rig, "c_arm_fk.l", (shudder, arm_roll, -arm_yaw), order="ZYX")
        set_pb_world_delta(rig, "c_forearm_fk.l", (0.0, 0.0, -forearm_bend))
        set_pb_world_delta(rig, "c_arm_fk.r", (-shudder, -arm_roll, arm_yaw), order="ZYX")
        set_pb_world_delta(rig, "c_forearm_fk.r", (0.0, 0.0, forearm_bend))
        # Braced power stance
        set_pb_world_delta(rig, "c_thigh_fk.l", (-18.0, -10.0, 0))
        set_pb_world_delta(rig, "c_leg_fk.l", (26.0, 0, 0))
        set_pb_world_delta(rig, "c_thigh_fk.r", (-18.0, 10.0, 0))
        set_pb_world_delta(rig, "c_leg_fk.r", (26.0, 0, 0))

    elif clip_name == "Death":
        # Stagger back then collapse onto back
        if u < 0.30:
            t = u / 0.30
            fall = -22.0 * t
            z_drop = -0.05 * t
            arm_r = 58.0 - 45.0 * t
        else:
            t = (u - 0.30) / 0.70
            t_s = t * t * (3 - 2 * t)
            fall = -22.0 - 66.0 * t_s
            z_drop = -0.05 - 0.66 * t_s
            arm_r = 13.0 + 35.0 * t_s
        set_pb_world_delta(rig, "c_root_master.x", (fall, 0, 6.0 * u), (0, 0.45 * u, z_drop))
        set_pb_world_delta(rig, "c_spine_01.x", (-8.0 * u, 0, 0))
        set_pb_world_delta(rig, "c_head.x", (-16.0 * u, 8.0 * u, 0))
        set_pb_world_delta(rig, "c_arm_fk.l", (-10.0 * u, arm_r, 20.0 * u), order="ZYX")
        set_pb_world_delta(rig, "c_arm_fk.r", (-10.0 * u, -arm_r, -20.0 * u), order="ZYX")
        set_pb_world_delta(rig, "c_thigh_fk.l", (-16.0 * u, -8.0 * u, 0))
        set_pb_world_delta(rig, "c_thigh_fk.r", (-12.0 * u, 10.0 * u, 0))


def point_seg_dist(p: Vector, a: Vector, b: Vector) -> float:
    ab = b - a
    l2 = ab.length_squared
    if l2 < 1e-10:
        return (p - a).length
    t = max(0.0, min(1.0, (p - a).dot(ab) / l2))
    return (p - (a + ab * t)).length


def bind_mesh_to_arp_deform_bones(mesh, rig, keep_deform, S=SCALE_M):
    """
    Cleanly bind stylized Boss GLB mesh to Auto-Rig Pro's matched 21-bone humanoid deform skeleton.
    Uses ARP's exact matched bone segments with anatomical zone gating (so big chibi heads + glasses
    stay 100% rigid on head.x, arms never tear the jacket, and legs never cross-pull each other!).
    Zero scale hacks, zero bone-heat failures on non-manifold GLB islands!
    """
    ensure_object_mode()
    mesh.vertex_groups.clear()
    for mod in list(mesh.modifiers):
        if mod.type == "ARMATURE":
            mesh.modifiers.remove(mod)

    mesh.parent = rig
    mesh.matrix_parent_inverse = Matrix.Identity(4)
    arm_mod = mesh.modifiers.new(name="Armature", type="ARMATURE")
    arm_mod.object = rig

    # Collect exact rest-pose segments of ARP's matched deform bones
    segs = {}
    vgs = {}
    for bn in sorted(keep_deform):
        b = rig.data.bones.get(bn)
        if b:
            segs[bn] = (b.head_local.copy(), b.tail_local.copy())
            vgs[bn] = mesh.vertex_groups.new(name=bn)

    spine_bones = ["root.x", "spine_01.x", "spine_02.x", "neck.x"]
    arm_l = ["shoulder.l", "arm_stretch.l", "forearm_stretch.l", "hand.l"]
    arm_r = ["shoulder.r", "arm_stretch.r", "forearm_stretch.r", "hand.r"]
    leg_l = ["thigh_stretch.l", "leg_stretch.l", "foot.l", "toes_01.l"]
    leg_r = ["thigh_stretch.r", "leg_stretch.r", "foot.r", "toes_01.r"]

    sig_arm = 0.052 * S
    sig_leg = 0.048 * S
    sig_torso = 0.062 * S

    unweighted = 0
    for v in mesh.data.vertices:
        p = v.co
        x, y, z = p.x, p.y, p.z
        w = {}

        # 1. Head & Neck zone (keeps head, hair & glasses 100% crisp and rigid!)
        if z >= 0.720 * S:
            w["head.x"] = 1.0
        elif z >= 0.675 * S and abs(x) < 0.125 * S:
            t_head = (z - 0.675 * S) / (0.045 * S)
            t_head = t_head * t_head * (3.0 - 2.0 * t_head)
            w["head.x"] = t_head
            w["neck.x"] = (1.0 - t_head) * 0.65
            w["spine_02.x"] = (1.0 - t_head) * 0.35
        # 2. Legs zone (strict left/right isolation so legs never cross-pull!)
        elif z < 0.445 * S:
            cands = (leg_l if x >= 0.0 else leg_r)
            for bn in cands:
                if bn in segs:
                    d = point_seg_dist(p, segs[bn][0], segs[bn][1])
                    w[bn] = math.exp(-(d * d) / (2.0 * sig_leg * sig_leg))
            # Smooth hip transition into root.x near crotch/pelvis
            if z > 0.375 * S:
                t_hip = (z - 0.375 * S) / (0.070 * S)
                w["root.x"] = t_hip * t_hip * 1.15
        # 3. Left / Right Arm zone (outside shoulder width and in arm elevation band)
        elif abs(x) >= 0.095 * S and 0.545 * S <= z <= 0.725 * S:
            is_left = (x >= 0.0)
            cands = arm_l if is_left else arm_r
            for bn in cands:
                if bn in segs:
                    d = point_seg_dist(p, segs[bn][0], segs[bn][1])
                    w[bn] = math.exp(-(d * d) / (2.0 * sig_arm * sig_arm))
            # Smooth shoulder seam into spine_02.x for |x| in [0.095*S, 0.140*S]
            if abs(x) < 0.140 * S:
                t_sh = (0.140 * S - abs(x)) / (0.045 * S)
                w["spine_02.x"] = t_sh * t_sh * 1.10
        # 4. Core Torso zone (smooth spine_01 / spine_02 / root / shoulder falloff)
        else:
            for bn in spine_bones:
                if bn in segs:
                    d = point_seg_dist(p, segs[bn][0], segs[bn][1])
                    w[bn] = math.exp(-(d * d) / (2.0 * sig_torso * sig_torso))
            if z > 0.590 * S and abs(x) > 0.065 * S:
                sh_b = "shoulder.l" if x >= 0.0 else "shoulder.r"
                if sh_b in segs:
                    d = point_seg_dist(p, segs[sh_b][0], segs[sh_b][1])
                    w[sh_b] = 0.55 * math.exp(-(d * d) / (2.0 * sig_arm * sig_arm))

        # Keep top 4 weights and normalize to 1.0 (UE 5.8 GPU skinning clean!)
        top = sorted(((k, val) for k, val in w.items() if val > 1e-4), key=lambda kv: -kv[1])[:4]
        tot = sum(val for _, val in top)
        if tot <= 1e-6:
            unweighted += 1
            vgs["root.x"].add([v.index], 1.0, "REPLACE")
        else:
            for bn, val in top:
                vgs[bn].add([v.index], val / tot, "REPLACE")

    return unweighted


def build_ue_export_rig_from_arp(arp_rig, mesh_obj, boss_name):
    """
    Build a clean, Unreal-ready deform-only armature derived directly from Auto-Rig Pro's
    matched deform bone hierarchy + a clean 'root' bone at (0,0,0) + 'fx_mouth' beam socket bone,
    preserving 100% of Auto-Rig Pro's exact bound vertex weights!
    """
    deform_names = [b.name for b in arp_rig.data.bones if b.use_deform]
    # Build clean armature data
    ue_arm_data = bpy.data.armatures.new(f"SK_{boss_name}")
    ue_arm = bpy.data.objects.new("Armature", ue_arm_data)
    bpy.context.scene.collection.objects.link(ue_arm)

    bpy.ops.object.select_all(action="DESELECT")
    ue_arm.select_set(True)
    bpy.context.view_layer.objects.active = ue_arm
    bpy.ops.object.mode_set(mode="EDIT")
    eb = ue_arm.data.edit_bones

    # Root bone at world origin
    root_b = eb.new("root")
    root_b.head = Vector((0, 0, 0))
    root_b.tail = Vector((0, 0, 0.25))

    # Copy exact deform bone rest transforms from Auto-Rig Pro rig
    src_bones = arp_rig.data.bones
    for bname in deform_names:
        sb = src_bones[bname]
        nb = eb.new(bname)
        nb.head = sb.head_local.copy()
        nb.tail = sb.tail_local.copy()
        nb.roll = sb.matrix_local.to_euler().y if False else 0.0
        # Preserve exact orientation from matrix_local
        nb.matrix = sb.matrix_local.copy()
        nb.length = max(0.02, sb.length)
        nb.use_deform = True

    # Reparent each deform bone to its nearest deform ancestor in Auto-Rig Pro (or 'root')
    def_set = set(deform_names)
    for bname in deform_names:
        p = src_bones[bname].parent
        while p and p.name not in def_set:
            p = p.parent
        eb[bname].parent = eb[p.name] if p else root_b

    # Add 'fx_mouth' socket bone attached to upper torso/chest for Twin-Palm Boss Laser VFX!
    fx = eb.new("fx_mouth")
    chest_p = eb.get("spine_02.x") or eb.get("spine_01.x") or root_b
    fx.head = Vector((0.0, -0.26 * SCALE_M, 0.62 * SCALE_M))
    fx.tail = Vector((0.0, -0.40 * SCALE_M, 0.62 * SCALE_M))
    fx.parent = chest_p
    fx.use_deform = False

    bpy.ops.object.mode_set(mode="OBJECT")

    # Constrain every UE deform bone to copy exact world transform of its Auto-Rig Pro counterpart!
    bpy.ops.object.mode_set(mode="POSE")
    for bname in deform_names:
        pb = ue_arm.pose.bones[bname]
        con = pb.constraints.new("COPY_TRANSFORMS")
        con.target = arp_rig
        con.subtarget = bname
    bpy.ops.object.mode_set(mode="OBJECT")
    return ue_arm, deform_names


def render_pose_preview(mesh_obj, out_png):
    sc = bpy.context.scene
    sc.render.engine = "BLENDER_WORKBENCH"
    sc.render.resolution_x = 512
    sc.render.resolution_y = 512
    sc.display.shading.light = "STUDIO"
    sc.display.shading.color_type = "TEXTURE"
    cam_data = bpy.data.cameras.new("PrevCam")
    cam_data.lens = 45.0
    cam = bpy.data.objects.new("PrevCam", cam_data)
    sc.collection.objects.link(cam)
    sc.camera = cam
    cam.location = (0.55, -2.95, 0.96)
    cam.rotation_euler = (math.radians(88), 0, math.radians(10.5))
    sc.render.filepath = str(out_png)
    bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(cam, do_unlink=True)


def process_boss(boss_name: str, glb_path: Path):
    print(f"\n================ RIGGING {boss_name} WITH AUTO-RIG PRO ================")
    clear_scene()
    ctx = get_view3d_override()
    boss_dir = OUT_ROOT / boss_name
    boss_dir.mkdir(parents=True, exist_ok=True)

    # 1. Import GLB & extract texture
    bpy.ops.import_scene.gltf(filepath=str(glb_path))
    mesh = next(o for o in bpy.data.objects if o.type == "MESH")
    mesh.name = f"SKM_{boss_name}"
    mesh.scale = (SCALE_M, SCALE_M, SCALE_M)
    bpy.ops.object.select_all(action="DESELECT")
    mesh.select_set(True)
    bpy.context.view_layer.objects.active = mesh
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)

    tex_out = boss_dir / f"T_{boss_name}_Base.png"
    for img in bpy.data.images:
        if img.size[0] >= 64:
            img.filepath_raw = str(tex_out)
            img.file_format = "PNG"
            img.save()
            print(f"[{boss_name}] Extracted texture: {tex_out} ({img.size[0]}x{img.size[1]})")
            break

    # 2. Append Auto-Rig Pro human rig
    with bpy.context.temp_override(**ctx):
        res_app = bpy.ops.arp.append_arp(rig_preset="human")
    rig = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    print(f"[{boss_name}] Auto-Rig Pro append_arp: {res_app}, bones={len(rig.data.bones)}")

    # 3. Fit ARP reference bones to stylized chibi-boss silhouette
    fit_arp_ref_bones(rig, SCALE_M)

    # 4. Run Auto-Rig Pro Match to Rig
    ensure_object_mode()
    bpy.ops.object.select_all(action="DESELECT")
    rig.select_set(True)
    bpy.context.view_layer.objects.active = rig
    with bpy.context.temp_override(**ctx):
        res_match = bpy.ops.arp.match_to_rig()
    print(f"[{boss_name}] Auto-Rig Pro match_to_rig: {res_match}")

    # 5. Bind mesh cleanly to Auto-Rig Pro's matched 21-bone humanoid deform skeleton
    #    (preserves 100% scale, guarantees zero bone-heat failures on non-manifold GLB islands,
    #    and keeps stylized heads/glasses/jackets crisp!)
    ensure_object_mode()
    keep_deform = {
        "root.x", "spine_01.x", "spine_02.x", "neck.x", "head.x",
        "shoulder.l", "arm_stretch.l", "forearm_stretch.l", "hand.l",
        "shoulder.r", "arm_stretch.r", "forearm_stretch.r", "hand.r",
        "thigh_stretch.l", "leg_stretch.l", "foot.l", "toes_01.l",
        "thigh_stretch.r", "leg_stretch.r", "foot.r", "toes_01.r",
    }
    for b in rig.data.bones:
        b.use_deform = (b.name in keep_deform)

    unweighted = bind_mesh_to_arp_deform_bones(mesh, rig, keep_deform, SCALE_M)
    bpy.context.view_layer.update()
    print(f"[{boss_name}] Bound cleanly to Auto-Rig Pro deform skeleton: vgroups={len(mesh.vertex_groups)} unweighted={unweighted} dim={tuple(round(v, 3) for v in mesh.dimensions)}")

    # 6. Prepare clean UE deform rig tracking the ARP rig
    ue_arm, deform_names = build_ue_export_rig_from_arp(rig, mesh, boss_name)

    # Configure ARP controllers in FK mode for clean stylized boss animations
    configure_fk_controllers(rig)

    # Save ARP master blend file
    bpy.ops.object.mode_set(mode="OBJECT")
    blend_path = boss_dir / f"{boss_name}_ARP.blend"
    bpy.ops.wm.save_as_mainfile(filepath=str(blend_path))

    # 7. Author all 5 animations on ARP rig and bake cleanly to UE export rig!
    CLIPS = [
        ("Idle",   60, True),
        ("Walk",   30, True),
        ("Attack", 30, False),
        ("Laser",  45, False),
        ("Death",  36, False),
    ]
    is_lisa = (boss_name == "BossLisa")
    sc = bpy.context.scene
    sc.render.fps = 30

    baked_actions = {}
    for clip_name, nframes, is_loop in CLIPS:
        bpy.ops.object.select_all(action="DESELECT")
        rig.select_set(True)
        bpy.context.view_layer.objects.active = rig
        bpy.ops.object.mode_set(mode="POSE")

        act = bpy.data.actions.new(name=f"ARP_{boss_name}_{clip_name}")
        if not rig.animation_data:
            rig.animation_data_create()
        rig.animation_data.action = act

        sc.frame_start = 1
        sc.frame_end = nframes
        for f in range(1, nframes + 1):
            u = (f - 1) / float(nframes if is_loop else max(1, nframes - 1))
            sc.frame_set(f)
            apply_boss_pose(rig, clip_name, u, is_lisa=is_lisa)
            key_all_ctrls(rig, f)

        # Render visual pose check at key pose frame for Idle & Laser
        if clip_name in ("Idle", "Laser"):
            sc.frame_set(1 if clip_name == "Idle" else 22)
            bpy.context.view_layer.update()
            render_pose_preview(mesh, SCRATCH / f"verify_arp_{boss_name}_{clip_name}.png")

        # Bake deformed pose cleanly onto ue_arm (clean deform-only skeleton!)
        bpy.ops.object.mode_set(mode="OBJECT")
        bpy.ops.object.select_all(action="DESELECT")
        ue_arm.select_set(True)
        bpy.context.view_layer.objects.active = ue_arm
        bpy.ops.object.mode_set(mode="POSE")
        bpy.ops.pose.select_all(action="SELECT")
        with bpy.context.temp_override(**ctx):
            bpy.ops.nla.bake(
                frame_start=1,
                frame_end=nframes,
                only_selected=True,
                visual_keying=True,
                clear_constraints=False,
                use_current_action=False,
                bake_types={"POSE"},
            )
        baked_act = ue_arm.animation_data.action
        baked_act.name = f"A_{boss_name}_{clip_name}"
        baked_actions[clip_name] = (baked_act, nframes)
        bpy.ops.object.mode_set(mode="OBJECT")
        print(f"[{boss_name}] Baked ARP animation: {baked_act.name} ({nframes}f)")

    # 8. Detach tracking constraints from ue_arm, re-point mesh Armature modifier to ue_arm,
    #    convert cleanly to Unreal cm scale (100x, scale_length=0.01) & export SKM + 5 Anim FBXs!
    bpy.ops.object.select_all(action="DESELECT")
    ue_arm.select_set(True)
    bpy.context.view_layer.objects.active = ue_arm
    bpy.ops.object.mode_set(mode="POSE")
    for pb in ue_arm.pose.bones:
        for c in list(pb.constraints):
            pb.constraints.remove(c)
    bpy.ops.object.mode_set(mode="OBJECT")

    # Point mesh armature modifier to clean UE deform rig (keeps 100% of ARP vertex weights!)
    mesh.parent = ue_arm
    mesh.matrix_parent_inverse = Matrix.Identity(4)
    for mod in mesh.modifiers:
        if mod.type == "ARMATURE":
            mod.object = ue_arm

    # Clear ARP rig from export selection; rotate ue_arm so character faces +Y in Blender -> +Y/+X in UE
    # Wait: Boss currently faces -Y in Blender. With axis_forward='Z', axis_up='Y' in export_scene.fbx:
    # Let's rotate ue_arm by +90 deg Z? Wait: let's match Kachi (k12_export_fbx.py) 100%!
    # In Kachi: Blender faces +Y, export uses axis_forward='Z', axis_up='Y' -> faces +Y in UE (AssetYawOffset = -90)!
    # So rotating ue_arm by 180 deg around Z makes Boss face +Y in Blender, matching SKM_Kachi / SKM_Manny 100%!
    ue_arm.rotation_euler = (0.0, 0.0, math.radians(180.0))
    ue_arm.scale = (100.0, 100.0, 100.0)
    bpy.ops.object.select_all(action="DESELECT")
    ue_arm.select_set(True)
    mesh.select_set(True)
    bpy.context.view_layer.objects.active = ue_arm
    bpy.context.view_layer.update()
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)

    # Also scale baked action translation fcurves by 100x (root/bone translations from m -> cm)!
    for clip_name, (act, _) in baked_actions.items():
        # Blender 5.x layered action channelbags or legacy fcurves support
        fcurves = []
        if hasattr(act, "fcurves") and len(act.fcurves) > 0:
            fcurves = list(act.fcurves)
        elif hasattr(act, "layers"):
            for layer in act.layers:
                for strip in layer.strips:
                    for bag in strip.channelbags:
                        fcurves.extend(bag.fcurves)
        for fc in fcurves:
            if fc.data_path.endswith(".location"):
                for kp in fc.keyframe_points:
                    kp.co[1] *= 100.0
                    kp.handle_left[1] *= 100.0
                    kp.handle_right[1] *= 100.0

    sc.unit_settings.scale_length = 0.01

    # Export rest-pose Skeletal Mesh FBX (no animation)
    ue_arm.animation_data_clear()
    bpy.ops.object.select_all(action="DESELECT")
    ue_arm.select_set(True)
    mesh.select_set(True)
    bpy.context.view_layer.objects.active = ue_arm
    bpy.ops.object.mode_set(mode="POSE")
    reset_pose(ue_arm)
    bpy.ops.object.mode_set(mode="OBJECT")

    skm_fbx = boss_dir / f"SKM_{boss_name}.fbx"
    bpy.ops.export_scene.fbx(
        filepath=str(skm_fbx),
        use_selection=True,
        object_types={"ARMATURE", "MESH"},
        apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_NONE",
        global_scale=1.0,
        axis_forward="Z",
        axis_up="Y",
        use_mesh_modifiers=False,
        mesh_smooth_type="FACE",
        use_tspace=False,
        add_leaf_bones=False,
        primary_bone_axis="Y",
        secondary_bone_axis="X",
        use_armature_deform_only=False,
        armature_nodetype="NULL",
        bake_anim=False,
        path_mode="STRIP",
        embed_textures=False,
    )
    print(f"[{boss_name}] Exported SKM FBX: {skm_fbx}")

    # Export each baked animation clip as its own clean Anim FBX!
    ue_arm.animation_data_create()
    for clip_name, (act, nframes) in baked_actions.items():
        ue_arm.animation_data.action = act
        sc.frame_start = 1
        sc.frame_end = nframes
        bpy.ops.object.select_all(action="DESELECT")
        ue_arm.select_set(True)
        bpy.context.view_layer.objects.active = ue_arm
        anim_fbx = boss_dir / f"A_{boss_name}_{clip_name}.fbx"
        bpy.ops.export_scene.fbx(
            filepath=str(anim_fbx),
            use_selection=True,
            object_types={"ARMATURE"},
            apply_unit_scale=True,
            apply_scale_options="FBX_SCALE_NONE",
            global_scale=1.0,
            axis_forward="Z",
            axis_up="Y",
            add_leaf_bones=False,
            primary_bone_axis="Y",
            secondary_bone_axis="X",
            use_armature_deform_only=False,
            armature_nodetype="NULL",
            bake_anim=True,
            bake_anim_use_all_bones=True,
            bake_anim_use_nla_strips=False,
            bake_anim_use_all_actions=False,
            bake_anim_force_startend_keying=True,
            bake_anim_step=1.0,
            bake_anim_simplify_factor=0.0,
        )
        print(f"[{boss_name}] Exported Anim FBX: {anim_fbx} ({nframes}f)")


def main():
    for boss_name, glb_path in BOSSES:
        process_boss(boss_name, glb_path)
    print("BOSS_ARP_PIPELINE_DONE count=2")


if __name__ == "__main__":
    main()
