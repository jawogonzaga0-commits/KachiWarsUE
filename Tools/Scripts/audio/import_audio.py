# Imports all 151 Kachi Wars audio WAVs (SFX, Synth, Announcer, Looping BGM, 10x8 Tagalog Kachi Voices)
# into /Game/KachiWars/Audio/... as USoundWave assets.
# Re-runnable: replaces existing assets. Run via: Tools/kw_run.ps1 py <this file>
import os
import unreal

ROOT = os.path.join(unreal.Paths.project_dir(), "SourceArt", "Audio")
HERO_IDS = ["kachi", "ryuji", "aegis", "seraphina", "vex", "nova", "kage", "freya", "ignis", "volt"]

JOBS = [
    ("SFX", "/Game/KachiWars/Audio/SFX", False),
    ("Announcer", "/Game/KachiWars/Audio/Announcer", False),
    ("Music", "/Game/KachiWars/Audio/Music", True),
]
for hid in HERO_IDS:
    JOBS.append((os.path.join("Voices", hid), f"/Game/KachiWars/Audio/Voices/{hid}", False))

tools = unreal.AssetToolsHelpers.get_asset_tools()
counts = {"sfx": 0, "ann": 0, "bgm": 0, "voices": 0, "failed": 0}

for sub, dest, is_bgm in JOBS:
    folder = os.path.join(ROOT, sub)
    if not os.path.isdir(folder):
        print("AUDIO_WARN missing folder:", folder)
        continue
    tasks = []
    for f in sorted(os.listdir(folder)):
        if not f.lower().endswith(".wav"):
            continue
        t = unreal.AssetImportTask()
        t.filename = os.path.join(folder, f)
        t.destination_path = dest
        t.destination_name = os.path.splitext(f)[0]
        t.replace_existing = True
        t.automated = True
        t.save = False
        tasks.append(t)
    if not tasks:
        continue
    tools.import_asset_tasks(tasks)
    for t in tasks:
        if not t.imported_object_paths:
            counts["failed"] += 1
            print("AUDIO_FAIL", t.filename)
            continue
        for p in t.imported_object_paths:
            sw = unreal.load_asset(p)
            if not sw:
                counts["failed"] += 1
                print("AUDIO_LOAD_FAIL", p)
                continue
            if is_bgm and "TitanUlt" not in p:  # the ultimate theme plays once
                try:
                    sw.set_editor_property("looping", True)
                except Exception as exc:
                    print("AUDIO_LOOP_WARN", p, exc)
            unreal.EditorAssetLibrary.save_loaded_asset(sw)
            if sub == "SFX":
                counts["sfx"] += 1
            elif sub == "Announcer":
                counts["ann"] += 1
            elif sub == "Music":
                counts["bgm"] += 1
            else:
                counts["voices"] += 1

total = counts["sfx"] + counts["ann"] + counts["bgm"] + counts["voices"]
print(
    f"AUDIO_IMPORT_DONE total={total} sfx={counts['sfx']} ann={counts['ann']} "
    f"bgm={counts['bgm']} voices={counts['voices']} failed={counts['failed']}"
)
