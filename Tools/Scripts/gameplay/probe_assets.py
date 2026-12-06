# Probe template assets used by gameplay fallbacks (read-only).
import unreal
def p(*a): print("KWPROBE", *a)
sk = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
p("manny", sk)
if sk:
    for m in sk.materials:
        mi = m.material_interface
        p("  slot", m.material_slot_name, mi.get_path_name() if mi else None)
        if mi:
            try:
                p("   vec params", [str(x) for x in unreal.MaterialEditingLibrary.get_vector_parameter_names(mi)])
                p("   scalar params", [str(x) for x in unreal.MaterialEditingLibrary.get_scalar_parameter_names(mi)])
            except Exception as e:
                p("   err", e)
    p("bounds", sk.get_bounds())
for path in ["/Engine/BasicShapes/BasicShapeMaterial", "/Engine/EngineMaterials/EmissiveMeshMaterial"]:
    mi = unreal.load_asset(path)
    p(path, mi)
    if mi:
        p("   vec params", [str(x) for x in unreal.MaterialEditingLibrary.get_vector_parameter_names(mi)])
abp = unreal.load_asset("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed")
p("abp", abp)
try:
    graphs = unreal.BlueprintEditorLibrary.find_graph(abp, "AnimGraph")
    p("animgraph", graphs)
except Exception as e:
    p("graph err", e)
# check slot via generated class default object
try:
    gen = unreal.load_object(None, "/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C")
    p("gen", gen)
except Exception as e:
    p("gen err", e)
for path in ["/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01","/Game/Variant_Combat/Anims/AM_ComboAttack"]:
    a = unreal.load_asset(path); p(path, a, a.get_play_length() if a else None)
    if a and isinstance(a, unreal.AnimMontage):
        try: p("  slots", [str(t.slot_name) for t in a.get_editor_property("slot_anim_tracks")])
        except Exception as e: p("  slot err", e)
p("kachiwars content", unreal.EditorAssetLibrary.list_assets("/Game/KachiWars", True, False)[:50])
