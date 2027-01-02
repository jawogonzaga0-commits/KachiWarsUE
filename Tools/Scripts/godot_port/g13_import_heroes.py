"""Imports the hero bodies and clips of the Godot version (g10, g11, g12, g14) into /Game/KachiWars/Characters/Kachi/Heroes.
Additive: the bodies in Kachi/Classes and the shared montages stay. Only assets named here are made again.
kw_run.ps1 py Tools/Scripts/godot_port/g13_import_heroes.py -AllowRender [-ScriptArgs "mat mesh anim <ids>"]   nothing = everything"""
import unreal, sys, os, json
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()); SRC = P + 'Saved/GodotPort/heroes_ue'
K = '/Game/KachiWars/Characters/Kachi'; H = K + '/Heroes'
eal, mel, AL, BEL = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary, unreal.AnimationLibrary, unreal.BlueprintEditorLibrary; at = unreal.AssetToolsHelpers.get_asset_tools()
log = lambda *a: print('KWH', *a)
args = [a for a in sys.argv[1:] if a]; what = [a for a in args if a in ('mat', 'mesh', 'anim')] or ['mat', 'mesh', 'anim']
plays = json.load(open(SRC + '/plays.json')); look = json.load(open(SRC + '/look.json')); arms = json.load(open(SRC + '/arms.json')); CLIPS = plays['clips']
ids = [a for a in args if a in arms] or list(arms)
skel = unreal.load_asset(K + '/SK_Kachi'); base = unreal.load_asset(K + '/SKM_Kachi')
lin = lambda h: [((c / 255 + .055) / 1.055) ** 2.4 if c > 10 else c / 255 / 12.92 for c in (int(h[i:i + 2], 16) for i in (0, 2, 4))]


def fresh(p):
    if eal.does_asset_exist(p):
        if not eal.delete_asset(p): unreal.SystemLibrary.collect_garbage(); assert eal.delete_asset(p), p


def task(fn, name, opts=None):
    t = unreal.AssetImportTask()
    for k, v in dict(filename=fn, destination_path=H, destination_name=name, automated=True, replace_existing=True, save=False).items(): t.set_editor_property(k, v)
    if opts: t.options = opts
    at.import_asset_tasks([t]); return unreal.load_asset(H + '/' + name)


# hero_high.gdshader. The vertex colour of the Godot mesh is in UV1 (r, g) and UV2 (b, a): a says what a part is made of.
HERO = '''float3 tex = Texture2DSample(Albedo, AlbedoSampler, UV).rgb; float3 vc = float3(A, B.x); float a = B.y;
float plain = step(0.6, a), glowing = step(0.6, a) * step(a, 0.85), weapon = step(0.2, a) * step(a, 0.6), lit = step(0.4, a) * step(a, 0.6);
float3 vlin = pow(max(vc, 0.0), 2.2); float3 c = lerp(tex, vlin, plain); float3 s = pow(max(c, 0.0), 1.0 / 2.2);
float high = max(s.r, max(s.g, s.b)), low = min(s.r, min(s.g, s.b)), sat = (high - low) / max(high, 0.001);
float skin = step(s.g, s.r) * step(s.b, s.g) * smoothstep(0.45, 0.65, high) * smoothstep(0.08, 0.16, sat) * (1.0 - smoothstep(0.5, 0.65, sat)) * (1.0 - weapon) * (1.0 - plain);
float grey = 1.0 - smoothstep(0.1, 0.3, sat);
Rough = lerp(lerp(lerp(0.8, 0.45, grey), 0.55, skin), vc.b, weapon); Spec = lerp(lerp(0.4, 0.6, grey), 0.5 + 0.5 * vc.g, weapon); Metal = weapon * vc.g * 0.6;
float strips = lit * saturate((s.b - s.r - 0.3) * 4.0);
float face = 1.0 - abs(dot(normalize(N), normalize(V)));
float edge = weapon * (0.12 + face * face) * (0.85 + 0.15 * sin(T * 2.2));
Emit = c * (weapon * vc.r + strips * 2.5 * Glow + glowing * 2.0 + SelfLight) + WeaponGlow.rgb * edge * 1.6 * Glow + Flash; Skin = c * float3(0.9, 0.45, 0.35) * skin; SkinMask = lerp(1.0, 0.55, skin);
return c;'''


