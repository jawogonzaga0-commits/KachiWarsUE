"""Imports the converted Godot arena (g02_arena_gltf.py) and builds its materials in /Game/KachiWars/Arena3LaneG.
The materials are the High shaders of the Godot game (high/*.gdshader) written as Custom nodes, in Godot's axes: at = (x, height, y) in metres.
Light is real here: Lumen, Single Layer Water and foliage transmission replace the mirror camera and the light() functions.
Run: kw_run.ps1 py <this file> [-ScriptArgs "mesh tex mat"]   (no argument = everything)
"""
import glob, os, sys
import unreal

PROJ = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC = os.path.join(PROJ, 'Saved', 'GodotPort', 'arena_ue')
ROOT = '/Game/KachiWars/Arena3LaneG'
MESH, TEX, MAT = ROOT + '/Meshes', ROOT + '/Textures', ROOT + '/Materials'
eal, mel = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
MP, CO = unreal.MaterialProperty, unreal.CustomMaterialOutputType
what = [a for a in sys.argv[1:] if a] or ['tex', 'mesh', 'mat']
log = lambda *a: print('KWG', *a)


def run_import(fn, folder, name, options=None):
    t = unreal.AssetImportTask()
    for k, v in dict(filename=fn, destination_path=folder, destination_name=name, automated=True, replace_existing=True, save=False).items(): t.set_editor_property(k, v)
    if options: t.set_editor_property('options', options)
    at.import_asset_tasks([t]); return unreal.load_asset(folder + '/' + name)


# ---------------------------------------------------------------- textures
TC, TA = unreal.TextureCompressionSettings, unreal.TextureAddress
DATA = ('Noise', 'arena_ao', 'arena_depth', 'base_floor_n', 'stone')
def textures():
    for fn in sorted(glob.glob(SRC + '/tex/*')):
        n = os.path.splitext(os.path.basename(fn))[0]; short = n[6:]; t = run_import(fn, TEX, n)
        if short == 'Sky': log('sky', t.get_class().get_name())
        elif short in DATA:
            t.set_editor_property('srgb', False); t.set_editor_property('compression_settings', TC.TC_VECTOR_DISPLACEMENTMAP)
        elif short.endswith('_N') or short.endswith('stone_n') or short.startswith('Ripple'):
            t.set_editor_property('srgb', False); t.set_editor_property('compression_settings', TC.TC_NORMALMAP); t.set_editor_property('flip_green_channel', False)
        if short in ('arena_ao', 'arena_depth'):
            t.set_editor_property('address_x', TA.TA_CLAMP); t.set_editor_property('address_y', TA.TA_CLAMP); t.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        eal.save_loaded_asset(t)
    log('textures', len(eal.list_assets(TEX)))


