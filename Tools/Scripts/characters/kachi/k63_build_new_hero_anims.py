# Unreal importer for the 15 new heroes: clips (blender/k55_author_new_hero_clips.py), montages, idles, BS_Kachi_LongGun_Locomotion and one ABP_Kachi_<id> each.
# Additive: it only ever deletes and rebuilds assets that are named in this file; nothing of the first 12 heroes is touched.
# Run: kw_run.ps1 py Tools/Scripts/characters/kachi/k63_build_new_hero_anims.py   [-ScriptArgs "<clip or hero ids...>" limits the run;  "check" only reads and reports]
import unreal, os, sys, json, re
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kachi_vrm

ROOT = "/Game/KachiWars/Characters/Kachi"; AUTH = ROOT + "/Anims/Authored"; MONT = ROOT + "/Montages"; CLS = ROOT + "/Classes"
SRC = os.path.join(kachi_vrm.WORK, "anims"); eal = unreal.EditorAssetLibrary; at = unreal.AssetToolsHelpers.get_asset_tools(); AL = unreal.AnimationLibrary; BEL = unreal.BlueprintEditorLibrary
IDS = "reaper vanguard havoc azure shogun sylvan glacia nightshade tigra maverick pulsar stella ember jade raven".split()
LONG_GUN = ("havoc", "pulsar")                       # both hands stay on the weapon while walking and running
COMBO = ["%sBasic" % n for n in "Scythe Mech Cannon Knight Odachi Bow Twin Tiger Pistol Rifle Wand Spirit Spear".split()]
SKILL = "ScytheSpin MechRush CannonSkill KnightThrust OdachiDraw BowSkill TwinDash TigerPounce TigerSpin TigerKick TigerRoar TigerRush PistolFan RifleSkill WandSkill SpiritSkill SpearSweep KatanaGround KatanaDance KatanaCleave KatanaPhase SpearTalon SpearStorm SpearWing SpearHex".split()
ULT = "ScytheReap MechSlam MechMelt CannonUlt KnightJudgement OdachiDragon OdachiCuts BowUlt TwinUlt TigerUlt TigerVictory KatanaVictory KatanaCutter KatanaBoundary SpearMurder SpearKing SpearVictory PistolUlt RifleUlt WandUlt SpiritUlt SpearUlt".split()
GUNS = ("Cannon", "Pistol", "Rifle")
args = [a for a in sys.argv[1:] if a and a != "-"]; check = "check" in args; only = [a for a in args if a != "check"]
skel = unreal.load_asset(ROOT + "/SK_Kachi"); mesh = unreal.load_asset(ROOT + "/SKM_Kachi"); morphs = set(str(n) for n in mesh.get_all_morph_target_names())
log = lambda *a: print("KW_NEW_ANIM", *a)
load = lambda clip: json.load(open(os.path.join(SRC, "Kachi_%s.json" % clip)))
todo = lambda *names: not check and (not only or any(n in only for n in names))


def fresh(path):
    if eal.does_asset_exist(path): assert eal.delete_asset(path), path


def build_sequence(clip):
    js = load(clip); name = "Kachi_" + clip; fresh(AUTH + "/" + name)
    f = unreal.AnimSequenceFactory(); f.set_editor_property("target_skeleton", skel); f.set_editor_property("preview_skeletal_mesh", mesh)
    seq = at.create_asset(name, AUTH, unreal.AnimSequence, f)
    if not seq:                                            # the deleted one is sometimes still held in memory: let it go and try again
        unreal.SystemLibrary.collect_garbage(); fresh(AUTH + "/" + name); unreal.SystemLibrary.collect_garbage(); seq = at.create_asset(name, AUTH, unreal.AnimSequence, f)
    assert seq, "could not replace " + name
    c = seq.controller; n = js["frames"]
    c.open_bracket("KW import " + name, False); c.set_frame_rate(unreal.FrameRate(js["fps"], 1), False); c.set_number_of_frames(unreal.FrameNumber(n - 1), False); c.remove_all_bone_tracks(False)
    for bone, tr in js["tracks"].items():
        c.add_bone_curve(bone, False); c.set_bone_track_keys(bone, [unreal.Vector(*p) for p in tr["t"]], [unreal.Quat(*q) for q in tr["q"]], [unreal.Vector(1, 1, 1)] * n, False)
    c.close_bracket(False)
    for cn, vals in js.get("curves", {}).items():
        if cn not in morphs: log("missing morph", cn); continue
        AL.add_curve(seq, cn, unreal.RawCurveTrackTypes.RCT_FLOAT, False); AL.add_float_curve_keys(seq, cn, [i / js["fps"] for i in range(len(vals))], vals)
    try: seq.set_editor_property("loop", bool(js.get("loop")))
    except Exception: pass
    eal.save_asset(seq.get_path_name()); log("seq", name, round(AL.get_sequence_length(seq), 3)); return seq, js


