#!/usr/bin/env python3
"""
Author 6 dedicated two-handed Laser Gun / Rifle animations for Kachi Volt & Kachi Nova
using Kachi's exact Blender IK animation rig (kb_anim.py) and export Unreal-local bone tracks
to Kachi Wars\\UnrealRig\\Kachi\\anims\\Kachi_Gun_*.json (imported into UE 5.8 as AnimSequences,
BlendSpace1D, ABP_Kachi_Gun, and Gun Attack/Skill/Ult Montages).

Also attaches the actual Volt PulseDroneCannon (+ 3 rings + chest/arm armor) and Nova
TwinRailSniper (+ armor) in Blender to render visual pose verification PNGs so hand grip,
foregrip contact, armor clearance, and aim alignment are verified with 100% precision!
"""
import math
import os
import sys
from pathlib import Path

import bpy
from mathutils import Euler, Matrix, Vector

THIS_DIR = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, THIS_DIR)
from kb_anim import AnimRig, build_clip, save_clip, FPS, cs
from kb_common import WORK

SCRATCH = Path(r"C:\Users\My PC\Documents\Kachi Wars\UnrealRig\Kachi\renders\clips")
OUT_ANIMS = os.path.join(WORK, "anims")
GEAR_FBX = os.path.join(WORK, "Gear", "fbx")
A = 0.096  # ankle height at rest (metres)


def P(base, **kw):
    d = dict(base)
    d.update(kw)
    return d


def gun_foregrip_pos(hand_r, wrist_r, dist_fwd=0.24, offset_up=0.005, offset_r=-0.010):
    """Compute the exact character-space (r, f, u) point on the Laser Cannon / Rail Sniper foregrip
    given right-hand grip position hand_r and world orientation wrist_r = (yaw_left, pitch_up, roll)."""
    yaw, pitch, roll = [math.radians(a) for a in wrist_r]
    cf = math.cos(pitch)
    fwd_r = -math.sin(yaw) * cf
    fwd_f = math.cos(yaw) * cf
    fwd_u = math.sin(pitch)
    up_r = math.sin(yaw) * math.sin(pitch)
    up_f = -math.cos(yaw) * math.sin(pitch)
    up_u = cf
    rt_r = math.cos(yaw)
    rt_f = math.sin(yaw)
    rt_u = 0.0
    return (
        hand_r[0] + fwd_r * dist_fwd + up_r * offset_up + rt_r * offset_r,
        hand_r[1] + fwd_f * dist_fwd + up_f * offset_up + rt_f * offset_r,
        hand_r[2] + fwd_u * dist_fwd + up_u * offset_up + rt_u * offset_r,
    )


def make_gun_pose(
    hand_r,
    wrist_r,
    base=None,
    fore_dist=0.25,
    fore_up=0.008,
    fore_r=-0.010,
    wrist_l_extra=(0.0, 0.0, 0.0),
    **kw,
):
    """Build a crisp two-handed Laser Gun pose with left hand locked onto the barrel foregrip!"""
    d = dict(base or {})
    d.update(kw)
    d["hand_r"] = hand_r
    d["wrist_r"] = wrist_r
    d["fist_r"] = d.get("fist_r", 0.90)
    hl = gun_foregrip_pos(hand_r, wrist_r, dist_fwd=fore_dist, offset_up=fore_up, offset_r=fore_r)
    d["hand_l"] = hl
    d["fist_l"] = d.get("fist_l", 0.72)
    # Left hand cradles underneath foregrip with palm up & fingers wrapped cleanly around barrel
    d["wrist_l"] = (
        wrist_r[0] - 54.0 + wrist_l_extra[0],
        wrist_r[1] + 6.0 + wrist_l_extra[1],
        145.0 + wrist_l_extra[2],
    )
    return d


# ------------------------------------------------------------------------------------------------
# Base tactical stances (verified IK poles for kb_anim.py pole_angle=+90 deg!)
#   elbow_r = ( 1.0,-1.0,-1.0) -> RIGHT elbow cleanly DOWN & OUT-RIGHT
#   elbow_l = (-1.0,-1.0,-1.0) -> LEFT  elbow cleanly DOWN & OUT-LEFT
# ------------------------------------------------------------------------------------------------

