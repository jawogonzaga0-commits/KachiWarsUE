"""Re-import all 103 freshly split ElevenLabs v4 Filipino WAV files
(80 Camille Kachi character voices + 23 Luigi Filipino kill & match announcer clips)
into Unreal Engine 5.8 without touching Music or SFX assets.

Usage: kw_run.ps1 py Tools/Scripts/audio/reimport_elevenlabs_voices.py
"""
import os
import unreal

AT = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary

AUDIO_SRC = r"C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\SourceArt\Audio"

HERO_IDS = ["kachi", "ryuji", "aegis", "seraphina", "vex", "nova", "kage", "freya", "ignis", "volt", "titan", "brutus",
            "reaper", "vanguard", "havoc", "azure", "shogun", "sylvan", "glacia", "nightshade", "tigra", "maverick", "pulsar", "stella", "ember", "jade", "raven"]
# KW_VOICE_HEROES=titan,brutus imports only those heroes and leaves the announcer alone.
ONLY = [h for h in os.environ.get("KW_VOICE_HEROES", "").split(",") if h]
HERO_IDS = ONLY or HERO_IDS
VOICE_EVENTS = ["select", "move", "attack", "skill", "ult", "kill", "death", "respawn"]
ANN_CLIPS = [
    "first_blood", "double_kill", "triple_kill", "quadra_kill", "rampage", "killing_spree",
    "dominating", "mega_kill", "unstoppable", "wicked_sick", "monster_kill", "godlike",
    "beyond_godlike", "ultra_kill", "ownage", "blood_lust", "shutdown",
    "match_start", "boss_spawn", "boss_slain", "runes", "victory", "defeat",
]


def main():
    tasks = []
    dest_paths = []

    for hero in HERO_IDS:
        for ev in VOICE_EVENTS:
            name = f"SW_VO_{hero}_{ev}"
            src = os.path.join(AUDIO_SRC, "Voices", hero, f"{name}.wav")
            assert os.path.isfile(src), f"Missing voice WAV: {src}"
            dest_dir = f"/Game/KachiWars/Audio/Voices/{hero}"
            t = unreal.AssetImportTask()
            t.set_editor_property("filename", src)
            t.set_editor_property("destination_path", dest_dir)
            t.set_editor_property("destination_name", name)
            t.set_editor_property("automated", True)
            t.set_editor_property("replace_existing", True)
            t.set_editor_property("save", False)
            tasks.append(t)
            dest_paths.append(f"{dest_dir}/{name}")

    for clip in ([] if ONLY else ANN_CLIPS):
        name = f"SW_Ann_{clip}"
        src = os.path.join(AUDIO_SRC, "Announcer", f"{name}.wav")
        assert os.path.isfile(src), f"Missing announcer WAV: {src}"
        dest_dir = "/Game/KachiWars/Audio/Announcer"
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", src)
        t.set_editor_property("destination_path", dest_dir)
        t.set_editor_property("destination_name", name)
        t.set_editor_property("automated", True)
        t.set_editor_property("replace_existing", True)
        t.set_editor_property("save", False)
        tasks.append(t)
        dest_paths.append(f"{dest_dir}/{name}")

    AT.import_asset_tasks(tasks)

    ok = 0
    failed = 0
    for p in dest_paths:
        sw = unreal.load_asset(p)
        if sw:
            sw.set_editor_property("looping", False)
            EAL.save_asset(p, only_if_is_dirty=False)
            ok += 1
        else:
            unreal.log_error(f"KW_ELEVENLABS_IMPORT: missing after import: {p}")
            failed += 1

    unreal.log(f"KW_ELEVENLABS_IMPORT_DONE ok={ok} failed={failed}")


main()
