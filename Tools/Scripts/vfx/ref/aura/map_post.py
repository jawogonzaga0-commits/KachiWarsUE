"""After build_ref: stagger the nine looping pads (KWFXAge) and recolour the last six, so one sheet shows time and recolouring."""
import unreal
COLS = [None] * 3 + [(1.0, 0.22, 0.02)] * 3 + [(0.03, 0.85, 0.10)] * 3
AGES = [2.95, 3.2, 3.45, 2.95, 3.2, 3.45, 2.95, 3.2, 3.45]
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
na = [a for a in eas.get_all_level_actors() if isinstance(a, unreal.NiagaraActor)]
for a in eas.get_all_level_actors():
    if isinstance(a, unreal.PlayerStart):   # its default pawn (a sphere) hid the centre pad
        a.set_actor_location(unreal.Vector(0, 640 * 6, 50), False, False)
na.sort(key=lambda a: (round(a.get_actor_location().y), round(a.get_actor_location().x)))
for a, c, t in zip(na, COLS, AGES):
    co = a.niagara_component
    co.set_editor_property("auto_activate", False)
    a.set_editor_property("tags", [f"KWFXAge={t:.3f}"])
    if c:
        co.set_variable_linear_color("Color", unreal.LinearColor(*c, 1.0))
print("[kwref] aura pads staggered", len(na), unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level())