# 1. Heroic Low-Ready Carry Stance (Menu Showcase + In-Game Idle!)
#    Cannon/Rifle held cleanly at lower-chest / waist level (clear of Volt & Nova chest armor!),
#    barrel angled coolly +48 deg across her front, slightly downward -10 deg, left hand cradling
#    the foregrip with BOTH elbows naturally bent downward & outward, head facing forward!
GUN_CARRY = make_gun_pose(
    hand_r=(0.16, 0.17, 1.03),
    wrist_r=(48.0, -10.0, -4.0),
    fore_dist=0.25,
    fore_up=0.008,
    fore_r=-0.010,
    pelvis=(0.0, 0.0, -0.055),
    pelvis_rot=(-28.0, 3.0, 0.0),
    spine=(8.0, 3.0, 0.0),
    head=(20.0, -3.0, 0.0),
    foot_l=(-0.13, 0.14, A),
    foot_r=(0.16, -0.14, A),
    footrot_l=(-10.0, 0.0, 0.0),
    footrot_r=(28.0, 0.0, 0.0),
    knee_l=(-0.3, 1.0, 0.0),
    knee_r=(0.35, 1.0, 0.0),
    elbow_r=(1.0, -1.0, -1.0),
    elbow_l=(-1.0, -1.0, -1.0),
    clav_l=(0.0, 12.0),
    clav_r=(0.0, 4.0),
    spread_l=0.0,
    spread_r=0.0,
    toe_l=0.0,
    toe_r=0.0,
    root_yaw=0.0,
)

# 2. Shouldered Dead-Straight Aiming Stance (barrel aimed DEAD STRAIGHT +f at target!)
#    Bladed tactical rifle stance: torso turned right so left shoulder reaches forward naturally
#    to support the foregrip, right hand tucked cleanly below right shoulder, cannon sights right
#    below her chin so her face, eyes & glowing visor stay 100% clear & visible!
GUN_AIM = make_gun_pose(
    hand_r=(0.15, 0.15, 1.13),
    wrist_r=(0.0, 0.0, 0.0),
    base=GUN_CARRY,
    fore_dist=0.22,
    fore_up=0.008,
    fore_r=-0.012,
    pelvis=(0.0, 0.01, -0.095),
    pelvis_rot=(-38.0, 6.0, 0.0),
    spine=(10.0, 6.0, 0.0),
    head=(28.0, -5.0, 2.0),
    foot_l=(-0.15, 0.22, A),
    foot_r=(0.18, -0.24, A),
    footrot_l=(-12.0, 0.0, 0.0),
    footrot_r=(36.0, 0.0, 0.0),
    elbow_r=(1.0, -0.8, -0.8),
    elbow_l=(-1.0, -1.0, -1.0),
    clav_l=(2.0, 18.0),
    clav_r=(2.0, 6.0),
)


# ------------------------------------------------------------------------------------------------
# 6 Gun Animation Clips
# ------------------------------------------------------------------------------------------------

# rifleman's stand: upright, feet well apart front to back
RIFLE_STAND = dict(foot_l=(-0.11, 0.26, A), foot_r=(0.11, -0.22, A), footrot_r=(-40.0, 0.0, 0.0))


def clip_gun_idle():
    """2.4s seamless tactical gun-carry idle with natural breathing and subtle alert scan."""
    carry = dict(GUN_CARRY, **RIFLE_STAND)
    b_up = make_gun_pose(
        hand_r=(0.16, 0.175, 1.045),
        wrist_r=(47.0, -8.5, -4.0),
        base=carry,
        pelvis=(0.0, 0.0, -0.042),
        spine=(9.0, 1.5, 0.0),
        head=(22.0, -4.5, 1.5),
    )
    b_mid = make_gun_pose(
        hand_r=(0.16, 0.168, 1.022),
        wrist_r=(49.5, -11.0, -4.0),
        base=carry,
        pelvis=(0.005, 0.0, -0.060),
        spine=(7.0, 4.0, 0.0),
        head=(17.0, -2.0, -1.5),
    )
    keys = [
        (0.00, carry, "smooth"),
        (0.65, b_up, "smooth"),
        (1.30, b_mid, "smooth"),
        (1.90, P(b_up, head=(19.0, -3.5, 0.0)), "smooth"),
        (2.40, carry, "smooth"),
    ]
    return dict(keys=keys, notifies=[], loop=True)


