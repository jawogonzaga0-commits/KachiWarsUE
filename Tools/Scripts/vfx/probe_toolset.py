"""Probe: dump Niagara toolset schema + template asset list (diagnostic, read-only)."""
import json, os, time
import unreal

OUT = r"C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Saved\vfx_probe"
os.makedirs(OUT, exist_ok=True)

R = unreal.ToolsetRegistry
print("registry available", R.is_available())
for n in ["NiagaraToolset_System", "NiagaraToolset_Info", "NiagaraToolset_Component"]:
    print(n, R.is_toolset_registered(n))
try:
    s = R.get_toolset_json_schema(unreal.NiagaraToolset_System)
    open(os.path.join(OUT, "schema_system.json"), "w", encoding="utf-8").write(s)
    print("schema len", len(s))
    s = R.get_toolset_json_schema(unreal.NiagaraToolset_Info)
    open(os.path.join(OUT, "schema_info.json"), "w", encoding="utf-8").write(s)
except Exception as e:
    print("schema err", e)
try:
    allS = R.get_all_toolset_json_schemas()
    open(os.path.join(OUT, "schema_all.json"), "w", encoding="utf-8").write(allS)
except Exception as e:
    print("all schema err", e)

ar = unreal.AssetRegistryHelpers.get_asset_registry()
lines = []
for root in ["/Niagara", "/NiagaraToolsets", "/Engine/BasicShapes", "/Engine/EngineMeshes", "/Engine/Functions/Engine_MaterialFunctions02"]:
    for a in ar.get_assets_by_path(root, recursive=True):
        lines.append(f"{a.asset_class_path.asset_name}\t{a.package_name}")
open(os.path.join(OUT, "assets.txt"), "w", encoding="utf-8").write("\n".join(sorted(lines)))
print("assets", len(lines))
