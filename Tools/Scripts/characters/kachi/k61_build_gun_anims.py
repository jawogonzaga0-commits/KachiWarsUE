#!/usr/bin/env python3
"""
Import the 6 authored Laser Gun animations (Kachi_Gun_*.json from k54_author_gun_clips.py)
into UE 5.8 on SK_Kachi WITHOUT touching any existing authored Kachi clips or montages:
  - /Game/KachiWars/Characters/Kachi/Anims/Authored/Kachi_Gun_{Idle,Walk,Run,BasicAttack,Skill,Ult}
  - /Game/KachiWars/Characters/Kachi/Anims/Authored/BS_Kachi_Gun_Locomotion (1D: 0->Idle, 240->Walk, 560->Run)
  - /Game/KachiWars/Characters/Kachi/Montages/AM_Kachi_GunAttack (sections A1/A2/A3 + Hit notifies)
  - /Game/KachiWars/Characters/Kachi/Montages/AM_Kachi_GunSkill  (Hit notify)
  - /Game/KachiWars/Characters/Kachi/Montages/AM_Kachi_GunUlt    (Hit notify)
  - /Game/KachiWars/Characters/Kachi/ABP_Kachi_Gun               (compiled with 0 errors!)
"""
import json
import os
import sys
import unreal

sys.path.insert(0, os.path.dirname(__file__))
import kachi_vrm

ROOT = "/Game/KachiWars/Characters/Kachi"
AUTH = ROOT + "/Anims/Authored"
MONT = ROOT + "/Montages"
SRC = os.path.join(kachi_vrm.WORK, "anims")
ABP_TEMPLATE = "/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"

EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
AL = unreal.AnimationLibrary
BEL = unreal.BlueprintEditorLibrary


def log(*a):
    print("KW_GUN_UE", *a)


def pin_by_name(node, name):
    for p in node.list_all_pins():
        if str(p.get_pin_name()) == name:
            return p
    return None


def recreate_asset(path):
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)


def build_sequence(js, skel, mesh, morphs):
    name = js["name"]
    asset_path = f"{AUTH}/{name}"
    recreate_asset(asset_path)

    f = unreal.AnimSequenceFactory()
    f.set_editor_property("target_skeleton", skel)
    f.set_editor_property("preview_skeletal_mesh", mesh)
    seq = AT.create_asset(name, AUTH, unreal.AnimSequence, f)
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
            log("  missing morph", cn)
            continue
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
    EAL.save_asset(seq.get_path_name())
    log("seq", name, "frames=", n, "len=", round(AL.get_sequence_length(seq), 3), "loop=", bool(js.get("loop")))
    return seq


def build_montage(mname, seq, skel, notifies=(), sections=None, blend_in=0.05, blend_out=0.16):
    mpath = f"{MONT}/{mname}"
    recreate_asset(mpath)

    f = unreal.AnimMontageFactory()
    f.set_editor_property("source_animation", seq)
    f.set_editor_property("target_skeleton", skel)
    m = AT.create_asset(mname, MONT, unreal.AnimMontage, f)
    length = AL.get_sequence_length(seq)
    try:
        bi = m.get_editor_property("blend_in")
        bi.set_editor_property("blend_time", blend_in)
        m.set_editor_property("blend_in", bi)
        bo = m.get_editor_property("blend_out")
        bo.set_editor_property("blend_time", blend_out)
        m.set_editor_property("blend_out", bo)
    except Exception as e:
        log("  blend", e)

    secs = sections or [("Default", 0.0)]
    mp = m.get_path_name()
    items = []
    for sn, t in secs:
        items.append(
            '(SectionName="%s",NextSectionName="None",LinkedMontage="%s",SlotIndex=0,SegmentIndex=0,LinkMethod=Absolute,'
            'CachedLinkMethod=Absolute,SegmentBeginTime=0.000000,SegmentLength=%.6f,LinkValue=%.6f,LinkedSequence="%s")'
            % (sn, mp, length, t, seq.get_path_name())
        )
    cmd = "SET %s CompositeSections (%s)" % (mp, ",".join(items))
    unreal.SystemLibrary.execute_console_command(None, cmd)
    names = [str(m.get_section_name(i)) for i in range(m.get_num_sections())]

    if notifies:
        AL.add_animation_notify_track(m, "Gameplay")
        for nn, t in notifies:
            ev = AL.add_animation_notify_event(m, "Gameplay", min(t, length - 0.01), unreal.AnimNotify_PlayMontageNotify)
            if ev:
                ev.set_editor_property("notify_name", nn)
                log("  notify", mname, ev.get_editor_property("notify_name"), round(t, 3))

    EAL.save_asset(mp)
    log("montage", mname, "len=", round(length, 3), "sections=", names,
        "notifies=", [str(x) for x in AL.get_animation_notify_event_names(m)])
    return m