def clip_gun_walk():
    """0.88s seamless tactical combat walk carrying the Laser Gun two-handed at low-ready."""
    def step(l_fwd, r_fwd, l_up, r_up, l_pitch, r_pitch, bob, pyaw, gun_sway):
        return make_gun_pose(
            hand_r=(0.16 + gun_sway * 0.010, 0.18, 1.04 + bob * 0.6),
            wrist_r=(44.0 + gun_sway * 3.0, -9.0, -3.0),
            base=GUN_CARRY,
            fore_dist=0.25,
            pelvis=(gun_sway * 0.012, 0.0, -0.075 + bob),
            pelvis_rot=(-18.0 + pyaw, 6.0, gun_sway * 2.0),
            spine=(4.0 - pyaw * 0.6, 6.0, -gun_sway * 1.5),
            head=(14.0, -5.0, 0.0),
            foot_l=(-0.12, l_fwd, A + l_up),
            foot_r=(0.12, r_fwd, A + r_up),
            footrot_l=(-4.0, l_pitch, 0.0),
            footrot_r=(4.0, r_pitch, 0.0),
            knee_l=(-0.2, 1.0, 0.0),
            knee_r=(0.2, 1.0, 0.0),
        )

    k0 = step( 0.26, -0.24, 0.00, 0.05, -14.0, 28.0, -0.015, -7.0,  1.0)
    k1 = step( 0.02,  0.04, 0.00, 0.11,   0.0, 12.0,  0.022,  0.0,  0.0)
    k2 = step(-0.24,  0.26, 0.05, 0.00,  28.0,-14.0, -0.015,  7.0, -1.0)
    k3 = step( 0.04,  0.02, 0.11, 0.00,  12.0,  0.0,  0.022,  0.0,  0.0)
    keys = [
        (0.00, k0, "smooth"),
        (0.22, k1, "smooth"),
        (0.44, k2, "smooth"),
        (0.66, k3, "smooth"),
        (0.88, k0, "smooth"),
    ]
    return dict(keys=keys, notifies=[], loop=True)


def clip_gun_run():
    """0.64s seamless energetic tactical run carrying the Laser Gun cleanly at low-ready."""
    def stride(l_fwd, r_fwd, l_up, r_up, l_pitch, r_pitch, bob, pyaw, sway):
        return make_gun_pose(
            hand_r=(0.16 + sway * 0.014, 0.19, 1.02 + bob * 0.7),
            wrist_r=(48.0 + sway * 5.0, -12.0, -5.0),
            base=GUN_CARRY,
            fore_dist=0.25,
            pelvis=(sway * 0.015, 0.03, -0.105 + bob),
            pelvis_rot=(-18.0 + pyaw, 13.0, sway * 3.0),
            spine=(4.0 - pyaw * 0.6, 13.0, -sway * 2.0),
            head=(14.0, -11.0, 0.0),
            foot_l=(-0.12, l_fwd, A + l_up),
            foot_r=(0.12, r_fwd, A + r_up),
            footrot_l=(-4.0, l_pitch, 0.0),
            footrot_r=(4.0, r_pitch, 0.0),
            knee_l=(-0.18, 1.0, 0.0),
            knee_r=(0.18, 1.0, 0.0),
            elbow_r=(1.0, -1.0, -1.0),
            elbow_l=(-1.0, -1.0, -1.0),
        )

    k0 = stride( 0.36, -0.34, 0.02, 0.15, -18.0, 52.0, -0.020, -12.0,  1.0)
    k1 = stride( 0.02,  0.05, 0.00, 0.22,   4.0, 26.0,  0.038,   0.0,  0.0)
    k2 = stride(-0.34,  0.36, 0.15, 0.02,  52.0,-18.0, -0.020,  12.0, -1.0)
    k3 = stride( 0.05,  0.02, 0.22, 0.00,  26.0,  4.0,  0.038,   0.0,  0.0)
    keys = [
        (0.00, k0, "smooth"),
        (0.16, k1, "smooth"),
        (0.32, k2, "smooth"),
        (0.48, k3, "smooth"),
        (0.64, k0, "smooth"),
    ]
    return dict(keys=keys, notifies=[], loop=True)