# ---------------------------------------------------------------- meshes
def meshes():
    pipe = unreal.InterchangeGenericAssetsPipeline()
    pipe.set_editor_property('use_source_name_for_asset', True)
    mp, mt, cm = (pipe.get_editor_property(k) for k in ('mesh_pipeline', 'material_pipeline', 'common_meshes_properties'))
    mt.set_editor_property('import_materials', False)
    for o, k, v in ((mp, 'build_nanite', False), (mp, 'combine_static_meshes', True), (mp, 'collision', False), (mp, 'import_collision', False), (mp, 'generate_lightmap_u_vs', False), (mp, 'import_skeletal_meshes', False),
                    (cm, 'recompute_normals', False), (cm, 'recompute_tangents', True), (cm, 'use_full_precision_u_vs', True)):
        try: o.set_editor_property(k, v)
        except Exception as e: log('pipeline', k, str(e)[:90])
    for fn in sorted(glob.glob(SRC + '/*.glb')):
        n = os.path.splitext(os.path.basename(fn))[0]
        opt = unreal.InterchangePipelineStackOverride(); opt.set_editor_property('override_pipelines', [unreal.SoftObjectPath(pipe.get_path_name())])
        try: m = run_import(fn, MESH, n, opt)
        except Exception as e: log('import failed', n, e); continue
        if not m: log('MISSING', n); continue
        b = m.get_bounding_box(); log(n, 'slots', [str(s.material_slot_name) for s in m.static_materials], 'uvs', unreal.EditorStaticMeshLibrary.get_num_uv_channels(m, 0) if hasattr(unreal, 'EditorStaticMeshLibrary') else '?',
            'box', [round(v) for v in (b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z)])
        if 'Terrain' in n: m.get_editor_property('body_setup').set_editor_property('collision_trace_flag', unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        eal.save_loaded_asset(m)


# ---------------------------------------------------------------- materials
class Mat:
    def __init__(self, name, **props):
        p = MAT + '/' + name
        if eal.does_asset_exist(p): self.m = unreal.load_asset(p); mel.delete_all_material_expressions(self.m)
        else: self.m = at.create_asset(name, MAT, unreal.Material, unreal.MaterialFactoryNew())
        for k, v in props.items(): self.m.set_editor_property(k, v)
        self.y = 0; self.p = p
    def e(self, cls, **kw):
        x = mel.create_material_expression(self.m, getattr(unreal, 'MaterialExpression' + cls), -900, self.y); self.y += 130
        for k, v in kw.items(): x.set_editor_property(k, v)
        return x
    def tex(self, name, kind='color'):
        t = unreal.load_asset(TEX + '/T_KWG_' + name); assert t, name
        st = unreal.MaterialSamplerType
        x = self.e('TextureObjectParameter', parameter_name=name, texture=t); x.set_editor_property('sampler_type', {'color': st.SAMPLERTYPE_COLOR, 'normal': st.SAMPLERTYPE_NORMAL, 'data': st.SAMPLERTYPE_LINEAR_COLOR}[kind]); return x
    def scalar(self, n, v): return self.e('ScalarParameter', parameter_name=n, default_value=v)
    def vec(self, n, v): return self.e('VectorParameter', parameter_name=n, default_value=unreal.LinearColor(*v, *([1.0] if len(v) == 3 else [])))
    def uv(self, i): return self.e('TextureCoordinate', coordinate_index=i)
    def wp(self): return self.e('WorldPosition')
    def vn(self): return self.e('VertexNormalWS')
    def time(self): return self.e('Time')
    def custom(self, code, inputs, out, extra=()):
        c = self.e('Custom', code=code, output_type=out); arr = []
        for n in inputs: i = unreal.CustomInput(); i.set_editor_property('input_name', n); arr.append(i)
        c.set_editor_property('inputs', arr); ex = []
        for n, t in extra: o = unreal.CustomOutput(); o.set_editor_property('output_name', n); o.set_editor_property('output_type', t); ex.append(o)
        c.set_editor_property('additional_outputs', ex)
        for n, src in inputs.items():
            a, o = src if isinstance(src, tuple) else (src, '')
            assert mel.connect_material_expressions(a, o, c, n), n
        return c
    def out(self, x, o, prop): assert mel.connect_material_property(x, o, prop), (o, prop)
    def done(self, usage=()):
        for u in usage: mel.set_material_usage(self.m, u)
        mel.recompile_material(self.m); eal.save_loaded_asset(self.m)
        err = mel.get_material_compile_errors(self.m) if hasattr(mel, 'get_material_compile_errors') else []
        st = mel.get_statistics(self.m); log('mat', self.m.get_name(), 'ps', st.num_pixel_shader_instructions, 'samplers', st.num_samplers, err or ''); return self.m


F1, F2, F3, F4 = CO.CMOT_FLOAT1, CO.CMOT_FLOAT2, CO.CMOT_FLOAT3, CO.CMOT_FLOAT4
SM, BM = unreal.MaterialShadingModel, unreal.BlendMode
ISM = unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES
AT = 'float3 at = WP.xzy * 0.01;\n'                       # Godot's axes: y is up
DIRE = '''#define KW_DIRE(c, moss, rock) (dot(c, float3(0.3, 0.6, 0.1)) * lerp(lerp(float3(0.56, 0.49, 0.39), float3(0.62, 0.52, 0.58), rock), float3(0.52, 0.40, 0.25), moss))
'''

GROUND = AT + DIRE + '''
struct Bed { float2 pebbles(float2 p) { float2 cell = floor(p); float2 best = float2(9, 0);
  for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { float2 c = cell + float2(i, j);
    float2 h = frac(sin(float2(dot(c, float2(127.1, 311.7)), dot(c, float2(269.5, 183.3)))) * 43758.5);
    float d = length(c + 0.2 + h * 0.6 - p) / lerp(0.45, 1.0, h.x); if (d < best.x) best = float2(d, h.y); }
  return float2(1.0 - smoothstep(0.16, 0.44, best.x), best.y); } } bed_;
#define TEX(t, uv) Texture2DSample(t, t##Sampler, uv)
#define WRAP(t, s) (TEX(t, at.xz * (s)) * w.y + TEX(t, at.zy * (s)) * w.x + TEX(t, at.xy * (s)) * w.z)
#define WRAPN(t, s) (UnpackNormalMap(TEX(t, at.xz * (s))).xy * w.y + UnpackNormalMap(TEX(t, at.zy * (s))).xy * w.x + UnpackNormalMap(TEX(t, at.xy * (s))).xy * w.z)
float3 tint = float3(A, B.x); float3 n = normalize(VN.xzy);
float3 w = pow(abs(n), 4.0); w /= w.x + w.y + w.z;
float big = TEX(Noise, at.xz / 37.0).r, small_ = TEX(Noise, at.zx / 9.0).r, fine = TEX(Noise, at.xz / 2.7).r;
float fray = (small_ - 0.5) * 0.9 + (fine - 0.5) * 0.9;
float moss = smoothstep(0.32, 0.68, B.y + fray * step(0.02, B.y) * step(B.y, 0.98));
float rock = smoothstep(0.30, 0.70, C.x + fray * step(0.02, C.x) * step(C.x, 0.98));
float deck = smoothstep(0.35, 0.65, C.y), glow = D.x, dire = D.y;
float soil = max(0.0, 1.0 - moss - rock - deck - glow);
moss = max(moss, soil * smoothstep(0.62, 0.72, big * 0.6 + small_ * 0.4) * 0.8 * smoothstep(-0.4, -0.1, at.y));
float3 soil_c = WRAP(Soil, 1.0 / 6.0).rgb * float3(2.1, 3.0, 3.6), moss_c = WRAP(Moss, 1.0 / 4.6).rgb * float3(2.7, 1.65, 6.5);
float3 earth = tint * soil_c * 0.8 * lerp(float3(0.86, 0.83, 0.68), float3(0.95, 0.98, 0.72), rock);
float3 c = lerp(earth, float3(1.02, 0.90, 0.84) * float3(0.24, 0.48, 0.17) * moss_c * 0.8, moss);
c *= lerp(0.62, 1.38, big) * lerp(0.8, 1.2, small_);
c = lerp(c, c * float3(1.35, 1.05, 0.75), moss * smoothstep(0.45, 0.8, small_) * 0.6);
c = lerp(c, KW_DIRE(c, moss, rock) * 1.4, dire * (1.0 - glow));
float under = smoothstep(-0.62, -0.78, at.y) * (1.0 - glow);
if (under > 0.0) { float2 large = bed_.pebbles(at.xz * 0.8), little = bed_.pebbles(at.xz * 2.3 + 7.0);
  float3 b = lerp(float3(0.20, 0.20, 0.11), float3(0.34, 0.31, 0.19), small_) * lerp(0.75, 1.25, fine);
  b = lerp(b, float3(0.10, 0.17, 0.07), smoothstep(0.52, 0.72, big) * 0.8);
  b = lerp(b, lerp(float3(0.13, 0.17, 0.14), float3(0.40, 0.40, 0.31), little.y), little.x * 0.6);
  b = lerp(b, lerp(float3(0.10, 0.14, 0.12), float3(0.32, 0.34, 0.27), large.y), large.x * 0.7 * step(0.5, large.y));
  c = lerp(c, b * 1.5, under); }
float wet = smoothstep(-0.2, -0.6, at.y) * (1.0 - glow);
float2 bump = lerp(WRAPN(SoilN, 1.0 / 4.6), WRAPN(RockN, 1.0 / 3.4) * 1.4, max(rock, deck * 0.5));
float3 along = normalize(float3(n.y + abs(n.z) + 0.01, -n.x, 0.0)), across = normalize(cross(along, n));
Normal = normalize(n + (along * bump.x + across * bump.y) * lerp(0.9, 0.35, max(deck, wet)) * (1.0 - glow)).xzy;
float rough = lerp(0.92, 0.72, rock); rough = lerp(rough, lerp(0.18, 0.5, small_), deck); Rough = lerp(rough, 0.42, wet * 0.8);
Metal = deck * 0.35; c *= lerp(1.0, 0.7, wet * (1.0 - under));
Occ = TEX(AO, (at.xz + 78.0) / 156.0).r; c *= lerp(0.45, 1.0, Occ);
Emit = tint * glow * 1.4; return saturate(c * (1.0 - glow * 0.7) * Gain);
'''

# Beer's law, scattering, refraction and reflections are the job of Single Layer Water; waves, ripples, current and foam are Godot's.
WATER = AT + '''
#define TEX(t, uv) Texture2DSample(t, t##Sampler, uv)
float depth = TEX(Depth, (at.xz + 78.25) / 156.5).r;
float2 a = UnpackNormalMap(TEX(RippleA, at.xz * 0.055 + T * float2(0.020, 0.013))).xy, b = UnpackNormalMap(TEX(RippleB, at.xz * 0.12 + T * float2(-0.027, -0.018))).xy;
float2 ripple = (a + b) * Ripple;
float calm = smoothstep(0.02, 0.35, depth), k = 6.2832 / 3.2, t = T * 1.1;
float3 ph = float3(dot(at.xz, float2(0.8, 0.6)) * k + t * 1.7, dot(at.xz, float2(-0.5, 0.86)) * k * 1.6 + t * 2.3, dot(at.xz, float2(0.95, -0.3)) * k * 0.6 - t);
float3 sl = cos(ph) * float3(0.45, 0.25, 0.30) * 0.035 * calm * k * float3(1.0, 1.6, 0.6);
float3 n = normalize(float3(-(sl.x * 0.8 - sl.y * 0.5 + sl.z * 0.95) + ripple.x, 1.0, -(sl.x * 0.6 + sl.y * 0.86 - sl.z * 0.3) + ripple.y));
float mask = (TEX(Noise, at.xz * 0.45 + T * float2(0.021, 0.012)).r + TEX(Noise, at.zx * 0.765 - T * float2(0.017, 0.026)).r) * 0.5;
float shallow = 1.0 - smoothstep(0.0, 0.22, depth);
float foam = smoothstep(0.42, 0.62, shallow * 0.75 + (mask - 0.5) * 1.1) * shallow * Foam;
float2 course = float2(dot(at.xz, float2(0.707, 0.707)) - T * 0.55, dot(at.xz, float2(-0.707, 0.707)));
float streak = smoothstep(0.52, 0.80, TEX(Noise, course * float2(0.022, 0.16) + ripple * 0.10).r) * 0.10;
float4 fog = TEX(FogTexture, (WP.xy - FogRect.xy) / FogRect.zw) * FogOn;
Normal = n.xzy; float cosine = saturate(dot(n.xzy, normalize(CV)));
Rough = lerp(lerp(0.06, 0.14, cosine), 0.8, foam); Spec = 0.255 * ReflectBoost * (1.0 - fog.a);
Cover = lerp(saturate(foam + streak), 1.0, fog.a);
return lerp(lerp(float3(0.17, 0.60, 0.45), float3(0.79, 0.93, 0.91), saturate(foam * 4.0)), fog.rgb, fog.a);
'''
WAVES = AT + '''float k = 6.2832 / 3.2, t = T * 1.1, calm = smoothstep(0.02, 0.35, Texture2DSampleLevel(Depth, DepthSampler, (at.xz + 78.25) / 156.5, 0).r);
float3 ph = float3(dot(at.xz, float2(0.8, 0.6)) * k + t * 1.7, dot(at.xz, float2(-0.5, 0.86)) * k * 1.6 + t * 2.3, dot(at.xz, float2(0.95, -0.3)) * k * 0.6 - t);
return float3(0, 0, dot(sin(ph), float3(0.45, 0.25, 0.30)) * 3.5 * calm);'''

FLOOR = AT + '''
#define TEX(t, uv) Texture2DSample(t, t##Sampler, uv)
float4 c = TEX(Albedo, UV); float3 r = TEX(Relief, UV).rgb;
float big = TEX(Noise, at.xz / 31.0).r, small_ = TEX(Noise, at.zx / 7.0).r; Occ = TEX(AO, (at.xz + 78.0) / 156.0).r;
float2 bump = r.xy * 2.0 - 1.0; Normal = normalize(float3(bump.x, -bump.y, sqrt(saturate(1.0 - dot(bump, bump))) + 0.2));
float polish = saturate(r.z + (small_ - 0.5) * 0.7); Rough = lerp(0.95, 0.28, polish); Spec = lerp(0.15, 0.5, polish);
Emit = c.rgb * c.a * (1.5 + 0.4 * sin(T * 1.4)) * Glow;
return saturate(c.rgb * Bright * lerp(0.72, 1.28, big) * lerp(0.88, 1.12, small_) * lerp(0.45, 1.0, Occ) * (1.0 - 0.6 * c.a));
'''
PROPS = AT + '''
#define TEX(t, uv) Texture2DSample(t, t##Sampler, uv)
float3 tint = float3(A, B.x); float glow = B.y, metal = C.x, through = C.y, plain = max(metal * 0.7, through), gem = step(0.05, glow);
float stone = TEX(Stone, UV).r * 1.8, spots = TEX(Noise, (at.xz + at.y) / 6.0).r;
float3 c = tint * lerp(stone, 1.0, plain) * lerp(lerp(0.75, 1.25, spots), 1.0, plain);
float3 nt = UnpackNormalMap(TEX(StoneN, UV)).xyz; Normal = normalize(float3(float2(nt.x, -nt.y) * 1.1 * (1.0 - plain), 1.0));
Metal = metal * 0.75; Rough = lerp(lerp(lerp(0.95, 0.7, spots), 0.38, metal), 0.12, gem); Spec = lerp(0.35, 0.7, gem);
float rim = pow(1.0 - saturate(dot(normalize(VN), normalize(CV))), 2.5);
Emit = tint * (glow * (1.7 + 0.3 * sin(T * 1.4 + at.x)) + gem * rim * 1.2) * Glow; Occ = lerp(lerp(0.55, 1.0, saturate((at.y - 1.0) * 1.3)), 1.0, gem);
Back = tint * through * 0.7; return saturate(c * 0.8 * (1.0 - glow * 0.5));
'''
LEAVES = '''float4 c = Texture2DSample(Albedo, AlbedoSampler, UV); float3 t = float3(A, B.x);
c.rgb = lerp(c.rgb, float3(0.72, 0.95, 0.46) * dot(c.rgb, float3(0.25, 0.65, 0.10)), Green * 0.65);
c.rgb *= t * 0.80 * lerp(0.4, 1.15, B.y); Mask = c.a; Back = saturate(c.rgb * lerp(float3(0.95, 0.75, 0.75), float3(0.70, 0.85, 0.30), Green) * 1.1); return saturate(c.rgb);'''
SWAY = '''float3 at = WP.xzy * 0.01; float bend = pow(saturate(B.y * 6.5 / 8.0), 1.5);
return float3(sin(T * 1.3 + at.x * 0.3 + at.y * 0.6) * 14.0, cos(T * 1.1 + at.z * 0.3 + at.x * 0.5) * 10.0, 0) * bend;'''
GRASS = '''float own = frac(B.y * 7.3 + C.x);
float3 top = lerp(float3(0.075, 0.205, 0.110), float3(0.150, 0.275, 0.120), smoothstep(0.2, 0.9, own));
float3 c = lerp(float3(0.012, 0.062, 0.048), top, smoothstep(0.0, 0.85, A.y)) * lerp(0.85, 1.15, frac(own * 5.7)) * (1.0 + 0.3 * smoothstep(0.75, 1.0, A.y));
if (B.x < 0.25) c = float3(0.300, 0.135, 0.040);
float l = dot(c, float3(0.3, 0.6, 0.1)); float3 dry = l * lerp(float3(1.10, 0.68, 0.50), float3(1.25, 0.92, 0.56), smoothstep(0.04, 0.22, l));
c = lerp(c, dry, C.y) * 1.15 * lerp(0.90, 1.07, smoothstep(0.35, 0.65, A.x)); Back = saturate(c * float3(0.50, 0.80, 0.42) * 1.4); return saturate(c);'''
GRASSWAY = '''float3 at = WP.xzy * 0.01; float bend = A.y * A.y; float gust = sin(T * 1.4 + at.x * 0.35 + at.z * 0.22);
return float3(gust * 10.0 + sin(T * 3.1 + at.z * 2.0) * 3.0, cos(T * 1.2 + at.x * 0.4) * 7.0, 0) * bend;'''
TOWER = '''float3 c = Texture2DSample(Albedo, AlbedoSampler, UV).rgb; float g = smoothstep(0.12, 0.45, dot(c, Key.rgb)); Emit = c * (g * 2.2 + 0.10) * Glow; return saturate(c * 1.25);'''
SHAFT_MOVE = '''float3 ax = normalize(Axis.xyz), side = normalize(cross(ax, normalize(CP - WP))); return side * (UV.x - 0.5) * A.x * 100.0;'''
SHAFT = '''float e = pow(sin(UV.x * 3.14159), 2.0) * smoothstep(0.0, 0.35, UV.y) * smoothstep(1.0, 0.75, UV.y);
float dust = Texture2DSample(Noise, NoiseSampler, float2(UV.x * 0.35, UV.y * 0.12) + B + T * float2(0.012, 0.004)).r; return Colour.rgb * Strength * e * lerp(0.3, 1.5, dust);'''
AIR_MOVE = '''float life = Drift.w, t = frac(T / life + A.x); float3 way = Drift.xyz * (0.6 + 0.8 * B.x) * life * (t - 0.5);
way += float3(sin(T * 0.9 + B.y * 40.0), sin(T * 0.7 + B.x * 50.0), cos(T * 1.1 + B.y * 30.0)) * 0.35;
float fade = smoothstep(0.0, 0.15, t) * smoothstep(1.0, 0.8, t); float3 v = normalize(CP - WP), r = normalize(cross(float3(0, 0, 1), v)), u = cross(v, r);
float an = Spin * (B.x - 0.5) * T + B.y * 6.28; float2 q = (UV - 0.5) * A.y * fade * float2(1.0, Flat); q = float2(q.x * cos(an) - q.y * sin(an), q.x * sin(an) + q.y * cos(an));
return (way + r * q.x + u * q.y) * 100.0;'''


def materials():
    g = Mat('M_KWG_Ground', tangent_space_normal=False)
    tx = dict(Noise=g.tex('Noise', 'data'), Soil=g.tex('Soil_D'), Moss=g.tex('Moss_D'), SoilN=g.tex('Soil_N', 'normal'), RockN=g.tex('RockDetail_N', 'normal'), AO=g.tex('arena_ao', 'data'))
    c = g.custom(GROUND, dict(WP=g.wp(), VN=g.vn(), A=g.uv(1), B=g.uv(2), C=g.uv(3), D=g.uv(4), Gain=g.scalar('Gain', 1.0), **tx), F3, [('Normal', F3), ('Rough', F1), ('Metal', F1), ('Occ', F1), ('Emit', F3)])
    for o, p in (('', MP.MP_BASE_COLOR), ('Normal', MP.MP_NORMAL), ('Rough', MP.MP_ROUGHNESS), ('Metal', MP.MP_METALLIC), ('Occ', MP.MP_AMBIENT_OCCLUSION), ('Emit', MP.MP_EMISSIVE_COLOR)): g.out(c, 'return' if not o else o, p)
    g.done()

    g = Mat('M_KWG_Water', shading_model=SM.MSM_SINGLE_LAYER_WATER, tangent_space_normal=False)
    T, D = g.time(), g.tex('arena_depth', 'data')
    fog = g.e('TextureObjectParameter', parameter_name='FogTexture', texture=unreal.load_asset('/Engine/EngineResources/Black'), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    c = g.custom(WATER, dict(WP=g.wp(), CV=g.e('CameraVectorWS'), T=T, Depth=D, RippleA=g.tex('RippleA', 'normal'), RippleB=g.tex('RippleB', 'normal'), Noise=g.tex('Noise', 'data'), FogTexture=fog, FogRect=(g.vec('FogRect', (-8000, -8000, 16000, 16000)), 'RGBA'),
                 FogOn=g.scalar('FogOn', 0.0), Ripple=g.scalar('Ripple', 0.26), Foam=g.scalar('Foam', 0.45), ReflectBoost=g.scalar('ReflectBoost', 2.4)), F3, [('Normal', F3), ('Rough', F1), ('Spec', F1), ('Cover', F1)])
    for o, p in (('return', MP.MP_BASE_COLOR), ('Normal', MP.MP_NORMAL), ('Rough', MP.MP_ROUGHNESS), ('Spec', MP.MP_SPECULAR), ('Cover', MP.MP_OPACITY)): g.out(c, o, p)
    g.out(g.custom(WAVES, dict(WP=g.wp(), T=T, Depth=D), F3), '', MP.MP_WORLD_POSITION_OFFSET)
    w = g.e('SingleLayerWaterMaterialOutput')
    for n, x in (('ScatteringCoefficients', g.vec('Scattering', (0.0006, 0.0032, 0.0028))), ('AbsorptionCoefficients', g.vec('Absorption', (0.0125, 0.0050, 0.0055))), ('PhaseG', g.scalar('PhaseG', 0.0))):
        if not mel.connect_material_expressions(x, '', w, n): log('water pin', n, mel.get_material_expression_input_names(w))
    g.done()

    g = Mat('M_KWG_BaseFloor'); T = g.time()
    c = g.custom(FLOOR, dict(WP=g.wp(), UV=g.uv(0), T=T, Albedo=g.tex('cyan_floor'), Relief=g.tex('base_floor_n', 'data'), Noise=g.tex('Noise', 'data'), AO=g.tex('arena_ao', 'data'), Bright=g.scalar('Bright', 0.58), Glow=g.scalar('Glow', 1.0)), F3,
                 [('Normal', F3), ('Rough', F1), ('Spec', F1), ('Occ', F1), ('Emit', F3)])
    for o, p in (('return', MP.MP_BASE_COLOR), ('Normal', MP.MP_NORMAL), ('Rough', MP.MP_ROUGHNESS), ('Spec', MP.MP_SPECULAR), ('Occ', MP.MP_AMBIENT_OCCLUSION), ('Emit', MP.MP_EMISSIVE_COLOR)): g.out(c, o, p)
    floor = g.done()

    g = Mat('M_KWG_BaseProps', shading_model=SM.MSM_TWO_SIDED_FOLIAGE); T = g.time()
    c = g.custom(PROPS, dict(WP=g.wp(), VN=g.vn(), CV=g.e('CameraVectorWS'), UV=g.uv(0), A=g.uv(1), B=g.uv(2), C=g.uv(3), T=T, Stone=g.tex('stone', 'data'), StoneN=g.tex('base_stone_n', 'normal'), Noise=g.tex('Noise', 'data'), Glow=g.scalar('Glow', 1.0)), F3,
                 [('Normal', F3), ('Metal', F1), ('Rough', F1), ('Spec', F1), ('Occ', F1), ('Emit', F3), ('Back', F3)])
    for o, p in (('return', MP.MP_BASE_COLOR), ('Normal', MP.MP_NORMAL), ('Metal', MP.MP_METALLIC), ('Rough', MP.MP_ROUGHNESS), ('Spec', MP.MP_SPECULAR), ('Occ', MP.MP_AMBIENT_OCCLUSION), ('Emit', MP.MP_EMISSIVE_COLOR), ('Back', MP.MP_SUBSURFACE_COLOR)): g.out(c, o, p)
    g.out(g.custom('float cloth = C.y * step(B.y, 0.05); return VN * sign(VN.x + VN.y) * sin(T * 1.8 + WP.z * 0.02 + WP.x * 0.01) * 5.0 * cloth;', dict(WP=g.wp(), VN=g.vn(), B=g.uv(2), C=g.uv(3), T=T), F3), '', MP.MP_WORLD_POSITION_OFFSET)
    g.done()

    g = Mat('M_KWG_Leaves', shading_model=SM.MSM_TWO_SIDED_FOLIAGE, blend_mode=BM.BLEND_MASKED, two_sided=True, opacity_mask_clip_value=0.4)
    c = g.custom(LEAVES, dict(UV=g.uv(0), A=g.uv(1), B=g.uv(2), Albedo=g.tex('OakLeaves_D'), Green=g.scalar('Green', 1.0)), F3, [('Mask', F1), ('Back', F3)])
    for o, p in (('return', MP.MP_BASE_COLOR), ('Mask', MP.MP_OPACITY_MASK), ('Back', MP.MP_SUBSURFACE_COLOR)): g.out(c, o, p)
    g.out(g.scalar('Roughness', 0.85), '', MP.MP_ROUGHNESS); g.out(g.scalar('Specular', 0.2), '', MP.MP_SPECULAR)
    g.out(g.custom(SWAY, dict(WP=g.wp(), B=g.uv(2), T=g.time()), F3), '', MP.MP_WORLD_POSITION_OFFSET); leaves = g.done([ISM])

    g = Mat('M_KWG_Trunk')
    c = g.custom('float3 c = Texture2DSample(Albedo, AlbedoSampler, UV).rgb * float3(A, B.x) * 0.80 * lerp(0.4, 1.15, B.y); return saturate(c);', dict(UV=g.uv(0), A=g.uv(1), B=g.uv(2), Albedo=g.tex('OakTrunk_D')), F3); g.out(c, '', MP.MP_BASE_COLOR)
    g.out(g.scalar('Roughness', 0.85), '', MP.MP_ROUGHNESS); g.out(g.scalar('Specular', 0.2), '', MP.MP_SPECULAR)
    g.out(g.custom(SWAY, dict(WP=g.wp(), B=g.uv(2), T=g.time()), F3), '', MP.MP_WORLD_POSITION_OFFSET); trunk = g.done([ISM])

    # "Fade" is the contract with KWFogOfWar.cpp: 1 = solid, about 0.35 = see-through around the player's own hero
    g = Mat('M_KWG_Grass', shading_model=SM.MSM_TWO_SIDED_FOLIAGE, blend_mode=BM.BLEND_MASKED, two_sided=True)
    c = g.custom(GRASS, dict(A=g.uv(0), B=g.uv(1), C=g.uv(2)), F3, [('Back', F3)]); g.out(c, 'return', MP.MP_BASE_COLOR); g.out(c, 'Back', MP.MP_SUBSURFACE_COLOR)
    g.out(g.scalar('Roughness', 0.8), '', MP.MP_ROUGHNESS); g.out(g.scalar('Specular', 0.15), '', MP.MP_SPECULAR)
    g.out(g.custom('float2 p = floor(Parameters.SvPosition.xy); float d = frac(52.9829189 * frac(dot(p, float2(0.06711056, 0.00583715)))); return Fade > 0.99 ? 1.0 : step(d, Fade * 0.8);', dict(Fade=g.scalar('Fade', 1.0)), F1), '', MP.MP_OPACITY_MASK)
    g.out(g.custom(GRASSWAY, dict(WP=g.wp(), A=g.uv(0), T=g.time()), F3), '', MP.MP_WORLD_POSITION_OFFSET); g.done()

    g = Mat('M_KWG_Prop', two_sided=True); d = g.e('PerInstanceCustomData3Vector', const_default_value=unreal.LinearColor(0.4, 0.42, 0.4, 1))
    c = g.custom(AT + '''float grain = 0.85 + 0.15 * frac(sin(dot(floor(at.xz * 9.0), float2(12.99, 78.23))) * 43758.5); float dry = smoothstep(-0.62, -0.40, at.y);
Rough = lerp(0.35, 0.85, dry); return saturate(D * D * 1.6 * grain * lerp(0.7, 1.0, dry));''', dict(WP=g.wp(), D=d), F3, [('Rough', F1)]); g.out(c, 'return', MP.MP_BASE_COLOR); g.out(c, 'Rough', MP.MP_ROUGHNESS); g.out(g.scalar('Specular', 0.3), '', MP.MP_SPECULAR); g.done([ISM])

    g = Mat('M_KWG_Tower'); c = g.custom(TOWER, dict(UV=g.uv(0), Albedo=g.tex('Tower_cyan'), Key=g.vec('GlowKey', (-0.9, 0.3, 0.7)), Glow=g.scalar('Glow', 1.0)), F3, [('Emit', F3)]); g.out(c, 'return', MP.MP_BASE_COLOR); g.out(c, 'Emit', MP.MP_EMISSIVE_COLOR)
    g.out(g.scalar('Roughness', 0.5), '', MP.MP_ROUGHNESS); g.out(g.scalar('Specular', 0.35), '', MP.MP_SPECULAR)
    # "Cut" (cm, KWDefenseTower.cpp): a fallen tower is pressed flat above this height, which leaves a jagged stump
    g.out(g.custom('float top = Cut + 35.0 * sin(L.x * 0.07) * sin(L.y * 0.09 + 1.0); return float3(0, 0, min(0.0, top - L.z));', dict(L=g.e('LocalPosition'), Cut=g.scalar('Cut', 10000.0)), F3), '', MP.MP_WORLD_POSITION_OFFSET); tower = g.done()

    g = Mat('M_KWG_Void'); g.out(g.vec('Colour', (0.006, 0.010, 0.016)), '', MP.MP_BASE_COLOR); g.out(g.scalar('Roughness', 1.0), '', MP.MP_ROUGHNESS); g.out(g.scalar('Specular', 0.0), '', MP.MP_SPECULAR); g.done()

    add = dict(blend_mode=BM.BLEND_ADDITIVE, shading_model=SM.MSM_UNLIT, two_sided=True)
    g = Mat('M_KWG_Shaft', **add)
    g.out(g.custom(SHAFT, dict(UV=g.uv(0), B=g.uv(2), T=g.time(), Noise=g.tex('Noise', 'data'), Colour=g.vec('Colour', (1.0, 0.71, 0.34)), Strength=g.scalar('Strength', 0.20)), F3), '', MP.MP_EMISSIVE_COLOR)
    g.out(g.custom(SHAFT_MOVE, dict(WP=g.wp(), CP=g.e('CameraPositionWS'), UV=g.uv(0), A=g.uv(1), Axis=g.vec('Axis', (-0.5, -0.5, 0.72))), F3), '', MP.MP_WORLD_POSITION_OFFSET); shaft = g.done()

    for n, blend in (('Glow', BM.BLEND_ADDITIVE), ('Solid', BM.BLEND_TRANSLUCENT)):
        g = Mat('M_KWG_Air' + n, blend_mode=blend, shading_model=SM.MSM_UNLIT, two_sided=True); col = g.vec('Colour', (1.0, 0.83, 0.38)); k = g.scalar('Strength', 0.75)
        dot = g.custom('float r = length(UV - 0.5) * 2.0; return saturate((1.0 - r) / 0.9);' if n == 'Glow' else 'return step(length(UV - 0.5) * 2.0, 0.9);', dict(UV=g.uv(0)), F1)
        g.out(g.custom('return C.rgb * K * D;' if n == 'Glow' else 'return C.rgb * K;', dict(C=col, K=k, D=dot), F3), '', MP.MP_EMISSIVE_COLOR)
        if n == 'Solid': g.out(dot, '', MP.MP_OPACITY)
        g.out(g.custom(AIR_MOVE, dict(WP=g.wp(), CP=g.e('CameraPositionWS'), UV=g.uv(0), A=g.uv(1), B=g.uv(2), T=g.time(), Drift=(g.vec('Drift', (0.25, 0.1, 0.12, 9.0)), 'RGBA'), Spin=g.scalar('Spin', 0.0), Flat=g.scalar('Flat', 1.0)), F3), '', MP.MP_WORLD_POSITION_OFFSET); g.done()

    def inst(name, parent, tex=None, scal=None, vec=None):
        p = MAT + '/' + name; mi = unreal.load_asset(p) if eal.does_asset_exist(p) else at.create_asset(name, MAT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(mi, unreal.load_asset(MAT + '/' + parent))
        for k, v in (tex or {}).items(): mel.set_material_instance_texture_parameter_value(mi, k, unreal.load_asset(TEX + '/T_KWG_' + v))
        for k, v in (scal or {}).items(): mel.set_material_instance_scalar_parameter_value(mi, k, v)
        for k, v in (vec or {}).items(): mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(*v))
        mel.update_material_instance(mi); eal.save_asset(p)
    for n in ('Oak', 'Birch', 'Pine'): inst('MI_KWG_Leaves_' + n, 'M_KWG_Leaves', {'OakLeaves_D': n + 'Leaves_D'}); inst('MI_KWG_Trunk_' + n, 'M_KWG_Trunk', {'OakTrunk_D': n + 'Trunk_D'})
    inst('MI_KWG_Leaves_Blossom', 'M_KWG_Leaves', {'OakLeaves_D': 'BlossomLeaves'}, {'Green': 0.0})
    inst('MI_KWG_BaseFloor_Red', 'M_KWG_BaseFloor'); inst('MI_KWG_BaseFloor_Blue', 'M_KWG_BaseFloor', {'cyan_floor': 'orange_floor'}, {'Bright': 0.85})
    inst('MI_KWG_Tower_cyan', 'M_KWG_Tower'); inst('MI_KWG_Tower_orange', 'M_KWG_Tower', {'Tower_cyan': 'Tower_orange'}, None, {'GlowKey': ORANGE_KEY}); inst('MI_KWG_Tower_cyan', 'M_KWG_Tower', None, None, {'GlowKey': CYAN_KEY})
    inst('MI_KWG_Shaft_Red', 'M_KWG_Shaft', None, {'Strength': 0.34}, {'Colour': (0.212, 0.775, 1.0, 1), 'Axis': (0.1, 0.05, 1, 0)}); inst('MI_KWG_Shaft_Blue', 'M_KWG_Shaft', None, {'Strength': 0.34}, {'Colour': (1.0, 0.254, 0.045, 1), 'Axis': (0.1, 0.05, 1, 0)})
    inst('MI_KWG_Air_Pollen', 'M_KWG_AirGlow'); inst('MI_KWG_Air_Embers', 'M_KWG_AirGlow', None, {'Strength': 3.0}, {'Colour': (1.0, 0.21, 0.017, 1), 'Drift': (0.2, 0.1, 0.9, 7.0)})
    inst('MI_KWG_Air_Leaves', 'M_KWG_AirSolid', None, {'Strength': 0.7, 'Spin': 9.0, 'Flat': 0.5}, {'Colour': (0.34, 0.48, 0.04, 1), 'Drift': (1.1, 0.5, -0.75, 7.0)}); inst('MI_KWG_Air_Petals', 'M_KWG_AirSolid', None, {'Strength': 0.8, 'Spin': 7.0, 'Flat': 0.5}, {'Colour': (1.0, 0.42, 0.60, 1), 'Drift': (0.7, 0.3, -0.5, 7.0)})


CYAN_KEY, ORANGE_KEY = (-1.0, 0.35, 0.8, 0), (1.0, -0.1, -1.0, 0)      # match.gd TOWER_LOOK
if 'tex' in what: textures()
if 'mesh' in what: meshes()
if 'mat' in what: materials()
log('DONE g03', what)
