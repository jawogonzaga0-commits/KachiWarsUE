"""3-Lane Arena Step 1: Author WebGPU-optimized Dota 2-style Pure Nature terrain, clear shallow
river water, 1-sampler tree bark/leaves, 0-texture water interaction VFX materials, minimalist
obsidian bases, and FogOfWar decal under /Game/KachiWars/Arena3Lane/Materials/.

WebGPU Optimizations:
  - M_KW3L_NaturalGround : 3 texture samplers max (shared normal map; Radiant vs Dire biome instances)
  - M_KW3L_MinimalRiver  : 100% BLEND_OPAQUE shallow clear riverbed-through-water look + dual ripples + edge foam
  - M_KW3L_TreeTrunk     : 1 texture sampler (no distant bark normal map)
  - M_KW3L_TreeLeaves    : 1 texture sampler BLEND_MASKED TwoSided (no distant leaf normal map)
  - M_KW3L_WaterRipple   : 0-texture BLEND_ADDITIVE Unlit concentric ripple rings (PerInstanceCustomData alpha)
  - M_KW3L_WaterSplash   : 0-texture BLEND_OPAQUE Unlit splash droplets

Run: .\\Tools\\kw_run.ps1 py "C:/Users/My PC/Documents/Unreal Projects/KachiWarsUE/Tools/Scripts/arena3lane/m01_materials.py" -AllowRender
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else
                r'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\arena3lane')
import unreal
from kw3l_common import *

mel = unreal.MaterialEditingLibrary
MP = unreal.MaterialProperty
MST = unreal.MaterialSamplerType

ensure_dir(A3L)
ensure_dir(MAT3L)


def load_tex(name):
    p = name if name.startswith('/') else (TEX3L + '/' + name)
    obj = unreal.load_asset(p)
    if obj is None:
        raise RuntimeError(f'Missing Pure Nature texture asset: {p} (run m00_import_pure_nature.py first)')
    return obj


class G:
    """Material-graph builder (proven UE 5.9 API, 100% WebGPU-safe expressions)."""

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

    def tex2d(self, name, default_tex_name, sampler_type=MST.SAMPLERTYPE_COLOR, uvs=None, group='Textures'):
        ex = self.e('TextureSampleParameter2D', parameter_name=name, group=group)
        ex.set_editor_property('texture', load_tex(default_tex_name))
        ex.set_editor_property('sampler_type', sampler_type)
        if uvs is not None:
            self.c(uvs, ex, 'UVs')
        return ex

    def mask(self, src, chans):
        m = self.e('ComponentMask', r='r' in chans, g='g' in chans, b='b' in chans, a='a' in chans)
        self.c(src, m, 'Input')
        return m

    def const(self, v):
        return self.e('Constant', r=float(v))

    def const3(self, r, g, b):
        return self.e('Constant3Vector', constant=unreal.LinearColor(float(r), float(g), float(b), 1.0))

    def c(self, src, dst, inp):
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

    def append(self, a, b):
        return self.op('AppendVector', a, b)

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

    def sine(self, src, period=1.0):
        ex = self.e('Sine', period=float(period))
        self.c(src, ex, 'Input')
        return ex

    def norm_strength(self, normal_rgb, strength_node):
        flat = self.const3(0.0, 0.0, 1.0)
        blended = self.lerp(flat, normal_rgb, strength_node)
        return self.un('Normalize', blended)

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
                except Exception:
                    pass
        mel.layout_material_expressions(self.m)
        mel.recompile_material(self.m)
        eal.save_asset(self.path)
        log('material', self.path)
        return self.m


# ==============================================================================
# 1. M_KW3L_NaturalGround — WebGPU-Lean 3-Sampler World-Aligned Pure Nature Soil/Moss/Rock
# ==============================================================================
def build_natural_ground():
    """WebGPU-optimized Opaque DefaultLit terrain shader (only 3 texture samplers!).
    Blends PrimaryAlbedo (soil/earth/stone) + SecondaryAlbedo (moss/grass/dirt) via macro
    organic world-XY waves + upward-normal moss deposition, with ONE shared GroundNormal.
    """
    g = G(MAT3L + '/M_KW3L_NaturalGround',
          blend_mode=unreal.BlendMode.BLEND_OPAQUE,
          shading_model=unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

    wp = g.e('WorldPosition')
    wx = g.mask(wp, 'r')
    wy = g.mask(wp, 'g')
    wz = g.mask(wp, 'b')

    tile_sz = g.scalar('TileSize', 460.0, 'Mapping')
    sec_tile_sz = g.scalar('SecondaryTileSize', 560.0, 'Mapping')
    uv_cliff_shift = g.mul(wz, g.scalar('CliffZUVScale', 0.35, 'Mapping'))
    uv1 = g.div(g.append(g.add(wx, uv_cliff_shift), g.add(wy, uv_cliff_shift)), tile_sz)
    uv2 = g.div(g.append(g.add(wx, uv_cliff_shift), g.sub(wy, uv_cliff_shift)), sec_tile_sz)

    # Only 3 samplers total for fast WebGPU fragment performance across 80% of screen area!
    tex1_d = g.tex2d('PrimaryAlbedo', 'T_KW3L_Soil_D', MST.SAMPLERTYPE_COLOR, uv1)
    tex2_d = g.tex2d('SecondaryAlbedo', 'T_KW3L_Moss_D', MST.SAMPLERTYPE_COLOR, uv2)
    tex_n = g.tex2d('GroundNormal', 'T_KW3L_Soil_N', MST.SAMPLERTYPE_NORMAL, uv1)

    col1 = g.mul((tex1_d, 'RGB'), g.vec('PrimaryTint', col('jungleFloor'), 'Color'))
    col2 = g.mul((tex2_d, 'RGB'), g.vec('SecondaryTint', col('jungleMoss'), 'Color'))

    # Large-scale organic biome drift (breaks up tiling cleanly across 152m)
    m1 = g.mul(
        g.sine(g.div(g.add(wx, g.mul(wy, g.const(0.67))), g.const(1750.0))),
        g.sine(g.div(g.sub(wy, g.mul(wx, g.const(0.53))), g.const(1480.0))),
    )
    m2 = g.mul(
        g.sine(g.div(g.add(wx, g.mul(wy, g.const(-0.82))), g.const(680.0))),
        g.sine(g.div(g.add(wy, g.mul(wx, g.const(0.41))), g.const(590.0))),
    )
    macro_n = g.un('Saturate', g.add(g.mul(g.add(g.mul(m1, g.const(0.68)), g.mul(m2, g.const(0.32))), g.const(0.5)), g.const(0.5)))

    blend_amt = g.scalar('BlendAmount', 0.56, 'Blend')
    blend_bias = g.un('Saturate', g.add(g.mul(g.sub(macro_n, g.const(0.5)), g.scalar('BlendContrast', 1.65, 'Blend')), blend_amt))

    vn = g.e('VertexNormalWS')
    up = g.un('Saturate', g.mask(vn, 'b'))
    slope_moss = g.mul(
        g.un('Saturate', g.div(g.sub(up, g.const(0.58)), g.const(0.30))),
        g.scalar('UpSlopeSecondary', 0.0, 'Blend'),
    )
    final_blend = g.un('Saturate', g.op('Max', blend_bias, slope_moss))

    albedo_drift = g.add(g.const(1.0), g.mul(g.sub(macro_n, g.const(0.5)), g.scalar('MacroVariation', 0.16, 'Surface')))
    slope_lift = g.add(g.const(1.0), g.mul(g.sub(up, g.const(0.5)), g.scalar('SlopeContrast', 0.16, 'Surface')))

    g.out(g.mul(g.lerp(col1, col2, final_blend), g.mul(albedo_drift, slope_lift)), MP.MP_BASE_COLOR)
    g.out(g.norm_strength((tex_n, 'RGB'), g.scalar('NormalStrength', 0.68, 'Surface')), MP.MP_NORMAL)

    r_base = g.lerp(g.scalar('PrimaryRoughness', 0.86, 'Surface'),
                    g.scalar('SecondaryRoughness', 0.84, 'Surface'), final_blend)
    r_var = g.mul(g.sub(macro_n, g.const(0.5)), g.scalar('RoughnessVariation', 0.08, 'Surface'))
    g.out(g.clamp(g.add(r_base, r_var), 0.34, 0.96), MP.MP_ROUGHNESS)
    g.out(g.scalar('Metallic', 0.02, 'Surface'), MP.MP_METALLIC)
    g.out(g.scalar('Specular', 0.28, 'Surface'), MP.MP_SPECULAR)
    g.out(g.const3(0.0, 0.0, 0.0), MP.MP_EMISSIVE_COLOR)
    return g.done()


# ==============================================================================
# 2. M_KW3L_ObsidianStone — 0-texture matte dark-obsidian for Bases, Towers & Perimeter
# ==============================================================================
def build_obsidian_stone():
    g = G(MAT3L + '/M_KW3L_ObsidianStone',
          blend_mode=unreal.BlendMode.BLEND_OPAQUE,
          shading_model=unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

    wp = g.e('WorldPosition')
    wx = g.mask(wp, 'r')
    wy = g.mask(wp, 'g')
    wz = g.mask(wp, 'b')

    s1a = g.sine(g.div(g.add(wx, g.mul(wy, g.const(0.73))), g.const(1400.0)))
    s1b = g.sine(g.div(g.sub(wy, g.mul(wx, g.const(0.61))), g.const(1180.0)))
    oct1 = g.mul(s1a, s1b)

    s2a = g.sine(g.div(g.add(wx, g.mul(wz, g.const(1.35))), g.const(310.0)))
    s2b = g.sine(g.div(g.sub(wy, g.mul(wz, g.const(1.15))), g.const(260.0)))
    oct2 = g.mul(s2a, s2b)

    stone_var = g.add(g.mul(oct1, g.const(0.65)), g.mul(oct2, g.const(0.35)))

    vn = g.e('VertexNormalWS')
    up = g.un('Saturate', g.mask(vn, 'b'))
    slope_mul = g.add(g.const(1.0), g.mul(g.sub(up, g.const(0.5)), g.scalar('SlopeContrast', 0.24, 'Surface')))

    albedo_var = g.add(g.const(1.0), g.mul(stone_var, g.scalar('AlbedoVariation', 0.055, 'Surface')))
    base_col = g.vec('BaseColor', col('darkAlloy'), 'Color')
    g.out(g.mul(base_col, g.mul(albedo_var, slope_mul)), MP.MP_BASE_COLOR)

    rough_raw = g.add(g.scalar('Roughness', 0.62, 'Surface'),
                      g.mul(stone_var, g.scalar('RoughnessVariation', 0.06, 'Surface')))
    g.out(g.clamp(rough_raw, 0.35, 0.95), MP.MP_ROUGHNESS)
    g.out(g.scalar('Metallic', 0.16, 'Surface'), MP.MP_METALLIC)
    g.out(g.scalar('Specular', 0.42, 'Surface'), MP.MP_SPECULAR)

    em = g.mul(g.vec('EmissiveColor', unreal.LinearColor(0.0, 0.0, 0.0, 1.0), 'Emissive'),
               g.scalar('EmissiveStrength', 0.0, 'Emissive'))
    g.out(em, MP.MP_EMISSIVE_COLOR)
    return g.done()


# ==============================================================================
# 3. M_KW3L_BlueprintVoid — 0-texture deep charcoal diorama table + subtle grid
# ==============================================================================
def build_blueprint_void():
    g = G(MAT3L + '/M_KW3L_BlueprintVoid',
          blend_mode=unreal.BlendMode.BLEND_OPAQUE,
          shading_model=unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

    wp = g.e('WorldPosition')
    xy = g.mask(wp, 'rg')
    wx = g.mask(wp, 'r')
    wy = g.mask(wp, 'g')

    grid_uv = g.div(xy, g.scalar('GridSize', 900.0, 'Grid'))
    f = g.un('Frac', grid_uv)
    fx = g.mask(f, 'r')
    fy = g.mask(f, 'g')

    cx = g.un('Abs', g.sub(fx, g.const(0.5)))
    cy = g.un('Abs', g.sub(fy, g.const(0.5)))
    d_line = g.sub(g.const(0.5), g.op('Max', cx, cy))

    line_w = g.scalar('LineWidth', 0.012, 'Grid')
    line_soft = g.scalar('LineSoftness', 0.016, 'Grid')
    line_mask = g.un('OneMinus', g.un('Saturate', g.div(g.sub(d_line, line_w), line_soft)))

    bg_col = g.vec('BgColor', col('voidBg'), 'Color')
    grid_col = g.vec('GridColor', col('voidGrid'), 'Color')
    table_col = g.lerp(bg_col, grid_col, line_mask)

    vig_r = g.scalar('VignetteRadius', 15000.0, 'Grid')
    nx = g.div(wx, vig_r)
    ny = g.div(wy, vig_r)
    r2 = g.un('Saturate', g.add(g.mul(nx, nx), g.mul(ny, ny)))
    vig_str = g.scalar('VignetteStrength', 0.32, 'Grid')
    vig_mul = g.lerp(g.const(1.0), g.sub(g.const(1.0), vig_str), r2)
    final_col = g.mul(table_col, vig_mul)

    g.out(final_col, MP.MP_BASE_COLOR)
    g.out(g.scalar('Roughness', 0.94, 'Surface'), MP.MP_ROUGHNESS)
    g.out(g.const(0.0), MP.MP_METALLIC)
    g.out(g.scalar('Specular', 0.04, 'Surface'), MP.MP_SPECULAR)
    g.out(g.mul(final_col, g.scalar('EmissiveLift', 0.82, 'Grid')), MP.MP_EMISSIVE_COLOR)
    return g.done()


# ==============================================================================
# 4. M_KW3L_MinimalRiver — Dota 2 Shallow Clear Riverbed-Through-Water (100% Opaque WebGPU!)
# ==============================================================================
def build_minimal_river():
    """Opaque DefaultLit Dota 2-style shallow clear river water (ZERO translucent overdraw on WebGPU!).
    - Shows warm pebbly/muddy riverbed softly through the shallow slate-teal water (stronger near banks/stairs!)
    - Dual-layer downstream-panning Pure Nature ripple normals (T_KW3L_Water_N) catching sunlit glints
    - Crisp subtle shoreline foam hugging bank edges & gentle open-channel sunlit caustics (T_KW3L_Water_Foam).
    """
    g = G(MAT3L + '/M_KW3L_MinimalRiver',
          blend_mode=unreal.BlendMode.BLEND_OPAQUE,
          shading_model=unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

    wp = g.e('WorldPosition')
    wx = g.mask(wp, 'r')
    wy = g.mask(wp, 'g')
    t = g.e('Time')

    inv_s2 = g.const(0.70710678)
    u = g.mul(g.add(wx, wy), inv_s2)
    v = g.mul(g.sub(wy, wx), inv_s2)

    # Dual panning Pure Nature water ripple normals flowing downstream NW -> SE
    flow_spd = g.scalar('FlowSpeed', 0.055, 'River')
    uv1_scale = g.scalar('RippleScaleA', 580.0, 'River')
    uv2_scale = g.scalar('RippleScaleB', 340.0, 'River')

    uv_n1 = g.append(
        g.sub(g.div(u, uv1_scale), g.mul(t, flow_spd)),
        g.add(g.div(v, uv1_scale), g.mul(t, g.mul(flow_spd, g.const(0.22)))),
    )
    uv_n2 = g.append(
        g.sub(g.div(u, uv2_scale), g.mul(t, g.mul(flow_spd, g.const(0.68)))),
        g.sub(g.div(v, uv2_scale), g.mul(t, g.mul(flow_spd, g.const(0.35)))),
    )

    n1 = g.tex2d('WaterNormalA', 'T_KW3L_Water_N', MST.SAMPLERTYPE_NORMAL, uv_n1)
    n2 = g.tex2d('WaterNormalB', 'T_KW3L_Water_N', MST.SAMPLERTYPE_NORMAL, uv_n2)
    n_mix = g.un('Normalize', g.add((n1, 'RGB'), (n2, 'RGB')))
    g.out(g.norm_strength(n_mix, g.scalar('NormalStrength', 0.64, 'River')), MP.MP_NORMAL)

    # Submerged riverbed soil/pebbles gently refracted by ripple normal XY (authentic shallow Dota 2 clarity!)
    bed_tile = g.scalar('BedTileSize', 520.0, 'River')
    refract = g.mul(g.mask(n_mix, 'rg'), g.const(0.035))
    uv_bed = g.add(g.div(g.append(wx, wy), bed_tile), refract)
    bed_tex = g.tex2d('RiverBedAlbedo', 'T_KW3L_Soil_D', MST.SAMPLERTYPE_COLOR, uv_bed)
    bed_col = g.mul((bed_tex, 'RGB'), g.vec('BedColor', col('riverBed'), 'Color'))

    # Shoreline foam & subtle open-water sunlit caustics
    foam_scale = g.scalar('FoamScale', 500.0, 'River')
    uv_foam = g.append(
        g.sub(g.div(u, foam_scale), g.mul(t, g.mul(flow_spd, g.const(0.42)))),
        g.add(g.div(v, foam_scale), g.mul(g.sine(g.div(u, g.const(850.0))), g.const(0.10))),
    )
    foam_tex = g.tex2d('WaterFoam', 'T_KW3L_Water_Foam', MST.SAMPLERTYPE_LINEAR_GRAYSCALE, uv_foam)
    foam_val = (foam_tex, 'R')

    # Shallow depth profile: near banks/Mid-stairs (|v| >= 440) riverbed peeks clearly through; center is serene teal
    abs_v = g.un('Abs', v)
    bank_t = g.un('Saturate', g.div(abs_v, g.scalar('BankWidth', 760.0, 'River')))
    center = g.un('OneMinus', bank_t)

    # Delicate shoreline foam strictly hugging the water-edge bank rim (not a wide painted band!)
    edge_band = g.un('Saturate', g.div(g.sub(abs_v, g.scalar('FoamStart', 470.0, 'River')),
                                       g.scalar('FoamBand', 320.0, 'River')))
    bank_foam = g.un('Saturate', g.mul(g.mul(foam_val, edge_band), g.scalar('FoamStrength', 0.48, 'River')))
    caustics = g.un('Saturate', g.mul(g.mul(foam_val, center), g.scalar('CausticStrength', 0.22, 'River')))

    fres = g.e('Fresnel')
    g.c(g.const(3.4), fres, 'ExponentIn')

    deep_col = g.vec('DeepColor', col('riverDeep'), 'Color')
    mid_col = g.vec('MidColor', col('riverMid'), 'Color')
    glow_col = g.vec('GlowColor', col('riverGlow'), 'Color')
    bright_col = g.vec('BrightColor', col('riverBright'), 'Color')
    foam_col = g.vec('FoamColor', col('riverFoam'), 'Color')

    # Water body tint blended with visible submerged riverbed (Dota 2 shallow-stream look!)
    water_tint = g.lerp(deep_col, glow_col, g.un('Saturate', g.add(g.mul(caustics, g.const(0.65)), g.mul(fres, g.const(0.28)))))
    bed_vis = g.lerp(g.scalar('BedVisCenter', 0.26, 'River'),
                     g.scalar('BedVisBank', 0.56, 'River'), bank_t)
    shallow_col = g.lerp(water_tint, bed_col, bed_vis)
    water_final = g.lerp(shallow_col, foam_col, bank_foam)
    g.out(water_final, MP.MP_BASE_COLOR)

    # Glossy clear water specular (rougher only on aerated edge foam)
    r_water = g.lerp(g.scalar('Roughness', 0.11, 'Surface'), g.const(0.55), bank_foam)
    g.out(g.clamp(r_water, 0.08, 0.72), MP.MP_ROUGHNESS)
    g.out(g.scalar('Metallic', 0.04, 'Surface'), MP.MP_METALLIC)
    g.out(g.lerp(g.scalar('Specular', 0.78, 'Surface'), g.const(0.32), bank_foam), MP.MP_SPECULAR)

    # Gentle natural underwater clarity luminance (readable under Fog-of-War twilight too)
    em_t = g.un('Saturate', g.add(g.mul(caustics, g.const(0.70)), g.mul(bank_foam, g.const(0.55))))
    em_col = g.lerp(mid_col, bright_col, em_t)
    em_amt = g.lerp(g.scalar('EmissiveMin', 0.10, 'River'),
                    g.scalar('EmissiveMax', 0.24, 'River'), em_t)
    g.out(g.mul(g.mul(em_col, em_amt), g.scalar('EmissiveScale', 1.0, 'River')), MP.MP_EMISSIVE_COLOR)
    return g.done()


# ==============================================================================
# 5. M_KW3L_MinimalGlow — 0-texture Opaque Unlit crisp lane/base circuit traces
# ==============================================================================
def build_minimal_glow():
    g = G(MAT3L + '/M_KW3L_MinimalGlow',
          blend_mode=unreal.BlendMode.BLEND_OPAQUE,
          shading_model=unreal.MaterialShadingModel.MSM_UNLIT)

    c = g.vec('Color', col('iceCyan'), 'Glow')
    inten = g.scalar('Intensity', 2.8, 'Glow')

    t = g.e('Time')
    s = g.sine(g.mul(t, g.scalar('PulseSpeed', 0.75, 'Pulse')))
    pulse = g.add(g.const(1.0), g.mul(s, g.scalar('PulseAmp', 0.04, 'Pulse')))

    wp = g.e('WorldPosition')
    diag = g.add(g.mask(wp, 'r'), g.mask(wp, 'g'))
    fr = g.un('Frac', g.sub(
        g.div(diag, g.scalar('FlowLength', 1400.0, 'Flow')),
        g.mul(t, g.scalar('FlowSpeed', 0.35, 'Flow')),
    ))
    head = g.power(fr, g.const(4.0))
    flow = g.lerp(g.const(1.0), g.add(g.const(0.74), g.mul(head, g.const(0.85))),
                  g.scalar('FlowAmount', 0.0, 'Flow'))

    g.out(g.mul(g.mul(g.mul(c, inten), pulse), flow), MP.MP_EMISSIVE_COLOR)
    return g.done()


# ==============================================================================
# 6. M_KW3L_MinimalBrush — 0-texture Opaque forest emerald Stealth Grass
# ==============================================================================
def build_minimal_brush():
    g = G(MAT3L + '/M_KW3L_MinimalBrush',
          blend_mode=unreal.BlendMode.BLEND_OPAQUE,
          shading_model=unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

    base_c = g.vec('BaseColor', col('brushDark'), 'Brush')
    rim_c = g.vec('RimColor', col('brushRim'), 'Brush')

    fres = g.e('Fresnel')
    g.c(g.scalar('FresnelExp', 2.4, 'Brush'), fres, 'ExponentIn')

    vn = g.e('VertexNormalWS')
    up = g.un('Saturate', g.mask(vn, 'b'))

    fade = g.scalar('Fade', 1.0, 'Brush')
    fade_lift = g.mul(g.un('OneMinus', g.un('Saturate', fade)), g.const(0.35))

    rim_mask = g.un('Saturate', g.add(
        g.add(g.mul(fres, g.scalar('RimStrength', 0.42, 'Brush')), g.mul(up, g.const(0.32))),
        fade_lift,
    ))
    g.out(g.lerp(base_c, rim_c, rim_mask), MP.MP_BASE_COLOR)
    g.out(g.scalar('Roughness', 0.78, 'Surface'), MP.MP_ROUGHNESS)
    g.out(g.scalar('Metallic', 0.0, 'Surface'), MP.MP_METALLIC)
    g.out(g.scalar('Specular', 0.24, 'Surface'), MP.MP_SPECULAR)
    g.out(g.mul(rim_c, g.mul(rim_mask, g.scalar('RimEmissive', 0.06, 'Brush'))), MP.MP_EMISSIVE_COLOR)
    return g.done()


# ==============================================================================
# 7. M_KW3L_TreeTrunk — WebGPU 1-Sampler Opaque Pure Nature Bark
# ==============================================================================
def build_tree_trunk():
    g = G(MAT3L + '/M_KW3L_TreeTrunk',
          blend_mode=unreal.BlendMode.BLEND_OPAQUE,
          shading_model=unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

    tc = g.e('TextureCoordinate')
    tex_d = g.tex2d('TrunkAlbedo', 'T_KW3L_PineTrunk_D', MST.SAMPLERTYPE_COLOR, tc)
    g.out(g.mul((tex_d, 'RGB'), g.vec('BarkTint', lin('#C8BEB2'), 'Color')), MP.MP_BASE_COLOR)
    g.out(g.scalar('Roughness', 0.88, 'Surface'), MP.MP_ROUGHNESS)
    g.out(g.const(0.0), MP.MP_METALLIC)
    g.out(g.scalar('Specular', 0.20, 'Surface'), MP.MP_SPECULAR)
    g.out(g.const3(0.0, 0.0, 0.0), MP.MP_EMISSIVE_COLOR)
    return g.done()


# ==============================================================================
# 8. M_KW3L_TreeLeaves — WebGPU 1-Sampler Masked Two-Sided Pure Nature Canopy
# ==============================================================================
def build_tree_leaves():
    g = G(MAT3L + '/M_KW3L_TreeLeaves',
          blend_mode=unreal.BlendMode.BLEND_MASKED,
          shading_model=unreal.MaterialShadingModel.MSM_DEFAULT_LIT,
          two_sided=True,
          opacity_mask_clip_value=0.38)

    tc = g.e('TextureCoordinate')
    tex_d = g.tex2d('LeafAlbedo', 'T_KW3L_PineLeaves_D', MST.SAMPLERTYPE_COLOR, tc)

    vn = g.e('VertexNormalWS')
    up = g.un('Saturate', g.add(g.mul(g.mask(vn, 'b'), g.const(0.5)), g.const(0.5)))

    wp = g.e('WorldPosition')
    inst_var = g.mul(g.sine(g.div(g.mask(wp, 'r'), g.const(1150.0))),
                     g.sine(g.div(g.mask(wp, 'g'), g.const(1150.0))))
    var_mul = g.add(g.const(1.0), g.mul(inst_var, g.scalar('WorldHueVar', 0.10, 'Color')))

    grad_tint = g.lerp(g.vec('ShadowTint', lin('#8EBC9A'), 'Color'),
                       g.vec('SunTint', lin('#ECFCDA'), 'Color'), up)
    albedo = g.mul(g.mul((tex_d, 'RGB'), grad_tint), var_mul)

    g.out(albedo, MP.MP_BASE_COLOR)
    g.out((tex_d, 'A'), MP.MP_OPACITY_MASK)
    g.out(g.scalar('Roughness', 0.68, 'Surface'), MP.MP_ROUGHNESS)
    g.out(g.const(0.0), MP.MP_METALLIC)
    g.out(g.scalar('Specular', 0.18, 'Surface'), MP.MP_SPECULAR)
    g.out(g.mul(albedo, g.mul(up, g.scalar('SubsurfaceLift', 0.12, 'Color'))), MP.MP_EMISSIVE_COLOR)
    return g.done()


# ==============================================================================
# 9. M_KW3L_WaterRipple & M_KW3L_WaterSplash — 0-Texture WebGPU River Interaction VFX
# ==============================================================================
def build_water_ripple():
    """0-texture Additive Unlit organic Dota 2 water ripple ring (PerInstanceCustomData[0] = fade)."""
    g = G(MAT3L + '/M_KW3L_WaterRipple',
          blend_mode=unreal.BlendMode.BLEND_ADDITIVE,
          shading_model=unreal.MaterialShadingModel.MSM_UNLIT,
          two_sided=True)

    tc = g.e('TextureCoordinate')
    u_c = g.sub(g.mask(tc, 'r'), g.const(0.5))
    v_c = g.sub(g.mask(tc, 'g'), g.const(0.5))
    r2 = g.add(g.mul(u_c, u_c), g.mul(v_c, v_c))
    # Radius r in [0..1] from center to edge of quad
    r = g.mul(g.un('SquareRoot', g.op('Max', r2, g.const(1e-5))), g.const(2.0))

    # Organic world-space wave wobble so ripples feel like real disturbed water (not geometric neon rings)
    wp = g.e('WorldPosition')
    wx = g.mul(g.mask(wp, 'r'), g.const(0.032))
    wy = g.mul(g.mask(wp, 'g'), g.const(0.037))
    wob = g.add(g.const(0.76), g.mul(g.sine(g.add(wx, wy)), g.const(0.24)))
    wob2 = g.add(g.const(0.80), g.mul(g.sine(g.sub(wx, wy)), g.const(0.20)))
    breakup = g.mul(wob, wob2)

    # Soft primary wave crest at r=0.78 + subtle trailing wake crest at r=0.48
    d1 = g.un('Abs', g.sub(r, g.const(0.78)))
    ring1 = g.power(g.un('OneMinus', g.un('Saturate', g.div(d1, g.const(0.21)))), g.const(2.3))

    d2 = g.un('Abs', g.sub(r, g.const(0.48)))
    ring2 = g.mul(g.power(g.un('OneMinus', g.un('Saturate', g.div(d2, g.const(0.20)))), g.const(2.5)), g.const(0.42))

    # Smooth circle edge mask (0 outside r=0.98 so corners never clip square)
    edge_clip = g.un('OneMinus', g.un('Saturate', g.div(g.sub(r, g.const(0.86)), g.const(0.12))))
    ring_alpha = g.mul(g.mul(g.un('Saturate', g.add(ring1, ring2)), edge_clip), breakup)

    # Per-instance fade via PerInstanceCustomData[0] (default 1.0)
    fade_node = g.const(1.0)
    if hasattr(unreal, 'MaterialExpressionPerInstanceCustomData'):
        try:
            fade_node = g.e('PerInstanceCustomData', data_index=0, default_value=1.0)
        except Exception:
            fade_node = g.const(1.0)

    # Natural sunlit seafoam white-aqua strictly below bloom threshold (no neon glare!)
    ripple_col = g.vec('RippleColor', lin('#B8E6E4'), 'Ripple')
    strength = g.scalar('RippleIntensity', 0.44, 'Ripple')
    g.out(g.mul(g.mul(ripple_col, strength), g.mul(ring_alpha, fade_node)), MP.MP_EMISSIVE_COLOR)
    return g.done()


def build_water_splash():
    """0-texture Opaque Unlit sunlit water spray droplet for AKWRiverSplashManager SplashISM."""
    g = G(MAT3L + '/M_KW3L_WaterSplash',
          blend_mode=unreal.BlendMode.BLEND_OPAQUE,
          shading_model=unreal.MaterialShadingModel.MSM_UNLIT)
    splash_col = g.vec('SplashColor', lin('#CCE8EC'), 'Splash')
    g.out(g.mul(splash_col, g.scalar('SplashIntensity', 0.72, 'Splash')), MP.MP_EMISSIVE_COLOR)
    return g.done()


# ==============================================================================
# 10. M_FogOfWar — Deferred Decal Fog of War overlay (intact contract w/ KWFogOfWar.cpp)
# ==============================================================================
def build_fog_of_war():
    g = G(MAT3L + '/M_FogOfWar',
          material_domain=unreal.MaterialDomain.MD_DEFERRED_DECAL,
          blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT)
    tc = g.e('TextureCoordinate')
    tex = g.e('TextureSampleParameter2D', parameter_name='FogTexture', group='FogOfWar')
    default_tex = unreal.load_asset(ENV_TEX + '/T_KW_TechFloor_D')
    if default_tex is None:
        default_tex = unreal.load_asset('/Engine/EngineResources/DefaultTexture')
    if default_tex is not None:
        tex.set_editor_property('texture', default_tex)
    g.c(tc, tex, 'UVs')
    rgb = (tex, 'RGB')
    a = (tex, 'A')
    tint = g.vec('Tint', unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    g.out(g.mul(rgb, tint), MP.MP_BASE_COLOR)
    g.out(g.mul(a, g.scalar('Opacity', 1.0)), MP.MP_OPACITY)
    g.out(g.scalar('Roughness', 1.0), MP.MP_ROUGHNESS)
    g.out(g.scalar('Metallic', 0.0), MP.MP_METALLIC)
    g.out(g.scalar('Specular', 0.0), MP.MP_SPECULAR)
    g.out(g.mul(g.mul(rgb, tint), g.scalar('EmissiveStrength', 0.0)), MP.MP_EMISSIVE_COLOR)
    return g.done()


# ==============================================================================
# Compile all 11 master materials
# ==============================================================================
M_GROUND = build_natural_ground()
M_STONE = build_obsidian_stone()
M_VOID = build_blueprint_void()
M_RIVER = build_minimal_river()
M_GLOW = build_minimal_glow()
M_BRUSH = build_minimal_brush()
M_TRUNK = build_tree_trunk()
M_LEAVES = build_tree_leaves()
M_RIPPLE = build_water_ripple()
M_SPLASH = build_water_splash()
M_FOW = build_fog_of_war()


def mi(name, parent, scalars=None, vectors=None, textures=None):
    path = MAT3L + '/' + name
    if eal.does_asset_exist(path):
        inst = unreal.load_asset(path)
        mel.clear_all_material_instance_parameters(inst)
    else:
        inst = asset_tools.create_asset(name, MAT3L, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(inst, parent)
    for k, v in (scalars or {}).items():
        mel.set_material_instance_scalar_parameter_value(inst, k, float(v))
    for k, v in (vectors or {}).items():
        mel.set_material_instance_vector_parameter_value(inst, k, v)
    for k, tname in (textures or {}).items():
        mel.set_material_instance_texture_parameter_value(inst, k, load_tex(tname))
    mel.update_material_instance(inst)
    eal.save_asset(path)
    log('mi', path)
    return inst


# ==============================================================================
# A. Pure Nature Soil, Moss, Earth Lane, Radiant/Dire Dota 2 Stairs & Rock Instances
# ==============================================================================
mi('MI_KW3L_VoidGrid', M_VOID,
   {'GridSize': 900.0, 'LineWidth': 0.012, 'LineSoftness': 0.016,
    'VignetteRadius': 15000.0, 'VignetteStrength': 0.34,
    'EmissiveLift': 0.82, 'Roughness': 0.94, 'Specular': 0.04},
   {'BgColor': col('voidBg'), 'GridColor': col('voidGrid')})

LANE_SCALARS = {
    'TileSize': 420.0, 'SecondaryTileSize': 580.0, 'CliffZUVScale': 0.25,
    'BlendAmount': 0.24, 'BlendContrast': 1.35, 'UpSlopeSecondary': 0.0,
    'MacroVariation': 0.14, 'SlopeContrast': 0.12, 'NormalStrength': 0.68,
    'PrimaryRoughness': 0.84, 'SecondaryRoughness': 0.86, 'RoughnessVariation': 0.07,
    'Metallic': 0.02, 'Specular': 0.28,
}
LANE_VECTORS = {
    'PrimaryTint': lin('#C6B6A0'),
    'SecondaryTint': lin('#A89074'),
}
LANE_TEXTURES = {
    'PrimaryAlbedo': 'T_KW3L_Soil_D',
    'SecondaryAlbedo': 'T_KW3L_PathSoil_D',
    'GroundNormal': 'T_KW3L_Soil_N',
}
mi('MI_KW3L_LaneRoad', M_GROUND, LANE_SCALARS, LANE_VECTORS, LANE_TEXTURES)

# Radiant (SW) sunlit mossy forest & warm earth (matches Dota 2 Radiant Mid bank!)
JUNGLE_SCALARS = {
    'TileSize': 460.0, 'SecondaryTileSize': 560.0, 'CliffZUVScale': 0.35,
    'BlendAmount': 0.62, 'BlendContrast': 1.65, 'UpSlopeSecondary': 0.20,
    'MacroVariation': 0.18, 'SlopeContrast': 0.16, 'NormalStrength': 0.68,
    'PrimaryRoughness': 0.88, 'SecondaryRoughness': 0.85, 'RoughnessVariation': 0.08,
    'Metallic': 0.01, 'Specular': 0.26,
}
JUNGLE_VECTORS = {
    'PrimaryTint': lin('#AE977D'),
    'SecondaryTint': lin('#92C674'),
}
JUNGLE_TEXTURES = {
    'PrimaryAlbedo': 'T_KW3L_Soil_D',
    'SecondaryAlbedo': 'T_KW3L_Moss_D',
    'GroundNormal': 'T_KW3L_Soil_N',
}
mi('MI_KW3L_JungleFloor', M_GROUND, JUNGLE_SCALARS, JUNGLE_VECTORS, JUNGLE_TEXTURES)

# Dota 2 Radiant (SW) & Dire (NE) Mid-Lane weathered stone stairs descending into the shallow river
mi('MI_KW3L_RampStone_Radiant', M_GROUND,
   {'TileSize': 380.0, 'SecondaryTileSize': 500.0, 'CliffZUVScale': 0.35,
    'BlendAmount': 0.22, 'BlendContrast': 1.50, 'UpSlopeSecondary': 0.15,
    'MacroVariation': 0.14, 'SlopeContrast': 0.20, 'NormalStrength': 0.78,
    'PrimaryRoughness': 0.80, 'SecondaryRoughness': 0.84, 'RoughnessVariation': 0.06,
    'Metallic': 0.03, 'Specular': 0.32},
   {'PrimaryTint': lin('#D0C4A8'), 'SecondaryTint': lin('#8CB06E')},
   {'PrimaryAlbedo': 'T_KW3L_Soil_D', 'SecondaryAlbedo': 'T_KW3L_Moss_D', 'GroundNormal': 'T_KW3L_RockDetail_N'})

mi('MI_KW3L_RampStone_Dire', M_GROUND,
   {'TileSize': 380.0, 'SecondaryTileSize': 500.0, 'CliffZUVScale': 0.35,
    'BlendAmount': 0.20, 'BlendContrast': 1.50, 'UpSlopeSecondary': 0.15,
    'MacroVariation': 0.14, 'SlopeContrast': 0.22, 'NormalStrength': 0.80,
    'PrimaryRoughness': 0.78, 'SecondaryRoughness': 0.84, 'RoughnessVariation': 0.06,
    'Metallic': 0.05, 'Specular': 0.34},
   {'PrimaryTint': lin('#868E96'), 'SecondaryTint': lin('#627E66')},
   {'PrimaryAlbedo': 'T_KW3L_Soil_D', 'SecondaryAlbedo': 'T_KW3L_Moss_D', 'GroundNormal': 'T_KW3L_RockDetail_N'})

ROCKWALL_SCALARS = {
    'TileSize': 480.0, 'SecondaryTileSize': 580.0, 'CliffZUVScale': 0.65,
    'BlendAmount': 0.12, 'BlendContrast': 1.50, 'UpSlopeSecondary': 0.72,
    'MacroVariation': 0.16, 'SlopeContrast': 0.26, 'NormalStrength': 0.80,
    'PrimaryRoughness': 0.74, 'SecondaryRoughness': 0.82, 'RoughnessVariation': 0.08,
    'Metallic': 0.06, 'Specular': 0.34,
}
ROCKWALL_VECTORS = {
    'PrimaryTint': lin('#8C99A8'),
    'SecondaryTint': lin('#86B274'),
}
ROCKWALL_TEXTURES = {
    'PrimaryAlbedo': 'T_KW3L_Soil_D',
    'SecondaryAlbedo': 'T_KW3L_Moss_D',
    'GroundNormal': 'T_KW3L_RockDetail_N',
}
mi('MI_KW3L_RockWall', M_GROUND, ROCKWALL_SCALARS, ROCKWALL_VECTORS, ROCKWALL_TEXTURES)

mi('MI_KW3L_RockCap', M_GROUND,
   {'TileSize': 480.0, 'SecondaryTileSize': 560.0, 'CliffZUVScale': 0.35,
    'BlendAmount': 0.68, 'BlendContrast': 1.60, 'UpSlopeSecondary': 0.58,
    'MacroVariation': 0.16, 'SlopeContrast': 0.20, 'NormalStrength': 0.70,
    'PrimaryRoughness': 0.72, 'SecondaryRoughness': 0.82, 'RoughnessVariation': 0.07,
    'Metallic': 0.04, 'Specular': 0.32},
   {'PrimaryTint': lin('#96A0AA'), 'SecondaryTint': lin('#8AB878')},
   ROCKWALL_TEXTURES)

PIT_SCALARS = {
    'TileSize': 440.0, 'SecondaryTileSize': 540.0, 'CliffZUVScale': 0.35,
    'BlendAmount': 0.26, 'BlendContrast': 1.50, 'UpSlopeSecondary': 0.0,
    'MacroVariation': 0.16, 'SlopeContrast': 0.14, 'NormalStrength': 0.74,
    'PrimaryRoughness': 0.48, 'SecondaryRoughness': 0.62, 'RoughnessVariation': 0.10,
    'Metallic': 0.03, 'Specular': 0.46,
}
PIT_VECTORS = {
    'PrimaryTint': lin('#94897B'),
    'SecondaryTint': lin('#74996A'),
}
PIT_TEXTURES = {
    'PrimaryAlbedo': 'T_KW3L_Soil_D',
    'SecondaryAlbedo': 'T_KW3L_Moss_D',
    'GroundNormal': 'T_KW3L_Soil_N',
}
mi('MI_KW3L_PitFloor', M_GROUND, PIT_SCALARS, PIT_VECTORS, PIT_TEXTURES)

mi('MI_KW3L_PerimeterFrame', M_STONE,
   {'Roughness': 0.56, 'RoughnessVariation': 0.04, 'AlbedoVariation': 0.035,
    'SlopeContrast': 0.28, 'Metallic': 0.20, 'Specular': 0.46},
   {'BaseColor': col('perimeterFrame')})

mi('MI_KW3L_TraceCyan', M_GLOW,
   {'Intensity': 2.8, 'PulseAmp': 0.04, 'PulseSpeed': 0.70, 'FlowAmount': 0.0},
   {'Color': col('iceCyan')})

mi('MI_KW3L_TraceAmber', M_GLOW,
   {'Intensity': 2.6, 'PulseAmp': 0.04, 'PulseSpeed': 0.70, 'FlowAmount': 0.0},
   {'Color': col('warmAmber')})

mi('MI_KW3L_TraceRiverTeal', M_GLOW,
   {'Intensity': 1.15, 'PulseAmp': 0.05, 'PulseSpeed': 0.60, 'FlowAmount': 0.0},
   {'Color': col('traceRiverTeal')})

mi('MI_KW3L_BrushDark', M_BRUSH,
   {'Roughness': 0.76, 'Metallic': 0.0, 'Specular': 0.24,
    'RimStrength': 0.44, 'FresnelExp': 2.2, 'RimEmissive': 0.06, 'Fade': 1.0},
   {'BaseColor': col('brushDark'), 'RimColor': col('brushRim')})

# ==============================================================================
# B. WebGPU 1-Sampler Pure Nature Tree Instances (6)
# ==============================================================================
mi('MI_KW3L_TreeTrunk_Pine', M_TRUNK,
   {'Roughness': 0.88, 'Specular': 0.20}, {'BarkTint': lin('#C4B3A0')},
   {'TrunkAlbedo': 'T_KW3L_PineTrunk_D'})

mi('MI_KW3L_TreeLeaves_Pine', M_LEAVES,
   {'Roughness': 0.66, 'Specular': 0.20, 'WorldHueVar': 0.12, 'SubsurfaceLift': 0.13},
   {'ShadowTint': lin('#8EBC9A'), 'SunTint': lin('#ECFCDA')},
   {'LeafAlbedo': 'T_KW3L_PineLeaves_D'})

mi('MI_KW3L_TreeTrunk_Oak', M_TRUNK,
   {'Roughness': 0.88, 'Specular': 0.20}, {'BarkTint': lin('#CBB6A0')},
   {'TrunkAlbedo': 'T_KW3L_OakTrunk_D'})

mi('MI_KW3L_TreeLeaves_Oak', M_LEAVES,
   {'Roughness': 0.64, 'Specular': 0.20, 'WorldHueVar': 0.12, 'SubsurfaceLift': 0.12},
   {'ShadowTint': lin('#92BE8E'), 'SunTint': lin('#F0FFD0')},
   {'LeafAlbedo': 'T_KW3L_OakLeaves_D'})

mi('MI_KW3L_TreeTrunk_Birch', M_TRUNK,
   {'Roughness': 0.82, 'Specular': 0.24}, {'BarkTint': lin('#E2DED6')},
   {'TrunkAlbedo': 'T_KW3L_BirchTrunk_D'})

mi('MI_KW3L_TreeLeaves_Birch', M_LEAVES,
   {'Roughness': 0.62, 'Specular': 0.20, 'WorldHueVar': 0.14, 'SubsurfaceLift': 0.12},
   {'ShadowTint': lin('#9AC894'), 'SunTint': lin('#F4FFD8')},
   {'LeafAlbedo': 'T_KW3L_BirchLeaves_D'})

TREE_SLOT_MATS = {
    'SM_KW3L_Tree_PineA': {'Trunk': 'MI_KW3L_TreeTrunk_Pine', 'Leaves': 'MI_KW3L_TreeLeaves_Pine'},
    'SM_KW3L_Tree_PineB': {'Trunk': 'MI_KW3L_TreeTrunk_Pine', 'Leaves': 'MI_KW3L_TreeLeaves_Pine'},
    'SM_KW3L_Tree_Oak':   {'Trunk': 'MI_KW3L_TreeTrunk_Oak',  'Leaves': 'MI_KW3L_TreeLeaves_Oak'},
    'SM_KW3L_Tree_Birch': {'Trunk': 'MI_KW3L_TreeTrunk_Birch', 'Leaves': 'MI_KW3L_TreeLeaves_Birch'},
}
for mesh_name, slot_map in TREE_SLOT_MATS.items():
    mpath = MESH3L + '/' + mesh_name
    sm = unreal.load_asset(mpath)
    if sm is not None:
        slots = list(sm.get_editor_property('static_materials') or [])
        for s in slots:
            sn = str(s.material_slot_name)
            if sn in slot_map:
                s.material_interface = unreal.load_asset(MAT3L + '/' + slot_map[sn])
        sm.set_editor_property('static_materials', slots)
        eal.save_asset(mpath, only_if_is_dirty=False)
        log('tree_mesh_mats', mesh_name, slot_map)

# ==============================================================================
# C. Backward-Compatible Material Instances + Dire Biome + Shallow Clear River
# ==============================================================================
mi('MI_KW3L_WetAlloy_Lane', M_GROUND, LANE_SCALARS, LANE_VECTORS, LANE_TEXTURES)
mi('MI_KW3L_WetAlloy_Jungle', M_GROUND, JUNGLE_SCALARS, JUNGLE_VECTORS, JUNGLE_TEXTURES)
# Dire (NE) moodier slate-moss forest floor (matching Dota 2 Dire biome contrast!)
mi('MI_KW3L_WetAlloy_JungleDire', M_GROUND,
   {**JUNGLE_SCALARS, 'BlendAmount': 0.48},
   {'PrimaryTint': lin('#807B75'), 'SecondaryTint': lin('#688B6A')},
   JUNGLE_TEXTURES)
mi('MI_KW3L_WetAlloy_Cliff', M_GROUND, ROCKWALL_SCALARS, ROCKWALL_VECTORS, ROCKWALL_TEXTURES)

# --- Radiant (SW / Red spawn) Base
mi('MI_KW3L_Radiant_Deck', M_STONE,
   {'Roughness': 0.62, 'RoughnessVariation': 0.04, 'AlbedoVariation': 0.040,
    'SlopeContrast': 0.18, 'Metallic': 0.16, 'Specular': 0.44},
   {'BaseColor': col('radiantDeck')})
mi('MI_KW3L_Radiant_White', M_STONE,
   {'Roughness': 0.58, 'RoughnessVariation': 0.05, 'AlbedoVariation': 0.045,
    'SlopeContrast': 0.26, 'Metallic': 0.18, 'Specular': 0.46},
   {'BaseColor': col('radiantBody')})
mi('MI_KW3L_Radiant_Gold', M_STONE,
   {'Roughness': 0.52, 'RoughnessVariation': 0.04, 'AlbedoVariation': 0.035,
    'SlopeContrast': 0.30, 'Metallic': 0.22, 'Specular': 0.50},
   {'BaseColor': col('radiantTrim')})
mi('MI_KW3L_Radiant_Glow', M_GLOW,
   {'Intensity': 3.2, 'PulseAmp': 0.06, 'PulseSpeed': 0.85, 'FlowAmount': 0.0},
   {'Color': col('iceCyan')})
mi('MI_KW3L_Radiant_TeamGlow', M_GLOW,
   {'Intensity': 3.6, 'PulseAmp': 0.07, 'PulseSpeed': 0.95, 'FlowAmount': 0.0},
   {'Color': col('iceCyanBright')})
mi('MI_KW3L_Radiant_Conduit', M_GLOW,
   {'Intensity': 2.8, 'PulseAmp': 0.05, 'PulseSpeed': 0.80,
    'FlowAmount': 0.35, 'FlowSpeed': 0.35, 'FlowLength': 1400.0},
   {'Color': col('iceCyan')})

# --- Dire (NE / Blue spawn) Base
mi('MI_KW3L_Dire_Deck', M_STONE,
   {'Roughness': 0.62, 'RoughnessVariation': 0.04, 'AlbedoVariation': 0.040,
    'SlopeContrast': 0.18, 'Metallic': 0.16, 'Specular': 0.44},
   {'BaseColor': col('direDeck')})
mi('MI_KW3L_Dire_Obsidian', M_STONE,
   {'Roughness': 0.58, 'RoughnessVariation': 0.05, 'AlbedoVariation': 0.045,
    'SlopeContrast': 0.26, 'Metallic': 0.18, 'Specular': 0.46},
   {'BaseColor': col('direBody')})
mi('MI_KW3L_Dire_Iron', M_STONE,
   {'Roughness': 0.52, 'RoughnessVariation': 0.04, 'AlbedoVariation': 0.035,
    'SlopeContrast': 0.30, 'Metallic': 0.22, 'Specular': 0.50},
   {'BaseColor': col('direTrim')})
mi('MI_KW3L_Dire_Glow', M_GLOW,
   {'Intensity': 3.0, 'PulseAmp': 0.06, 'PulseSpeed': 0.85, 'FlowAmount': 0.0},
   {'Color': col('warmAmber')})
mi('MI_KW3L_Dire_TeamGlow', M_GLOW,
   {'Intensity': 3.4, 'PulseAmp': 0.07, 'PulseSpeed': 0.95, 'FlowAmount': 0.0},
   {'Color': col('warmAmberBright')})
mi('MI_KW3L_Dire_Conduit', M_GLOW,
   {'Intensity': 2.6, 'PulseAmp': 0.05, 'PulseSpeed': 0.80,
    'FlowAmount': 0.35, 'FlowSpeed': -0.35, 'FlowLength': 1400.0},
   {'Color': col('warmAmber')})

# --- Dota 2 Shallow Clear River Water (100% Opaque, visible riverbed + ripples + subtle edge foam)
mi('MI_KW3L_PlasmaCoolant', M_RIVER,
   {'FlowSpeed': 0.055, 'RippleScaleA': 580.0, 'RippleScaleB': 340.0,
    'NormalStrength': 0.64, 'BedTileSize': 520.0,
    'BedVisCenter': 0.26, 'BedVisBank': 0.56,
    'FoamScale': 500.0, 'BankWidth': 760.0,
    'FoamStart': 470.0, 'FoamBand': 320.0, 'FoamStrength': 0.48, 'CausticStrength': 0.22,
    'Roughness': 0.11, 'Metallic': 0.04, 'Specular': 0.78,
    'EmissiveMin': 0.10, 'EmissiveMax': 0.24, 'EmissiveScale': 1.0},
   {'DeepColor': col('riverDeep'), 'MidColor': col('riverMid'),
    'GlowColor': col('riverGlow'), 'BrightColor': col('riverBright'),
    'FoamColor': col('riverFoam'), 'BedColor': col('riverBed')},
   {'WaterNormalA': 'T_KW3L_Water_N', 'WaterNormalB': 'T_KW3L_Water_N',
    'RiverBedAlbedo': 'T_KW3L_Soil_D', 'WaterFoam': 'T_KW3L_Water_Foam'})

mi('MI_KW3L_EnergyBridge_Cyan', M_STONE,
   {'Roughness': 0.58, 'RoughnessVariation': 0.04, 'AlbedoVariation': 0.040,
    'SlopeContrast': 0.22, 'Metallic': 0.18, 'Specular': 0.46},
   {'BaseColor': col('radiantBody')})
mi('MI_KW3L_EnergyDeck_River', M_GROUND, PIT_SCALARS, PIT_VECTORS, PIT_TEXTURES)
mi('MI_KW3L_Foliage_Radiant', M_BRUSH,
   {'Roughness': 0.76, 'Metallic': 0.0, 'Specular': 0.24,
    'RimStrength': 0.44, 'FresnelExp': 2.2, 'RimEmissive': 0.06, 'Fade': 1.0},
   {'BaseColor': col('brushDark'), 'RimColor': col('brushRim')})
mi('MI_KW3L_Foliage_Dire', M_BRUSH,
   {'Roughness': 0.76, 'Metallic': 0.0, 'Specular': 0.24,
    'RimStrength': 0.42, 'FresnelExp': 2.2, 'RimEmissive': 0.05, 'Fade': 1.0},
   {'BaseColor': lin('#224530'), 'RimColor': lin('#4E8B54')})
mi('MI_KW3L_DarkAlloy', M_STONE,
   {'Roughness': 0.62, 'RoughnessVariation': 0.05, 'AlbedoVariation': 0.045,
    'SlopeContrast': 0.22, 'Metallic': 0.18, 'Specular': 0.44},
   {'BaseColor': col('darkAlloy')})
mi('MI_KW3L_TreeBark', M_TRUNK,
   {'Roughness': 0.88, 'Specular': 0.20}, {'BarkTint': lin('#C4B3A0')},
   {'TrunkAlbedo': 'T_KW3L_PineTrunk_D'})
mi('MI_KW3L_SecretShop_Sign', M_GLOW,
   {'Intensity': 1.8, 'PulseAmp': 0.04, 'PulseSpeed': 0.65, 'FlowAmount': 0.0},
   {'Color': col('warmAmber')})
mi('MI_KW3L_SecretShop_SignCyan', M_GLOW,
   {'Intensity': 1.8, 'PulseAmp': 0.04, 'PulseSpeed': 0.65, 'FlowAmount': 0.0},
   {'Color': col('iceCyan')})
mi('MI_KW3L_Orbital_Metal', M_STONE,
   {'Roughness': 0.62, 'RoughnessVariation': 0.05, 'AlbedoVariation': 0.040,
    'SlopeContrast': 0.20, 'Metallic': 0.20, 'Specular': 0.44},
   {'BaseColor': lin('#384558')})
mi('MI_KW3L_Orbital_Glow', M_GLOW,
   {'Intensity': 1.8, 'PulseAmp': 0.04, 'PulseSpeed': 0.50, 'FlowAmount': 0.0},
   {'Color': col('iceCyan')})

# Purge the 7 obsolete normal maps now that zero materials reference them (saves ~5 MB in Wasm pak!)
for obs in ('T_KW3L_Moss_N', 'T_KW3L_PathSoil_N', 'T_KW3L_PineTrunk_N', 'T_KW3L_PineLeaves_N',
            'T_KW3L_OakTrunk_N', 'T_KW3L_OakLeaves_N', 'T_KW3L_BirchLeaves_N'):
    op = TEX3L + '/' + obs
    if eal.does_asset_exist(op):
        eal.delete_asset(op)
        log('purged_obsolete_tex', op)

log('DONE m01_materials')