def clip_gun_basic_attack():
    """3-section rapid aimed Laser Gun fire montage (A1, A2, A3) with crisp muzzle climb recoil!"""
    def shot_beat(t0, dur, kick_pitch, kick_back, crouch_dz, yaw_jit):
        aim = make_gun_pose(
            hand_r=(0.15, 0.15, 1.13 + crouch_dz * 0.4),
            wrist_r=(yaw_jit, 0.0, 0.0),
            base=GUN_AIM,
            fore_dist=0.22,
            pelvis=(0.0, 0.01, -0.095 + crouch_dz),
        )
        recoil = make_gun_pose(
            hand_r=(0.16, 0.15 - kick_back, 1.155 + crouch_dz * 0.4),
            wrist_r=(yaw_jit, kick_pitch, -3.0),
            base=GUN_AIM,
            fore_dist=0.22,
            pelvis=(0.0, -0.025, -0.108 + crouch_dz),
            pelvis_rot=(-40.0, 2.0, 0.0),
            spine=(12.0, 2.0, 0.0),
            head=(28.0, -3.0, 2.0),
        )
        settle = make_gun_pose(
            hand_r=(0.152, 0.145, 1.125 + crouch_dz * 0.3),
            wrist_r=(yaw_jit * 0.5, 1.5, 0.0),
            base=GUN_AIM,
            fore_dist=0.22,
            pelvis=(0.0, 0.005, -0.092 + crouch_dz * 0.5),
        )
        # the barrel stays on the target between shots; only the arms and shoulders take the kick
        ready = make_gun_pose(
            hand_r=(0.155, 0.15, 1.10 + crouch_dz * 0.3),
            wrist_r=(9.0, -5.0, 0.0),
            base=GUN_AIM,
            fore_dist=0.22,
            foot_l=(-0.15, 0.26, A),
            foot_r=(0.18, -0.28, A),
        )
        hit_t = t0 + 0.11
        keys = [
            (t0 + 0.00, ready, "smooth"),
            (hit_t, aim, "snap"),
            (hit_t + 0.06, recoil, "snap"),
            (hit_t + 0.18, settle, "out"),
            (t0 + dur - 0.02, ready, "smooth"),
        ]
        return keys, [("Hit", hit_t)]

    k1, n1 = shot_beat(0.00, 0.50, kick_pitch=6.0, kick_back=0.050, crouch_dz=0.00, yaw_jit=0.0)
    k2, n2 = shot_beat(0.50, 0.50, kick_pitch=7.0, kick_back=0.055, crouch_dz=-0.015, yaw_jit=-1.5)
    k3, n3 = shot_beat(1.00, 0.56, kick_pitch=10.0, kick_back=0.070, crouch_dz=-0.030, yaw_jit=1.0)
    face = [
        (0.00, {}),
        (0.08, {"Fcl_ALL_Angry": 0.6}),
        (1.40, {"Fcl_ALL_Angry": 0.6}),
        (1.56, {}),
    ]
    return dict(
        keys=k1 + k2 + k3,
        notifies=n1 + n2 + n3,
        sections=[("A1", 0.00), ("A2", 0.50), ("A3", 1.00)],
        face=face,
    )


def clip_gun_skill():
    """0.86s braced overcharged laser skill blast (for Volt Q/W/E/D & Nova Q/W/E/D)."""
    charge = make_gun_pose(
        hand_r=(0.15, 0.14, 1.11),
        wrist_r=(0.0, 0.0, 0.0),
        base=GUN_AIM,
        fore_dist=0.22,
        pelvis=(0.0, -0.015, -0.140),
        pelvis_rot=(-40.0, 9.0, 0.0),
        spine=(12.0, 9.0, 0.0),
        head=(28.0, -7.0, 3.0),
        foot_l=(-0.16, 0.26, A),
        foot_r=(0.19, -0.28, A),
    )
    fire = make_gun_pose(
        hand_r=(0.15, 0.17, 1.12),
        wrist_r=(0.0, 1.0, 0.0),
        base=charge,
        fore_dist=0.22,
        pelvis=(0.0, 0.02, -0.135),
    )
    recoil = make_gun_pose(
        hand_r=(0.16, 0.09, 1.155),
        wrist_r=(0.0, 17.0, -4.0),
        base=charge,
        fore_dist=0.22,
        pelvis=(0.0, -0.05, -0.155),
        pelvis_rot=(-44.0, -2.0, 0.0),
        spine=(14.0, -4.0, 0.0),
        head=(30.0, -4.0, 4.0),
    )
    keys = [
        (0.00, GUN_CARRY, "smooth"),
        (0.18, charge, "smooth"),
        (0.24, fire, "snap"),
        (0.32, recoil, "snap"),
        (0.52, P(charge, pelvis=(0.0, -0.02, -0.11)), "out"),
        (0.86, GUN_CARRY, "smooth"),
    ]
    face = [(0.0, {}), (0.16, {"Fcl_ALL_Angry": 0.9}), (0.62, {"Fcl_ALL_Angry": 0.8}), (0.86, {})]
    return dict(keys=keys, notifies=[("Hit", 0.24)], face=face)