def build_montage(clip, seq, js, combo, bi, bo):
    name = "AM_Kachi_" + clip; fresh(MONT + "/" + name); f = unreal.AnimMontageFactory(); f.set_editor_property("source_animation", seq); f.set_editor_property("target_skeleton", skel)
    m = at.create_asset(name, MONT, unreal.AnimMontage, f); L = AL.get_sequence_length(seq); mp = m.get_path_name()
    for prop, v in (("blend_in", bi), ("blend_out", bo)):
        b = m.get_editor_property(prop); b.set_editor_property("blend_time", v); m.set_editor_property(prop, b)
    items = ['(SectionName="%s",NextSectionName="None",LinkedMontage="%s",SlotIndex=0,SegmentIndex=0,LinkMethod=Absolute,CachedLinkMethod=Absolute,SegmentBeginTime=0.000000,SegmentLength=%.6f,LinkValue=%.6f,LinkedSequence="%s")'
             % (sn, mp, L, t, seq.get_path_name()) for sn, t in (js["sections"] if combo else [("Default", 0.0)])]
    unreal.SystemLibrary.execute_console_command(None, "SET %s CompositeSections (%s)" % (mp, ",".join(items)))
    AL.add_animation_notify_track(m, "Gameplay")
    for nn, t in js["notifies"]:
        AL.add_animation_notify_event(m, "Gameplay", min(t, L - .01), unreal.AnimNotify_PlayMontageNotify).set_editor_property("notify_name", nn)
    eal.save_asset(mp)


def players(abp, cls):
    for g in BEL.list_graphs(abp):
        for n in list(unreal.BlueprintGraphEditor.get_graph_editor(g).list_all_nodes()):
            if n.get_class().get_name() == cls: yield n, n.get_editor_property("node")


def errors(abp): return sum(len(list(unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors())) for g in BEL.list_graphs(abp))


def build_abp(cid, idle, bs=None, run=None):
    """copy of ABP_Kachi with its own idle (run: and its own walk / run blend space); the two long guns copy ABP_Kachi_Gun (same event graph and states) with their idle and carry blend space"""
    path = CLS + "/ABP_Kachi_" + cid; fresh(path); abp = eal.duplicate_asset(ROOT + ("/ABP_Kachi_Gun" if bs else "/ABP_Kachi"), path); n = 0
    for node, st in players(abp, "AnimGraphNode_SequencePlayer"):
        old = st.get_editor_property("sequence")
        if old and old.get_name() == ("Kachi_Gun_Idle" if bs else "MM_Idle"): st.set_editor_property("sequence", idle); node.set_editor_property("node", st); n += 1
    if bs or run:
        k = 0
        for node, st in players(abp, "AnimGraphNode_BlendSpacePlayer"): st.set_editor_property("blend_space", bs or run); node.set_editor_property("node", st); k += 1
        assert k, path
    BEL.compile_blueprint(abp); e = errors(abp); eal.save_asset(path); log("abp", path, "idle nodes", n, "errors", e); assert n and not e, path


def build_blendspace(idle, cid):
    """idle / walk / run over the ground speed, like BS_Kachi_Gun_Locomotion"""
    name = "BS_Kachi_LongGun_" + cid; fresh(AUTH + "/" + name); f = unreal.BlendSpaceFactory1D(); f.set_editor_property("target_skeleton", skel); bs = at.create_asset(name, AUTH, unreal.BlendSpace1D, f)
    ps = bs.get_editor_property("blend_parameters"); p = ps[0]; [p.set_editor_property(k, v) for k, v in (("display_name", "Speed"), ("min", 0.0), ("max", 720.0), ("grid_num", 6))]; ps[0] = p; bs.set_editor_property("blend_parameters", ps); out = []
    for seq, spd in ((idle, 0.0), (unreal.load_asset(AUTH + "/Kachi_LongGun_Walk"), 240.0), (unreal.load_asset(AUTH + "/Kachi_LongGun_Run"), 560.0)):
        s = unreal.BlendSample(); s.set_editor_property("animation", seq); s.set_editor_property("sample_value", unreal.Vector(spd, 0, 0)); s.set_editor_property("rate_scale", 1.0); out.append(s)
    bs.set_editor_property("sample_data", out); log(name, "resampled", unreal.KWKachiAnimLibrary.resample_blend_space(bs)); eal.save_asset(AUTH + "/" + name); return bs


