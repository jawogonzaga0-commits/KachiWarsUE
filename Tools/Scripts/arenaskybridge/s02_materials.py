"""Skybridge ARAM step 2: build all master materials & material instances under
/Game/KachiWars/ArenaSkybridge/Materials/ (100% WebGPU-safe standard UE MaterialExpressions).

IMPORTANT: Always invoke with -AllowRender in UE 5.9 so shaders compile cleanly:
  & "...\Tools\kw_run.ps1" py "...\Tools\Scripts\arenaskybridge\s02_materials.py" -AllowRender
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else
                r'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\arenaskybridge')
import unreal
from kwsky_common import *

mel = unreal.MaterialEditingLibrary
MP = unreal.MaterialProperty

# `-ScriptArgs grass` rebuilds only M_KW_SkyGrass and its instances (leaves the other Skybridge materials untouched)
GRASS_ONLY = any(a.lower() == 'grass' for a in sys.argv[1:])
LIN_GRAY = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE

ensure_dir(SKY)
ensure_dir(MAT)
ensure_dir(MI)


class G:
    """Clean UE 5.9 material-graph builder (WebGPU-safe shared samplers)."""

    def __init__(self, path, **props):
        name = path.rsplit('/', 1)[1]
        folder = path.rsplit('/', 1)[0]
        if eal.does_asset_exist(path):
            self.m = unreal.load_asset(path)
            mel.delete_all_material_expressions(self.m)
        else:
            self.m = asset_tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
        for k, v in props.items():
            self.m.set_editor_property(k, v)
        self.path = path
        self.y = 0

    def e(self, cls, x=-600, **props):
        self.y += 120
        ex = mel.create_material_expression(self.m, getattr(unreal, 'MaterialExpression' + cls), x, self.y)
        for k, v in props.items():
            ex.set_editor_property(k, v)
        return ex

    def scalar(self, name, default, group='Params'):
        return self.e('ScalarParameter', parameter_name=name, default_value=float(default), group=group)

    def vec(self, name, default, group='Params'):
        p = self.e('VectorParameter', parameter_name=name, default_value=default, group=group)
        return self.mask(p, 'rgb')

    def tex(self, name, texpath, uv=None, normal=False, sampler_type=None, out='RGB'):
        t = self.e('TextureSampleParameter2D', parameter_name=name, group='Textures')
        asset = unreal.load_asset(texpath)
        if asset is None:
            raise RuntimeError('Missing required Skybridge texture: ' + texpath)
        t.set_editor_property('texture', asset)
        if sampler_type is not None:
            t.set_editor_property('sampler_type', sampler_type)
        elif normal:
            t.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        if hasattr(unreal, 'SamplerSourceMode') and hasattr(unreal.SamplerSourceMode, 'SSM_WRAP_WORLD_GROUP_SETTINGS'):
            try:
                t.set_editor_property('sampler_source', unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
            except Exception:
                pass
        if uv is not None:
            self.c(uv, t, 'UVs')
        return (t, out)

    def mask(self, src, chans):
        m = self.e('ComponentMask', r='r' in chans, g='g' in chans, b='b' in chans, a='a' in chans)
        self.c(src, m, 'Input')
        return m

    def const(self, v):
        return self.e('Constant', r=float(v))

    def const2(self, r, g):
        return self.e('Constant2Vector', r=float(r), g=float(g))

    def const3(self, r, g, b):
        return self.e('Constant3Vector', constant=unreal.LinearColor(float(r), float(g), float(b), 1.0))

    def c(self, src, dst, inp):
        se, so = src if isinstance(src, tuple) else (src, '')
        ok = False
        for name in ([inp] + {'Input': [''], 'Exponent': ['Exp', 'E'], 'ExponentIn': ['Exponent', 'ExponentIn'],
                              'AlphaThreshold': ['Alpha Threshold', '']}.get(inp, [])):
            if mel.connect_material_expressions(se, so, dst, name):
                ok = True
                break
        if not ok:
            log('WARN connect failed', self.path, inp)

    def op(self, cls, a, b=None, **props):
        ex = self.e(cls, **props)
        self.c(a, ex, 'A' if b is not None or cls in ('Add', 'Multiply', 'Subtract', 'Divide', 'Max', 'Min', 'Dot', 'AppendVector') else 'Input')
        if b is not None:
            self.c(b, ex, 'B')
        return ex

    def un(self, cls, a, **props):
        ex = self.e(cls, **props)
        self.c(a, ex, 'Input')
        return ex

    def mul(self, a, b):
        return self.op('Multiply', a, b)

    def add(self, a, b):
        return self.op('Add', a, b)

    def sub(self, a, b):
        return self.op('Subtract', a, b)

    def div(self, a, b):
        return self.op('Divide', a, b)

    def lerp(self, a, b, alpha):
        ex = self.e('LinearInterpolate')
        self.c(a, ex, 'A')
        self.c(b, ex, 'B')
        self.c(alpha, ex, 'Alpha')
        return ex

    def power(self, base, exp):
        ex = self.e('Power')
        self.c(base, ex, 'Base')
        self.c(exp, ex, 'Exponent')
        return ex

    def clamp(self, src, lo=0.0, hi=1.0):
        ex = self.e('Clamp', min_default=float(lo), max_default=float(hi))
        self.c(src, ex, 'Input')
        return ex

    def out(self, src, prop):
        if isinstance(src, tuple):
            ok = mel.connect_material_property(src[0], src[1], prop)
        else:
            ok = mel.connect_material_property(src, '', prop)
        if not ok:
            log('WARN output connect failed', self.path, prop)

    def done(self):
        for u in ('MATUSAGE_INSTANCED_STATIC_MESHES', 'MATUSAGE_STATIC_LIGHTING'):
            if hasattr(unreal.MaterialUsage, u):
                try:
                    mel.set_material_usage(self.m, getattr(unreal.MaterialUsage, u))
                except Exception:
                    pass
        mel.layout_material_expressions(self.m)
        mel.recompile_material(self.m)
        eal.save_asset(self.path)
        log('material', self.path)
        return self.m


def pulse_term(g, default_speed=1.6, default_amp=0.12):
    t = g.e('Time')
    spd = g.scalar('PulseSpeed', default_speed, 'Pulse')
    amp = g.scalar('PulseAmp', default_amp, 'Pulse')
    s = g.e('Sine', period=1.0)
    g.c(g.mul(t, spd), s, 'Input')
    return g.add(g.const(1.0), g.mul(s, amp))


# ==============================================================================
# 1. M_KW_SkyDeck — Wet-satin dark metallic cyber-road with Red->Neutral->Blue team energy wash
# ==============================================================================
def build_sky_deck():
    g = G(MAT + '/M_KW_SkyDeck', tangent_space_normal=False)
    wp = g.e('WorldPosition')
    xy = g.mask(wp, 'rg')
    wx = g.mask(wp, 'r')
    wy = g.mask(wp, 'g')

    tile = g.scalar('TileSize', 1200.0, 'Tiling')
    uv = g.div(xy, tile)

    alb = g.tex('BaseColorTex', TEX + '/T_KW_SkyDeck_D', uv)
    nrm = g.tex('NormalTex', TEX + '/T_KW_SkyDeck_N', uv, normal=True)
    rgh = g.tex('RoughnessTex', TEX + '/T_KW_SkyDeck_R', uv, sampler_type=LIN_GRAY, out='R')

    # Broad macro sheen breakup so the 132 m span feels richly reflective & never flat
    macro_uv = g.mul(uv, g.scalar('MacroScale', 0.173, 'Tiling'))
    macro_r = g.tex('MacroTex', TEX + '/T_KW_SkyDeck_R', macro_uv, sampler_type=LIN_GRAY, out='R')
    macro_f = g.lerp(g.const(0.88), g.const(1.14), macro_r)

    # Team energy radial gradient along X: Red (-X < -16m) -> neutral slate center -> Blue (+X > +16m)
    red_fade = g.power(g.un('Saturate', g.div(g.sub(g.mul(wx, g.const(-1.0)), g.const(1600.0)), g.const(4600.0))), g.const(1.35))
    blue_fade = g.power(g.un('Saturate', g.div(g.sub(wx, g.const(1600.0)), g.const(4600.0))), g.const(1.35))

    # Subtle radial falloff away from centerline (stronger glow around towers & Nexuses)
    lat_fall = g.un('OneMinus', g.un('Saturate', g.div(g.un('Abs', wy), g.const(1400.0))))
    lat_boost = g.add(g.const(0.45), g.mul(lat_fall, g.const(0.55)))

    tint_neutral = g.vec('DeckTint', lin('#F4F8FF'), 'Color')
    tint_red = g.vec('RedDeckTint', lin('#FFD2C6'), 'Color')
    tint_blue = g.vec('BlueDeckTint', lin('#C8EEFF'), 'Color')

    t1 = g.lerp(tint_neutral, tint_red, g.mul(red_fade, g.scalar('TeamTintStrength', 0.48, 'Color')))
    t2 = g.lerp(t1, tint_blue, g.mul(blue_fade, g.scalar('TeamTintStrength', 0.48, 'Color')))

    base_col = g.mul(g.mul(alb, t2), g.mul(macro_f, g.scalar('Brightness', 1.48, 'Color')))
    g.out(base_col, MP.MP_BASE_COLOR)

    # World-space normal (deck strictly +Z)
    up_n = g.const3(0.0, 0.0, 1.0)
    n_ws = g.un('Normalize', g.lerp(up_n, nrm, g.scalar('NormalStrength', 0.85, 'Surface')))
    g.out(n_ws, MP.MP_NORMAL)

    # Wet-satin specular cyber-road roughness (glossy center lanes, slightly rougher recessed seams)
    r_mod = g.add(g.mul(rgh, g.scalar('RoughnessScale', 0.78, 'Surface')),
                  g.add(g.scalar('RoughnessBias', -0.02, 'Surface'), g.mul(g.sub(macro_r, g.const(0.45)), g.const(0.14))))
    g.out(g.clamp(r_mod, 0.14, 0.86), MP.MP_ROUGHNESS)
    g.out(g.scalar('Metallic', 0.46, 'Surface'), MP.MP_METALLIC)
    g.out(g.scalar('Specular', 0.74, 'Surface'), MP.MP_SPECULAR)

    # Extract bright recessed circuit-trace inlays in T_KW_SkyDeck_D -> crisp subtle team-colored deck circuits!
    red_glow_col = g.vec('RedGlowColor', lin('#FF4820'), 'Emissive')
    blue_glow_col = g.vec('BlueGlowColor', lin('#00D8FF'), 'Emissive')
    alb_lum = g.mask(g.un('Desaturation', alb), 'r')
    trace_mask = g.un('Saturate', g.mul(g.sub(alb_lum, g.scalar('TraceThreshold', 0.052, 'Emissive')), g.const(18.0)))
    trace_c1 = g.lerp(g.vec('MidTraceColor', lin('#A4D4EE'), 'Emissive'), red_glow_col, red_fade)
    trace_col = g.lerp(trace_c1, blue_glow_col, blue_fade)
    em_trace = g.mul(trace_col, g.mul(trace_mask, g.scalar('TraceGlow', 1.45, 'Emissive')))

    # Subtle ambient team bounce wash fading toward Red & Blue Nexus plazas
    em_red = g.mul(red_glow_col, g.mul(red_fade, lat_boost))
    em_blue = g.mul(blue_glow_col, g.mul(blue_fade, lat_boost))
    em_wash = g.mul(g.add(em_red, em_blue), g.scalar('TeamBounceGlow', 0.24, 'Emissive'))
    g.out(g.add(em_wash, em_trace), MP.MP_EMISSIVE_COLOR)
    return g.done()


# ==============================================================================
# 2. M_KW_SkyHull — Tri-planar dark-steel sci-fi bridge hull, parapets, pylons, skyscrapers & gold dais
# ==============================================================================
def build_sky_hull():
    g = G(MAT + '/M_KW_SkyHull', tangent_space_normal=False)
    wp = g.e('WorldPosition')
    tile = g.scalar('TileSize', 480.0, 'Texture')
    pos = g.div(wp, tile)
    px = g.mask(pos, 'r')
    py = g.mask(pos, 'g')
    pz = g.mask(pos, 'b')
    neg_pz = g.mul(pz, g.const(-1.0))

    uv_x = g.op('AppendVector', py, neg_pz)
    uv_y = g.op('AppendVector', px, neg_pz)
    uv_z = g.op('AppendVector', px, py)

    vn = g.e('VertexNormalWS')
    an = g.un('Abs', vn)
    wx_r = g.power(g.mul(g.mask(an, 'r'), g.const(1.25)), g.const(8.0))
    wy_r = g.power(g.mask(an, 'g'), g.const(8.0))
    wz_r = g.power(g.mul(g.mask(an, 'b'), g.const(1.15)), g.const(8.0))
    w_sum = g.add(g.add(wx_r, wy_r), g.add(wz_r, g.const(1e-5)))
    wx = g.div(wx_r, w_sum)
    wy = g.div(wy_r, w_sum)
    wz = g.div(wz_r, w_sum)

    d_x = g.tex('DetailTex', TEX + '/T_KW_SkyHull_D', uv_x)
    d_y = g.tex('DetailTex', TEX + '/T_KW_SkyHull_D', uv_y)
    d_z = g.tex('DetailTex', TEX + '/T_KW_SkyHull_D', uv_z)
    d_tri = g.add(g.add(g.mul(d_x, wx), g.mul(d_y, wy)), g.mul(d_z, wz))

    # Extract luminance of hull texture (T_KW_SkyHull_D mean linear ~0.022) -> normalized 0.35..1.55 panel contrast!
    d_lum = g.mask(g.un('Desaturation', d_tri), 'r')
    d_norm = g.clamp(g.add(g.const(0.32), g.mul(d_lum, g.scalar('DetailGain', 30.0, 'Texture'))), 0.28, 1.55)
    tex_str = g.scalar('TexStrength', 0.85, 'Texture')
    bc = g.vec('BaseColor', col('darkSteel'), 'Color')
    g.out(g.mul(bc, g.lerp(g.const(1.0), d_norm, tex_str)), MP.MP_BASE_COLOR)

    r_x = g.tex('RoughnessTex', TEX + '/T_KW_SkyHull_R', uv_x, sampler_type=LIN_GRAY, out='R')
    r_y = g.tex('RoughnessTex', TEX + '/T_KW_SkyHull_R', uv_y, sampler_type=LIN_GRAY, out='R')
    r_z = g.tex('RoughnessTex', TEX + '/T_KW_SkyHull_R', uv_z, sampler_type=LIN_GRAY, out='R')
    r_tri = g.add(g.add(g.mul(r_x, wx), g.mul(r_y, wy)), g.mul(r_z, wz))

    base_r = g.scalar('Roughness', 0.36, 'Surface')
    r_tex = g.add(base_r, g.mul(g.sub(r_tri, g.const(0.45)), g.scalar('RoughnessDetail', 0.75, 'Texture')))
    g.out(g.clamp(g.lerp(base_r, r_tex, tex_str), 0.14, 0.94), MP.MP_ROUGHNESS)

    n_x = g.tex('NormalTex', TEX + '/T_KW_SkyHull_N', uv_x, normal=True)
    n_y = g.tex('NormalTex', TEX + '/T_KW_SkyHull_N', uv_y, normal=True)
    n_z = g.tex('NormalTex', TEX + '/T_KW_SkyHull_N', uv_z, normal=True)
    dn_x = g.op('AppendVector', g.op('AppendVector', g.const(0.0), g.mask(n_x, 'r')), g.mul(g.mask(n_x, 'g'), g.const(-1.0)))
    dn_y = g.op('AppendVector', g.op('AppendVector', g.mask(n_y, 'r'), g.const(0.0)), g.mul(g.mask(n_y, 'g'), g.const(-1.0)))
    dn_z = g.op('AppendVector', g.op('AppendVector', g.mask(n_z, 'r'), g.mask(n_z, 'g')), g.const(0.0))
    dn_ws = g.add(g.add(g.mul(dn_x, wx), g.mul(dn_y, wy)), g.mul(dn_z, wz))
    n_ws = g.un('Normalize', g.add(vn, g.mul(dn_ws, g.scalar('NormalStrength', 0.75, 'Texture'))))
    g.out(n_ws, MP.MP_NORMAL)

    g.out(g.scalar('Metallic', 0.62, 'Surface'), MP.MP_METALLIC)
    g.out(g.scalar('Specular', 0.52, 'Surface'), MP.MP_SPECULAR)
    em = g.mul(g.vec('EmissiveColor', unreal.LinearColor(0, 0, 0, 1), 'Emissive'), g.scalar('EmissiveStrength', 0.0, 'Emissive'))
    g.out(em, MP.MP_EMISSIVE_COLOR)
    return g.done()


# ==============================================================================
# 3. M_KW_SkyCrystal — Luminous faceted crystal material (Nexuses, Tower Spires, Stealth Bushes)
# ==============================================================================
def build_sky_crystal():
    g = G(MAT + '/M_KW_SkyCrystal')
    base_c = g.vec('BaseColor', col('cyan'), 'Color')
    core_c = g.vec('CoreColor', col('cyanCore'), 'Color')
    rim_c = g.vec('RimColor', col('cyanRim'), 'Color')

    g.out(base_c, MP.MP_BASE_COLOR)
    g.out(g.scalar('Roughness', 0.12, 'Surface'), MP.MP_ROUGHNESS)
    g.out(g.scalar('Metallic', 0.14, 'Surface'), MP.MP_METALLIC)
    g.out(g.scalar('Specular', 0.90, 'Surface'), MP.MP_SPECULAR)

    fres = g.e('Fresnel')
    g.c(g.scalar('FresnelExp', 2.2, 'Crystal'), fres, 'ExponentIn')

    # Facet highlight boost from upward/side normals so crystal facets stay super crisp (never flat glowing blobs!)
    vn = g.e('VertexNormalWS')
    facet = g.add(g.const(0.65), g.mul(g.un('Saturate', g.mask(vn, 'b')), g.const(0.55)))

    em_core = g.mul(core_c, g.mul(g.scalar('CoreGlow', 2.2, 'Crystal'), facet))
    em_rim = g.mul(rim_c, g.mul(fres, g.scalar('RimGlow', 2.8, 'Crystal')))
    em = g.mul(g.add(em_core, em_rim), pulse_term(g, 1.2, 0.08))
    g.out(em, MP.MP_EMISSIVE_COLOR)
    return g.done()


# ==============================================================================
# 4. M_KW_SkyGlow — Clean daylight-tuned neon lane lines, tower conduits, spawn pads & spire lights
# ==============================================================================
def build_sky_glow():
    g = G(MAT + '/M_KW_SkyGlow')
    c = g.vec('Color', col('cyan'), 'Color')
    inten = g.scalar('Intensity', 4.5, 'Glow')
    g.out(g.mul(c, g.const(0.20)), MP.MP_BASE_COLOR)
    g.out(g.const(0.18), MP.MP_ROUGHNESS)
    g.out(g.const(0.05), MP.MP_METALLIC)

    # Optional subtle travelling flow along world X for lane conduits
    wp = g.e('WorldPosition')
    wx = g.mask(wp, 'r')
    t = g.e('Time')
    flow_f = g.un('Frac', g.sub(g.div(wx, g.scalar('FlowLength', 1200.0, 'Flow')), g.mul(t, g.scalar('FlowSpeed', 0.45, 'Flow'))))
    flow_head = g.power(flow_f, g.const(5.0))
    flow = g.lerp(g.const(1.0), g.add(g.const(0.70), g.mul(flow_head, g.const(1.2))), g.scalar('FlowAmount', 0.0, 'Flow'))

    em = g.mul(g.mul(g.mul(c, inten), pulse_term(g, 1.5, 0.10)), flow)
    g.out(em, MP.MP_EMISSIVE_COLOR)
    return g.done()


# ==============================================================================
# 5. M_KW_SkyShield — Translucent ruby-crimson energy bubble dome around Red Nexus
# ==============================================================================
def build_sky_shield():
    g = G(MAT + '/M_KW_SkyShield',
          blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT,
          shading_model=unreal.MaterialShadingModel.MSM_UNLIT,
          two_sided=True)
    wp = g.e('WorldPosition')
    wz = g.mask(wp, 'b')
    t = g.e('Time')

    fres = g.e('Fresnel')
    g.c(g.scalar('FresnelExp', 2.0, 'Shield'), fres, 'ExponentIn')

    # Delicate holographic scan shimmer + bright base deck-seal ring near Z = 0..80 cm
    scan = g.un('Frac', g.sub(g.div(wz, g.const(28.0)), g.mul(t, g.const(0.45))))
    scan_hi = g.mul(g.power(scan, g.const(6.0)), g.const(0.42))
    base_ring = g.power(g.un('OneMinus', g.un('Saturate', g.div(wz, g.const(85.0)))), g.const(2.2))

    c_body = g.vec('BodyColor', lin('#FF182C'), 'Shield')
    c_rim = g.vec('RimColor', lin('#FF7082'), 'Shield')
    col_mix = g.lerp(c_body, c_rim, g.un('Saturate', g.add(fres, base_ring)))

    glow_fac = g.add(g.const(0.55), g.add(g.mul(fres, g.const(2.2)), g.add(scan_hi, g.mul(base_ring, g.const(1.6)))))
    em = g.mul(g.mul(col_mix, g.scalar('Intensity', 2.8, 'Shield')), g.mul(glow_fac, pulse_term(g, 1.0, 0.06)))
    g.out(em, MP.MP_EMISSIVE_COLOR)

    op = g.clamp(g.add(g.scalar('BaseOpacity', 0.16, 'Shield'),
                       g.add(g.mul(fres, g.scalar('RimOpacity', 0.48, 'Shield')), g.mul(base_ring, g.const(0.32)))), 0.0, 0.78)
    g.out(op, MP.MP_OPACITY)
    return g.done()


# ==============================================================================
# 6. M_KW_SkyBeam — Vertical glowing cyan sky-beam rising from Floating Aerial Relay Citadel
# ==============================================================================
def build_sky_beam():
    g = G(MAT + '/M_KW_SkyBeam',
          blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT,
          shading_model=unreal.MaterialShadingModel.MSM_UNLIT,
          two_sided=True)
    wp = g.e('WorldPosition')
    wz = g.mask(wp, 'b')
    t = g.e('Time')

    # Soft cylinder silhouette: opaque in core, softly feathered at grazing edges (1 - Fresnel)
    fres = g.e('Fresnel')
    g.c(g.const(1.6), fres, 'ExponentIn')
    soft_edge = g.power(g.un('OneMinus', fres), g.const(1.5))

    # Vertical fade from relay base Z=400 up to sky Z=7400
    h_frac = g.un('Saturate', g.div(g.sub(wz, g.scalar('BaseZ', 350.0, 'Beam')), g.scalar('BeamHeight', 6800.0, 'Beam')))
    v_fade = g.power(g.un('OneMinus', h_frac), g.const(1.35))

    # Subtle upward rising energy pulses
    rise = g.un('Frac', g.sub(g.div(wz, g.const(900.0)), g.mul(t, g.const(0.55))))
    pulse_band = g.add(g.const(0.82), g.mul(g.power(rise, g.const(4.0)), g.const(0.45)))

    c = g.vec('Color', lin('#38F0FF'), 'Beam')
    g.out(g.mul(g.mul(c, g.scalar('Intensity', 3.4, 'Beam')), pulse_band), MP.MP_EMISSIVE_COLOR)
    op = g.clamp(g.mul(g.mul(soft_edge, v_fade), g.scalar('Opacity', 0.58, 'Beam')), 0.0, 0.85)
    g.out(op, MP.MP_OPACITY)
    return g.done()


# ==============================================================================
# 7. M_KW_SkyWaterfall — Cascading holographic digital data-waterfalls (translucent so vivid over white clouds!)
# ==============================================================================
def build_sky_waterfall():
    g = G(MAT + '/M_KW_SkyWaterfall',
          blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT,
          shading_model=unreal.MaterialShadingModel.MSM_UNLIT,
          two_sided=True)
    tc = g.e('TextureCoordinate')
    u = g.mask(tc, 'r')
    wp = g.e('WorldPosition')
    wz = g.mask(wp, 'b')
    t = g.e('Time')

    # World-Z driven downward V so scrolling is strictly downward & immune to mesh UV flip!
    v_base = g.div(g.mul(wz, g.const(-1.0)), g.scalar('ScrollTileZ', 1600.0, 'Waterfall'))
    v1 = g.sub(v_base, g.mul(t, g.scalar('Speed1', 0.45, 'Waterfall')))
    v2 = g.sub(g.mul(v_base, g.const(1.55)), g.mul(t, g.scalar('Speed2', 0.72, 'Waterfall')))
    uv1 = g.op('AppendVector', g.mul(u, g.scalar('TileU1', 1.4, 'Waterfall')), v1)
    uv2 = g.op('AppendVector', g.add(g.mul(u, g.scalar('TileU2', 2.3, 'Waterfall')), g.const(0.37)), v2)

    s1 = g.tex('WaterfallTexA', TEX + '/T_KW_SkyWaterfall_A', uv1, sampler_type=LIN_GRAY, out='R')
    s2 = g.tex('WaterfallTexB', TEX + '/T_KW_SkyWaterfall_A', uv2, sampler_type=LIN_GRAY, out='R')
    streaks = g.un('Saturate', g.add(g.mul(s1, g.const(0.78)), g.mul(s2, g.const(0.58))))

    # Soft horizontal edge fade: sin(pi * U) -> 0 at edges U=0,1; 1 at center U=0.5 (UE Sine period=1 -> sin(2pi*x), so use 0.5*U!)
    s_edge = g.e('Sine', period=1.0)
    g.c(g.mul(u, g.const(0.5)), s_edge, 'Input')
    h_fade = g.power(g.un('Saturate', s_edge), g.const(0.55))

    # Vertical envelope in world Z: bright crest at top (-60 cm), fading softly into clouds by -3750 cm
    top_t = g.un('Saturate', g.div(g.sub(wz, g.scalar('BottomZ', -3750.0, 'Waterfall')), g.scalar('DropSpan', 3680.0, 'Waterfall')))
    v_fade = g.power(top_t, g.const(0.75))
    crest = g.power(top_t, g.const(6.0))

    c_deep = g.vec('DeepColor', lin('#0254B8'), 'Waterfall')
    c_hot = g.vec('HotColor', lin('#54F0FF'), 'Waterfall')
    streaks_sharp = g.un('Saturate', g.mul(g.power(streaks, g.const(1.55)), g.const(1.45)))
    col_mix = g.lerp(c_deep, c_hot, g.un('Saturate', g.add(streaks_sharp, g.mul(crest, g.const(0.45)))))

    env = g.mul(h_fade, v_fade)
    em = g.mul(col_mix, g.mul(g.scalar('Intensity', 2.2, 'Waterfall'), g.add(g.const(0.55), g.mul(streaks_sharp, g.const(0.95)))))
    g.out(em, MP.MP_EMISSIVE_COLOR)

    op = g.clamp(g.mul(g.add(g.mul(streaks_sharp, g.const(0.92)), g.mul(crest, g.const(0.38))), g.mul(env, g.scalar('Opacity', 0.94, 'Waterfall'))), 0.0, 0.96)
    g.out(op, MP.MP_OPACITY)
    return g.done()


# ==============================================================================
# 8. M_KW_SkyClouds — Lush sunlit silver-white / cool-blue billowing cumulus cloud sea
# ==============================================================================
def build_sky_clouds():
    g = G(MAT + '/M_KW_SkyClouds')
    wp = g.e('WorldPosition')
    xy = g.mask(wp, 'rg')
    wz = g.mask(wp, 'b')
    t = g.e('Time')

    drift1 = g.mul(t, g.const2(0.0025, 0.0012))
    drift2 = g.mul(t, g.const2(-0.0014, 0.0020))
    uv1 = g.add(g.div(xy, g.scalar('CloudTile1', 8500.0, 'Clouds')), drift1)
    uv2 = g.add(g.div(xy, g.scalar('CloudTile2', 22000.0, 'Clouds')), drift2)

    n1 = g.tex('CloudTexA', TEX + '/T_KW_SkyCloud_A', uv1, sampler_type=LIN_GRAY, out='R')
    n2 = g.tex('CloudTexB', TEX + '/T_KW_SkyCloud_A', uv2, sampler_type=LIN_GRAY, out='R')
    billow = g.un('Saturate', g.add(g.mul(n1, g.const(0.62)), g.mul(n2, g.const(0.48))))

    # Upward-facing cloud tops catch sunlit silver-white; lower troughs & undersides stay dreamy cool sky-blue
    # Weight procedural billowing cloud texture strongly (72%) over mesh normals (28%) so individual lobe seams melt away!
    vn = g.e('VertexNormalWS')
    up = g.un('Saturate', g.add(g.mul(g.mask(vn, 'b'), g.const(0.55)), g.const(0.45)))
    alt = g.un('Saturate', g.div(g.sub(wz, g.const(-4400.0)), g.const(2800.0)))
    shade = g.un('Saturate', g.add(g.mul(billow, g.const(0.72)), g.mul(g.mul(up, alt), g.const(0.32))))

    c_low = g.vec('ShadowColor', col('cloudShadow'), 'Clouds')
    c_hi = g.vec('TopColor', col('cloudTop'), 'Clouds')
    cloud_col = g.lerp(c_low, c_hi, shade)

    g.out(cloud_col, MP.MP_BASE_COLOR)
    g.out(g.const(0.96), MP.MP_ROUGHNESS)
    g.out(g.const(0.0), MP.MP_METALLIC)
    g.out(g.const(0.08), MP.MP_SPECULAR)
    # Soft atmospheric multiple-scattering self-illumination keeps cloud crevices luminous while preserving crisp sunlit tops vs moody slate-blue cloud valleys!
    g.out(g.mul(cloud_col, g.scalar('ScatterLift', 0.18, 'Clouds')), MP.MP_EMISSIVE_COLOR)
    return g.done()


# ==============================================================================
# 9. M_KW_SkyCloudWisp — Translucent drifting misty cloud veils wrapping bridge pylons & skyscraper bases
# ==============================================================================
def build_sky_cloud_wisp():
    g = G(MAT + '/M_KW_SkyCloudWisp',
          blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT,
          shading_model=unreal.MaterialShadingModel.MSM_UNLIT,
          two_sided=True)
    tc = g.e('TextureCoordinate')
    wp = g.e('WorldPosition')
    xy = g.mask(wp, 'rg')
    t = g.e('Time')

    # Soft radial disc falloff from TC (0.5, 0.5) so mist planes NEVER have visible rectangular edges
    d_uv = g.sub(tc, g.const2(0.5, 0.5))
    dx = g.mask(d_uv, 'r')
    dy = g.mask(d_uv, 'g')
    r2 = g.add(g.mul(dx, dx), g.mul(dy, dy))
    radial = g.power(g.un('OneMinus', g.un('Saturate', g.mul(r2, g.const(4.2)))), g.const(1.8))

    uv = g.add(g.div(xy, g.scalar('TileSize', 6500.0, 'Mist')), g.mul(t, g.const2(0.004, 0.002)))
    n = g.tex('CloudTex', TEX + '/T_KW_SkyCloud_A', uv, sampler_type=LIN_GRAY, out='R')

    c = g.vec('Color', lin('#DCE8F4'), 'Mist')
    g.out(g.mul(c, g.scalar('Brightness', 1.02, 'Mist')), MP.MP_EMISSIVE_COLOR)
    op = g.clamp(g.mul(g.mul(radial, n), g.scalar('Opacity', 0.42, 'Mist')), 0.0, 0.65)
    g.out(op, MP.MP_OPACITY)
    return g.done()


# ==============================================================================
# 10. M_KW_SkyOvercast — High-altitude misty silver-blue daylight sky dome
# ==============================================================================
def build_sky_overcast():
    g = G(MAT + '/M_KW_SkyOvercast',
          shading_model=unreal.MaterialShadingModel.MSM_UNLIT,
          is_sky=True,
          two_sided=True)
    cv = g.e('CameraVectorWS')
    upz = g.mul(g.mask(cv, 'b'), g.const(-1.0))
    h = g.un('Saturate', g.mul(upz, g.const(1.8)))
    hor = g.vec('HorizonColor', col('skyHorizon'), 'Sky')
    zen = g.vec('ZenithColor', col('skyZenith'), 'Sky')
    base = g.lerp(hor, zen, g.power(h, g.const(0.65)))
    below = g.un('Saturate', g.mul(upz, g.const(-2.8)))
    ground = g.vec('GroundColor', col('skyGround'), 'Sky')
    c = g.lerp(base, ground, below)
    g.out(g.mul(c, g.scalar('SkyIntensity', 1.05, 'Sky')), MP.MP_EMISSIVE_COLOR)
    return g.done()


# ==============================================================================
# 11. M_KW_SkyGrass — League-style brush: lush leafy green clumps that turn see-through around your own hero
# ==============================================================================
def build_sky_grass():
    # Masked + dithered opacity so the brush your own hero stands in can fade (C++ sets scalar "Fade" 1 -> 0.35)
    g = G(MAT + '/M_KW_SkyGrass', two_sided=True, blend_mode=unreal.BlendMode.BLEND_MASKED)
    wp = g.e('WorldPosition')
    wx = g.mask(wp, 'r')
    wy = g.mask(wp, 'g')
    wz = g.mask(wp, 'b')
    t = g.e('Time')

    # Vertical gradient: shadowed deep-green base -> leafy mid green -> sunlit yellow-green leaf tips
    h_frac = g.un('Saturate', g.div(wz, g.scalar('BladeHeight', 170.0, 'Grass')))
    c_root = g.vec('RootColor', lin('#123B1C'), 'Grass')
    c_mid = g.vec('MidColor', lin('#2F7A2B'), 'Grass')
    c_tip = g.vec('TipColor', lin('#9CCB4A'), 'Grass')
    # Long painterly gradient like League river grass: dark forest base, green body, lime upper third
    c1 = g.lerp(c_root, c_mid, g.un('Saturate', g.mul(h_frac, g.const(2.0))))
    base_col = g.lerp(c1, c_tip, g.power(h_frac, g.const(1.45)))

    # Soft painterly colour variation between neighbouring leaves (world-space, slow breeze)
    wave_in = g.add(g.div(g.add(wx, wy), g.const(160.0)), g.mul(t, g.const(0.35)))
    w_s = g.e('Sine', period=1.0)
    g.c(wave_in, w_s, 'Input')
    dapple = g.add(g.const(0.92), g.mul(w_s, g.const(0.10)))

    g.out(g.mul(base_col, dapple), MP.MP_BASE_COLOR)
    g.out(g.scalar('Roughness', 0.62, 'Surface'), MP.MP_ROUGHNESS)
    g.out(g.scalar('Metallic', 0.0, 'Surface'), MP.MP_METALLIC)
    g.out(g.scalar('Specular', 0.38, 'Surface'), MP.MP_SPECULAR)

    # Very subtle sunlit rim on the leaf tips so the bush reads clearly from the top-down camera (no neon glow)
    fres = g.e('Fresnel')
    g.c(g.const(3.0), fres, 'ExponentIn')
    tip_glow = g.mul(c_tip, g.mul(g.add(g.mul(g.power(h_frac, g.const(3.0)), g.const(0.30)), g.mul(fres, g.const(0.20))),
                                  g.scalar('TipGlow', 0.12, 'Grass')))
    g.out(tip_glow, MP.MP_EMISSIVE_COLOR)

    # See-through fade (screen-space stipple): Fade 1 = solid brush, ~0.35 = stippled so your own hero stays visible inside.
    # Per-pixel hash noise n in [0,1); a pixel is kept when n < Fade. Opacity-mask clip is 0.3333, so mask = Fade - n + 0.3333.
    sp = g.e('ScreenPosition')
    hash_in = g.op('DotProduct', (sp, 'PixelPosition'), g.const2(12.9898, 78.233))
    h_sin = g.e('Sine', period=1.0)
    g.c(hash_in, h_sin, 'Input')
    noise = g.un('Frac', g.mul(h_sin, g.const(43758.5453)))
    fade = g.scalar('Fade', 1.0, 'Grass')
    g.out(g.add(g.sub(fade, noise), g.const(0.3333)), MP.MP_OPACITY_MASK)
    return g.done()


# ==============================================================================
# Build all 11 master materials
# ==============================================================================
if GRASS_ONLY:
    M_HULL = unreal.load_asset(MAT + '/M_KW_SkyHull')
    M_DECK = M_CRYSTAL = M_GLOW = M_SHIELD = M_BEAM = M_WATERFALL = M_CLOUDS = M_WISP = M_SKY = None
    M_GRASS = build_sky_grass()
else:
    M_DECK = build_sky_deck()
    M_HULL = build_sky_hull()
    M_CRYSTAL = build_sky_crystal()
    M_GLOW = build_sky_glow()
    M_SHIELD = build_sky_shield()
    M_BEAM = build_sky_beam()
    M_WATERFALL = build_sky_waterfall()
    M_CLOUDS = build_sky_clouds()
    M_WISP = build_sky_cloud_wisp()
    M_SKY = build_sky_overcast()
    M_GRASS = build_sky_grass()


# ==============================================================================
# Build all Material Instances
# ==============================================================================
def mi(name, parent, scalars=None, vectors=None, textures=None):
    if GRASS_ONLY and not name.startswith('MI_KW_SkyGrass'):
        return None
    path = MI + '/' + name
    if eal.does_asset_exist(path):
        inst = unreal.load_asset(path)
        mel.clear_all_material_instance_parameters(inst)
    else:
        inst = asset_tools.create_asset(name, MI, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(inst, parent)
    for k, v in (scalars or {}).items():
        mel.set_material_instance_scalar_parameter_value(inst, k, float(v))
    for k, v in (vectors or {}).items():
        mel.set_material_instance_vector_parameter_value(inst, k, v)
    for k, v in (textures or {}).items():
        mel.set_material_instance_texture_parameter_value(inst, k, unreal.load_asset(v))
    mel.update_material_instance(inst)
    eal.save_asset(path)
    return inst


# Deck — sleek spotless dark wet-graphite metallic highway with smooth specular reflections (zero baked PCB lines)
mi('MI_KW_SkyDeck_Main', M_DECK,
   {'TileSize': 1200.0, 'MacroScale': 0.173, 'Brightness': 1.15, 'TeamTintStrength': 0.28,
    'NormalStrength': 0.55, 'RoughnessScale': 0.72, 'RoughnessBias': -0.04, 'Metallic': 0.50,
    'Specular': 0.76, 'TeamBounceGlow': 0.12, 'TraceThreshold': 1.0, 'TraceGlow': 0.0},
   {'DeckTint': lin('#E6EEF8'), 'RedDeckTint': lin('#FFC8BC'), 'BlueDeckTint': lin('#B8E8FF'),
    'MidTraceColor': lin('#8CC4E4'), 'RedGlowColor': lin('#FF3E18'), 'BlueGlowColor': lin('#00C8F8')})

# Hull / Metallic Architecture / Skyscrapers / Dais Gold
mi('MI_KW_SkyHull_DarkSteel', M_HULL,
   {'TileSize': 460.0, 'TexStrength': 0.85, 'DetailGain': 30.0, 'NormalStrength': 0.80,
    'Roughness': 0.34, 'RoughnessDetail': 0.75, 'Metallic': 0.65, 'Specular': 0.54},
   {'BaseColor': col('darkSteel')})
mi('MI_KW_SkyHull_DeepArmor', M_HULL,
   {'TileSize': 560.0, 'TexStrength': 0.80, 'DetailGain': 28.0, 'NormalStrength': 0.72,
    'Roughness': 0.46, 'RoughnessDetail': 0.70, 'Metallic': 0.56, 'Specular': 0.46},
   {'BaseColor': col('deepArmor')})
mi('MI_KW_SkyHull_LightTrim', M_HULL,
   {'TileSize': 380.0, 'TexStrength': 0.55, 'DetailGain': 26.0, 'NormalStrength': 0.55,
    'Roughness': 0.25, 'RoughnessDetail': 0.50, 'Metallic': 0.82, 'Specular': 0.64},
   {'BaseColor': col('lightTrim')})
mi('MI_KW_SkyHull_Gold', M_HULL,
   {'TileSize': 360.0, 'TexStrength': 0.28, 'DetailGain': 24.0, 'NormalStrength': 0.32,
    'Roughness': 0.24, 'RoughnessDetail': 0.40, 'Metallic': 0.88, 'Specular': 0.72},
   {'BaseColor': col('gold')})
mi('MI_KW_SkyHull_CopperGold', M_HULL,
   {'TileSize': 360.0, 'TexStrength': 0.28, 'DetailGain': 24.0, 'NormalStrength': 0.32,
    'Roughness': 0.28, 'RoughnessDetail': 0.40, 'Metallic': 0.82, 'Specular': 0.68},
   {'BaseColor': lin('#7C4C3C')})
mi('MI_KW_SkyHull_Skyscraper', M_HULL,
   {'TileSize': 1250.0, 'TexStrength': 0.78, 'DetailGain': 24.0, 'NormalStrength': 0.65,
    'Roughness': 0.48, 'RoughnessDetail': 0.65, 'Metallic': 0.36, 'Specular': 0.42},
   {'BaseColor': lin('#50657E')})
mi('MI_KW_SkyHull_SkyscraperFore', M_HULL,
   {'TileSize': 960.0, 'TexStrength': 0.86, 'DetailGain': 28.0, 'NormalStrength': 0.74,
    'Roughness': 0.38, 'RoughnessDetail': 0.72, 'Metallic': 0.52, 'Specular': 0.50},
   {'BaseColor': lin('#263547')})
mi('MI_KW_SkyHull_Relay', M_HULL,
   {'TileSize': 500.0, 'TexStrength': 0.78, 'DetailGain': 28.0, 'NormalStrength': 0.75,
    'Roughness': 0.34, 'RoughnessDetail': 0.65, 'Metallic': 0.64, 'Specular': 0.54},
   {'BaseColor': lin('#384B63')})

# Crystals — ACES-calibrated jewel saturation so every facet stays razor-sharp & vibrant (zero white/yellow washout!)
mi('MI_KW_SkyCrystal_Blue', M_CRYSTAL,
   {'Roughness': 0.08, 'Metallic': 0.14, 'FresnelExp': 2.2, 'CoreGlow': 0.88, 'RimGlow': 1.65, 'PulseAmp': 0.07},
   {'BaseColor': lin('#00B8DC'), 'CoreColor': lin('#00C8F2'), 'RimColor': lin('#62F6FF')})
mi('MI_KW_SkyCrystal_Red', M_CRYSTAL,
   {'Roughness': 0.08, 'Metallic': 0.14, 'FresnelExp': 2.2, 'CoreGlow': 0.82, 'RimGlow': 1.45, 'PulseAmp': 0.07},
   {'BaseColor': lin('#B80614'), 'CoreColor': lin('#E80416'), 'RimColor': lin('#FF283A')})
mi('MI_KW_SkyCrystal_RedTower', M_CRYSTAL,
   {'Roughness': 0.09, 'Metallic': 0.14, 'FresnelExp': 2.1, 'CoreGlow': 1.05, 'RimGlow': 1.65, 'PulseAmp': 0.09},
   {'BaseColor': lin('#D62208'), 'CoreColor': lin('#F0300A'), 'RimColor': lin('#FF6818')})
mi('MI_KW_SkyCrystal_BrushTeal', M_CRYSTAL,
   {'Roughness': 0.12, 'Metallic': 0.10, 'FresnelExp': 2.2, 'CoreGlow': 0.52, 'RimGlow': 1.08, 'PulseAmp': 0.05},
   {'BaseColor': lin('#089A82'), 'CoreColor': lin('#06AA8A'), 'RimColor': lin('#38F2CE')})
mi('MI_KW_SkyCrystal_BrushAqua', M_CRYSTAL,
   {'Roughness': 0.12, 'Metallic': 0.10, 'FresnelExp': 2.2, 'CoreGlow': 0.55, 'RimGlow': 1.15, 'PulseAmp': 0.05},
   {'BaseColor': lin('#08A6D6'), 'CoreColor': lin('#06A0D4'), 'RimColor': lin('#48EAFF')})
mi('MI_KW_SkyCrystal_BrushViolet', M_CRYSTAL,
   {'Roughness': 0.12, 'Metallic': 0.10, 'FresnelExp': 2.2, 'CoreGlow': 0.68, 'RimGlow': 1.38, 'PulseAmp': 0.06},
   {'BaseColor': lin('#5A2CE0'), 'CoreColor': lin('#521ED8'), 'RimColor': lin('#AA6CFF')})

# Emissive Neons / Lane Lines / Spawn Pads / Skyscraper Lights
mi('MI_KW_SkyGlow_Cyan', M_GLOW, {'Intensity': 3.2, 'PulseAmp': 0.08, 'PulseSpeed': 1.5}, {'Color': lin('#0AE0FF')})
mi('MI_KW_SkyGlow_CyanFlow', M_GLOW, {'Intensity': 3.0, 'PulseAmp': 0.07, 'FlowAmount': 0.55, 'FlowSpeed': -0.45, 'FlowLength': 1400.0}, {'Color': lin('#0CE2FF')})
mi('MI_KW_SkyGlow_CyanSoft', M_GLOW, {'Intensity': 1.15, 'PulseAmp': 0.04}, {'Color': lin('#46B8DC')})
mi('MI_KW_SkyGlow_IceWhite', M_GLOW, {'Intensity': 2.4, 'PulseAmp': 0.03}, {'Color': lin('#D6E8F8')})
mi('MI_KW_SkyGlow_Orange', M_GLOW, {'Intensity': 2.8, 'PulseAmp': 0.08, 'PulseSpeed': 1.5}, {'Color': lin('#FF4814')})
mi('MI_KW_SkyGlow_OrangeFlow', M_GLOW, {'Intensity': 2.6, 'PulseAmp': 0.07, 'FlowAmount': 0.55, 'FlowSpeed': 0.45, 'FlowLength': 1400.0}, {'Color': lin('#FF4412')})
mi('MI_KW_SkyGlow_Red', M_GLOW, {'Intensity': 2.3, 'PulseAmp': 0.08, 'PulseSpeed': 1.4}, {'Color': lin('#EE1624')})
mi('MI_KW_SkyGlow_Gold', M_GLOW, {'Intensity': 2.2, 'PulseAmp': 0.05}, {'Color': col('gold')})
# Dedicated rich SpawnPad disc shaders (never clip to solid white/yellow!)
mi('MI_KW_SkyPad_BlueGlow', M_GLOW, {'Intensity': 1.65, 'PulseAmp': 0.08, 'PulseSpeed': 1.2}, {'Color': lin('#14C8FF')})
mi('MI_KW_SkyPad_BlueCore', M_GLOW, {'Intensity': 2.60, 'PulseAmp': 0.08, 'PulseSpeed': 1.2}, {'Color': lin('#68F0FF')})
mi('MI_KW_SkyPad_RedGlow', M_GLOW, {'Intensity': 1.25, 'PulseAmp': 0.08, 'PulseSpeed': 1.2}, {'Color': lin('#D65224')})
mi('MI_KW_SkyPad_RedCore', M_GLOW, {'Intensity': 1.95, 'PulseAmp': 0.08, 'PulseSpeed': 1.2}, {'Color': lin('#FF7238')})

# Shield Dome, Relay Sky-Beam, Waterfalls, Clouds & Sky
mi('MI_KW_SkyShield_Red', M_SHIELD,
   {'FresnelExp': 2.1, 'Intensity': 2.2, 'BaseOpacity': 0.16, 'RimOpacity': 0.58, 'PulseAmp': 0.05},
   {'BodyColor': lin('#E00E22'), 'RimColor': lin('#FF485A')})
mi('MI_KW_SkyBeam_Cyan', M_BEAM,
   {'BaseZ': 550.0, 'BeamHeight': 5600.0, 'Intensity': 2.1, 'Opacity': 0.34},
   {'Color': lin('#38DCFF')})
mi('MI_KW_SkyBeam_Core', M_BEAM,
   {'BaseZ': 550.0, 'BeamHeight': 6200.0, 'Intensity': 3.2, 'Opacity': 0.48},
   {'Color': lin('#A8F6FF')})
mi('MI_KW_SkyWaterfall_Cyan', M_WATERFALL,
   {'ScrollTileZ': 1450.0, 'Speed1': 0.46, 'Speed2': 0.74, 'TileU1': 1.35, 'TileU2': 2.25,
    'BottomZ': -3750.0, 'DropSpan': 3680.0, 'Intensity': 2.2, 'Opacity': 0.94},
   {'DeepColor': lin('#0254B8'), 'HotColor': lin('#54F0FF')})
mi('MI_KW_SkyClouds_Sea', M_CLOUDS,
   {'CloudTile1': 10500.0, 'CloudTile2': 26000.0, 'ScatterLift': 0.18},
   {'ShadowColor': lin('#7D98B6'), 'TopColor': lin('#DCE6F2')})
mi('MI_KW_SkyClouds_Sheet', M_CLOUDS,
   {'CloudTile1': 16000.0, 'CloudTile2': 38000.0, 'ScatterLift': 0.24},
   {'ShadowColor': lin('#8EA7C2'), 'TopColor': lin('#D4E0EE')})
mi('MI_KW_SkyCloudWisp', M_WISP,
   {'TileSize': 6800.0, 'Brightness': 0.92, 'Opacity': 0.56},
   {'Color': lin('#CFDCEB')})
mi('MI_KW_SkyOvercast', M_SKY,
   {'SkyIntensity': 0.94},
   {'HorizonColor': lin('#C2D3E6'), 'ZenithColor': lin('#8EA7C2'), 'GroundColor': lin('#A9BDD4')})

# League-style brush instances: deep leafy green body, lighter yellow-green leaf clusters, dark earthy base pad
# League river-grass look (reference art): dark forest-green roots -> vibrant green blades -> bright lime tips
mi('MI_KW_SkyGrass_Lush', M_GRASS,
   {'BladeHeight': 160.0, 'Roughness': 0.66, 'TipGlow': 0.16, 'Fade': 1.0},
   {'RootColor': lin('#0C3320'), 'MidColor': lin('#2C8040'), 'TipColor': lin('#9EDB5C')})
mi('MI_KW_SkyGrass_TealTip', M_GRASS,
   {'BladeHeight': 150.0, 'Roughness': 0.62, 'TipGlow': 0.20, 'Fade': 1.0},
   {'RootColor': lin('#113D26'), 'MidColor': lin('#379447'), 'TipColor': lin('#B8EC72')})
mi('MI_KW_SkyGrass_Soil', M_HULL,
   {'TileSize': 340.0, 'TexStrength': 0.55, 'DetailGain': 22.0, 'NormalStrength': 0.45,
    'Roughness': 0.90, 'RoughnessDetail': 0.40, 'Metallic': 0.0, 'Specular': 0.18},
   {'BaseColor': lin('#0F2A1C')})

log('DONE s02_materials')
