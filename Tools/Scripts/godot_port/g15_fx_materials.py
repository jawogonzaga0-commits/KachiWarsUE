"""Materials of KWSmallFx.cpp: small_fx.gdshader, blood_strand.gdshader and blood_pool.gdshader of the Godot version, picture part only
(the shape of the mesh is made in C++). Vertex data: UV0 = place in the sprite, -1..1; UV1 = age, white; UV2 = random, length; UV3 = shape, strength.
kw_run.ps1 py Tools/Scripts/godot_port/g15_fx_materials.py -AllowRender"""
import unreal, re
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()); DIR = '/Game/KachiWars/VFX/GodotFx'
G = P + '../KachiWar Godo/match/'; eal, mel = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary; at = unreal.AssetToolsHelpers.get_asset_tools()
CO, MP = unreal.CustomMaterialOutputType, unreal.MaterialProperty


def hlsl(name):
    """functions and the body of fragment(), as HLSL"""
    s = re.sub(r'//[^\n]*', '', open(G + name, encoding='utf8').read())
    def block(i):
        d = 0
        for j in range(s.index('{', i), len(s)):
            d += (s[j] == '{') - (s[j] == '}')
            if d == 0: return s[i:j + 1]
    fs = [block(m.start()) for m in re.finditer(r'^(float|vec3) \w+\(', s, re.M)]; main = block(s.index('void fragment()')); main = main[main.index('{') + 1:-1]
    def conv(t):
        t = re.sub(r'abs\(mat2\(vec2\(cos\(turn\), sin\(turn\)\), vec2\(-sin\(turn\), cos\(turn\)\)\) \* p\)', 'abs(float2(cos(turn) * p.x - sin(turn) * p.y, sin(turn) * p.x + cos(turn) * p.y))', t)
        t = re.sub(r'mat2\(vec2\(cos\(turn\), sin\(turn\)\), vec2\(-sin\(turn\), cos\(turn\)\)\) \* p', 'float2(cos(turn) * p.x - sin(turn) * p.y, sin(turn) * p.x + cos(turn) * p.y)', t)
        t = re.sub(r'\bvec3\((\d+\.\d+)\)', r'float3(\1, \1, \1)', t)
        for a, b in (('vec2', 'float2'), ('vec3', 'float3'), ('vec4', 'float4'), ('fract', 'frac'), ('mix', 'lerp'), ('atan', 'atan2'), ('TIME', 'T')): t = re.sub(r'\b%s\b' % a, b, t)
        return t
    names = [re.match(r'(?:float|vec3) (\w+)\(', f)[1] for f in fs]; main = conv(main); body = '\n'.join(conv(f) for f in fs)
    for n in names: main = re.sub(r'\b%s\(' % n, 'f_.fn_%s(' % n, main); body = re.sub(r'\b%s\(' % n, 'fn_%s(' % n, body)     # line is a word of HLSL
    return 'struct Fns { %s }; Fns f_;\n' % body + main


def make(name, blend, code, inputs, extra=('ALPHA',)):
    p = DIR + '/' + name
    if eal.does_asset_exist(p): m = unreal.load_asset(p); mel.delete_all_material_expressions(m)
    else: m = at.create_asset(name, DIR, unreal.Material, unreal.MaterialFactoryNew())
    for k, v in dict(blend_mode=blend, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True).items(): m.set_editor_property(k, v)
    c = mel.create_material_expression(m, unreal.MaterialExpressionCustom, -400, 0); c.set_editor_property('code', code); c.set_editor_property('output_type', CO.CMOT_FLOAT3); arr = []
    for n in inputs: i = unreal.CustomInput(); i.set_editor_property('input_name', n); arr.append(i)
    c.set_editor_property('inputs', arr); o = unreal.CustomOutput(); o.set_editor_property('output_name', 'ALPHA'); o.set_editor_property('output_type', CO.CMOT_FLOAT1); c.set_editor_property('additional_outputs', [o])
    for k, (n, v) in enumerate(inputs.items()):
        if isinstance(v, int): x = mel.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, -800, k * 120); x.set_editor_property('coordinate_index', v)
        else: x = mel.create_material_expression(m, getattr(unreal, 'MaterialExpression' + v), -800, k * 120)
        assert mel.connect_material_expressions(x, '', c, n), n
    assert mel.connect_material_property(c, 'return', MP.MP_EMISSIVE_COLOR) and mel.connect_material_property(c, 'ALPHA', MP.MP_OPACITY)
    mel.recompile_material(m); eal.save_loaded_asset(m); print('KWF', name, mel.get_statistics(m).num_pixel_shader_instructions)


BM = unreal.BlendMode
make('M_KWG_SmallFx', BM.BLEND_ALPHA_COMPOSITE, 'float2 UV = P0; int shape = int(C.x + 0.5); float4 more = float4(A.x, A.y, B.x, B.y); float4 tint = float4(Col.rgb, C.y); float3 ALBEDO; ALPHA = 0;\n' + hlsl('small_fx.gdshader') + '\nreturn ALBEDO;', dict(P0=0, A=1, B=2, C=3, Col='VertexColor'))
make('M_KWG_BloodStrand', BM.BLEND_TRANSLUCENT, 'float2 at = P0; float seed = A.x; float4 look = float4(0, 1, 1, A.y); float3 ALBEDO; ALPHA = 0;\n' + hlsl('blood_strand.gdshader') + '\nreturn ALBEDO;', dict(P0=0, A=1, T='Time'))
make('M_KWG_BloodPool', BM.BLEND_TRANSLUCENT, 'float2 UV = P0 * 0.5 + 0.5; float spread = A.x, strength = A.y, seed = B.x; float3 ALBEDO; ALPHA = 0;\n' + hlsl('blood_pool.gdshader') + '\nreturn ALBEDO;', dict(P0=0, A=1, B=2, T='Time'))
print('KWF DONE g15')
