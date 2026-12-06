"""Fix Kachi's locomotion blend space and AnimBP (idempotent):
1. BS_Idle_Walk_Run: align speed samples to SK_Kachi's measured clip speeds (Walk 290, Jog 580, FastJog 750 @ 1.293x)
   with faster weight interpolation (8.0) for crisp start/stop.
2. ABP_Kachi EventGraph:
   - Drive Ground Speed from UKWKachiAnimLibrary::GetMeshSpaceGroundSpeed (world speed / mesh scale ~1.61x)
     so Kachi's feet plant cleanly at walk, base hero (660 cm/s), and hasted (1100 cm/s) speeds.
   - Remove the GetCurrentAcceleration != 0 gate from Set Should Move (Should Move = Ground Speed > 5.0)
     so click-move and AI bots never glide in Idle pose.
   - Tighten Direction clamp when bOrientRotationToMovement is on (-22..22 deg) so Kachi faces cleanly forward.
3. ABP_Kachi AnimGraph:
   - Bypass the unused mannequin Foot IK ControlRig node (SK_Kachi has no ik_foot bones).
Run via: kw_run.ps1 py "C:/Users/My PC/Documents/Unreal Projects/KachiWarsUE/Tools/Scripts/characters/kachi/walk/w10_fix_kachi_locomotion.py"
"""
import unreal
from editor_toolset.toolsets.blueprint import BlueprintTools

BEL = unreal.BlueprintEditorLibrary
EAL = unreal.EditorAssetLibrary
ROOT = "/Game/KachiWars/Characters/Kachi"
RET = ROOT + "/Anims/Retargeted"


def log(*a):
    print("KW_WALK", *a)


def pin(node, name, direction=None):
    for p in node.list_all_pins():
        if str(p.get_pin_name()) == name and (direction is None or p.get_pin_direction() == direction):
            return p
    return None


def title_of(node):
    return str(node.get_node_title()).replace("\n", " ").strip()


def fix_blendspace():
    bs_path = RET + "/BS_Idle_Walk_Run"
    bs = unreal.load_asset(bs_path)
    if not bs:
        log("ERROR missing blendspace", bs_path)
        return
    params = bs.get_editor_property("blend_parameters")
    # Axis 0 = Direction (-180..180), Axis 1 = Speed (0..900)
    p1 = params[1]
    p1.set_editor_property("display_name", "Speed")
    p1.set_editor_property("min", 0.0)
    p1.set_editor_property("max", 900.0)
    p1.set_editor_property("grid_num", 6)
    params[1] = p1
    bs.set_editor_property("blend_parameters", params)
    try:
        bs.set_editor_property("target_weight_interpolation_speed_per_sec", 8.0)
    except Exception as ex:
        log("interp speed skip", ex)

    dirs = [
        (-180.0, "Bwd"), (-135.0, "Bwd_Left"), (-90.0, "Left"), (-45.0, "Fwd_Left"),
        (0.0, "Fwd"),
        (45.0, "Fwd_Right"), (90.0, "Right"), (135.0, "Bwd_Right"), (180.0, "Bwd"),
    ]
    idle_seq = unreal.load_asset(RET + "/MM_Idle")
    samples = []

    def add_sample(anim, x, y, rate=1.0):
        if not anim:
            log("WARNING missing sample anim for", x, y)
            return
        s = unreal.BlendSample()
        s.set_editor_property("animation", anim)
        s.set_editor_property("sample_value", unreal.Vector(x, y, 0.0))
        s.set_editor_property("rate_scale", float(rate))
        samples.append(s)

    for ang, _ in dirs:
        add_sample(idle_seq, ang, 0.0, 1.0)
    for ang, suf in dirs:
        add_sample(unreal.load_asset(f"{RET}/MF_Unarmed_Walk_{suf}"), ang, 290.0, 1.0)
    for ang, suf in dirs:
        jog = unreal.load_asset(f"{RET}/MF_Unarmed_Jog_{suf}")
        add_sample(jog, ang, 580.0, 1.0)
        add_sample(jog, ang, 900.0, 900.0 / 580.0)

    bs.set_editor_property("sample_data", samples)
    if hasattr(unreal, "KWKachiAnimLibrary") and hasattr(unreal.KWKachiAnimLibrary, "resample_blend_space"):
        log("BS resample:", unreal.KWKachiAnimLibrary.resample_blend_space(bs))
    EAL.save_asset(bs_path)
    log("BS_Idle_Walk_Run updated samples=", len(bs.get_editor_property("sample_data")))


