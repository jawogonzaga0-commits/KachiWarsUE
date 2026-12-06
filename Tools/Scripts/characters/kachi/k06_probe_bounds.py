# Probe: SKM_Kachi bounds vs Manny (gameplay scales the mesh by TargetHeight / bounds height).
import unreal
for p in ("/Game/KachiWars/Characters/Kachi/SKM_Kachi", "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"):
    m = unreal.load_asset(p)
    b = m.get_bounds()
    print("KW", p, "origin", b.origin, "extent", b.box_extent, "radius", b.sphere_radius)
    ib = m.get_imported_bounds()
    print("KW   imported", ib.origin, ib.box_extent)
    for prop in ("positive_bounds_extension", "negative_bounds_extension"):
        try:
            print("KW  ", prop, m.get_editor_property(prop))
        except Exception as e:
            print("KW  ", prop, "n/a", e)
