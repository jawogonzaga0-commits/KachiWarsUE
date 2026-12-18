"""After build_ref (sig_* keys): arena-like bright floor + arena sun strength, pawn moved off the pads, optional recolour.
A file 'hue.txt' next to this script ("r g b" linear) recolours every pad (second-hue check)."""
import os
import unreal
HERE = os.path.dirname(os.path.abspath(__file__))
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
floor = unreal.load_asset("/Game/KachiWars/Environment/Materials/Instances/MI_KW_TacFloor_Navy")
hue = None
hp = os.path.join(HERE, "hue.txt")
if os.path.exists(hp):
    hue = [float(v) for v in open(hp).read().split()[:3]]
for a in eas.get_all_level_actors():
    if isinstance(a, unreal.PlayerStart):
        a.set_actor_location(unreal.Vector(0, 30000, 50), False, False)
    elif isinstance(a, unreal.DirectionalLight):
        a.light_component.set_editor_property("intensity", 4.6)
        a.set_actor_rotation(unreal.Rotator(0, -50, -134), False)
    elif isinstance(a, unreal.StaticMeshActor) and floor:
        smc = a.static_mesh_component
        if smc.static_mesh and smc.static_mesh.get_name() == "Plane" and a.get_actor_scale3d().x > 50:
            smc.set_material(0, floor)
    elif isinstance(a, unreal.NiagaraActor) and hue:
        a.niagara_component.set_variable_linear_color("Color", unreal.LinearColor(*hue, 1.0))
print("[kwref] sig map_post", HERE, "hue", hue, unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level())