def build_blendspace(seqs, skel):
    bs_path = f"{AUTH}/BS_Kachi_Gun_Locomotion"
    recreate_asset(bs_path)

    bs_fac = unreal.BlendSpaceFactory1D()
    bs_fac.set_editor_property("target_skeleton", skel)
    bs = AT.create_asset("BS_Kachi_Gun_Locomotion", AUTH, unreal.BlendSpace1D, bs_fac)
    params = bs.get_editor_property("blend_parameters")
    p0 = params[0]
    p0.set_editor_property("display_name", "Speed")
    p0.set_editor_property("min", 0.0)
    p0.set_editor_property("max", 720.0)
    p0.set_editor_property("grid_num", 6)
    params[0] = p0
    bs.set_editor_property("blend_parameters", params)

    samples = []
    for clip_name, spd in (("Kachi_Gun_Idle", 0.0), ("Kachi_Gun_Walk", 240.0), ("Kachi_Gun_Run", 560.0)):
        s = unreal.BlendSample()
        s.set_editor_property("animation", seqs[clip_name])
        s.set_editor_property("sample_value", unreal.Vector(spd, 0.0, 0.0))
        s.set_editor_property("rate_scale", 1.0)
        samples.append(s)
    bs.set_editor_property("sample_data", samples)
    if hasattr(unreal, "KWKachiAnimLibrary") and hasattr(unreal.KWKachiAnimLibrary, "resample_blend_space"):
        res = unreal.KWKachiAnimLibrary.resample_blend_space(bs)
        log("blendspace resampled:", res)
    EAL.save_asset(bs_path)
    log("blendspace saved:", bs_path)
    return bs


def build_gun_abp(seqs, bs, skel, mesh):
    abp_path = f"{ROOT}/ABP_Kachi_Gun"
    recreate_asset(abp_path)

    abp = EAL.duplicate_asset(ABP_TEMPLATE, abp_path)
    assert abp, f"Failed to duplicate {ABP_TEMPLATE} -> {abp_path}"
    abp.set_editor_property("target_skeleton", skel)
    try:
        abp.set_editor_property("preview_skeletal_mesh", mesh)
    except Exception:
        pass

    idle_seq = seqs["Kachi_Gun_Idle"]
    for g in BEL.list_graphs(abp):
        ed = unreal.BlueprintGraphEditor.get_graph_editor(g)
        for n in list(ed.list_all_nodes()):
            cls = n.get_class().get_name()
            if cls == "AnimGraphNode_SequencePlayer":
                st = n.get_editor_property("node")
                st.set_editor_property("sequence", idle_seq)
                n.set_editor_property("node", st)
            elif cls == "AnimGraphNode_BlendSpacePlayer":
                st = n.get_editor_property("node")
                st.set_editor_property("blend_space", bs)
                n.set_editor_property("node", st)
                x, y = pin_by_name(n, "X"), pin_by_name(n, "Y")
                src = None
                for c in (y.list_connected_pins() if y else []):
                    src = c
                for p in (x, y):
                    if p:
                        for c in list(p.list_connected_pins()):
                            c.break_single_pin_link(p)
                if src and x:
                    src.try_create_connection(x)
            elif cls == "AnimGraphNode_ControlRig":
                src_p = pin_by_name(n, "Source")
                out_p = pin_by_name(n, "Pose")
                upstream = list(src_p.list_connected_pins()) if src_p else []
                downstream = list(out_p.list_connected_pins()) if out_p else []
                ed.remove_nodes([n])
                for u in upstream:
                    for d in downstream:
                        u.try_create_connection(d)

    # Remove CurrentAcceleration gate so AI & player heroes blend smoothly with GroundSpeed!
    for g in BEL.list_graphs(abp):
        if g.get_name() != "EventGraph":
            continue
        ed = unreal.BlueprintGraphEditor.get_graph_editor(g)
        nodes = list(ed.list_all_nodes())
        title = lambda node: str(node.get_node_title()).replace("\n", " ")
        setm = next((n for n in nodes if n.get_class().get_name() == "K2Node_VariableSet" and title(n) == "Set ShouldMove"), None)
        gt = next((n for n in nodes if title(n) == "float > float"), None)
        if setm and gt:
            dst = pin_by_name(setm, "ShouldMove")
            src = pin_by_name(gt, "ReturnValue")
            for c in list(dst.list_connected_pins()):
                c.break_single_pin_link(dst)
            src.try_create_connection(dst)
            dead = [n for n in nodes if title(n) in ("AND Boolean", "Not Equal (Vector)", "GetCurrentAcceleration")]
            for n in nodes:
                if title(n) == "Get MovementComponent":
                    outs = [c for p in n.list_all_pins() for c in p.list_connected_pins()]
                    if outs and all(str(c.get_owning_node().get_node_title()) == "GetCurrentAcceleration" for c in outs):
                        dead.append(n)
            ed.remove_nodes(dead)

    for g in BEL.list_graphs(abp):
        if g.get_name() != "AnimGraph":
            continue
        ed = unreal.BlueprintGraphEditor.get_graph_editor(g)
        for n in list(ed.list_all_nodes()):
            if n.get_class().get_name().startswith("K2Node") and not any(p.list_connected_pins() for p in n.list_all_pins()):
                ed.remove_nodes([n])

    BEL.compile_blueprint(abp)
    EAL.save_asset(abp_path)
    errs = 0
    for g in BEL.list_graphs(abp):
        ed = unreal.BlueprintGraphEditor.get_graph_editor(g)
        errs += len(list(ed.list_nodes_with_errors()))
    log(f"ABP_Kachi_Gun compiled & saved: {abp_path} (errors={errs})")
    assert errs == 0, f"ABP_Kachi_Gun compiled with {errs} errors!"
    return abp