def build_tigra_locomotion(idle):
    """BS_Idle_Walk_Run with Tigra's own walk and run in the forward directions (the anim class keeps the direction within 22 deg while she faces her path); sideways and backwards stay shared.
    Walk is made for 148 cm/s, run for 455 (K58 SPEED); full run from 410, her normal speed on the unscaled mesh."""
    path = AUTH + "/BS_Kachi_Tigra"; fresh(path); bs = eal.duplicate_asset(ROOT + "/Anims/Retargeted/BS_Idle_Walk_Run", path); walk, run = (unreal.load_asset(AUTH + "/Kachi_Tigra_" + n) for n in ("Walk", "Run")); out = []; seen = set()
    def add(seq, x, y, rate): s = unreal.BlendSample(); s.set_editor_property("animation", seq); s.set_editor_property("sample_value", unreal.Vector(x, y, 0)); s.set_editor_property("rate_scale", rate); out.append(s)
    for s in bs.get_editor_property("sample_data"):
        v = s.get_editor_property("sample_value"); fwd = abs(v.x) < 50
        if v.y < 1: add(idle, v.x, 0, 1.0)
        elif not fwd: add(s.get_editor_property("animation"), v.x, v.y, s.get_editor_property("rate_scale"))
        elif v.x not in seen:
            seen.add(v.x)
            for seq, y, made in ((walk, 148.0, 148.0), (run, 410.0, 455.0), (run, 900.0, 455.0)): add(seq, v.x, y, y / made)
    assert len(seen) == 3 and walk and run, seen; bs.set_editor_property("sample_data", out); log("BS_Kachi_Tigra", len(out), "samples, resampled", unreal.KWKachiAnimLibrary.resample_blend_space(bs)); eal.save_asset(path); return bs


guns = lambda clip: clip.startswith(GUNS)
for group, combo, bi, bo in ((COMBO, True, .05, .18), (SKILL, False, .06, .22), (ULT, False, .06, .24)):
    for clip in group:
        if todo(clip): s, js = build_sequence(clip); build_montage(clip, s, js, combo, .04 if guns(clip) else bi, .16 if guns(clip) and combo else bo)
for clip in ("LongGun_Walk", "LongGun_Run"):
    if todo(clip, *LONG_GUN): build_sequence(clip)
for clip in ("Tigra_Walk", "Tigra_Run"):
    if todo(clip, "tigra"): build_sequence(clip)
for cid in IDS:
    if todo(cid, "Idle_" + cid): s, _ = build_sequence("Idle_" + cid); build_abp(cid, s, build_blendspace(s, cid) if cid in LONG_GUN else None, build_tigra_locomotion(s) if cid == "tigra" else None)

def sections(m):
    """names and start times from a text export: the section array is not readable from Python"""
    f = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "KWLogs", "k63_section.t3d"); t = unreal.AssetExportTask()
    for k, v in (("object", m), ("filename", f), ("automated", True), ("prompt", False), ("replace_identical", True), ("exporter", unreal.ObjectExporterT3D())): t.set_editor_property(k, v)
    assert unreal.Exporter.run_asset_export_task(t), m; raw = open(f, "rb").read(); os.remove(f); raw = raw.decode("utf-16" if raw[:2] in (b"\xff\xfe", b"\xfe\xff") else "utf8", "replace"); out = []
    for line in re.findall(r"CompositeSections\(\d+\)=\(.*", raw):
        v = re.search(r"LinkValue=([\d.]+)", line); out.append((re.search(r'SectionName="([^"]+)"', line).group(1), round(float(v.group(1)), 2) if v else 0.0))
    return out


bad = 0                                              # read everything back from the saved assets
for clip in COMBO + SKILL + ULT:
    m = unreal.load_asset(MONT + "/AM_Kachi_" + clip); js = load(clip)
    if not m: log("MISSING", clip); bad += 1; continue
    secs = sections(m)
    ev = [(str(e.get_editor_property("notify").get_editor_property("notify_name")), round(AL.get_anim_notify_event_trigger_time(e), 2)) for e in AL.get_animation_notify_events(m)]; want = [(a, round(t, 2)) for a, t in js["sections"]] or [("Default", 0.0)]
    ok = secs == want and len(ev) == len(js["notifies"]) and all(a == b and abs(t - u) < .02 for (a, t), (b, u) in zip(sorted(ev), sorted(map(tuple, js["notifies"])))) and abs(m.get_play_length() - (js["frames"] - 1) / js["fps"]) < .02 and m.get_editor_property("skeleton") == skel; bad += not ok
    print("KW_TABLE | AM_Kachi_%s | %.2f | %s | %s | %s" % (clip, m.get_play_length(), secs, ev, "ok" if ok else "BAD"))
for cid in IDS:
    a = unreal.load_asset(CLS + "/ABP_Kachi_" + cid); idle = unreal.load_asset(AUTH + "/Kachi_Idle_" + cid); e = errors(a) if a else 99; used = [s.get_editor_property("sequence") for _, s in players(a, "AnimGraphNode_SequencePlayer")] if a else []
    ok = a and idle and not e and idle in used; bad += not ok; print("KW_TABLE | ABP_Kachi_%s | idle %.2f | errors %d | %s" % (cid, idle.get_play_length() if idle else 0, e, "ok" if ok else "BAD"))
log("ALL_DONE bad", bad); assert not bad
