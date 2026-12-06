# Kachi locomotion fix (ABP_Kachi + its blend space). Idempotent.
#  1. ShouldMove = GroundSpeed > 3. Epic's template also required CurrentAcceleration != 0, which is always zero for AI path
#     following (every hero, player included, is moved by KWHeroAIController -> RequestDirectMove), so heroes slid in Idle.
#  2. GroundSpeed = UKWKachiAnimLibrary::GetMeshSpaceGroundSpeed (world speed / mesh scale). Heroes are scaled ~1.6x to their
#     class height; the blend space is authored at the clips' natural speeds, so it must be fed mesh-space speed.
#  3. BS_Idle_Walk_Run speed axis = the measured natural root speeds of the retargeted clips (walk 290, jog 580 cm/s on
#     SK_Kachi, w01_probe_rootspeed.py) plus a rate-scaled jog row (x1.55 at 900) so hasted heroes keep their feet planted.
import unreal
from editor_toolset.toolsets.blueprint import _BlueprintCache

ROOT = "/Game/KachiWars/Characters/Kachi"
WALK, JOG, FAST, FAST_RATE = 290.0, 580.0, 900.0, 900.0 / 580.0
BEL = unreal.BlueprintEditorLibrary
def log(*a): print("KW", *a)

abp = unreal.load_asset(ROOT + "/ABP_Kachi")
eg = [g for g in BEL.list_graphs(abp) if g.get_name() == "EventGraph"][0]
ed = unreal.BlueprintGraphEditor.get_graph_editor(eg)
title = lambda n: str(n.get_node_title()).replace("\n", " ")

def pin(node, name):
    for p in node.list_all_pins():
        if str(p.get_pin_name()) == name:
            return p
    return None

nodes = list(ed.list_all_nodes())
# ---- 1. ShouldMove without the acceleration gate
setm = next((n for n in nodes if n.get_class().get_name() == "K2Node_VariableSet" and title(n) == "Set Should Move"), None)
gt = next((n for n in nodes if title(n) == "float > float"), None)
dead = [n for n in nodes if title(n) in ("AND Boolean", "Not Equal (Vector)", "GetCurrentAcceleration")]
if setm and gt and dead:
    dst = pin(setm, "Should Move")
    for c in list(dst.list_connected_pins()):
        c.break_single_pin_link(dst)
    log("ShouldMove <- GroundSpeed > 3:", pin(gt, "ReturnValue").try_create_connection(dst))
    for n in nodes:
        if title(n) == "Get MovementComponent":
            outs = [c for p in n.list_all_pins() for c in p.list_connected_pins()]
            if outs and all(title(c.get_owning_node()) == "GetCurrentAcceleration" for c in outs):
                dead.append(n)
    ed.remove_nodes(dead)
    log("removed acceleration gate nodes", len(dead))
else:
    log("acceleration gate already removed" if setm and gt else "WARNING ShouldMove nodes not found")

# ---- 2. mesh-space ground speed
nodes = list(ed.list_all_nodes())
setgs = next((n for n in nodes if n.get_class().get_name() == "K2Node_VariableSet" and title(n) == "Set Ground Speed"), None)
gs_pin = pin(setgs, "Ground Speed") if setgs else None
src = [c.get_owning_node() for c in gs_pin.list_connected_pins()] if gs_pin else []
if src and "GetMeshSpaceGroundSpeed" in title(src[0]).replace(" ", ""):
    log("ground speed already mesh-space")
elif gs_pin:
    cache = _BlueprintCache.get(eg)
    ids = [n for v in cache.values() for n in v if "meshspacegroundspeed" in n.lower().replace(" ", "")]
    log("node type ids", ids)
    fn = ed.create_node_from_name(ids[0], unreal.Vector2D(setgs.get_node_pos().x - 260, setgs.get_node_pos().y + 160), [], None)
    for c in list(gs_pin.list_connected_pins()):
        c.break_single_pin_link(gs_pin)
    log("GroundSpeed <- GetMeshSpaceGroundSpeed:", pin(fn, "ReturnValue").try_create_connection(gs_pin))
    # the old VectorLengthXY node only fed GroundSpeed; remove it if orphaned
    for n in src:
        if not any(p.list_connected_pins() for p in n.list_all_pins() if p.get_pin_direction() == unreal.EdGraphPinDirection.EGPD_OUTPUT):
            ed.remove_nodes([n])
            log("removed", title(n))
BEL.compile_blueprint(abp)
unreal.EditorAssetLibrary.save_asset(abp.get_path_name())

# ---- 3. blend space speeds
bs = unreal.load_asset(ROOT + "/Anims/Retargeted/BS_Idle_Walk_Run")
samples = list(bs.get_editor_property("sample_data"))
base = [s for s in samples if abs(s.get_editor_property("rate_scale") - 1.0) < 1e-3 or s.get_editor_property("sample_value").y < 650]
new = []
jogs = []
for s in base:
    v = s.get_editor_property("sample_value")
    a = s.get_editor_property("animation")
    name = a.get_name() if a else ""
    if v.y >= 650:
        continue   # previous fast row, rebuilt below
    if "Walk" in name:
        s.set_editor_property("sample_value", unreal.Vector(v.x, WALK, 0))
    elif "Jog" in name:
        s.set_editor_property("sample_value", unreal.Vector(v.x, JOG, 0))
        jogs.append((a, v.x))
    new.append(s)
for a, x in jogs:
    f = unreal.BlendSample()
    f.set_editor_property("animation", a)
    f.set_editor_property("sample_value", unreal.Vector(x, FAST, 0))
    f.set_editor_property("rate_scale", FAST_RATE)
    new.append(f)
params = list(bs.get_editor_property("blend_parameters"))
params[1].set_editor_property("max", FAST)
params[1].set_editor_property("grid_num", 6)
bs.set_editor_property("blend_parameters", params)
bs.set_editor_property("sample_data", new)
unreal.EditorAssetLibrary.save_asset(bs.get_path_name())
for s in bs.get_editor_property("sample_data"):
    a = s.get_editor_property("animation")
    log("BS sample", a.get_name() if a else None, s.get_editor_property("sample_value"), round(s.get_editor_property("rate_scale"), 3))
log("BS speed axis", bs.get_editor_property("blend_parameters")[1].get_editor_property("min"), bs.get_editor_property("blend_parameters")[1].get_editor_property("max"))
log("DONE locomotion fix")
