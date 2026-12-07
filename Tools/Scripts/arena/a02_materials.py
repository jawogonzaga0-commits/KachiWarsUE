"""Arena step 2: master materials + material instances (PBR, emissive pulse, hologram, logo, sky).
Re-runnable: deletes and recreates everything under /Game/KachiWars/Environment/Materials.
Run: kw_run.ps1 py <this file>
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else r'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\arena')
import unreal
from kw_arena_common import *

mel = unreal.MaterialEditingLibrary
MP = unreal.MaterialProperty

# Global emissive scale (tuned against the PostProcess manual exposure in a03_build_level.py)
GLOW = 6.0


class G:
    """Tiny material-graph builder."""

    def __init__(self, path, **props):
        name = path.rsplit('/', 1)[1]
        folder = path.rsplit('/', 1)[0]
        if eal.does_asset_exist(path):
            # update in place so existing references (meshes, MIs, level) stay valid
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
        return self.e('ScalarParameter', parameter_name=name, default_value=default, group=group)

    def vec(self, name, default, group='Params'):
        p = self.e('VectorParameter', parameter_name=name, default_value=default, group=group)
        return self.mask(p, 'rgb')

    def tex(self, name, texpath, uv=None, normal=False, sampler_type=None, out='RGB'):
        t = self.e('TextureSampleParameter2D', parameter_name=name, group='Textures')
        t.set_editor_property('texture', unreal.load_asset(texpath))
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
        return self.e('Constant', r=v)

    def const3(self, r, g, b):
        return self.e('Constant3Vector', constant=unreal.LinearColor(r, g, b, 1))

    def c(self, src, dst, inp):
        """connect src (expr or (expr, outname)) -> dst.inp"""
        se, so = src if isinstance(src, tuple) else (src, '')
        ok = False
        for name in ([inp] + {'Input': [''], 'Exponent': ['Exp', 'E'], 'ExponentIn': ['Exponent', 'ExponentIn']}.get(inp, [])):
            if mel.connect_material_expressions(se, so, dst, name):
                ok = True
                break
        if not ok:
            log('WARN connect failed', self.path, inp)

    def op(self, cls, a, b=None, **props):
        ex = self.e(cls, **props)
        if cls in ('Lerp',):
            raise ValueError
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

    def out(self, src, prop):
        if isinstance(src, tuple):
            ok = mel.connect_material_property(src[0], src[1], prop)
        else:
            ok = mel.connect_material_property(src, '', prop)
        if not ok:
            log('WARN output connect failed', self.path, prop)

    def done(self):
        for u in ('MATUSAGE_INSTANCED_STATIC_MESHES', 'MATUSAGE_NANITE', 'MATUSAGE_STATIC_LIGHTING'):
            if hasattr(unreal.MaterialUsage, u):
                try:
                    mel.set_material_usage(self.m, getattr(unreal.MaterialUsage, u))
                except Exception as ex:
                    log('WARN usage', u, ex)
        mel.layout_material_expressions(self.m)
        mel.recompile_material(self.m)
        eal.save_asset(self.path)
        log('material', self.path)
        return self.m


def pulse_term(g, prefix=''):
    """1 + Amp * sin(2pi*(Time*Speed + Phase))"""
    t = g.e('Time')
    spd = g.scalar('PulseSpeed', 2.0, 'Pulse')
    ph = g.scalar('PulsePhase', 0.0, 'Pulse')
    amp = g.scalar('PulseAmp', 0.18, 'Pulse')
    s = g.e('Sine', period=1.0)
    g.c(g.add(g.mul(t, spd), ph), s, 'Input')
    return g.add(g.const(1.0), g.mul(s, amp))


def world_uv(g, tile_param):
    wp = g.e('WorldPosition')
    xy = g.mask(wp, 'rg')
    return g.div(xy, tile_param)


# ---------------------------------------------------------------- masters
ensure_dir(MAT)
ensure_dir(MI)


def build_deck():
    """World-aligned tiled PBR deck (main deck / plaza / base decks). LED pips in the albedo glow."""
    g = G(MAT + '/M_KW_Deck')
    tile = g.scalar('TileSize', 1000.0, 'Tiling')
    uv = world_uv(g, tile)
    alb = g.tex('BaseColorTex', TEX + '/T_KW_TechFloor_D', uv)
    nrm = g.tex('NormalTex', TEX + '/T_KW_TechFloor_N', uv, normal=True)
    # macro variation: same albedo sampled at a large odd scale
    macro_uv = g.mul(uv, g.scalar('MacroScale', 0.137, 'Tiling'))
    macro = g.tex('BaseColorTex', TEX + '/T_KW_TechFloor_D', macro_uv)
    macro_l = g.e('Desaturation')
    g.c(macro, macro_l, 'Input')
    macro_s = g.mask(macro_l, 'r')
    macro_f = g.lerp(g.const(1.0), g.mul(macro_s, g.const(4.0)), g.scalar('MacroStrength', 0.35, 'Tiling'))
    tint = g.vec('Tint', col('deck'))
    team = g.vec('TeamColor', unreal.LinearColor(1, 1, 1, 1), 'Team')
    tint2 = g.lerp(tint, team, g.scalar('TeamTintAmount', 0.0, 'Team'))
    base = g.mul(g.mul(alb, tint2), g.mul(macro_f, g.scalar('Brightness', 1.0)))
    g.out(base, MP.MP_BASE_COLOR)
    flat = g.const3(0, 0, 1)
    g.out(g.lerp(flat, nrm, g.scalar('NormalStrength', 0.9)), MP.MP_NORMAL)
    rough = g.add(g.scalar('Roughness', 0.42), g.mul(g.sub(macro_s, g.const(0.12)), g.scalar('RoughnessVariation', 0.6)))
    g.out(rough, MP.MP_ROUGHNESS)
    g.out(g.scalar('Metallic', 0.35), MP.MP_METALLIC)
    # pips: bright saturated texels in the albedo -> emissive
    pip = g.op('Max', g.sub(alb, g.scalar('PipThreshold', g_pip_thresh, 'Glow')), g.const(0.0))
    em = g.mul(g.mul(pip, g.scalar('PipGlow', 30.0, 'Glow')), pulse_term(g))
    g.out(em, MP.MP_EMISSIVE_COLOR)
    return g.done()


g_pip_thresh = 0.22


def build_metal():
    g = G(MAT + '/M_KW_Metal')
    bc = g.vec('BaseColor', col('slate'))
    g.out(bc, MP.MP_BASE_COLOR)
    g.out(g.scalar('Metallic', 0.7), MP.MP_METALLIC)
    # subtle world-space roughness breakup from the plaza texture (cheap, no extra texture)
    wp = g.e('WorldPosition')
    uv = g.div(g.add(g.mask(wp, 'rg'), g.mask(wp, 'gb')), g.const(-731.0))
    br = g.tex('BreakupTex', TEX + '/T_KW_TechPlaza_D', uv)
    brs = g.mask(br, 'g')
    rough = g.add(g.scalar('Roughness', 0.36), g.mul(g.sub(brs, g.const(0.25)), g.scalar('RoughnessVariation', 0.25)))
    g.out(rough, MP.MP_ROUGHNESS)
    g.out(g.scalar('Specular', 0.5), MP.MP_SPECULAR)
    em = g.mul(g.vec('EmissiveColor', unreal.LinearColor(0, 0, 0, 1)), g.scalar('EmissiveStrength', 0.0))
    g.out(em, MP.MP_EMISSIVE_COLOR)
    return g.done()


def build_glow():
    """Opaque emissive (Lumen-visible) with pulse + optional travelling flow pulses for conduits."""
    g = G(MAT + '/M_KW_Glow')
    colr = g.vec('Color', col('cyan'))
    inten = g.scalar('Intensity', 2.0 * GLOW)
    g.out(g.mul(colr, g.const(0.08)), MP.MP_BASE_COLOR)
    g.out(g.const(0.22), MP.MP_ROUGHNESS)
    g.out(g.const(0.0), MP.MP_METALLIC)
    pulse = pulse_term(g)
    # flow: frac((x+y)/FlowLength - Time*FlowSpeed)^Sharp
    wp = g.e('WorldPosition')
    d = g.add(g.mask(wp, 'r'), g.mask(wp, 'g'))
    f = g.sub(g.div(d, g.scalar('FlowLength', 900.0, 'Flow')), g.mul(g.e('Time'), g.scalar('FlowSpeed', 0.6, 'Flow')))
    fr = g.un('Frac', f)
    head = g.power(fr, g.scalar('FlowSharpness', 6.0, 'Flow'))
    flow = g.lerp(g.const(1.0), g.add(g.const(0.45), g.mul(head, g.const(2.4))), g.scalar('FlowAmount', 0.0, 'Flow'))
    em = g.mul(g.mul(g.mul(colr, inten), pulse), flow)
    g.out(em, MP.MP_EMISSIVE_COLOR)
    return g.done()


def build_holo():
    """Translucent additive unlit energy field: vertical fade, scanlines, fresnel rim."""
    g = G(MAT + '/M_KW_Holo',
          blend_mode=unreal.BlendMode.BLEND_ADDITIVE,
          shading_model=unreal.MaterialShadingModel.MSM_UNLIT,
          two_sided=True)
    colr = g.vec('Color', col('cyan'))
    inten = g.scalar('Intensity', 1.0 * GLOW)
    opac = g.scalar('Opacity', 0.35)
    wp = g.e('WorldPosition')
    op = g.e('ObjectPositionWS')
    h = g.div(g.sub(g.mask(wp, 'b'), g.mask(op, 'b')), g.scalar('FadeHeight', 450.0, 'Shape'))
    hs = g.un('Saturate', h)
    fade = g.lerp(g.const(1.0), g.power(g.un('OneMinus', hs), g.const(1.5)), g.scalar('VerticalFade', 0.0, 'Shape'))
    scan = g.un('Frac', g.sub(g.div(g.mask(wp, 'b'), g.scalar('ScanSpacing', 22.0, 'Shape')), g.mul(g.e('Time'), g.scalar('ScanSpeed', 0.8, 'Shape'))))
    scanl = g.add(g.const(0.7), g.mul(g.power(scan, g.const(6.0)), g.scalar('ScanAmount', 0.9, 'Shape')))
    fres = g.e('Fresnel')
    g.c(g.const(2.5), fres, 'ExponentIn')
    rim = g.lerp(g.const(1.0), g.add(g.const(0.35), g.mul(fres, g.const(1.8))), g.scalar('FresnelAmount', 0.6, 'Shape'))
    pulse = pulse_term(g)
    em = g.mul(g.mul(g.mul(g.mul(g.mul(colr, inten), opac), fade), g.mul(scanl, rim)), pulse)
    g.out(em, MP.MP_EMISSIVE_COLOR)
    return g.done()


def build_logo():
    """Masked logo/medallion inlay: texture colour + emissive lift, alpha as opacity mask."""
    g = G(MAT + '/M_KW_Logo', blend_mode=unreal.BlendMode.BLEND_MASKED)
    tc = g.e('TextureCoordinate')
    t = g.tex('LogoTex', TEX + '/T_KW_PCW_Medallion', tc)
    rgb = (t[0], 'RGB')
    a = (t[0], 'A')
    tint = g.vec('Tint', unreal.LinearColor(1, 1, 1, 1))
    g.out(g.mul(rgb, tint), MP.MP_BASE_COLOR)
    g.out(g.scalar('Roughness', 0.32), MP.MP_ROUGHNESS)
    g.out(g.scalar('Metallic', 0.25), MP.MP_METALLIC)
    # bright parts glow more (white letters, red/blue arcs) -> luminance^2 weighting
    d = g.e('Desaturation')
    g.c(rgb, d, 'Input')
    l = g.mask(d, 'r')
    em = g.mul(g.mul(rgb, g.power(l, g.const(1.5))), g.scalar('EmissiveStrength', 2.0 * GLOW))
    g.out(g.mul(em, pulse_term(g)), MP.MP_EMISSIVE_COLOR)
    g.out(a, MP.MP_OPACITY_MASK)
    return g.done()


def build_sky():
    g = G(MAT + '/M_KW_Sky', shading_model=unreal.MaterialShadingModel.MSM_UNLIT, is_sky=True, two_sided=True)
    cv = g.e('CameraVectorWS')
    upz = g.mul(g.mask(cv, 'b'), g.const(-1.0))  # view direction z
    h = g.un('Saturate', g.mul(upz, g.const(2.2)))
    hor = g.vec('HorizonColor', lin('#123048', mul=1.0), 'Sky')
    zen = g.vec('ZenithColor', lin('#03070D'), 'Sky')
    base = g.lerp(hor, zen, g.power(h, g.const(0.6)))
    below = g.un('Saturate', g.mul(upz, g.const(-3.0)))
    ground = g.vec('GroundColor', lin('#05101A'), 'Sky')
    c = g.lerp(base, ground, below)
    g.out(g.mul(c, g.scalar('SkyIntensity', 1.0, 'Sky')), MP.MP_EMISSIVE_COLOR)
    return g.done()


def build_decal():
    g = G(MAT + '/M_KW_Decal', material_domain=unreal.MaterialDomain.MD_DEFERRED_DECAL, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT)
    tc = g.e('TextureCoordinate')
    t = g.tex('DecalTex', TEX + '/T_KW_PCW_Mark', tc)
    rgb = (t[0], 'RGB')
    a = (t[0], 'A')
    tint = g.vec('Tint', unreal.LinearColor(1, 1, 1, 1))
    g.out(g.mul(rgb, tint), MP.MP_BASE_COLOR)
    g.out(g.mul(a, g.scalar('Opacity', 0.35)), MP.MP_OPACITY)
    g.out(g.scalar('Roughness', 0.3), MP.MP_ROUGHNESS)
    g.out(g.mul(g.mul(rgb, tint), g.scalar('EmissiveStrength', 0.0)), MP.MP_EMISSIVE_COLOR)
    return g.done()


def build_tac_floor():
    """World-aligned 420 cm PBR tiled slate-navy architectural floor (T_KW_TacFloor_{D,N,R}, WebGPU-safe)."""
    g = G(MAT + '/M_KW_TacFloor', tangent_space_normal=False)
    LIN_GRAY = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE
    tile = g.scalar('TileSize', 420.0, 'Grid')
    wp = g.e('WorldPosition')
    xy = g.mask(wp, 'rg')
    # Shift by +0.5 tile so grid lines align symmetrically around world origin (0, 0)
    uv = g.add(g.div(xy, tile), g.scalar('GridOffset', 0.5, 'Grid'))

    det = g.tex('DetailTex', TEX + '/T_KW_TacFloor_D', uv)
    nrm = g.tex('NormalTex', TEX + '/T_KW_TacFloor_N', uv, normal=True)
    rgh = g.tex('RoughnessTex', TEX + '/T_KW_TacFloor_R', uv, sampler_type=LIN_GRAY, out='R')

    # Subtle large-scale tonal modulation so broad expanses feel tactile
    s1 = g.e('Sine', period=1.0)
    g.c(g.div(g.mask(xy, 'r'), g.const(3360.0)), s1, 'Input')
    s2 = g.e('Sine', period=1.0)
    g.c(g.div(g.mask(xy, 'g'), g.const(3360.0)), s2, 'Input')
    macro = g.add(g.const(1.0), g.mul(g.mul(s1, s2), g.scalar('MacroAmp', 0.025, 'Color')))

    tile_col = g.vec('TileColor', lin('#32496A'), 'Color')
    det_gain = g.scalar('DetailGain', 1.14, 'Color')
    det_str = g.scalar('DetailStrength', 0.88, 'Color')
    det_mod = g.lerp(g.const3(1.0, 1.0, 1.0), g.mul(det, det_gain), det_str)
    base_col = g.mul(g.mul(tile_col, det_mod), macro)
    g.out(base_col, MP.MP_BASE_COLOR)

    # World-space normal (floor faces strictly +Z with U=+X, V=+Y matching DirectX Y-down normal map)
    up_n = g.const3(0.0, 0.0, 1.0)
    nrm_blend = g.lerp(up_n, nrm, g.scalar('NormalStrength', 0.85, 'Surface'))
    nrm_ws = g.un('Normalize', nrm_blend)
    g.out(nrm_ws, MP.MP_NORMAL)

    # Linear roughness map (0.38..0.60 slab face, ~0.84 matte grout)
    r_scaled = g.add(g.mul(rgh, g.scalar('RoughnessScale', 1.0, 'Surface')), g.scalar('RoughnessBias', 0.02, 'Surface'))
    rough = g.e('Clamp', min_default=0.18, max_default=0.95)
    g.c(r_scaled, rough, 'Input')
    g.out(rough, MP.MP_ROUGHNESS)

    # Subtle metallic on slab face only (reduces toward 0 in matte grout seams)
    slab_mask = g.un('Saturate', g.sub(g.const(1.55), g.mul(rgh, g.const(1.6))))
    met = g.mul(g.scalar('Metallic', 0.08, 'Surface'), slab_mask)
    g.out(met, MP.MP_METALLIC)
    g.out(g.scalar('Specular', 0.42, 'Surface'), MP.MP_SPECULAR)
    return g.done()


def build_tac_solid():
    """World-space tri-planar PBR architectural monolith material (walls, plinths, alcoves, turrets, backdrop; WebGPU-safe)."""
    g = G(MAT + '/M_KW_TacSolid', tangent_space_normal=False)
    LIN_GRAY = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE

    wp = g.e('WorldPosition')
    tile = g.scalar('WallTileSize', 360.0, 'Texture')
    pos = g.div(wp, tile)
    px = g.mask(pos, 'r')
    py = g.mask(pos, 'g')
    pz = g.mask(pos, 'b')
    neg_pz = g.mul(pz, g.const(-1.0))

    # Three world-aligned planar UVs (V runs -Z downward on walls so DirectX Y-down normals orient top bevels +Z)
    uv_x = g.op('AppendVector', py, neg_pz)  # +-X walls
    uv_y = g.op('AppendVector', px, neg_pz)  # +-Y walls
    uv_z = g.op('AppendVector', px, py)      # +-Z horizontal caps

    # Crisp tri-planar blend weights with slight X-bias so 45-deg chamfer walls avoid 50/50 seam double-vision
    vn = g.e('VertexNormalWS')
    an = g.un('Abs', vn)
    wx_r = g.power(g.mul(g.mask(an, 'r'), g.const(1.35)), g.const(8.0))
    wy_r = g.power(g.mask(an, 'g'), g.const(8.0))
    wz_r = g.power(g.mul(g.mask(an, 'b'), g.const(1.15)), g.const(8.0))
    w_sum = g.add(g.add(wx_r, wy_r), g.add(wz_r, g.const(1e-5)))
    wx = g.div(wx_r, w_sum)
    wy = g.div(wy_r, w_sum)
    wz = g.div(wz_r, w_sum)

    # Tri-planar albedo detail (neutral grayscale centered ~0.91 sRGB -> DetailGain 1.14 preserves exact reference hues)
    d_x = g.tex('DetailTex', TEX + '/T_KW_TacWall_D', uv_x)
    d_y = g.tex('DetailTex', TEX + '/T_KW_TacWall_D', uv_y)
    d_z = g.tex('DetailTex', TEX + '/T_KW_TacWall_D', uv_z)
    d_tri = g.add(g.add(g.mul(d_x, wx), g.mul(d_y, wy)), g.mul(d_z, wz))

    tex_str = g.scalar('TexStrength', 0.90, 'Texture')
    det_gain = g.scalar('DetailGain', 1.14, 'Texture')
    bc = g.vec('BaseColor', lin('#C83B3D'), 'Color')
    d_mod = g.lerp(g.const3(1.0, 1.0, 1.0), g.mul(d_tri, det_gain), tex_str)
    g.out(g.mul(bc, d_mod), MP.MP_BASE_COLOR)

    # Tri-planar linear roughness (centered at panel mean 0.45 so each MI's Roughness controls face sheen + matte seams)
    r_x = g.tex('RoughnessTex', TEX + '/T_KW_TacWall_R', uv_x, sampler_type=LIN_GRAY, out='R')
    r_y = g.tex('RoughnessTex', TEX + '/T_KW_TacWall_R', uv_y, sampler_type=LIN_GRAY, out='R')
    r_z = g.tex('RoughnessTex', TEX + '/T_KW_TacWall_R', uv_z, sampler_type=LIN_GRAY, out='R')
    r_tri = g.add(g.add(g.mul(r_x, wx), g.mul(r_y, wy)), g.mul(r_z, wz))

    base_rough = g.scalar('Roughness', 0.46, 'Surface')
    r_delta = g.sub(r_tri, g.const(0.45))
    r_tex = g.add(base_rough, g.mul(r_delta, g.scalar('RoughnessDetail', 0.95, 'Texture')))
    r_clamped = g.e('Clamp', min_default=0.18, max_default=0.96)
    g.c(g.lerp(base_rough, r_tex, tex_str), r_clamped, 'Input')
    g.out(r_clamped, MP.MP_ROUGHNESS)

    # Tri-planar world-space derivative normal perturbation (always outward, top bevels +Z, NormalStrength=0 -> VertexNormalWS)
    n_x = g.tex('NormalTex', TEX + '/T_KW_TacWall_N', uv_x, normal=True)
    n_y = g.tex('NormalTex', TEX + '/T_KW_TacWall_N', uv_y, normal=True)
    n_z = g.tex('NormalTex', TEX + '/T_KW_TacWall_N', uv_z, normal=True)
    dn_x = g.op('AppendVector', g.op('AppendVector', g.const(0.0), g.mask(n_x, 'r')), g.mul(g.mask(n_x, 'g'), g.const(-1.0)))
    dn_y = g.op('AppendVector', g.op('AppendVector', g.mask(n_y, 'r'), g.const(0.0)), g.mul(g.mask(n_y, 'g'), g.const(-1.0)))
    dn_z = g.op('AppendVector', g.op('AppendVector', g.mask(n_z, 'r'), g.mask(n_z, 'g')), g.const(0.0))
    dn_ws = g.add(g.add(g.mul(dn_x, wx), g.mul(dn_y, wy)), g.mul(dn_z, wz))
    n_ws = g.un('Normalize', g.add(vn, g.mul(dn_ws, g.scalar('NormalStrength', 0.80, 'Texture'))))
    g.out(n_ws, MP.MP_NORMAL)

    g.out(g.scalar('Metallic', 0.06, 'Surface'), MP.MP_METALLIC)
    g.out(g.scalar('Specular', 0.40, 'Surface'), MP.MP_SPECULAR)
    em = g.mul(g.vec('EmissiveColor', unreal.LinearColor(0, 0, 0, 1), 'Emissive'), g.scalar('EmissiveStrength', 0.0, 'Emissive'))
    g.out(em, MP.MP_EMISSIVE_COLOR)
    return g.done()


def build_tac_pillar():
    """Full-color armored fluted PBR material for destructible center AKWPillar columns (T_KW_TacPillar_{D,N,R})."""
    path = MAT + '/M_KW_TacPillar'
    # AKWPillar CDO holds a ConstructorHelpers reference to MI_KW_TacPillar -> M_KW_TacPillar, rooting its
    # expressions at startup; calling delete_all_material_expressions on rooted expressions asserts !IsRooted().
    if eal.does_asset_exist(path):
        existing = unreal.load_asset(path)
        if existing is not None and mel.get_num_material_expressions(existing) > 0:
            log('material (reused CDO-referenced)', path)
            return existing
    g = G(path)
    LIN_GRAY = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE

    tc = g.e('TextureCoordinate')
    tile_uv = g.op('AppendVector', g.scalar('TileU', 2.0, 'Tiling'), g.scalar('TileV', 1.0, 'Tiling'))
    uv = g.mul(tc, tile_uv)

    # Cylinder shaft full-color PBR maps (8 fluted ribs around circumference, aligned BandLow/BandHigh channels)
    shaft_d = g.tex('BaseColorTex', TEX + '/T_KW_TacPillar_D', uv)
    shaft_n = g.tex('NormalTex', TEX + '/T_KW_TacPillar_N', uv, normal=True)
    shaft_r = g.tex('RoughnessTex', TEX + '/T_KW_TacPillar_R', uv, sampler_type=LIN_GRAY, out='R')

    # Flat circular top/bottom cap mask (Abs(VertexNormalWS.Z) > 0.7 -> sleek bolted octagonal armored cap)
    vn = g.e('VertexNormalWS')
    up_mask = g.un('Saturate', g.mul(g.sub(g.un('Abs', g.mask(vn, 'b')), g.const(0.70)), g.const(5.0)))
    cap_det = g.tex('CapDetailTex', TEX + '/T_KW_TacFloor_D', tc)
    cap_nrm = g.tex('CapNormalTex', TEX + '/T_KW_TacFloor_N', tc, normal=True)
    cap_rgh = g.tex('CapRoughnessTex', TEX + '/T_KW_TacFloor_R', tc, sampler_type=LIN_GRAY, out='R')
    cap_col = g.mul(g.vec('CapColor', lin('#2B4264'), 'Color'), g.mul(cap_det, g.const(1.14)))

    tint = g.vec('Tint', unreal.LinearColor(1.0, 1.0, 1.0, 1.0), 'Color')
    base_col = g.mul(g.lerp(shaft_d, cap_col, up_mask), tint)
    g.out(base_col, MP.MP_BASE_COLOR)

    flat = g.const3(0.0, 0.0, 1.0)
    n_sel = g.lerp(shaft_n, cap_nrm, up_mask)
    g.out(g.lerp(flat, n_sel, g.scalar('NormalStrength', 0.95, 'Surface')), MP.MP_NORMAL)

    r_sel = g.lerp(shaft_r, cap_rgh, up_mask)
    r_scaled = g.add(g.mul(r_sel, g.scalar('RoughnessScale', 1.0, 'Surface')), g.scalar('RoughnessBias', 0.0, 'Surface'))
    rough = g.e('Clamp', min_default=0.18, max_default=0.92)
    g.c(r_scaled, rough, 'Input')
    g.out(rough, MP.MP_ROUGHNESS)

    g.out(g.scalar('Metallic', 0.38, 'Surface'), MP.MP_METALLIC)
    g.out(g.scalar('Specular', 0.48, 'Surface'), MP.MP_SPECULAR)
    return g.done()


M_TAC_FLOOR = build_tac_floor()
M_TAC_SOLID = build_tac_solid()
M_TAC_PILLAR = build_tac_pillar()
TAC_ONLY = ('tac_only' in sys.argv[1:])
if TAC_ONLY:
    M_SKY = unreal.load_asset(MAT + '/M_KW_Sky')
    M_LOGO = unreal.load_asset(MAT + '/M_KW_Logo')
else:
    M_DECK = build_deck()
    M_DECAL = build_decal()
    M_METAL = build_metal()
    M_GLOW = build_glow()
    M_HOLO = build_holo()
    M_LOGO = build_logo()
    M_SKY = build_sky()


# ---------------------------------------------------------------- instances
def mi(name, parent, scalars=None, vectors=None, textures=None):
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


if not TAC_ONLY:
    # Decks (spec §2 materials + coliseum theme colours)
    mi('MI_KW_Deck_Main', M_DECK, {'TileSize': 1000, 'Roughness': 0.42, 'Metallic': 0.35, 'NormalStrength': 0.88, 'Brightness': 1.35, 'PipGlow': 25},
       {'Tint': col('deck')})
    mi('MI_KW_Deck_Plaza', M_DECK, {'TileSize': 1200, 'Roughness': 0.34, 'Metallic': 0.48, 'NormalStrength': 0.95, 'Brightness': 1.1, 'PipGlow': 55, 'PipThreshold': 0.42, 'MacroStrength': 0.05},
       {'Tint': col('dais')}, {'BaseColorTex': TEX + '/T_KW_TechPlaza_D', 'NormalTex': TEX + '/T_KW_TechPlaza_N'})
    for team, cname in (('Red', 'red'), ('Blue', 'accentBlue')):
        mi('MI_KW_Deck_Base' + team, M_DECK, {'TileSize': 1100, 'Roughness': 0.40, 'Metallic': 0.44, 'NormalStrength': 0.85, 'Brightness': 1.45,
                                              'TeamTintAmount': 0.42, 'PipGlow': 40, 'PulseSpeed': 1.0},
           {'Tint': col('deck'), 'TeamColor': lin(COLORS[cname], mul=1.0)},
           {'BaseColorTex': TEX + '/T_KW_TechBase_D', 'NormalTex': TEX + '/T_KW_TechBase_N'})

    # Metals
    METALS = {
        'Slate': ('slate', 0.68, 0.36), 'Navy': ('navy', 0.6, 0.34), 'SteelLight': ('steelLight', 0.8, 0.26),
        'SteelTrim': ('steelTrim', 0.72, 0.30), 'Obsidian': ('obsidian', 0.48, 0.5), 'RelicTrim': ('relicTrim', 0.62, 0.32),
        'DeepNavy': ('deepNavy', 0.45, 0.6), 'SteelBlue': ('steelBlue', 0.7, 0.3),
    }
    for n, (c, m, r) in METALS.items():
        mi('MI_KW_Metal_' + n, M_METAL, {'Metallic': m, 'Roughness': r}, {'BaseColor': col(c)})
    mi('MI_KW_SideBay_Navy', M_METAL, {'Metallic': 0.35, 'Roughness': 0.42, 'EmissiveStrength': 1.35},
       {'BaseColor': col('navy'), 'EmissiveColor': lin('#0D375E')})

    # Emissive glows (intensity relative to GLOW)
    GLOWS = {
        'Red': ('red', 1.15), 'Blue': ('accentBlue', 2.0), 'Cyan': ('cyan', 1.6), 'Emerald': ('emerald', 1.6), 'Gold': ('gold', 1.6),
        'Violet': ('violet', 2.0), 'Orange': ('lavaOrange', 1.6), 'White': ('white', 2.0), 'DeepRed': ('deepRed', 1.2),
        'RedAccent': ('redAccent', 1.4),
    }
    # red/orange hue-shift toward yellow at high luminance through the filmic tonemapper -> red family is kept lower
    for n, (c, k) in GLOWS.items():
        mi('MI_KW_Glow_' + n, M_GLOW, {'Intensity': k * GLOW, 'PulseAmp': 0.2, 'PulseSpeed': 2.0}, {'Color': col(c)})
        mi('MI_KW_GlowDim_' + n, M_GLOW, {'Intensity': k * GLOW * 0.45, 'PulseAmp': 0.3, 'PulseSpeed': 0.8}, {'Color': col(c)})
        # strong "core" variant for reactor crystals / beacons
        mi('MI_KW_GlowHot_' + n, M_GLOW, {'Intensity': k * GLOW * 1.7, 'PulseAmp': 0.12, 'PulseSpeed': 1.2}, {'Color': col(c)})
    # Conduits: pulse + travelling flow (spec: emissive 1.35-2.0, amp 0.3-0.45, 1.8-2.4 Hz)
    for n, c in (('Red', 'red'), ('Blue', 'accentBlue'), ('Cyan', 'cyan')):
        mi('MI_KW_Conduit_' + n, M_GLOW, {'Intensity': (1.0 if n == 'Red' else 1.5) * GLOW, 'PulseAmp': 0.22, 'PulseSpeed': 2.2, 'FlowAmount': 0.75,
                                          'FlowSpeed': 0.55 if n != 'Blue' else -0.55, 'FlowLength': 1100}, {'Color': col(c)})

    # Holograms
    HOLOS = {'Red': 'red', 'Blue': 'accentBlue', 'Cyan': 'cyan', 'Gold': 'gold', 'Emerald': 'emerald', 'Violet': 'violet', 'Orange': 'lavaOrange', 'White': 'white'}
    for n, c in HOLOS.items():
        mi('MI_KW_Holo_' + n, M_HOLO, {'Opacity': 0.34, 'Intensity': GLOW}, {'Color': col(c)})
        mi('MI_KW_HoloFade_' + n, M_HOLO, {'Opacity': 0.05, 'Intensity': GLOW, 'VerticalFade': 1.0, 'FadeHeight': 340, 'FresnelAmount': 1.0}, {'Color': col(c)})
        mi('MI_KW_HoloFlat_' + n, M_HOLO, {'Opacity': 0.8, 'Intensity': GLOW, 'ScanAmount': 0.0, 'FresnelAmount': 0.0, 'PulseAmp': 0.25, 'PulseSpeed': 1.4},
           {'Color': col(c)})
    mi('MI_KW_HoloRange_Gold', M_HOLO, {'Opacity': 0.16, 'Intensity': GLOW, 'ScanAmount': 0.0, 'FresnelAmount': 0.0, 'PulseAmp': 0.3, 'PulseSpeed': 0.6},
       {'Color': col('gold')})
    mi('MI_KW_Holo_Spotlight', M_HOLO, {'Opacity': 0.012, 'Intensity': GLOW, 'VerticalFade': 1.0, 'FadeHeight': 820, 'FresnelAmount': 1.0, 'ScanAmount': 0.4},
       {'Color': col('cyan')})

    # Decals (painted floor markings)
    mi('MI_KW_Decal_Mark', M_DECAL, {'Opacity': 0.32, 'Roughness': 0.28, 'EmissiveStrength': 0.25}, textures={'DecalTex': TEX + '/T_KW_PCW_Mark'})
    mi('MI_KW_Decal_Logo', M_DECAL, {'Opacity': 0.30, 'Roughness': 0.28, 'EmissiveStrength': 0.25}, textures={'DecalTex': TEX + '/T_KW_PCW_Logo'})

    # Logos / medallion
    mi('MI_KW_Medallion', M_LOGO, {'EmissiveStrength': 0.35 * GLOW, 'Roughness': 0.35, 'Metallic': 0.2, 'PulseAmp': 0.05},
       textures={'LogoTex': TEX + '/T_KW_PCW_Medallion'})
    mi('MI_KW_LogoMark', M_LOGO, {'EmissiveStrength': 1.2 * GLOW, 'PulseAmp': 0.08},
       textures={'LogoTex': TEX + '/T_KW_PCW_Mark'})
    mi('MI_KW_LogoWide', M_LOGO, {'EmissiveStrength': 1.2 * GLOW, 'PulseAmp': 0.06},
       textures={'LogoTex': TEX + '/T_KW_PCW_Logo'})

# ---------------------------------------------------------------- tactical arena palette (Classic Coliseum v4 PBR)
mi('MI_KW_TacFloor_Navy', M_TAC_FLOOR,
   {'TileSize': 420.0, 'GridOffset': 0.5, 'DetailGain': 1.14, 'DetailStrength': 0.88, 'MacroAmp': 0.02,
    'NormalStrength': 0.88, 'RoughnessScale': 1.0, 'RoughnessBias': 0.03, 'Metallic': 0.08, 'Specular': 0.42},
   {'TileColor': lin('#32496A')},
   {'DetailTex': TEX + '/T_KW_TacFloor_D', 'NormalTex': TEX + '/T_KW_TacFloor_N', 'RoughnessTex': TEX + '/T_KW_TacFloor_R'})
mi('MI_KW_TacFloor_Alcove', M_TAC_FLOOR,
   {'TileSize': 420.0, 'GridOffset': 0.5, 'DetailGain': 1.14, 'DetailStrength': 0.88, 'MacroAmp': 0.015,
    'NormalStrength': 0.88, 'RoughnessScale': 1.0, 'RoughnessBias': 0.05, 'Metallic': 0.07, 'Specular': 0.36},
   {'TileColor': lin('#263B57')},
   {'DetailTex': TEX + '/T_KW_TacFloor_D', 'NormalTex': TEX + '/T_KW_TacFloor_N', 'RoughnessTex': TEX + '/T_KW_TacFloor_R'})

WALL_TEX = {'DetailTex': TEX + '/T_KW_TacWall_D', 'NormalTex': TEX + '/T_KW_TacWall_N', 'RoughnessTex': TEX + '/T_KW_TacWall_R'}
# WallTileSize=420 cm (2x2 grid -> 210 cm panels) locks wall vertical seams mathematically onto every 420 cm floor grid line!
mi('MI_KW_TacWall_Red', M_TAC_SOLID,
   {'Roughness': 0.46, 'Metallic': 0.05, 'Specular': 0.38, 'WallTileSize': 420.0, 'TexStrength': 0.74,
    'DetailGain': 1.13, 'NormalStrength': 0.74, 'RoughnessDetail': 0.90},
   {'BaseColor': lin('#C83B3D')}, WALL_TEX)
mi('MI_KW_TacWall_RedBright', M_TAC_SOLID,
   {'Roughness': 0.42, 'Metallic': 0.05, 'Specular': 0.40, 'WallTileSize': 420.0, 'TexStrength': 0.30,
    'DetailGain': 1.12, 'NormalStrength': 0.30, 'RoughnessDetail': 0.50},
   {'BaseColor': lin('#D34446')}, WALL_TEX)
mi('MI_KW_TacWall_RedDark', M_TAC_SOLID,
   {'Roughness': 0.62, 'Metallic': 0.04, 'Specular': 0.24, 'WallTileSize': 420.0, 'TexStrength': 0.45,
    'DetailGain': 1.12, 'NormalStrength': 0.40, 'RoughnessDetail': 0.60},
   {'BaseColor': lin('#68141A')}, WALL_TEX)
mi('MI_KW_TacPlinth_Navy', M_TAC_SOLID,
   {'Roughness': 0.48, 'Metallic': 0.12, 'Specular': 0.38, 'WallTileSize': 420.0, 'TexStrength': 0.85,
    'DetailGain': 1.16, 'NormalStrength': 0.80, 'RoughnessDetail': 0.90},
   {'BaseColor': lin('#1A2B45')}, WALL_TEX)
mi('MI_KW_TacPlinth_Dark', M_TAC_SOLID,
   {'Roughness': 0.54, 'Metallic': 0.10, 'Specular': 0.32, 'WallTileSize': 420.0, 'TexStrength': 0.78,
    'DetailGain': 1.15, 'NormalStrength': 0.72, 'RoughnessDetail': 0.82},
   {'BaseColor': lin('#111E33')}, WALL_TEX)
mi('MI_KW_TacSpawnInner', M_TAC_SOLID,
   {'Roughness': 0.50, 'Metallic': 0.08, 'Specular': 0.36, 'WallTileSize': 420.0, 'TexStrength': 0.36,
    'DetailGain': 1.12, 'NormalStrength': 0.38, 'RoughnessDetail': 0.65},
   {'BaseColor': lin('#263B58')}, WALL_TEX)
mi('MI_KW_TacSeam_Navy', M_TAC_SOLID,
   {'Roughness': 0.65, 'Metallic': 0.05, 'Specular': 0.25, 'TexStrength': 0.0, 'NormalStrength': 0.0},
   {'BaseColor': lin('#16263E')})
mi('MI_KW_TacEmblem_White', M_TAC_SOLID,
   {'Roughness': 0.36, 'Metallic': 0.0, 'Specular': 0.30, 'EmissiveStrength': 0.25, 'TexStrength': 0.0, 'NormalStrength': 0.0},
   {'BaseColor': lin('#F4F7FB'), 'EmissiveColor': lin('#FFFFFF')})
mi('MI_KW_TacBackdrop', M_TAC_SOLID,
   {'Roughness': 0.90, 'Metallic': 0.0, 'Specular': 0.12, 'TexStrength': 0.0, 'NormalStrength': 0.0},
   {'BaseColor': lin('#8A94A3')})
mi('MI_KW_TacSky', M_SKY, {'SkyIntensity': 1.0},
   {'HorizonColor': lin('#8E98A6'), 'ZenithColor': lin('#97A1AF'), 'GroundColor': lin('#848E9D')})

# Destructible center AKWPillar armored fluted PBR instance
mi('MI_KW_TacPillar', M_TAC_PILLAR,
   {'TileU': 2.0, 'TileV': 1.0, 'Metallic': 0.40, 'NormalStrength': 0.95, 'RoughnessScale': 0.96, 'RoughnessBias': 0.0, 'Specular': 0.50},
   {'Tint': unreal.LinearColor(1.0, 1.0, 1.0, 1.0), 'CapColor': lin('#2B4264')},
   {'BaseColorTex': TEX + '/T_KW_TacPillar_D', 'NormalTex': TEX + '/T_KW_TacPillar_N', 'RoughnessTex': TEX + '/T_KW_TacPillar_R',
    'CapDetailTex': TEX + '/T_KW_TacFloor_D', 'CapNormalTex': TEX + '/T_KW_TacFloor_N', 'CapRoughnessTex': TEX + '/T_KW_TacFloor_R'})

# Whisper-subtle architectural tactical floor inlays (clean up-close readability, zero neon glare from orbit)
for rname, bhex, ehex, estr in (
    ('Emerald', '#264A52', '#2DA884', 0.10),
    ('Cyan',    '#24435E', '#3A8FB8', 0.10),
    ('Gold',    '#4D473B', '#A68A45', 0.10),
    ('Orange',  '#543B3A', '#B55A38', 0.10),
    ('Violet',  '#3B3457', '#7A55B8', 0.10),
    ('Red',     '#572A35', '#B83B42', 0.12),
    ('Blue',    '#243E5C', '#3A78B8', 0.12),
):
    mi('MI_KW_TacRing_' + rname, M_TAC_SOLID,
       {'Roughness': 0.52, 'Metallic': 0.06, 'Specular': 0.32, 'EmissiveStrength': estr, 'TexStrength': 0.0, 'NormalStrength': 0.0},
       {'BaseColor': lin(bhex), 'EmissiveColor': lin(ehex)})

# Refined tactical core accents (harmonized with matte architectural red/navy palette)
mi('MI_KW_TacCore_Red', M_TAC_SOLID,
   {'Roughness': 0.36, 'Metallic': 0.10, 'Specular': 0.40, 'EmissiveStrength': 0.85, 'TexStrength': 0.25, 'NormalStrength': 0.25},
   {'BaseColor': lin('#D63A3E'), 'EmissiveColor': lin('#E83C40')}, WALL_TEX)
mi('MI_KW_TacCore_Blue', M_TAC_SOLID,
   {'Roughness': 0.36, 'Metallic': 0.10, 'Specular': 0.40, 'EmissiveStrength': 0.85, 'TexStrength': 0.25, 'NormalStrength': 0.25},
   {'BaseColor': lin('#2A82D4'), 'EmissiveColor': lin('#3898F0')}, WALL_TEX)

# Official PC Worth center arena logo (clean matte-crisp inlay, zero pulse/neon bloom)
mi('MI_KW_TacPCWLogo', M_LOGO,
   {'EmissiveStrength': 0.25, 'PulseAmp': 0.0, 'Roughness': 0.36, 'Metallic': 0.05},
   textures={'LogoTex': TEX + '/T_KW_PCW_Medallion'})

log('DONE a02_materials')
