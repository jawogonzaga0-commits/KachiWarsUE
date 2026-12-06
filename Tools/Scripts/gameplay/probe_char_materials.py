# Read-only probe: list material parameters of the Kachi / GpuMonster / robot materials (gameplay content layer).
import unreal

paths = [
    "/Game/KachiWars/Characters/Kachi/Materials/M_Kachi_Character",
    "/Game/KachiWars/Characters/Kachi/Materials/MI_Kachi_Shirt",
    "/Game/KachiWars/Characters/Kachi/Materials/MI_Kachi_Hair",
    "/Game/KachiWars/Characters/GpuMonster/Materials/MI_GpuMonster",
    "/Game/KachiWars/Characters/MinionRobot/Materials/MI_MinionRobot",
]
mel = unreal.MaterialEditingLibrary
for p in paths:
    a = unreal.load_asset(p)
    if not a:
        print("KWPROBE missing", p)
        continue
    try:
        vs = mel.get_vector_parameter_names(a)
        ss = mel.get_scalar_parameter_names(a)
        print("KWPROBE", p, "vectors=", [str(v) for v in vs], "scalars=", [str(s) for s in ss])
    except Exception as e:
        print("KWPROBE err", p, e)
for p in ["/Game/KachiWars/Characters/GpuMonster/SKM_GpuMonster", "/Game/KachiWars/Characters/Kachi/SKM_Kachi"]:
    m = unreal.load_asset(p)
    if m:
        b = m.get_bounds()
        print("KWPROBE bounds", p, b.origin, b.box_extent, [str(x.material_slot_name) for x in m.materials])
for p in ["/Game/KachiWars/Characters/GpuMonster/AM_GpuMonster_Attack"]:
    m = unreal.load_asset(p)
    if m:
        print("KWPROBE montage", p, m.get_play_length(), [ (n.notify_name if hasattr(n,'notify_name') else str(n)) for n in m.get_editor_property('notifies')])
print("KWPROBE DONE")