def main():
    skel = unreal.load_asset(ROOT + "/SK_Kachi")
    mesh = unreal.load_asset(ROOT + "/SKM_Kachi")
    assert skel and mesh, "Missing SK_Kachi or SKM_Kachi!"
    morphs = set(str(n) for n in mesh.get_all_morph_target_names()) if hasattr(mesh, "get_all_morph_target_names") else set()

    clip_names = [
        "Kachi_Gun_Idle",
        "Kachi_Gun_Walk",
        "Kachi_Gun_Run",
        "Kachi_Gun_BasicAttack",
        "Kachi_Gun_Skill",
        "Kachi_Gun_Ult",
    ]
    js_map = {}
    seqs = {}
    for cn in clip_names:
        jp = os.path.join(SRC, cn + ".json")
        assert os.path.isfile(jp), f"Missing authored clip JSON: {jp}"
        js = json.load(open(jp, "r", encoding="utf-8"))
        js_map[cn] = js
        seqs[cn] = build_sequence(js, skel, mesh, morphs)

    bs = build_blendspace(seqs, skel)

    ba = js_map["Kachi_Gun_BasicAttack"]
    build_montage(
        "AM_Kachi_GunAttack",
        seqs["Kachi_Gun_BasicAttack"],
        skel,
        notifies=[(a, b) for a, b in ba.get("notifies", [])],
        sections=[(s, t) for s, t in ba.get("sections", [("A1", 0.0)])],
        blend_in=0.04,
        blend_out=0.14,
    )
    build_montage(
        "AM_Kachi_GunSkill",
        seqs["Kachi_Gun_Skill"],
        skel,
        notifies=[(a, b) for a, b in js_map["Kachi_Gun_Skill"].get("notifies", [])],
        blend_in=0.05,
        blend_out=0.18,
    )
    build_montage(
        "AM_Kachi_GunUlt",
        seqs["Kachi_Gun_Ult"],
        skel,
        notifies=[(a, b) for a, b in js_map["Kachi_Gun_Ult"].get("notifies", [])],
        blend_in=0.06,
        blend_out=0.22,
    )

    build_gun_abp(seqs, bs, skel, mesh)
    EAL.save_directory(ROOT)
    log("ALL_DONE ok=1")


if __name__ == "__main__":
    main()
