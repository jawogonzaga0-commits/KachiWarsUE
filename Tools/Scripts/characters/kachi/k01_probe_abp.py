# Probe: dump graphs/nodes/pins of Epic's template anim blueprints (read-only).
import unreal
BEL = unreal.BlueprintEditorLibrary
for path in ["/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed", "/Game/Variant_Combat/Anims/ABP_Manny_Combat"]:
    bp = unreal.load_asset(path)
    print("KW ===", path, bp.get_class().get_name())
    print("KW vars", [str(v) for v in BEL.list_member_variable_names(bp, False)])
    for g in BEL.list_graphs(bp):
        nodes = list(unreal.BlueprintGraphEditor.get_graph_editor(g).list_all_nodes())
        print("KW graph", g.get_name(), g.get_class().get_name(), len(nodes))
        for n in nodes:
            try:
                pins = []
                for p in n.list_all_pins():
                    con = [(c.get_owning_node().get_name(), str(c.get_pin_name())) for c in p.list_connected_pins()]
                    v = ""
                    try: v = p.get_pin_value()
                    except Exception: pass
                    pins.append((str(p.get_pin_name()), v[:40] if v else "", con))
                print("KW   node", n.get_name(), n.get_class().get_name(), "|", str(n.get_node_title()).replace("\n", " / "), pins)
            except Exception as e:
                print("KW   node", n.get_name(), n.get_class().get_name(), "ERR", e)
bp = unreal.load_asset("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed")
g = [x for x in BEL.list_graphs(bp) if x.get_name() == "AnimGraph"][0]
ed = unreal.BlueprintGraphEditor.get_graph_editor(g)
av = list(ed.list_available_nodes([]))
print("KW available", len(av))
for a in av:
    if any(k in a.lower() for k in ["rigid", "slot", "dynamics", "legik", "two bone", "control rig", "blend", "layered", "state machine", "sequence", "inertial", "foot", "physics", "spring"]):
        print("KW av", a)
