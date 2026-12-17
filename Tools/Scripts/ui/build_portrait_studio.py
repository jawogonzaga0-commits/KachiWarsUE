"""Build /Game/KachiWars/Characters/Test/L_PortraitStudio: dedicated 3D portrait studio (27 heroes).
Each Kachi class gets an isolated studio booth (1400 cm spacing) with:
  - dark navy studio backdrop wall (MI_KW_SideBay_Navy)
  - 3-point portrait studio lighting (warm front key + cool soft fill + class-colored rim light)
  - AKWClassShowcaseCharacter equipped with full 3D class armor, head gear, eye shades/visors, halos, horns, pauldrons
Captured in one pass via:
  kw_run.ps1 shot /Game/KachiWars/Characters/Test/L_PortraitStudio <dummy.png> -Seconds 4 -Res 512x512 -GameArgs "-KWPortraitDir=<dir>"
"""
import os, sys
sys.path.insert(0, r"C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\characters\kachi\common")
import unreal
import kc_stage as S

LEVEL = "/Game/KachiWars/Characters/Test/L_PortraitStudio"

# (class_id, height_cm, class_accent_rgb_0_255, team_rgb_linear)
CLASSES = [
    ("kachi",     266, (255,  70,  75), (0.62, 0.015, 0.015)),
    ("ryuji",     266, (235,  45,  85), (0.62, 0.010, 0.045)),
    ("aegis",     282, ( 60, 175, 255), (0.02, 0.24,  0.65)),
    ("seraphina", 258, (255, 205,  60), (0.85, 0.52,  0.03)),
    ("vex",       264, (170,  95, 255), (0.28, 0.06,  0.85)),
    ("nova",      262, ( 45, 165, 255), (0.02, 0.28,  0.80)),
    ("kage",      258, (180,  70, 255), (0.32, 0.03,  0.75)),
    ("freya",     264, ( 40, 230, 255), (0.01, 0.55,  0.85)),
    ("ignis",     282, (255, 115,  30), (0.88, 0.16,  0.01)),
    ("volt",      266, (  0, 235, 255), (0.00, 0.65,  0.88)),
    ("titan",     288, ( 16, 225, 145), (0.04, 0.72,  0.42)),
    ("brutus",    284, (255,  46,  99), (0.78, 0.04,  0.22)),
    # 2026-12 heroes
    ("reaper",     266, (185,  28,  28), (0.49, 0.01, 0.01)),
    ("vanguard",   266, (255, 106,  42), (1.00, 0.14, 0.02)),
    ("havoc",      266, (132, 163,  50), (0.23, 0.37, 0.03)),
    ("azure",      266, ( 37,  99, 235), (0.01, 0.12, 0.84)),
    ("shogun",     266, (220,  38,  38), (0.72, 0.02, 0.02)),
    ("sylvan",     266, ( 34, 197,  94), (0.01, 0.57, 0.11)),
    ("glacia",     266, (125, 211, 252), (0.21, 0.66, 0.97)),
    ("nightshade", 266, (124,  58, 237), (0.20, 0.04, 0.85)),
    ("tigra",      266, (249, 115,  22), (0.95, 0.17, 0.00)),
    ("maverick",   266, (212, 160,  23), (0.67, 0.36, 0.01)),
    ("pulsar",     266, ( 34, 211, 238), (0.01, 0.66, 0.86)),
    ("stella",     266, ( 59, 130, 246), (0.04, 0.23, 0.92)),
    ("ember",      266, (251, 146,  60), (0.97, 0.29, 0.04)),
    ("jade",       266, ( 16, 185, 129), (0.00, 0.49, 0.22)),
    ("raven",      266, (167, 139, 250), (0.39, 0.26, 0.96)),
]
# -ScriptArgs "reaper jade ..." builds the studio with only those heroes; no argument = all 27.
ONLY = [a for a in sys.argv[1:] if a in [c[0] for c in CLASSES]]
CLASSES = [c for c in CLASSES if not ONLY or c[0] in ONLY]
ROWS = unreal.DataTableFunctionLibrary.get_data_table_row_names(unreal.load_asset("/Game/KachiWars/Characters/Kachi/Gear/DT_KachiClassGear"))
print("KWPORTRAIT gear rows", [str(r) for r in ROWS])      # gear=False would also drop the class body; a hero without a row wears kachi's default gauntlets

S.fresh_level(LEVEL)
S.stage(floor_scale=200, expo=1.15, dark=True)

