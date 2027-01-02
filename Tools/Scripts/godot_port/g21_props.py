"""Power runes and boss drops (g20_export_props.gd) -> /Game/KachiWars/Arena3LaneG/Props. Two meshes each: _Base stands, _Core hovers and turns (KWArenaDirector.cpp, KWBossDropItem.cpp).
python g21_props.py            makes the .glb files and cuts the pictures (numpy + Pillow)
kw_run.ps1 py Tools/Scripts/godot_port/g21_props.py -AllowRender        imports them
UV1 = tint r g, UV2 = tint b + strength of the glow, UV3 = glow colour r g, UV4 = glow colour b. One slot for each picture."""
import json, os, struct, sys
P = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..')); S = P + '/Saved/GodotPort/props'
LOOKS = ['Shine', 'Stone', 'Steel', 'Gold', 'Runes', 'Circuit', 'Crystal']      # ShopProps.Look + 1


def cut():
    import numpy as np
    from PIL import Image
    for n in ('albedo', 'surface'):
        im = Image.open(f'{S}/{n}.png').convert('RGBA')
        for i in range(6): im.crop((0, 512 * i, 512, 512 * i + 512)).save(f'{S}/T_KWG_Prop_{LOOKS[i + 1]}_{n[0].upper()}.png')
    for name, d in json.load(open(S + '/props.json')).items():
        a = {k: np.array(d[k], float) for k in ('pos', 'nrm', 'uv', 'uv2', 'col')}; idx = np.array(d['idx']).reshape(-1, 3); g = np.array(d['glow']) ** 2.2
        for part in (0, 1):
            views, acc, blob, pr, mats = [], [], bytearray(), [], []
            def add(x, comp, kind, target, bounds=False):
                x = np.ascontiguousarray(x); views.append({'buffer': 0, 'byteOffset': len(blob), 'byteLength': x.nbytes, 'target': target})
                e = {'bufferView': len(views) - 1, 'componentType': comp, 'count': len(x), 'type': kind}
                if bounds: e['min'] = x.min(0).tolist(); e['max'] = x.max(0).tolist()
                acc.append(e); blob.extend(x.tobytes()); return len(acc) - 1
            for look in range(7):
                f = idx[(a['uv2'][idx[:, 0], 0].round() == look - 1) & (a['uv2'][idx[:, 0], 1].round() == part)]
                if not len(f): continue
                use, inv = np.unique(f, return_inverse=True); n = len(use); c = a['col'][use]; t = c[:, :3] ** 2.2; z = np.zeros(n); f32 = lambda x: np.asarray(x).astype('<f4')
                at = {'POSITION': add(f32(a['pos'][use]), 5126, 'VEC3', 34962, True), 'NORMAL': add(f32(a['nrm'][use]), 5126, 'VEC3', 34962)}
                for k, uv in enumerate((a['uv'][use], t[:, :2], np.stack([t[:, 2], c[:, 3]], 1), np.stack([z + g[0], z + g[1]], 1), np.stack([z + g[2], z], 1))): at[f'TEXCOORD_{k}'] = add(f32(uv), 5126, 'VEC2', 34962)
                pr.append({'attributes': at, 'indices': add(inv.reshape(-1, 3)[:, [0, 2, 1]].astype('<u4').reshape(-1), 5125, 'SCALAR', 34963), 'material': len(mats)}); mats.append({'name': LOOKS[look]})
            fn = f"SM_KWG_{name}_{'Core' if part else 'Base'}"; blob += b'\0' * (-len(blob) % 4)
            js = json.dumps({'asset': {'version': '2.0'}, 'scene': 0, 'scenes': [{'nodes': [0]}], 'nodes': [{'mesh': 0, 'name': fn}], 'meshes': [{'name': fn, 'primitives': pr}], 'materials': mats, 'accessors': acc, 'bufferViews': views, 'buffers': [{'byteLength': len(blob)}]}).encode(); js += b' ' * (-len(js) % 4)
            open(f'{S}/{fn}.glb', 'wb').write(struct.pack('<III', 0x46546C67, 2, 28 + len(js) + len(blob)) + struct.pack('<II', len(js), 0x4E4F534A) + js + struct.pack('<II', len(blob), 0x004E4942) + blob); print(fn, [m['name'] for m in mats], len(blob))


CODE = '''float4 c = Texture2DSample(Albedo, AlbedoSampler, UV), s = Texture2DSample(Surface, SurfaceSampler, UV); float3 tint = float3(A, B.x); float glow = c.a * B.y;
float2 b = float2(s.a, s.g) * 2.0 - 1.0; Nrm = normalize(float3(b.x, -b.y, sqrt(max(0.05, 1.0 - dot(b, b))))); Metal = s.r; Rough = clamp(s.b, 0.06, 1.0);
Emit = float3(G, H.x) * glow * (1.25 + 0.3 * sin(T * 1.9)) * Power; return c.rgb * tint * (1.0 - 0.7 * min(glow, 1.0));'''


