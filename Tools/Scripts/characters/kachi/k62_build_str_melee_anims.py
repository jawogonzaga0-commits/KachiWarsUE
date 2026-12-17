# Kachi Wars — Additive Unreal importer for Kachi Titan & Kachi Brutus bespoke STR melee animations & montages.
# Unlike k60_build_anims.py, this NEVER deletes existing Anims/Authored or Montages (preserves GunAttack/GunSkill/GunUlt & base clips).
# Run: kw_run.ps1 py Tools/Scripts/characters/kachi/k62_build_str_melee_anims.py
import unreal, os, sys, json
sys.path.insert(0, os.path.dirname(__file__))
import kachi_vrm

ROOT = "/Game/KachiWars/Characters/Kachi"
AUTH = ROOT + "/Anims/Authored"
MONT = ROOT + "/Montages"
SRC = os.path.join(kachi_vrm.WORK, "anims")
eal = unreal.EditorAssetLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
AL = unreal.AnimationLibrary

skel = unreal.load_asset(ROOT + "/SK_Kachi")
mesh = unreal.load_asset(ROOT + "/SKM_Kachi")
morphs = set(str(n) for n in mesh.get_all_morph_target_names()) if hasattr(mesh, "get_all_morph_target_names") else set()

CLIPS = [
    ("Kachi_TitanKiWave",  "AM_Kachi_TitanKiWave",  False, 0.06, 0.22),
    ("Kachi_TitanKiField", "AM_Kachi_TitanKiField", False, 0.06, 0.22),
    ("Kachi_TitanKiBurst", "AM_Kachi_TitanKiBurst", False, 0.06, 0.24),
    ("Kachi_TitanBasic",      "AM_Kachi_TitanBasic",      True,  0.05, 0.18),
    ("Kachi_TitanUppercut",   "AM_Kachi_TitanUppercut",   False, 0.06, 0.22),
    ("Kachi_TitanQuake",      "AM_Kachi_TitanQuake",      False, 0.06, 0.22),
    ("Kachi_TitanCataclysm",  "AM_Kachi_TitanCataclysm",  False, 0.06, 0.24),
    ("Kachi_BrutusBasic",     "AM_Kachi_BrutusBasic",     True,  0.05, 0.18),
    ("Kachi_BrutusCleave",    "AM_Kachi_BrutusCleave",    False, 0.06, 0.22),
    ("Kachi_BrutusWhirlwind", "AM_Kachi_BrutusWhirlwind", False, 0.06, 0.22),
    ("Kachi_BrutusGuillotine","AM_Kachi_BrutusGuillotine",False, 0.06, 0.24),
]

def log(*a):
    print("KW_STR_ANIM", *a)

def build_sequence(js):
    name = js["name"]
    ap = AUTH + "/" + name
    if eal.does_asset_exist(ap):
        eal.delete_asset(ap)
    f = unreal.AnimSequenceFactory()
    f.set_editor_property("target_skeleton", skel)
    f.set_editor_property("preview_skeletal_mesh", mesh)
    seq = at.create_asset(name, AUTH, unreal.AnimSequence, f)
    c = seq.controller
    n = js["frames"]
    c.open_bracket("KW import " + name, False)
    c.set_frame_rate(unreal.FrameRate(js["fps"], 1), False)
    c.set_number_of_frames(unreal.FrameNumber(n - 1), False)
    c.remove_all_bone_tracks(False)
    for bone, tr in js["tracks"].items():
        c.add_bone_curve(bone, False)
        pos = [unreal.Vector(*p) for p in tr["t"]]
        rot = [unreal.Quat(q[0], q[1], q[2], q[3]) for q in tr["q"]]
        scl = [unreal.Vector(1, 1, 1)] * len(pos)
        c.set_bone_track_keys(bone, pos, rot, scl, False)
    c.close_bracket(False)
    for cn, vals in js.get("curves", {}).items():
        if morphs and cn not in morphs:
            continue
        AL.add_curve(seq, cn, unreal.RawCurveTrackTypes.RCT_FLOAT, False)
        times = [i / js["fps"] for i in range(len(vals))]
        AL.add_float_curve_keys(seq, cn, times, vals)
        try:
            AL.add_curve_meta_data(skel, cn)
            AL.set_curve_meta_data_morph_target(skel, cn, True)
        except Exception:
            pass
    try:
        seq.set_editor_property("loop", bool(js.get("loop")))
    except Exception:
        pass
    eal.save_asset(seq.get_path_name())
    log("seq", name, "frames", n, "len", round(AL.get_sequence_length(seq), 3))
    return seq