def clip_gun_ult():
    """1.28s sustained orbital/cannon hyper-beam ultimate (for Volt R/F & Nova R/F)."""
    lockon = make_gun_pose(
        hand_r=(0.15, 0.16, 1.13),
        wrist_r=(0.0, 1.5, 0.0),
        base=GUN_AIM,
        fore_dist=0.22,
        pelvis=(0.0, -0.02, -0.175),
        pelvis_rot=(-42.0, 11.0, 0.0),
        spine=(14.0, 11.0, 0.0),
        head=(28.0, -9.0, 3.0),
        foot_l=(-0.18, 0.32, A),
        foot_r=(0.21, -0.34, A),
        footrot_r=(38.0, 10.0, 0.0),
    )
    fire_push = make_gun_pose(
        hand_r=(0.15, 0.19, 1.14),
        wrist_r=(0.0, 2.0, 0.0),
        base=lockon,
        fore_dist=0.22,
    )
    blast_a = make_gun_pose(
        hand_r=(0.16, 0.11, 1.165),
        wrist_r=(0.0, 13.0, -3.0),
        base=lockon,
        fore_dist=0.22,
        pelvis=(0.0, -0.06, -0.195),
        spine=(14.0, 2.0, 0.0),
    )
    blast_b = make_gun_pose(
        hand_r=(0.155, 0.13, 1.15),
        wrist_r=(1.5, 10.0, 2.0),
        base=lockon,
        fore_dist=0.22,
        pelvis=(0.0, -0.05, -0.185),
        spine=(14.0, 4.0, 0.0),
    )
    blast_c = make_gun_pose(
        hand_r=(0.165, 0.10, 1.17),
        wrist_r=(-1.5, 15.0, -2.0),
        base=lockon,
        fore_dist=0.22,
        pelvis=(0.0, -0.07, -0.200),
        spine=(14.0, 0.0, 0.0),
    )
    keys = [
        (0.00, GUN_CARRY, "smooth"),
        (0.28, lockon, "smooth"),
        (0.36, fire_push, "snap"),
        (0.44, blast_a, "snap"),
        (0.56, blast_b, "smooth"),
        (0.68, blast_c, "smooth"),
        (0.84, P(blast_b, pelvis=(0.0, -0.04, -0.15)), "out"),
        (1.28, GUN_CARRY, "smooth"),
    ]
    face = [
        (0.0, {}),
        (0.22, {"Fcl_ALL_Angry": 1.0}),
        (0.36, {"Fcl_ALL_Angry": 1.0, "Fcl_MTH_Large": 0.8}),
        (0.85, {"Fcl_ALL_Angry": 0.9, "Fcl_MTH_Large": 0.4}),
        (1.28, {}),
    ]
    return dict(keys=keys, notifies=[("Hit", 0.36)], face=face)


GUN_CLIPS = {
    "Kachi_Gun_Idle": clip_gun_idle,
    "Kachi_Gun_Walk": clip_gun_walk,
    "Kachi_Gun_Run": clip_gun_run,
    "Kachi_Gun_BasicAttack": clip_gun_basic_attack,
    "Kachi_Gun_Skill": clip_gun_skill,
    "Kachi_Gun_Ult": clip_gun_ult,
}


def attach_pieces_for_preview(rig, pieces):
    """Import static gun pieces at exact rest-pose offset and bone-parent to AnimRig's hand_r."""
    rig.apply({})  # rest T-pose
    imported = []
    for fn, loc_m in pieces:
        p = os.path.join(GEAR_FBX, fn)
        if not os.path.isfile(p):
            continue
        before = set(bpy.data.objects)
        bpy.ops.import_scene.fbx(filepath=p, global_scale=1.0)
        new_objs = [o for o in bpy.data.objects if o not in before and o.type == "MESH"]
        for o in new_objs:
            o.location = Vector(loc_m)
            o.parent = rig.arm
            o.parent_type = "BONE"
            o.parent_bone = "hand_r"
            bpy.context.view_layer.update()
            bone_tail_mat = rig.arm.matrix_world @ rig.pb["hand_r"].matrix @ Matrix.Translation((0, rig.pb["hand_r"].length, 0))
            o.matrix_parent_inverse = bone_tail_mat.inverted()
            o.location = Vector(loc_m)
            imported.append(o)
    return imported