def assets():
    import unreal
    DIR = '/Game/KachiWars/Arena3LaneG/Props'; eal, mel = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary; at = unreal.AssetToolsHelpers.get_asset_tools(); MP, CO, ST = unreal.MaterialProperty, unreal.CustomMaterialOutputType, unreal.MaterialSamplerType
    def task(fn, name, opt=None):
        t = unreal.AssetImportTask()
        for k, v in dict(filename=fn, destination_path=DIR, destination_name=name, automated=True, replace_existing=True, save=False).items(): t.set_editor_property(k, v)
        if opt: t.set_editor_property('options', opt)
        at.import_asset_tasks([t]); x = unreal.load_asset(DIR + '/' + name); assert x, name; return x
    for l in LOOKS[1:]:
        for k in 'AS':
            t = task(f'{S}/T_KWG_Prop_{l}_{k}.png', f'T_KWG_Prop_{l}_{k}'); t.set_editor_property('srgb', k == 'A'); t.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_BC7); eal.save_loaded_asset(t)
    def mat(name):
        p = DIR + '/' + name
        if eal.does_asset_exist(p): m = unreal.load_asset(p); mel.delete_all_material_expressions(m); return m
        return at.create_asset(name, DIR, unreal.Material, unreal.MaterialFactoryNew())
    def node(m, cls, y, **kw):
        x = mel.create_material_expression(m, getattr(unreal, 'MaterialExpression' + cls), -800, y)
        for k, v in kw.items(): x.set_editor_property(k, v)
        return x
    def custom(m, code, ins, outs):
        c = node(m, 'Custom', 0, code=code, output_type=CO.CMOT_FLOAT3); arr = []; ex = []
        for n in ins: i = unreal.CustomInput(); i.set_editor_property('input_name', n); arr.append(i)
        for n, t in outs: o = unreal.CustomOutput(); o.set_editor_property('output_name', n); o.set_editor_property('output_type', t); ex.append(o)
        c.set_editor_property('inputs', arr); c.set_editor_property('additional_outputs', ex)
        for n, x in ins.items(): assert mel.connect_material_expressions(x, '', c, n), n
        return c
    uv = lambda m, i: node(m, 'TextureCoordinate', i * 100, coordinate_index=i)
    m = mat('M_KWG_Prop'); tex = lambda n, k, st: node(m, 'TextureObjectParameter', 700, parameter_name=n, texture=unreal.load_asset(f'{DIR}/T_KWG_Prop_Stone_{k}'), sampler_type=st)
    c = custom(m, CODE, dict(UV=uv(m, 0), A=uv(m, 1), B=uv(m, 2), G=uv(m, 3), H=uv(m, 4), T=node(m, 'Time', 600), Albedo=tex('Albedo', 'A', ST.SAMPLERTYPE_COLOR), Surface=tex('Surface', 'S', ST.SAMPLERTYPE_LINEAR_COLOR), Power=node(m, 'ScalarParameter', 900, parameter_name='Power', default_value=2.5)),
               [('Nrm', CO.CMOT_FLOAT3), ('Metal', CO.CMOT_FLOAT1), ('Rough', CO.CMOT_FLOAT1), ('Emit', CO.CMOT_FLOAT3)])
    for o, p in (('return', MP.MP_BASE_COLOR), ('Nrm', MP.MP_NORMAL), ('Metal', MP.MP_METALLIC), ('Rough', MP.MP_ROUGHNESS), ('Emit', MP.MP_EMISSIVE_COLOR)): assert mel.connect_material_property(c, o, p), o
    mel.recompile_material(m); eal.save_loaded_asset(m); print('KWP', m.get_name(), mel.get_statistics(m).num_pixel_shader_instructions)
    s = mat('M_KWG_PropShine'); s.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    c = custom(s, 'return float3(A, B.x) * B.y * Power;', dict(A=uv(s, 1), B=uv(s, 2), Power=node(s, 'ScalarParameter', 600, parameter_name='Power', default_value=3.0)), [])
    assert mel.connect_material_property(c, 'return', MP.MP_EMISSIVE_COLOR) or mel.connect_material_property(c, '', MP.MP_EMISSIVE_COLOR); mel.recompile_material(s); eal.save_loaded_asset(s)
    mats = {'Shine': s}
    for l in LOOKS[1:]:
        p = f'{DIR}/MI_KWG_Prop_{l}'; i = unreal.load_asset(p) if eal.does_asset_exist(p) else at.create_asset(f'MI_KWG_Prop_{l}', DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(i, m)
        for n, k in (('Albedo', 'A'), ('Surface', 'S')): mel.set_material_instance_texture_parameter_value(i, n, unreal.load_asset(f'{DIR}/T_KWG_Prop_{l}_{k}'))
        mel.update_material_instance(i); eal.save_loaded_asset(i); mats[l] = i
    pipe = unreal.InterchangeGenericAssetsPipeline(); pipe.set_editor_property('use_source_name_for_asset', True); mp, mt, cm = (pipe.get_editor_property(k) for k in ('mesh_pipeline', 'material_pipeline', 'common_meshes_properties')); mt.set_editor_property('import_materials', False)
    for o, k, v in ((mp, 'build_nanite', False), (mp, 'combine_static_meshes', True), (mp, 'collision', False), (mp, 'generate_lightmap_u_vs', False), (cm, 'recompute_normals', False), (cm, 'recompute_tangents', True), (cm, 'use_full_precision_u_vs', True)):
        try: o.set_editor_property(k, v)
        except Exception: pass      # a renamed option keeps its default
    sub = unreal.EditorStaticMeshLibrary      # the subsystem does not exist in a commandlet
    for fn in sorted(f for f in os.listdir(S) if f.endswith('.glb')):
        o = unreal.InterchangePipelineStackOverride(); o.set_editor_property('override_pipelines', [unreal.SoftObjectPath(pipe.get_path_name())]); x = task(f'{S}/{fn}', fn[:-4], o); names = []
        for i, sl in enumerate(x.static_materials):
            n = str(sl.material_slot_name); l = next(l for l in LOOKS if l.lower() in n.lower()); names.append(l); x.set_material(i, mats[l])
            if l == 'Shine': sub.enable_section_cast_shadow(x, False, 0, i)
        b = x.get_bounding_box(); eal.save_loaded_asset(x); print('KWP', fn, names, [round(v) for v in (b.min.x, b.min.z, b.max.x, b.max.z)])
    print('KWP DONE')


try: import unreal
except ImportError: cut()
else: assets()