def build_montage(mname, seq, js, is_combo, blend_in, blend_out):
    mp_path = MONT + "/" + mname
    if eal.does_asset_exist(mp_path):
        eal.delete_asset(mp_path)
    f = unreal.AnimMontageFactory()
    f.set_editor_property("source_animation", seq)
    f.set_editor_property("target_skeleton", skel)
    m = at.create_asset(mname, MONT, unreal.AnimMontage, f)
    length = AL.get_sequence_length(seq)
    try:
        bi = m.get_editor_property("blend_in"); bi.set_editor_property("blend_time", blend_in); m.set_editor_property("blend_in", bi)
        bo = m.get_editor_property("blend_out"); bo.set_editor_property("blend_time", blend_out); m.set_editor_property("blend_out", bo)
    except Exception as e:
        log("blend warn", e)
    secs = [(s, t) for s, t in js.get("sections", [])] if is_combo else [("Default", 0.0)]
    if not secs:
        secs = [("Default", 0.0)]
    mp = m.get_path_name()
    items = []
    for sn, t in secs:
        items.append('(SectionName="%s",NextSectionName="None",LinkedMontage="%s",SlotIndex=0,SegmentIndex=0,LinkMethod=Absolute,'
                     'CachedLinkMethod=Absolute,SegmentBeginTime=0.000000,SegmentLength=%.6f,LinkValue=%.6f,LinkedSequence="%s")'
                     % (sn, mp, length, t, seq.get_path_name()))
    unreal.SystemLibrary.execute_console_command(None, "SET %s CompositeSections (%s)" % (mp, ",".join(items)))
    notifies = [(a, b) for a, b in js.get("notifies", [])]
    if notifies:
        AL.add_animation_notify_track(m, "Gameplay")
        for nn, t in notifies:
            ev = AL.add_animation_notify_event(m, "Gameplay", min(t, length - 0.01), unreal.AnimNotify_PlayMontageNotify)
            if ev:
                ev.set_editor_property("notify_name", nn)
    eal.save_asset(mp)
    names = [str(m.get_section_name(i)) for i in range(m.get_num_sections())]
    log("montage", mname, "len", round(length, 3), "sections", names, "notifies", [str(x) for x in AL.get_animation_notify_event_names(m)])

CLIPS += [
    ("Kachi_GreatswordBasic", "AM_Kachi_GreatswordBasic", True,  0.06, 0.20),
    ("Kachi_GreatswordSlam",  "AM_Kachi_GreatswordSlam",  False, 0.06, 0.22),
    ("Kachi_GreatswordSpin",  "AM_Kachi_GreatswordSpin",  False, 0.06, 0.22),
    ("Kachi_KarambitBasic",   "AM_Kachi_KarambitBasic",   True,  0.04, 0.16),
    ("Kachi_GrimoireBasic",   "AM_Kachi_GrimoireBasic",   True,  0.06, 0.20),
    ("Kachi_KatanaBasic", "AM_Kachi_KatanaBasic", True, 0.05, 0.18),
    ("Kachi_ClawBasic", "AM_Kachi_ClawBasic", True, 0.05, 0.18),
    ("Kachi_StaffBasic", "AM_Kachi_StaffBasic", True, 0.05, 0.18),
    ("Kachi_Gun_BasicAttack", "AM_Kachi_GunAttack", True, 0.04, 0.14),
]


