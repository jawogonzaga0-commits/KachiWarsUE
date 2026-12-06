"""Step 4: ABP_<Robot> — velocity-driven locomotion + DefaultSlot for montages.
Python cannot create AnimGraph nodes in 5.8, so the template ABP_Unarmed is COPIED into our folder (template untouched),
retargeted to the robot skeleton and rewired: GroundSpeed (Character velocity Size2D) -> 1D blend space X,
idle/jump/fall/land players -> robot idle, mannequin foot-IK Control Rig node removed.
Usage: kw_run.ps1 py build_robot_abp.py -ScriptArgs "MinionRobot|GpuMonster" """
import unreal, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kw_robots_common as C
robot = sys.argv[1] if len(sys.argv) > 1 else 'MinionRobot'
cfg = C.ROBOTS[robot]; folder = cfg['folder']
TEMPLATE = '/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed'
path = f'{folder}/ABP_{robot}'
BEL = unreal.BlueprintEditorLibrary
mesh = unreal.load_asset(f'{folder}/SKM_{robot}')
skel = mesh.get_editor_property('skeleton')
idle = unreal.load_asset(f'{folder}/Anims/A_{robot}_Idle')
bs = unreal.load_asset(f'{folder}/Anims/BS_{robot}_Locomotion')

C.hard_delete(path)
abp = unreal.EditorAssetLibrary.duplicate_asset(TEMPLATE, path)
try:
    abp.set_editor_property('target_skeleton', skel)
except Exception as ex:
    C.log('target_skeleton set failed', ex)
C.log('abp skeleton', abp.get_editor_property('target_skeleton').get_path_name())
try:
    abp.set_editor_property('preview_skeletal_mesh', mesh)
except Exception:
    pass

def pin(node, name, direction=None):
    for p in node.list_all_pins():
        if str(p.get_pin_name()) == name and (direction is None or p.get_pin_direction() == direction):
            return p
    return None

for g in BEL.list_graphs(abp):
    ed = unreal.BlueprintGraphEditor.get_graph_editor(g)
    nodes = list(ed.list_all_nodes())
    for n in nodes:
        cls = n.get_class().get_name()
        if cls == 'AnimGraphNode_SequencePlayer':
            st = n.get_editor_property('node')
            st.set_editor_property('sequence', idle)
            n.set_editor_property('node', st)
            C.log('seq player ->', g.get_name(), n.get_editor_property('node').get_editor_property('sequence').get_name())
        elif cls == 'AnimGraphNode_BlendSpacePlayer':
            st = n.get_editor_property('node')
            st.set_editor_property('blend_space', bs)
            n.set_editor_property('node', st)
            x, y = pin(n, 'X'), pin(n, 'Y')
            src = None
            for c in (y.list_connected_pins() if y else []):
                src = c
            for p in (x, y):
                if p:
                    for c in list(p.list_connected_pins()):
                        c.break_single_pin_link(p)
            if src and x:
                C.log('rewire GroundSpeed -> X', src.try_create_connection(x))
            C.log('blendspace player ->', n.get_editor_property('node').get_editor_property('blend_space').get_name())
        elif cls == 'AnimGraphNode_ControlRig':
            src = pin(n, 'Source')
            upstream = list(src.list_connected_pins()) if src else []
            outp = pin(n, 'Pose')
            downstream = list(outp.list_connected_pins()) if outp else []
            ed.remove_nodes([n])
            for u in upstream:
                for d in downstream:
                    C.log('bypass control rig', u.try_create_connection(d))
# ShouldMove = GroundSpeed > 3 only. The template also requires CurrentAcceleration != 0, which is zero for AI
# path-following / direct velocity moves (minions are AI driven) and would leave them gliding in Idle.
for g in BEL.list_graphs(abp):
    if g.get_name() != 'EventGraph': continue
    ed = unreal.BlueprintGraphEditor.get_graph_editor(g)
    nodes = list(ed.list_all_nodes())
    title = lambda n: str(n.get_node_title()).replace('\n', ' ')
    setm = next((n for n in nodes if n.get_class().get_name() == 'K2Node_VariableSet' and title(n) == 'Set ShouldMove'), None)
    gt = next((n for n in nodes if title(n) == 'float > float'), None)
    if setm and gt:
        dst = pin(setm, 'ShouldMove')
        src = pin(gt, 'ReturnValue')
        for c in list(dst.list_connected_pins()):
            c.break_single_pin_link(dst)
        C.log('ShouldMove <- GroundSpeed>3', src.try_create_connection(dst))
        dead = [n for n in nodes if title(n) in ('AND Boolean', 'Not Equal (Vector)', 'GetCurrentAcceleration')]
        for n in nodes:   # the MovementComponent getter that only fed GetCurrentAcceleration
            if title(n) == 'Get MovementComponent':
                outs = [c for p in n.list_all_pins() for c in p.list_connected_pins()]
                if outs and all(str(c.get_owning_node().get_node_title()) == 'GetCurrentAcceleration' for c in outs):
                    dead.append(n)
        ed.remove_nodes(dead)
        C.log('removed acceleration gate nodes', len(dead))
    else:
        C.log('WARNING ShouldMove nodes not found', bool(setm), bool(gt))
# orphaned nodes feeding the deleted control rig (NOT IsFalling) are harmless; remove them for a clean graph
for g in BEL.list_graphs(abp):
    if g.get_name() != 'AnimGraph': continue
    ed = unreal.BlueprintGraphEditor.get_graph_editor(g)
    for n in list(ed.list_all_nodes()):
        if n.get_class().get_name().startswith('K2Node') and not any(p.list_connected_pins() for p in n.list_all_pins()):
            ed.remove_nodes([n])
    for n in ed.list_all_nodes():
        C.log('AnimGraph node', n.get_class().get_name(), str(n.get_node_title()).replace('\n', ' '))
BEL.compile_blueprint(abp)
C.save(path)
try:
    st = abp.get_editor_property('status')
    C.log('blueprint status', st)
except Exception as ex:
    C.log('status n/a', ex)
for g in BEL.list_graphs(abp):
    ed = unreal.BlueprintGraphEditor.get_graph_editor(g)
    for n in ed.list_nodes_with_errors():
        C.log('NODE ERROR', g.get_name(), n.get_class().get_name(), n.get_editor_property('error_msg') if True else '')
    for n in ed.list_nodes_with_warnings():
        C.log('node warning', g.get_name(), n.get_class().get_name())
C.log('DONE abp', path)