def material():
    CO = unreal.CustomMaterialOutputType; MP = unreal.MaterialProperty; p = H + '/M_KWG_Hero'
    if eal.does_asset_exist(p): m = unreal.load_asset(p); mel.delete_all_material_expressions(m)
    else: m = at.create_asset('M_KWG_Hero', H, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_PREINTEGRATED_SKIN); m.set_editor_property('two_sided', True); y = [0]
    def e(cls, **kw):
        x = mel.create_material_expression(m, getattr(unreal, 'MaterialExpression' + cls), -900, y[0]); y[0] += 130
        for k, v in kw.items(): x.set_editor_property(k, v)
        return x
    tex = e('TextureObjectParameter', parameter_name='BaseTex', texture=unreal.load_asset(H + '/T_KWG_Hero_kachi'))
    ins = dict(UV=e('TextureCoordinate', coordinate_index=0), A=e('TextureCoordinate', coordinate_index=1), B=e('TextureCoordinate', coordinate_index=2), N=e('VertexNormalWS'), V=e('CameraVectorWS'), T=e('Time'), Albedo=tex,
        WeaponGlow=e('VectorParameter', parameter_name='WeaponGlow', default_value=unreal.LinearColor(0, 0, 0, 1)), Glow=e('ScalarParameter', parameter_name='Glow', default_value=1.0),
        Flash=e('ScalarParameter', parameter_name='Flash', default_value=0.0), SelfLight=e('ScalarParameter', parameter_name='SelfLight', default_value=0.03))
    c = e('Custom', code=HERO, output_type=CO.CMOT_FLOAT3); arr = []; ex = []
    for n in ins: i = unreal.CustomInput(); i.set_editor_property('input_name', n); arr.append(i)
    for n, t in (('Rough', 1), ('Spec', 1), ('Metal', 1), ('Emit', 3), ('Skin', 3), ('SkinMask', 1)): o = unreal.CustomOutput(); o.set_editor_property('output_name', n); o.set_editor_property('output_type', CO.CMOT_FLOAT3 if t == 3 else CO.CMOT_FLOAT1); ex.append(o)
    c.set_editor_property('inputs', arr); c.set_editor_property('additional_outputs', ex)
    for n, s in ins.items(): assert mel.connect_material_expressions(s, '', c, n), n
    for o, q in (('return', MP.MP_BASE_COLOR), ('Rough', MP.MP_ROUGHNESS), ('Spec', MP.MP_SPECULAR), ('Metal', MP.MP_METALLIC), ('Emit', MP.MP_EMISSIVE_COLOR), ('Skin', MP.MP_SUBSURFACE_COLOR), ('SkinMask', MP.MP_OPACITY)): assert mel.connect_material_property(c, o, q), o
    mel.set_material_usage(m, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH); mel.recompile_material(m); eal.save_loaded_asset(m); log('material', mel.get_statistics(m).num_pixel_shader_instructions)


def texture(cid):
    tx = task(f'{SRC}/T_KWG_Hero_{cid}.png', f'T_KWG_Hero_{cid}'); tx.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_CHARACTER); tx.set_editor_property('max_texture_size', 2048); eal.save_loaded_asset(tx); return tx