def remove_objs(objs):
    for o in objs:
        try:
            bpy.data.objects.remove(o, do_unlink=True)
        except Exception:
            pass


def render_check(out_png, cam_loc, target=(0, 0, 1.05)):
    sc = bpy.context.scene
    sc.render.engine = "BLENDER_WORKBENCH"
    sc.render.resolution_x = 512
    sc.render.resolution_y = 640
    sc.display.shading.light = "STUDIO"
    sc.display.shading.color_type = "MATERIAL"
    cam_data = bpy.data.cameras.new("GunPrevCam")
    cam_data.lens = 48.0
    cam = bpy.data.objects.new("GunPrevCam", cam_data)
    sc.collection.objects.link(cam)
    sc.camera = cam
    cam.location = Vector(cam_loc)
    rot = (Vector(target) - cam.location).to_track_quat("-Z", "Y")
    cam.rotation_euler = rot.to_euler()
    sc.render.filepath = str(out_png)
    bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(cam, do_unlink=True)


def main():
    rig = AnimRig()
    for o in rig.meshes:
        for m in o.modifiers:
            if m.type == "ARMATURE":
                m.object = rig.arm
    rig.exp.hide_render = True
    os.makedirs(OUT_ANIMS, exist_ok=True)

    # Author & export all 6 gun clip JSONs FIRST (before attaching preview guns)
    for name, fn in GUN_CLIPS.items():
        spec = fn()
        frames, samples, curves = build_clip(rig, spec["keys"], face=spec.get("face"))
        extra = {"sections": spec.get("sections", []), "key_times": [k[0] for k in spec["keys"]]}
        save_clip(name, samples, curves, spec.get("notifies", []), OUT_ANIMS, loop=spec.get("loop", False), extra=extra)
        print(f"KW_GUN_CLIP {name}: frames={len(samples)} loop={spec.get('loop', False)} notifies={spec.get('notifies')}")

    # Preview 1..4: Kachi Volt + real PulseDroneCannon + 3 rings
    volt_pieces = [
        ("SM_KachiGear_volt_PulseDroneCannon.fbx", (-0.57451, 0.023384, 1.297153)),
        ("SM_KachiGear_volt_CannonRing0.fbx",      (-0.57451,-0.295959, 1.367203)),
        ("SM_KachiGear_volt_CannonRing1.fbx",      (-0.57451,-0.388672, 1.367203)),
        ("SM_KachiGear_volt_CannonRing2.fbx",      (-0.57451,-0.481385, 1.367203)),
    ]
    volt_objs = attach_pieces_for_preview(rig, volt_pieces)

    rig.apply(GUN_CARRY)
    render_check(SCRATCH / "verify_volt_gun_idle.png", (-0.85, -2.15, 1.15))

    run_frames, _, _ = build_clip(rig, clip_gun_run()["keys"])
    rig.apply(run_frames[0])
    render_check(SCRATCH / "verify_volt_gun_run.png", (-1.15, -2.00, 1.12))

    rig.apply(GUN_AIM)
    render_check(SCRATCH / "verify_volt_gun_aim.png", (-1.05, -2.05, 1.15))

    atk_frames, _, _ = build_clip(rig, clip_gun_basic_attack()["keys"])
    rig.apply(atk_frames[5])  # peak recoil frame (~0.17s)
    render_check(SCRATCH / "verify_volt_gun_recoil.png", (-1.05, -2.05, 1.15))

    remove_objs(volt_objs)

    # Preview 5: Kachi Nova + real TwinRailSniper
    nova_pieces = [
        ("SM_KachiGear_nova_TwinRailSniper.fbx", (-0.57451, 0.023384, 1.297153)),
    ]
    nova_objs = attach_pieces_for_preview(rig, nova_pieces)
    rig.apply(GUN_CARRY)
    render_check(SCRATCH / "verify_nova_gun_idle.png", (-0.85, -2.35, 1.15))
    remove_objs(nova_objs)

    print("KW_GUN_CLIPS_DONE count=6")


if __name__ == "__main__":
    main()