def fix_abp():
    abp_path = ROOT + "/ABP_Kachi"
    abp = unreal.load_asset(abp_path)
    if not abp:
        log("ERROR missing ABP", abp_path)
        return

    # 1. EventGraph edits
    for g in BEL.list_graphs(abp):
        if g.get_name() != "EventGraph":
            continue
        ed = unreal.BlueprintGraphEditor.get_graph_editor(g)
        nodes = list(ed.list_all_nodes())

        # 1a. Rewire Set Ground Speed <- GetMeshSpaceGroundSpeed(self)
        set_gs = next((n for n in nodes if n.get_class().get_name() == "K2Node_VariableSet" and title_of(n) == "Set Ground Speed"), None)
        if set_gs:
            gs_in = pin(set_gs, "Ground Speed")
            existing_ms = next((n for n in nodes if "Mesh Space Ground Speed" in title_of(n) or "GetMeshSpaceGroundSpeed" in title_of(n)), None)
            if not existing_ms:
                matches = BlueprintTools.find_node_types(g, "GetMeshSpaceGroundSpeed")
                log("GetMeshSpaceGroundSpeed matches:", matches)
                if matches:
                    existing_ms = BlueprintTools.create_node(g, matches[0], unreal.IntPoint(-260, 260))
            if existing_ms and gs_in:
                ret_pin = pin(existing_ms, "ReturnValue")
                if ret_pin:
                    for c in list(gs_in.list_connected_pins()):
                        c.break_single_pin_link(gs_in)
                    ok = ret_pin.try_create_connection(gs_in)
                    log("Set Ground Speed <- GetMeshSpaceGroundSpeed:", ok)
                    # Remove obsolete Vector Length XY if no longer connected
                    vlen = next((n for n in ed.list_all_nodes() if title_of(n) == "Vector Length XY"), None)
                    if vlen:
                        vout = pin(vlen, "ReturnValue")
                        if vout and not vout.list_connected_pins():
                            ed.remove_nodes([vlen])
                            log("removed obsolete Vector Length XY")
        else:
            log("WARNING Set Ground Speed node not found")

        # 1b. Remove acceleration gate: Should Move = Ground Speed > 5.0
        nodes = list(ed.list_all_nodes())
        setm = next((n for n in nodes if n.get_class().get_name() == "K2Node_VariableSet" and title_of(n) == "Set Should Move"), None)
        gt = next((n for n in nodes if title_of(n) == "float > float"), None)
        if setm and gt:
            b_pin = pin(gt, "B")
            if b_pin:
                try:
                    b_pin.set_pin_value("5.0")
                except Exception as ex:
                    log("set float>B skip", ex)
            dst = pin(setm, "Should Move")
            src = pin(gt, "ReturnValue")
            if dst and src:
                for c in list(dst.list_connected_pins()):
                    c.break_single_pin_link(dst)
                log("Should Move <- GroundSpeed > 5.0:", src.try_create_connection(dst))
                dead = [n for n in nodes if title_of(n) in ("AND Boolean", "Not Equal (Vector)", "GetCurrentAcceleration")]
                for n in nodes:
                    if title_of(n) == "Get MovementComponent":
                        outs = [c for p in n.list_all_pins() for c in p.list_connected_pins()]
                        if outs and all(title_of(c.get_owning_node()) == "GetCurrentAcceleration" for c in outs):
                            dead.append(n)
                if dead:
                    ed.remove_nodes(dead)
                    log("removed acceleration gate nodes:", len(dead))
        else:
            log("Should Move / float>float status:", bool(setm), bool(gt))

        # 1c. Tighten Direction clamp (-22..22) when bOrientRotationToMovement is enabled
        for n in list(ed.list_all_nodes()):
            if title_of(n) == "Clamp (Float)":
                pmin, pmax = pin(n, "Min"), pin(n, "Max")
                if pmin and pmax:
                    try:
                        pmin.set_pin_value("-22.0")
                        pmax.set_pin_value("22.0")
                        log("tightened Direction clamp to [-22, 22]")
                    except Exception as ex:
                        log("clamp set skip", ex)

    # 2. AnimGraph: bypass unused mannequin Foot IK ControlRig
    for g in BEL.list_graphs(abp):
        if g.get_name() != "AnimGraph":
            continue
        ed = unreal.BlueprintGraphEditor.get_graph_editor(g)
        for n in list(ed.list_all_nodes()):
            if n.get_class().get_name() == "AnimGraphNode_ControlRig":
                src = pin(n, "Source")
                upstream = list(src.list_connected_pins()) if src else []
                outp = pin(n, "Pose")
                downstream = list(outp.list_connected_pins()) if outp else []
                ed.remove_nodes([n])
                for u in upstream:
                    for d in downstream:
                        log("bypass ControlRig:", u.try_create_connection(d))
        # Clean up orphaned helper nodes that only fed ControlRig
        for _ in range(3):
            removed = 0
            for n in list(ed.list_all_nodes()):
                if n.get_class().get_name().startswith("K2Node"):
                    if not any(p.list_connected_pins() for p in n.list_all_pins()):
                        ed.remove_nodes([n])
                        removed += 1
            if not removed:
                break

    BEL.compile_blueprint(abp)
    EAL.save_asset(abp_path)
    try:
        log("ABP_Kachi compile status:", abp.get_editor_property("status"))
    except Exception:
        pass
    errs = 0
    for g in BEL.list_graphs(abp):
        ed = unreal.BlueprintGraphEditor.get_graph_editor(g)
        for n in ed.list_nodes_with_errors():
            errs += 1
            log("NODE ERROR", g.get_name(), n.get_class().get_name(), title_of(n))
    log("DONE ABP_Kachi errors=", errs)


if __name__ == "__main__":
    fix_blendspace()
    fix_abp()
