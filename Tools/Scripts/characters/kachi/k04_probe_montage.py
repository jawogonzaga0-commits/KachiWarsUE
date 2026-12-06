# Probe: montage / notify / data-controller Python API available in this engine build.
import unreal
def log(*a): print("KW", *a)
def names(o, f=None):
    return [n for n in dir(o) if not n.startswith("_") and (f is None or any(x in n.lower() for x in f))]
log("AnimMontage", names(unreal.AnimMontage, ["section", "slot", "segment", "composite", "blend", "track", "notif", "play", "length"]))
log("AnimationLibrary", names(unreal.AnimationLibrary, ["montage", "notify", "section", "curve", "frame", "length", "root"]))
log("controller", names(unreal.AnimationDataController))
log("factory", names(unreal.AnimMontageFactory))
log("pmn", [c for c in dir(unreal) if "MontageNotify" in c or "AnimNotify" in c][:40])
log("sequence", names(unreal.AnimSequence, ["controller", "data", "frame", "root", "loop", "rate", "skeleton"]))
for p in ("/Game/KachiWars/Characters/Kachi/Anims/Retargeted/AM_ComboAttack", "/Game/KachiWars/Characters/Kachi/Anims/Retargeted/AM_ChargedAttack"):
    m = unreal.load_asset(p)
    log(p, m.get_play_length() if hasattr(m, "get_play_length") else "")
    try:
        log(" sections", [ (s.get_editor_property("section_name"), s.get_editor_property("link_value") if True else 0) for s in m.get_editor_property("composite_sections")])
    except Exception as e:
        log(" sections err", e)
    try:
        st = m.get_editor_property("slot_anim_tracks")
        for t in st:
            segs = t.get_editor_property("anim_track").get_editor_property("anim_segments")
            log(" slot", t.get_editor_property("slot_name"), [(str(s.get_editor_property("anim_reference").get_name()), s.get_editor_property("start_pos"), s.get_editor_property("anim_start_time"), s.get_editor_property("anim_end_time")) for s in segs])
    except Exception as e:
        log(" slot err", e)
    try:
        log(" notifies", [(n.get_editor_property("notify_name"), n.get_editor_property("notify"), n.get_editor_property("trigger_time_offset")) for n in m.get_editor_property("notifies")])
    except Exception as e:
        log(" notif err", e)
    try:
        log(" num sections fn", unreal.AnimationLibrary.get_montage_section_names(m) if hasattr(unreal.AnimationLibrary, "get_montage_section_names") else "n/a")
    except Exception as e:
        log(" fn err", e)
abp = unreal.load_asset("/Game/KachiWars/Characters/Kachi/ABP_Kachi")
log("abp", abp, abp.get_editor_property("target_skeleton") if abp else None)
try:
    gc = abp.generated_class()
    log("abp vars", [p for p in dir(unreal.get_default_object(gc)) if not p.startswith("_")][-40:])
except Exception as e:
    log("abp err", e)