# Turn down default harsh sky/sun slightly so our studio 3-point portrait rigs drive the look cleanly
for a in S.eas.get_all_level_actors():
    if isinstance(a, unreal.DirectionalLight):
        a.light_component.set_editor_property("intensity", 0.65)
        a.set_actor_rotation(unreal.Rotator(roll=0, pitch=-32, yaw=125), False)
    elif isinstance(a, unreal.SkyLight):
        a.light_component.set_editor_property("intensity", 0.55)

backdrop_mesh = unreal.load_asset("/Engine/BasicShapes/Cube")
backdrop_mat = unreal.load_asset("/Game/KachiWars/Environment/Materials/Instances/MI_KW_SideBay_Navy")
if not backdrop_mat:
    backdrop_mat = unreal.load_asset("/Game/KachiWars/Environment/Materials/Instances/MI_KW_Metal_Navy")

SPACING = 720.0      # 27 booths must stay inside +-100 m: the stage is black beyond it
for i, (cid, h, acc_rgb, team_lin) in enumerate(CLASSES):
    x = (i - (len(CLASSES) - 1) * 0.5) * SPACING

    # 1. Character facing -Y with slight dynamic 3/4 turn (-98 deg) so visors, eye shades, helmets, horns, halos pop
    S.showcase(cid, (x, 0, 0), yaw=-98.0, height=h, team=team_lin, gear=True,
               pose_anim="/Game/KachiWars/Characters/Kachi/Anims/Retargeted/MM_Idle", pose_time=0.5)   # arms down: the fighting idles put weapons in front of the face

    # 2. Clean dark-navy studio backdrop wall behind the character (+Y = 175 cm)
    wall = S.spawn(unreal.StaticMeshActor, (x, 195.0, 200.0), (0, 0, 0))
    wall.set_actor_scale3d(unreal.Vector(6.5, 0.25, 5.2))
    wall.static_mesh_component.set_static_mesh(backdrop_mesh)
    wall.static_mesh_component.set_material(0, backdrop_mat)
    wall.static_mesh_component.set_editor_property("cast_shadow", False)
    wall.set_actor_label(f"Backdrop_{cid}")

    head_z = h * 0.85

    # 3. Soft front-left warm key light (illuminates face, eyes, helmet front, armor cleanly)
    key = S.spawn(unreal.RectLight, (x - 105.0, -210.0, head_z + 45.0), (0, -14.0, 66.0))
    key.light_component.set_editor_property("intensity", 9.0)
    key.light_component.set_editor_property("source_width", 190.0)
    key.light_component.set_editor_property("source_height", 190.0)
    key.light_component.set_editor_property("attenuation_radius", 650.0)
    key.light_component.set_editor_property("light_color", unreal.Color(r=255, g=248, b=242, a=255))
    key.light_component.set_editor_property("cast_shadows", False)
    key.set_actor_label(f"KeyLight_{cid}")

    # 4. Soft front-right cool fill light (preserves detail in dark visors, eye shades, helmets, hoods)
    fill = S.spawn(unreal.PointLight, (x + 125.0, -185.0, head_z + 10.0))
    fill.light_component.set_editor_property("intensity", 3.6)
    fill.light_component.set_editor_property("attenuation_radius", 580.0)
    fill.light_component.set_editor_property("source_radius", 60.0)
    fill.light_component.set_editor_property("light_color", unreal.Color(r=185, g=225, b=255, a=255))
    fill.light_component.set_editor_property("cast_shadows", False)
    fill.set_actor_label(f"FillLight_{cid}")

    # 5. Signature class-colored rim / backdrop halo light behind head & shoulders
    rim = S.spawn(unreal.PointLight, (x + 70.0, 125.0, head_z + 25.0))
    rim.light_component.set_editor_property("intensity", 7.5)
    rim.light_component.set_editor_property("attenuation_radius", 520.0)
    rim.light_component.set_editor_property("source_radius", 45.0)
    rim.light_component.set_editor_property("light_color", unreal.Color(r=acc_rgb[0], g=acc_rgb[1], b=acc_rgb[2], a=255))
    rim.light_component.set_editor_property("cast_shadows", False)
    rim.set_actor_label(f"RimLight_{cid}")

    # 6. Subtle opposite back-edge rim light to silhouette both sides of hair/headgear
    rim2 = S.spawn(unreal.PointLight, (x - 85.0, 120.0, head_z + 15.0))
    rim2.light_component.set_editor_property("intensity", 3.5)
    rim2.light_component.set_editor_property("attenuation_radius", 460.0)
    rim2.light_component.set_editor_property("source_radius", 40.0)
    rim2.light_component.set_editor_property("light_color", unreal.Color(r=80, g=210, b=255, a=255))
    rim2.light_component.set_editor_property("cast_shadows", False)
    rim2.set_actor_label(f"RimLight2_{cid}")

S.save()
print("KWPORTRAIT DONE built", LEVEL)
