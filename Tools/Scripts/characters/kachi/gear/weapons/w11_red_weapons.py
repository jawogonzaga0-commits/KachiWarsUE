# Bright red weapons (user request, 2026-12-17): Kachi Blaze's claw gauntlets and Kachi Ignis's Treasure Blade.
# Run with plain Python after w10 (writes T_..._D_red.png), then kw_run.ps1 py <this file> to import only those textures.
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from weapon_defs import OUT
RED = {"CelestialClaw": (30, .6, .1), "TreasureBlade": (45, .36, .22)}       # weapon: (darkest red, curve: lower = brighter, SelfLight of the material)
png = lambda w, end="": f"{OUT}/T_KachiWeapon_{w}_D{end}.png"
try:
    import unreal
except ImportError:
    import numpy as np
    from PIL import Image
    for w in RED:
        im = np.asarray(Image.open(png(w)).convert("RGBA")).astype(float)
        rgb = im[..., :3] / 255
        light = rgb @ [.3, .59, .11]
        light = np.clip(light / np.percentile(light, 97), 0, 1)
        red = np.stack([RED[w][0] + (255 - RED[w][0]) * light ** RED[w][1], 4 + 26 * light ** 2, 6 + 28 * light ** 2], -1)
        top = rgb.max(-1)
        gem = np.clip(((top - rgb.min(-1)) / np.maximum(top, 1e-3) - .6) * 6, 0, 1) * np.clip((top - .7) * 6, 0, 1)      # the blade's glowing orange studs stay
        red = red * (1 - gem[..., None]) + im[..., :3] * gem[..., None]
        Image.fromarray(np.dstack([red, im[..., 3]]).clip(0, 255).astype("uint8"), "RGBA").save(png(w, "_red"))
else:
    R = "/Game/KachiWars/Characters/Kachi/Gear/Weapons"
    for w in RED:
        name = f"T_KachiWeapon_{w}_D"
        t = unreal.AssetImportTask()
        for k, v in dict(filename=png(w, "_red"), destination_path=R, destination_name=name, automated=True, replace_existing=True, save=False).items():
            t.set_editor_property(k, v)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
        tx = unreal.load_asset(f"{R}/{name}")
        tx.set_editor_property("srgb", True)
        tx.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_CHARACTER)
        unreal.EditorAssetLibrary.save_asset(tx.get_path_name(), False)
        mi = unreal.load_asset(f"{R}/MI_KachiWeapon_{w}")
        unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(mi, "SelfLight", RED[w][2])
        unreal.MaterialEditingLibrary.update_material_instance(mi)
        unreal.EditorAssetLibrary.save_asset(mi.get_path_name(), False)
        print("KWW red", name, tx.blueprint_get_size_x(), tx.blueprint_get_size_y())
