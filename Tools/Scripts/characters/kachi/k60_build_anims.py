# Kachi step 5 (Unreal): import the authored clips (Kachi Wars\UnrealRig\Kachi\anims\*.json written by
# blender/k51_author_clips.py) as AnimSequences on SK_Kachi, then build every Contracts §5 montage with
# PlayMontageNotify "Hit" events, A1/A2/A3 sections (combo) and looping sections (Recall/Stun).
# Re-runnable: deletes/recreates Anims/Authored/* and Montages/*.
#   kw_run.ps1 py <this file> [-ScriptArgs "anims|montages|all"]
import unreal, os, sys, json, glob
sys.path.insert(0, os.path.dirname(__file__))
import kachi_vrm

ROOT = "/Game/KachiWars/Characters/Kachi"
AUTH = ROOT + "/Anims/Authored"
RET = ROOT + "/Anims/Retargeted"
MONT = ROOT + "/Montages"
SRC = os.path.join(kachi_vrm.WORK, "anims")
eal = unreal.EditorAssetLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
AL = unreal.AnimationLibrary
mode = sys.argv[1] if len(sys.argv) > 1 else "all"
def log(*a): print("KW", *a)

skel = unreal.load_asset(ROOT + "/SK_Kachi")
mesh = unreal.load_asset(ROOT + "/SKM_Kachi")
morphs = set(str(n) for n in mesh.get_all_morph_target_names()) if hasattr(mesh, "get_all_morph_target_names") else set()
log("morph targets", len(morphs))


def recreate_dir(d):
    if eal.does_directory_exist(d):
        for a in eal.list_assets(d, recursive=True, include_folder=False):
            eal.delete_asset(a.split(".")[0])
    else:
        eal.make_directory(d)


# ------------------------------------------------------------------ sequences
def build_sequence(js):
    name = js["name"]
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
    # facial morph curves
    for cn, vals in js.get("curves", {}).items():
        if morphs and cn not in morphs:
            log("  missing morph", cn); continue
        AL.add_curve(seq, cn, unreal.RawCurveTrackTypes.RCT_FLOAT, False)
        times = [i / js["fps"] for i in range(len(vals))]
        AL.add_float_curve_keys(seq, cn, times, vals)
        try:
            AL.add_curve_meta_data(skel, cn)
            AL.set_curve_meta_data_morph_target(skel, cn, True)
        except Exception as e:
            log("  curve meta", cn, e)
    try:
        seq.set_editor_property("loop", bool(js.get("loop")))
    except Exception:
        pass
    eal.save_asset(seq.get_path_name())
    log("seq", name, "frames", n, "len", round(AL.get_sequence_length(seq), 3), "curves", list(js.get("curves", {})))
    return seq


if mode in ("all", "anims"):
    recreate_dir(AUTH)
    # rest-pose sanity check of the Blender -> Unreal conversion
    rest = os.path.join(SRC, "_rest.json")
    if os.path.exists(rest):
        r = json.load(open(rest))
        ref = unreal.AnimPoseExtensions.get_reference_pose(skel)
        worst = (0, "")
        for b in ("pelvis", "spine_03", "upperarm_l", "lowerarm_r", "hand_l", "thigh_r", "foot_l", "head", "index_02_l", "ponytail_03"):
            t = unreal.AnimPoseExtensions.get_bone_pose(ref, b, unreal.AnimPoseSpaces.LOCAL)
            q = t.rotation
            qq = r[b][1]
            dot = abs(q.x * qq[0] + q.y * qq[1] + q.z * qq[2] + q.w * qq[3])
            dt = (t.translation - unreal.Vector(*r[b][0])).length()
            log("  rest check", b, "rotdot", round(dot, 5), "dt", round(dt, 3))
    for fn in sorted(glob.glob(os.path.join(SRC, "Kachi_*.json"))):
        build_sequence(json.load(open(fn)))

# ------------------------------------------------------------------ montages
def seq_path(name):
    for d in (AUTH, RET):
        if eal.does_asset_exist(d + "/" + name):
            return d + "/" + name
    return None


