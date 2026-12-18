"""After build_ref: move the PlayerStart (its default pawn is a sphere) behind the contact-sheet camera so it hides no pad."""
import unreal
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for a in eas.get_all_level_actors():
    if isinstance(a, unreal.PlayerStart):
        a.set_actor_location(unreal.Vector(0, 2000 * 6, 50), False, False)
print("[kwref] airbending pawn moved", unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level())
