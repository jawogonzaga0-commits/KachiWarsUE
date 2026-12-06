# Probe (read-only): ABP_Kachi graphs, BS_Idle_Walk_Run samples, natural ground speed of each locomotion clip on SK_Kachi.
import unreal
BEL = unreal.BlueprintEditorLibrary
ROOT = "/Game/KachiWars/Characters/Kachi"
def log(*a): print("KW", *a)

abp = unreal.load_asset(ROOT + "/ABP_Kachi")
log("vars", [str(v) for v in BEL.list_member_variable_names(abp, False)])
for g in BEL.list_graphs(abp):
    ed = unreal.BlueprintGraphEditor.get_graph_editor(g)
    nodes = list(ed.list_all_nodes())
    log("graph", g.get_name(), g.get_class().get_name(), len(nodes))
    for n in nodes:
        t = str(n.get_node_title()).replace("\n", " / ")
        extra = ""
        cls = n.get_class().get_name()
        try:
            if cls in ("AnimGraphNode_SequencePlayer", "AnimGraphNode_BlendSpacePlayer"):
                st = n.get_editor_property("node")
                for k in ("sequence", "blend_space", "play_rate", "loop_animation"):
                    try: extra += " %s=%s" % (k, st.get_editor_property(k))
                    except Exception: pass
        except Exception as e:
            extra = " ERR %s" % e
        links = []
        for p in n.list_all_pins():
            for c in p.list_connected_pins():
                links.append("%s->%s.%s" % (p.get_pin_name(), str(c.get_owning_node().get_node_title()).replace("\n", " ")[:30], c.get_pin_name()))
            if not p.list_connected_pins():
                try:
                    v = p.get_pin_value()
                    if v: links.append("%s=%s" % (p.get_pin_name(), v[:30]))
                except Exception:
                    pass
        log("  node", cls, "|", t, extra, links[:14])

bs = unreal.load_asset(ROOT + "/Anims/Retargeted/BS_Idle_Walk_Run")
if bs:
    for k in ("blend_parameters", "sample_data", "interpolation_param", "target_weight_interpolation_speed_per_sec"):
        try:
            v = bs.get_editor_property(k)
            if k == "sample_data":
                for s in v:
                    log("BS sample", s.get_editor_property("animation").get_name() if s.get_editor_property("animation") else None, s.get_editor_property("sample_value"), s.get_editor_property("rate_scale"))
            elif k == "blend_parameters":
                for b in v:
                    log("BS axis", b.get_editor_property("display_name"), b.get_editor_property("min"), b.get_editor_property("max"), b.get_editor_property("grid_num"))
            else:
                log("BS", k, v)
        except Exception as e:
            log("BS", k, "ERR", e)

AL = unreal.AnimationLibrary
mesh = unreal.load_asset(ROOT + "/SKM_Kachi")
skel = mesh.get_editor_property("skeleton")

def chain_tf(anim, bones, t):
    tf = unreal.Transform()
    for b in bones:
        local = AL.get_bone_pose_for_time(anim, b, t, False)
        tf = local.multiply(tf)
    return tf

def speed_probe(path):
    a = unreal.load_asset(path)
    if not a:
        log("missing", path); return
    L = a.get_play_length()
    n = 60
    dt = L / n
    side = {}
    for s in ("l", "r"):
        bones = ["root", "pelvis", "thigh_" + s, "calf_" + s, "foot_" + s, "ball_" + s]
        pts = [chain_tf(a, bones, i * dt).translation for i in range(n + 1)]
        side[s] = pts
    # forward axis: mannequin faces +Y in asset space
    vs = []
    for i in range(n):
        lo = "l" if side["l"][i].z < side["r"][i].z else "r"
        p0, p1 = side[lo][i], side[lo][i + 1]
        vs.append((-(p1.y - p0.y) / dt, p0.z))
    zmin = min(min(p.z for p in side["l"]), min(p.z for p in side["r"]))
    planted = sorted(v for v, z in vs if z < zmin + 3.0)
    med = planted[len(planted) // 2] if planted else 0
    yr = max(p.y for p in side["l"]) - min(p.y for p in side["l"])
    log("CLIP %-60s len %.3f  plantedFootSpeed median %.1f cm/s (n=%d)  footYrange %.1f  zmin %.1f" % (a.get_name(), L, med, len(planted), yr, zmin))

for p in [ROOT + "/Anims/Retargeted/MF_Unarmed_Walk_Fwd", ROOT + "/Anims/Retargeted/MF_Unarmed_Jog_Fwd",
          ROOT + "/Anims/Mixamo/Kachi_Mixamo_Walk", ROOT + "/Anims/Mixamo/SKM_MixamoSource_Anim"]:
    try:
        speed_probe(p)
    except Exception as e:
        log("probe err", p, e)
for a in unreal.EditorAssetLibrary.list_assets(ROOT + "/Anims", recursive=True):
    log("asset", a)
