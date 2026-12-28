# Imports the Effekseer skill effects used by the heroes into /Game/KachiWars/EffekseerVFX/<Folder>/{Texture,Model,<Effect>}.
#   kw_run.ps1 py <this file> -ScriptArgs "<folder of the effect library> [Folder ...]"     (names: import only these folders)
# The list of effects is read from Source/KachiWars/Moba/KWSkillEffects.cpp, so a new row there is all it takes.
import os, re, sys, unreal
SRC = sys.argv[1].replace("%20", " ") if len(sys.argv) > 1 else "E:/Jawo Game Creation/Vfx"
ONLY = sys.argv[2:]
ROOT = "/Game/KachiWars/EffekseerVFX"
code = open(os.path.join(unreal.Paths.project_dir(), "Source/KachiWars/Moba/KWSkillEffects.cpp"), encoding="utf-8").read()
EFFECTS = sorted(set(re.findall(r'EFK\("([A-Za-z_]+/[A-Za-z_]+)"\)', code)))
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.EditorAssetLibrary
bad = 0

def task(path, dest, factory=None):
    t = unreal.AssetImportTask()
    t.filename, t.destination_path, t.automated, t.replace_existing, t.save = path, dest, True, True, False
    if factory:
        t.factory = factory
    return t

for folder in sorted({e.split("/")[0] for e in EFFECTS}):
    if ONLY and folder not in ONLY:
        continue
    base, dest = f"{SRC}/{folder}", f"{ROOT}/{folder}"
    # textures and models first: the effect looks them up while it is imported
    jobs = [task(f"{base}/Texture/{f}", dest + "/Texture", unreal.TextureFactory()) for f in os.listdir(base + "/Texture") if f.lower().endswith(".png")]
    if os.path.isdir(base + "/Model"):
        jobs += [task(f"{base}/Model/{f}", dest + "/Model") for f in os.listdir(base + "/Model") if f.endswith(".efkmodel")]
    tools.import_asset_tasks(jobs)
    for j in jobs:
        for p in j.imported_object_paths:
            a = unreal.load_asset(p)
            if isinstance(a, unreal.Texture2D):
                a.set_editor_property("never_stream", True)      # a late mip would show as a blurry flash
                a.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_EFFECTS)
                a.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)      # blue pictures are taken for normal maps
                a.set_editor_property("srgb", True)
            lib.save_asset(p, only_if_is_dirty=False)
    names = [e.split("/")[1] for e in EFFECTS if e.split("/")[0] == folder]
    jobs = [task(f"{base}/{n}.efkefc", dest) for n in names]
    tools.import_asset_tasks(jobs)
    for n in names:
        a = unreal.load_asset(f"{dest}/{n}")
        if not a:
            print("MISSING", folder, n); bad += 1; continue
        a.set_editor_property("scale", 100.0)      # the effects are drawn in metres
        tex = list(a.get_editor_property("color_textures")) + list(a.get_editor_property("distortion_textures"))
        mdl = list(a.get_editor_property("models"))
        lost = sum(x is None for x in tex) + sum(x is None for x in mdl)
        bad += lost
        lib.save_loaded_asset(a, only_if_is_dirty=False)
        print("ok" if not lost else "LOST %d" % lost, folder, n, "textures", len(tex), "models", len(mdl))
print("KWEffekseerImport:", len(EFFECTS), "effects in the table,", bad, "problems")