def body(cid):
    tx = texture(cid); n = f'MI_KWG_Hero_{cid}'; p = H + '/' + n
    mi = unreal.load_asset(p) if eal.does_asset_exist(p) else at.create_asset(n, H, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, unreal.load_asset(H + '/M_KWG_Hero')); mel.set_material_instance_texture_parameter_value(mi, 'BaseTex', tx)
    mel.set_material_instance_vector_parameter_value(mi, 'WeaponGlow', unreal.LinearColor(*lin(look[cid]['color']), 1)); mel.update_material_instance(mi); eal.save_asset(p)
    ui = unreal.FbxImportUI()
    for k, v in dict(import_mesh=True, import_as_skeletal=True, mesh_type_to_import=unreal.FBXImportType.FBXIT_SKELETAL_MESH, import_materials=False, import_textures=False, import_animations=False, create_physics_asset=False, skeleton=skel).items(): ui.set_editor_property(k, v)
    sd = ui.get_editor_property('skeletal_mesh_import_data')
    for k, v in dict(import_morph_targets=False, normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS, convert_scene=True, force_front_x_axis=False, update_skeleton_reference_pose=False, use_t0_as_ref_pose=False).items(): sd.set_editor_property(k, v)
    m = task(f'{SRC}/SKM_Kachi_{cid}.fbx', f'SKM_Kachi_{cid}', ui); assert m, cid
    mats = list(m.get_editor_property('materials'))
    for s in mats: s.set_editor_property('material_interface', mi)
    m.set_editor_property('materials', mats); sms = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    for i in range(base.num_sockets()):
        s = base.get_socket_by_index(i); nm = s.get_editor_property('socket_name')
        if m.find_socket(nm): continue
        names = lambda: {str(m.get_socket_by_index(j).socket_name) for j in range(m.num_sockets())}
        c = unreal.new_object(unreal.SkeletalMeshSocket, outer=m); bone = s.get_editor_property('bone_name'); c.set_socket_parent(m, bone); old = names(); m.add_socket(c, False)
        for a in names() - old: sms.rename_socket(m, a, nm)
        c = m.find_socket(nm); c.set_socket_parent(m, bone); c.set_socket_local_transform(s.get_socket_local_transform())
    try: sms.remove_lods(m, [1, 2]); sms.regenerate_lod(m, 3)
    except Exception as x: log('lod', x)
    eal.save_asset(m.get_path_name(), False); b = m.get_bounds()
    log('mesh', cid, 'slots', len(mats), 'sockets', m.num_sockets(), 'lods', sms.get_lod_count(m), 'verts', sms.get_num_verts(m, 0), 'uvs', sms.get_num_uv_sets(m, 0) if hasattr(sms, 'get_num_uv_sets') else '?', 'box z %.1f..%.1f' % (b.origin.z - b.box_extent.z, b.origin.z + b.box_extent.z), m.get_editor_property('skeleton').get_name())


def sequence(cid, mesh, clip, js):
    name = f'Kachi_{clip}_{cid}'; path = f'{H}/Anims/{cid}'; fresh(path + '/' + name)
    f = unreal.AnimSequenceFactory(); f.set_editor_property('target_skeleton', skel); f.set_editor_property('preview_skeletal_mesh', mesh)
    seq = at.create_asset(name, path, unreal.AnimSequence, f); assert seq, name; c = seq.controller; n = js['frames']
    c.open_bracket('KW import', False); c.set_frame_rate(unreal.FrameRate(30, 1), False); c.set_number_of_frames(unreal.FrameNumber(n - 1), False); c.remove_all_bone_tracks(False); one = [unreal.Vector(1, 1, 1)] * n
    for bone, tr in js['tracks'].items():
        c.add_bone_curve(bone, False); c.set_bone_track_keys(bone, [unreal.Vector(*p) for p in tr['t']], [unreal.Quat(*q) for q in tr['q']], one, False)
    c.close_bracket(False)
    seq.set_editor_property('retarget_source_asset', mesh)      # made for this body: the pelvis must not be scaled to another one
    try: seq.set_editor_property('loop', bool(js.get('loop')))
    except Exception: pass
    eal.save_asset(seq.get_path_name(), False); return seq