def update_in_place(clip):
    """new keys into the existing sequence (same length): montages, blend spaces and anim blueprints keep pointing at it"""
    js = json.load(open(os.path.join(SRC, clip + ".json"))); path = AUTH + "/" + clip
    if not eal.does_asset_exist(path):
        log("skipped, not in the project:", clip); return
    seq = unreal.load_asset(path); c = seq.controller
    assert js["frames"] - 1 == round(AL.get_sequence_length(seq) * js["fps"]), clip + ": length changed"
    c.open_bracket("KW keys", False)
    for bone, tr in js["tracks"].items():
        c.set_bone_track_keys(bone, [unreal.Vector(*p) for p in tr["t"]], [unreal.Quat(*q) for q in tr["q"]], [unreal.Vector(1, 1, 1)] * len(tr["t"]), False)
    c.close_bracket(False); eal.save_asset(path); log("keys updated", clip)


if sys.argv[1:2] == ["keys"]:                  # -ScriptArgs "keys [clips...]": only refresh the motion of clips that already exist
    for clip in sys.argv[2:] or sorted(f[:-5] for f in os.listdir(SRC) if f.startswith("Kachi_") and f.endswith(".json")):
        update_in_place(clip)
    log("ALL_DONE keys"); sys.argv[1:] = ["-"]
only = [a for a in sys.argv[1:] if a]          # -ScriptArgs "Kachi_GreatswordBasic ..." limits the run
for clip_name, montage_name, is_combo, bi, bo in [c for c in CLIPS if not only or c[0] in only]:
    p = os.path.join(SRC, clip_name + ".json")
    assert os.path.isfile(p), f"Missing authored clip JSON: {p}"
    js = json.load(open(p))
    seq = build_sequence(js)
    build_montage(montage_name, seq, js, is_combo, bi, bo)

# idle stances: one clip and one copy of ABP_Kachi per class (the copy only swaps the Idle state's sequence)
IDLES = ["kachi", "ryuji", "aegis", "seraphina", "vex", "kage", "freya", "ignis", "titan", "brutus"]
for cid in IDLES:
    clip = "Kachi_Idle_" + cid
    if only and clip not in only:
        continue
    seq = build_sequence(json.load(open(os.path.join(SRC, clip + ".json"))))
    path = ROOT + "/Classes/ABP_Kachi_" + cid
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    abp = eal.duplicate_asset(ROOT + "/ABP_Kachi", path)
    n = errs = 0
    for g in unreal.BlueprintEditorLibrary.list_graphs(abp):
        for node in list(unreal.BlueprintGraphEditor.get_graph_editor(g).list_all_nodes()):
            if node.get_class().get_name() == "AnimGraphNode_SequencePlayer":
                st = node.get_editor_property("node")
                old = st.get_editor_property("sequence")
                if old and old.get_name() == "MM_Idle":
                    st.set_editor_property("sequence", seq)
                    node.set_editor_property("node", st)
                    n += 1
    unreal.BlueprintEditorLibrary.compile_blueprint(abp)
    for g in unreal.BlueprintEditorLibrary.list_graphs(abp):
        errs += len(list(unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors()))
    eal.save_asset(path)
    log("abp", path, "idle nodes", n, "errors", errs)
    assert n and not errs, path
if not only or "Kachi_Gun_Idle" in only:
    # rebuilt in place: BS_Kachi_Gun_Locomotion and ABP_Kachi_Gun keep pointing at it
    js = json.load(open(os.path.join(SRC, "Kachi_Gun_Idle.json")))
    seq = unreal.load_asset(AUTH + "/Kachi_Gun_Idle")
    c = seq.controller
    c.open_bracket("KW idle", False)
    assert js["frames"] - 1 == round(AL.get_sequence_length(seq) * js["fps"]), "gun idle length changed"
    for bone, tr in js["tracks"].items():
        c.set_bone_track_keys(bone, [unreal.Vector(*p) for p in tr["t"]], [unreal.Quat(*q) for q in tr["q"]], [unreal.Vector(1, 1, 1)] * len(tr["t"]), False)
    c.close_bracket(False)
    eal.save_asset(seq.get_path_name())
    log("gun idle updated")
log("ALL_DONE", len(CLIPS))