def make_montage(mname, seqname, notifies=(), sections=None, loop=False, blend_in=0.08, blend_out=0.2, hold_end=False):
    sp = seq_path(seqname)
    if not sp:
        log("MISSING sequence for", mname, seqname); return None
    seq = unreal.load_asset(sp)
    f = unreal.AnimMontageFactory()
    f.set_editor_property("source_animation", seq)
    f.set_editor_property("target_skeleton", skel)
    m = at.create_asset(mname, MONT, unreal.AnimMontage, f)
    length = AL.get_sequence_length(seq)
    try:
        bi = m.get_editor_property("blend_in"); bi.set_editor_property("blend_time", blend_in); m.set_editor_property("blend_in", bi)
        bo = m.get_editor_property("blend_out"); bo.set_editor_property("blend_time", blend_out); m.set_editor_property("blend_out", bo)
    except Exception as e:
        log("  blend", e)
    if hold_end:
        try:
            m.set_editor_property("enable_auto_blend_out", False)
        except Exception as e:
            log("  autoblend", e)
    # sections (FCompositeSection is not exposed to Python: use the SET console command -> FProperty::ImportText)
    secs = sections or [("Default", 0.0)]
    mp = m.get_path_name()
    items = []
    for i, (sn, t) in enumerate(secs):
        nxt = sn if loop else "None"
        items.append('(SectionName="%s",NextSectionName="%s",LinkedMontage="%s",SlotIndex=0,SegmentIndex=0,LinkMethod=Absolute,'
                     'CachedLinkMethod=Absolute,SegmentBeginTime=0.000000,SegmentLength=%.6f,LinkValue=%.6f,LinkedSequence="%s")'
                     % (sn, nxt, mp, length, t, seq.get_path_name()))
    cmd = "SET %s CompositeSections (%s)" % (mp, ",".join(items))
    unreal.SystemLibrary.execute_console_command(None, cmd)
    names = [str(m.get_section_name(i)) for i in range(m.get_num_sections())]
    # notifies
    if notifies:
        AL.add_animation_notify_track(m, "Gameplay")
        for nn, t in notifies:
            ev = AL.add_animation_notify_event(m, "Gameplay", min(t, length - 0.01), unreal.AnimNotify_PlayMontageNotify)
            if ev:
                ev.set_editor_property("notify_name", nn)
                log("  notify", mname, ev.get_editor_property("notify_name"), round(t, 3))
            else:
                log("  notify failed", mname, nn, t)
    eal.save_asset(mp)
    log("montage", mname, "<-", seqname, "len", round(length, 3), "sections", names,
        "notifies", [str(x) for x in AL.get_animation_notify_event_names(m)])
    return m


if mode in ("all", "montages"):
    recreate_dir(MONT)
    def js(n):
        p = os.path.join(SRC, n + ".json")
        return json.load(open(p)) if os.path.exists(p) else {}
    def nts(n):
        return [(a, b) for a, b in js(n).get("notifies", [])]
    ba = js("Kachi_BasicAttack")
    make_montage("AM_Kachi_BasicAttack", "Kachi_BasicAttack", nts("Kachi_BasicAttack"),
                 sections=[(s, t) for s, t in ba.get("sections", [("A1", 0.0)])], blend_in=0.05, blend_out=0.18)
    for slot, clip in (("Q", "Kachi_Q_FastestFist"), ("W", "Kachi_W_WindCyclone"), ("E", "Kachi_E_OneHandSmash"),
                       ("D", "Kachi_D_PowerEnhancement"), ("R", "Kachi_R_MeteorStrike"), ("F", "Kachi_F_SupercyanAura")):
        make_montage("AM_Kachi_" + slot, clip, nts(clip), blend_in=0.06, blend_out=0.22)
    make_montage("AM_Kachi_FlashStep", "Kachi_FlashStep", nts("Kachi_FlashStep"), blend_in=0.03, blend_out=0.15)
    make_montage("AM_Kachi_Parry", "Kachi_Parry", nts("Kachi_Parry"), blend_in=0.04, blend_out=0.18)
    make_montage("AM_Kachi_Recall", "Kachi_Recall_Loop", loop=True, blend_in=0.25, blend_out=0.25)
    make_montage("AM_Kachi_HitReact", "Kachi_HitReact", blend_in=0.03, blend_out=0.2)
    make_montage("AM_Kachi_Stun", "Kachi_Stun_Loop", loop=True, blend_in=0.12, blend_out=0.25)
    make_montage("AM_Kachi_Death", "MM_Death_Front_01", blend_in=0.1, blend_out=0.2, hold_end=True)
    make_montage("AM_Kachi_Victory", "Kachi_Victory", blend_in=0.2, blend_out=0.3, hold_end=True)
eal.save_directory(ROOT)
log("done")