def montage(cid, clip, seq):
    d = CLIPS[clip]; loops = clip.endswith('_Loop'); name = 'AM_Kachi_' + clip.replace('_Loop', ''); path = f'{H}/Montages/{cid}'; fresh(path + '/' + name)
    f = unreal.AnimMontageFactory(); f.set_editor_property('source_animation', seq); f.set_editor_property('target_skeleton', skel)
    m = at.create_asset(name, path, unreal.AnimMontage, f); L = AL.get_sequence_length(seq); mp = m.get_path_name()
    for prop, v in (('blend_in', d[0]), ('blend_out', d[1])): b = m.get_editor_property(prop); b.set_editor_property('blend_time', v); m.set_editor_property(prop, b)
    if clip in ('Death', 'Victory'): m.set_editor_property('enable_auto_blend_out', False)
    secs = [('A%d' % (i + 1), t) for i, t in enumerate(d[3])] if len(d[3]) > 1 else [('Default', 0.0)]
    unreal.SystemLibrary.execute_console_command(None, 'SET %s CompositeSections (%s)' % (mp, ','.join('(SectionName="%s",NextSectionName="%s",LinkedMontage="%s",SlotIndex=0,SegmentIndex=0,LinkMethod=Absolute,CachedLinkMethod=Absolute,SegmentBeginTime=0.000000,SegmentLength=%.6f,LinkValue=%.6f,LinkedSequence="%s")'
        % (sn, 'Default' if loops else 'None', mp, L, t, seq.get_path_name()) for sn, t in secs)))
    AL.add_animation_notify_track(m, 'Gameplay')
    for t in d[4]: AL.add_animation_notify_event(m, 'Gameplay', min(t, L - .01), unreal.AnimNotify_PlayMontageNotify).set_editor_property('notify_name', 'Hit')
    eal.save_asset(mp, False)


def players(abp, cls):
    for g in BEL.list_graphs(abp):
        for n in list(unreal.BlueprintGraphEditor.get_graph_editor(g).list_all_nodes()):
            if n.get_class().get_name() == cls: yield n, n.get_editor_property('node')


def locomotion(cid, idle, move):
    """One Move clip for every direction, as in the Godot version: its rate follows the speed (0.4 to 2 times that of the hero)."""
    path = f'{H}/Anims/{cid}/BS_Kachi_{cid}'; fresh(path); bs = eal.duplicate_asset(K + '/Anims/Retargeted/BS_Idle_Walk_Run', path); v = look[cid]['speed'] * 100 / arms[cid]['scale']; out = []
    for x in range(-180, 181, 45):
        for seq, y, rate in ((idle, 0, 1.0), (move, v * .4, .4), (move, v, 1.0), (move, min(900.0, v * 2), min(900.0, v * 2) / v)):
            s = unreal.BlendSample(); s.set_editor_property('animation', seq); s.set_editor_property('sample_value', unreal.Vector(x, y, 0)); s.set_editor_property('rate_scale', rate); out.append(s)
    bs.set_editor_property('sample_data', out); r = unreal.KWKachiAnimLibrary.resample_blend_space(bs); eal.save_asset(path, False)
    p = f'{H}/ABP_Kachi_{cid}'; fresh(p); abp = eal.duplicate_asset(K + '/ABP_Kachi', p); n = k = 0
    for node, st in players(abp, 'AnimGraphNode_SequencePlayer'):
        o = st.get_editor_property('sequence')
        if o and o.get_name() == 'MM_Idle': st.set_editor_property('sequence', idle); node.set_editor_property('node', st); n += 1
    for node, st in players(abp, 'AnimGraphNode_BlendSpacePlayer'): st.set_editor_property('blend_space', bs); node.set_editor_property('node', st); k += 1
    BEL.compile_blueprint(abp); bad = sum(len(list(unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors())) for g in BEL.list_graphs(abp)); eal.save_asset(p, False)
    log('abp', cid, 'idle', n, 'blend', k, 'errors', bad, 'resampled', r, 'full speed %.0f' % v); assert n and k and not bad, cid


if 'mat' in what: texture('kachi'); material()
if 'mesh' in what:
    for cid in ids: body(cid)
    unreal.KWKachiAnimLibrary.setup_shared_proportions(skel, True); eal.save_asset(K + '/SK_Kachi', False)
if 'anim' in what:
    for cid in ids:
        mesh = unreal.load_asset(f'{H}/SKM_Kachi_{cid}'); js = json.load(open(f'{SRC}/{cid}_clips.json')); done = {}
        for clip, d in js['clips'].items():
            done[clip] = sequence(cid, mesh, clip, d)
            if clip in CLIPS: montage(cid, clip, done[clip])
        locomotion(cid, done['Idle'], done['Move']); log('anim', cid, len(done), 'clips'); unreal.SystemLibrary.collect_garbage()
log('DONE g13', what, len(ids))
