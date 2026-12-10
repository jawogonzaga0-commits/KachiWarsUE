"""3-Lane Arena Step 1: Author ultra-lightweight, 0-texture WebGPU-optimized minimalist obsidian
diorama master materials, FogOfWar decal material, and all 38 Material Instances under
/Game/KachiWars/Arena3Lane/Materials/.

Master Materials (5 Opaque 0-texture WebGPU-friendly + 1 Deferred Decal FogOfWar):
  - M_KW3L_ObsidianStone  (Opaque DefaultLit, 0 textures, subtle world-XYZ micro-stone + chamfer lift)
  - M_KW3L_BlueprintVoid  (Opaque DefaultLit, 0 textures, deep charcoal void + thin procedural world-XY grid)
  - M_KW3L_MinimalRiver   (Opaque DefaultLit, 0 textures, serene teal-aqua channel shimmer + calm emissive)
  - M_KW3L_MinimalGlow    (Opaque Unlit,      0 textures, crisp flat emissive w/ optional subtle pulse/flow)
  - M_KW3L_MinimalBrush   (Opaque DefaultLit, 0 textures, matte dark slate-teal bush w/ subtle rim lightness)
  - M_FogOfWar            (Deferred Decal,    FogTexture parameter matching AKWFogOfWarManager PF_B8G8R8A8)

Run: .\\Tools\\kw_run.ps1 py "C:/Users/My PC/Documents/Unreal Projects/KachiWarsUE/Tools/Scripts/arena3lane/m01_materials.py"
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else
                r'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\arena3lane')
import unreal
from kw3l_common import *

mel = unreal.MaterialEditingLibrary
MP = unreal.MaterialProperty

ensure_dir(A3L)
ensure_dir(MAT3L)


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
# 1. M_KW3L_ObsidianStone — 0-texture matte dark-obsidian/slate stone (Opaque DefaultLit)
# ==============================================================================
def build_obsidian_stone():
    """Minimalist matte obsidian/slate surface with 0 texture samples.
    Pure-math 2-octave world-XYZ stone tonal/roughness modulation + subtle upward chamfer lift.
    Zero wet puddles, zero mirror glare, zero noisy tech pips.
    """
    g = G(MAT3L + '/M_KW3L_ObsidianStone',
          blend_mode=unreal.BlendMode.BLEND_OPAQUE,
          shading_model=unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

    wp = g.e('WorldPosition')
    wx = g.mask(wp, 'r')
    wy = g.mask(wp, 'g')
    wz = g.mask(wp, 'b')

    # Broad slate tonal drift (~1400 cm) + fine mineral micro-grain (~280 cm, including Z for cliffs)
    s1a = g.sine(g.div(g.add(wx, g.mul(wy, g.const(0.73))), g.const(1400.0)))
    s1b = g.sine(g.div(g.sub(wy, g.mul(wx, g.const(0.61))), g.const(1180.0)))
    oct1 = g.mul(s1a, s1b)

    s2a = g.sine(g.div(g.add(wx, g.mul(wz, g.const(1.35))), g.const(310.0)))
    s2b = g.sine(g.div(g.sub(wy, g.mul(wz, g.const(1.15))), g.const(260.0)))
    oct2 = g.mul(s2a, s2b)

    # Combined stone variation in [-1, +1]
    stone_var = g.add(g.mul(oct1, g.const(0.65)), g.mul(oct2, g.const(0.35)))

    # Subtle upward-normal chamfer readability lift (caps/bevels catch crisp cool slate light)
    vn = g.e('VertexNormalWS')
    up = g.un('Saturate', g.mask(vn, 'b'))
    slope_mul = g.add(g.const(1.0), g.mul(g.sub(up, g.const(0.5)), g.scalar('SlopeContrast', 0.24, 'Surface')))

    albedo_var = g.add(g.const(1.0), g.mul(stone_var, g.scalar('AlbedoVariation', 0.055, 'Surface')))
    base_col = g.vec('BaseColor', col('laneRoad'), 'Color')
    g.out(g.mul(base_col, g.mul(albedo_var, slope_mul)), MP.MP_BASE_COLOR)

    rough_raw = g.add(g.scalar('Roughness', 0.66, 'Surface'),
                      g.mul(stone_var, g.scalar('RoughnessVariation', 0.06, 'Surface')))
    g.out(g.clamp(rough_raw, 0.35, 0.95), MP.MP_ROUGHNESS)
    g.out(g.scalar('Metallic', 0.14, 'Surface'), MP.MP_METALLIC)
    g.out(g.scalar('Specular', 0.40, 'Surface'), MP.MP_SPECULAR)

    em = g.mul(g.vec('EmissiveColor', unreal.LinearColor(0.0, 0.0, 0.0, 1.0), 'Emissive'),
               g.scalar('EmissiveStrength', 0.0, 'Emissive'))
    g.out(em, MP.MP_EMISSIVE_COLOR)
    return g.done()


# ==============================================================================
# 2. M_KW3L_BlueprintVoid — 0-texture deep charcoal diorama table + thin procedural grid
# ==============================================================================
def build_blueprint_void():
    """Ultra-lightweight 0-texture blueprint table backdrop outside the diorama silhouette.
    Opaque DefaultLit with subtle EmissiveLift so the diorama casts a soft grounding shadow onto
    the table while the fine world-XY grid (#141C26 over #0B0F15) stays crisp everywhere.
    """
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

    # Distance to nearest X or Y grid line in [0, 0.5] using only Abs & Max (100% WebGPU-safe)
    cx = g.un('Abs', g.sub(fx, g.const(0.5)))
    cy = g.un('Abs', g.sub(fy, g.const(0.5)))
    d_line = g.sub(g.const(0.5), g.op('Max', cx, cy))

    line_w = g.scalar('LineWidth', 0.012, 'Grid')
    line_soft = g.scalar('LineSoftness', 0.016, 'Grid')
    line_mask = g.un('OneMinus', g.un('Saturate', g.div(g.sub(d_line, line_w), line_soft)))

    bg_col = g.vec('BgColor', col('voidBg'), 'Color')
    grid_col = g.vec('GridColor', col('voidGrid'), 'Color')
    table_col = g.lerp(bg_col, grid_col, line_mask)

    # Subtle radial vignette darkening toward outer table edges (matches studio diorama photo)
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
    g.out(g.mul(final_col, g.scalar('EmissiveLift', 0.95, 'Grid')), MP.MP_EMISSIVE_COLOR)
    return g.done()


# ==============================================================================
# 3. M_KW3L_MinimalRiver — 0-texture Opaque luminous teal-aqua diagonal river
# ==============================================================================
def build_minimal_river():
    """Opaque DefaultLit diagonal teal-aqua river with ZERO translucent overdraw.
    Single lightweight animated sine shimmer + channel-center luminous depth gradient so
    the river glows serenely (#1B6670 -> #4AC9C9/#55D4D2) and cleanly receives bridge/pit shadows.
    """
    g = G(MAT3L + '/M_KW3L_MinimalRiver',
          blend_mode=unreal.BlendMode.BLEND_OPAQUE,
          shading_model=unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

    wp = g.e('WorldPosition')
    wx = g.mask(wp, 'r')
    wy = g.mask(wp, 'g')
    t = g.e('Time')

    # River flows along NW -> SE diagonal: u = x + y (along river), v = y - x (across river)
    u = g.add(wx, wy)
    v = g.sub(wy, wx)

    # Single calm animated sine shimmer wave with subtle cross-channel bend
    s_cross = g.sine(g.div(v, g.scalar('CrossWaveLength', 820.0, 'River')))
    wave_phase = g.add(
        g.sub(g.div(u, g.scalar('WaveLength', 1400.0, 'River')),
              g.mul(t, g.scalar('FlowSpeed', 0.16, 'River'))),
        g.mul(s_cross, g.const(0.22))
    )
    shimmer = g.un('Saturate', g.add(g.mul(g.sine(wave_phase), g.const(0.5)), g.const(0.5)))

    # Deeper jade-teal near sculpted stone banks, brighter luminous aqua through open river center
    bank_t = g.un('Saturate', g.div(g.un('Abs', v), g.scalar('BankWidth', 1180.0, 'River')))
    center = g.un('OneMinus', bank_t)

    fres = g.e('Fresnel')
    g.c(g.const(2.8), fres, 'ExponentIn')

    deep_col = g.vec('DeepColor', col('riverDeep'), 'Color')
    mid_col = g.vec('MidColor', col('riverMid'), 'Color')
    glow_col = g.vec('GlowColor', col('riverGlow'), 'Color')
    bright_col = g.vec('BrightColor', col('riverBright'), 'Color')

    base_t = g.un('Saturate', g.add(
        g.add(g.mul(center, g.const(0.58)), g.mul(shimmer, g.const(0.30))),
        g.mul(fres, g.const(0.14))
    ))
    g.out(g.lerp(deep_col, glow_col, base_t), MP.MP_BASE_COLOR)

    r_base = g.scalar('Roughness', 0.20, 'Surface')
    g.out(g.clamp(g.add(r_base, g.mul(g.un('OneMinus', shimmer), g.const(0.08))), 0.12, 0.50), MP.MP_ROUGHNESS)
    g.out(g.scalar('Metallic', 0.08, 'Surface'), MP.MP_METALLIC)
    g.out(g.scalar('Specular', 0.62, 'Surface'), MP.MP_SPECULAR)

    # Calm self-luminous aqua gradient (0.32..0.60 range for serene channel depth, zero flat solid cyan)
    em_t = g.un('Saturate', g.add(g.mul(center, g.const(0.56)), g.mul(shimmer, g.const(0.44))))
    em_col = g.lerp(mid_col, bright_col, em_t)
    em_amt = g.lerp(g.scalar('EmissiveMin', 0.32, 'River'),
                    g.scalar('EmissiveMax', 0.60, 'River'), em_t)
    g.out(g.mul(g.mul(em_col, em_amt), g.scalar('EmissiveScale', 1.0, 'River')), MP.MP_EMISSIVE_COLOR)
    return g.done()


# ==============================================================================
# 4. M_KW3L_MinimalGlow — 0-texture Opaque Unlit crisp circuit traces & spire glow
# ==============================================================================
def build_minimal_glow():
    """Opaque Unlit crisp emissive material for razor-thin lane traces, SW Ice-Cyan / NE Warm Amber
    base inlays & spires, and subtle Boss/Camp floor runes. Zero lighting cost on WebGPU.
    """
    g = G(MAT3L + '/M_KW3L_MinimalGlow',
          blend_mode=unreal.BlendMode.BLEND_OPAQUE,
          shading_model=unreal.MaterialShadingModel.MSM_UNLIT)

    c = g.vec('Color', col('iceCyan'), 'Glow')
    inten = g.scalar('Intensity', 2.8, 'Glow')

    t = g.e('Time')
    s = g.sine(g.mul(t, g.scalar('PulseSpeed', 0.75, 'Pulse')))
    pulse = g.add(g.const(1.0), g.mul(s, g.scalar('PulseAmp', 0.04, 'Pulse')))

    # Optional gentle travelling pulse along world diagonal for conduit strips (off by default)
    wp = g.e('WorldPosition')
    diag = g.add(g.mask(wp, 'r'), g.mask(wp, 'g'))
    fr = g.un('Frac', g.sub(
        g.div(diag, g.scalar('FlowLength', 1400.0, 'Flow')),
        g.mul(t, g.scalar('FlowSpeed', 0.35, 'Flow'))
    ))
    head = g.power(fr, g.const(4.0))
    flow = g.lerp(g.const(1.0), g.add(g.const(0.74), g.mul(head, g.const(0.85))),
                  g.scalar('FlowAmount', 0.0, 'Flow'))

    g.out(g.mul(g.mul(g.mul(c, inten), pulse), flow), MP.MP_EMISSIVE_COLOR)
    return g.done()


# ==============================================================================
# 5. M_KW3L_MinimalBrush — 0-texture Opaque matte dark slate-teal Stealth Grass
# ==============================================================================
def build_minimal_brush():
    """Opaque DefaultLit stealth bush material with ZERO translucent overdraw.
    Matte dark slate-teal (#1A2B33) with subtle Fresnel + top-normal rim lightness so bushes
    read distinctly against obsidian rock walls. Honors AKWFogOfWarManager 'Fade' parameter
    subtly via rim lift while remaining 100% opaque single-pass for WebGPU.
    """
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
        g.add(g.mul(fres, g.scalar('RimStrength', 0.42, 'Brush')), g.mul(up, g.const(0.22))),
        fade_lift
    ))
    g.out(g.lerp(base_c, rim_c, rim_mask), MP.MP_BASE_COLOR)
    g.out(g.scalar('Roughness', 0.78, 'Surface'), MP.MP_ROUGHNESS)
    g.out(g.scalar('Metallic', 0.02, 'Surface'), MP.MP_METALLIC)
    g.out(g.scalar('Specular', 0.28, 'Surface'), MP.MP_SPECULAR)
    g.out(g.mul(rim_c, g.mul(rim_mask, g.scalar('RimEmissive', 0.10, 'Brush'))), MP.MP_EMISSIVE_COLOR)
    return g.done()


# ==============================================================================
# 6. M_FogOfWar — Deferred Decal Fog of War overlay (intact contract w/ KWFogOfWar.cpp)
# ==============================================================================
def build_fog_of_war():
    """World-aligned Deferred Decal Fog of War overlay material (matches AKWFogOfWarManager PF_B8G8R8A8 layout).
    Projects cleanly onto all terrain elevations (-180 river, 0 lanes, +120 bases, +220 high-ground cliffs).
    FogTexture RGB = twilight shadow tint, FogTexture A = fog opacity (0 visible, 132 shroud, 228 dark).
    """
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
# Compile all 6 master materials
# ==============================================================================
M_STONE = build_obsidian_stone()
M_VOID = build_blueprint_void()
M_RIVER = build_minimal_river()
M_GLOW = build_minimal_glow()
M_BRUSH = build_minimal_brush()
M_FOW = build_fog_of_war()


def mi(name, parent, scalars=None, vectors=None):
    """Create or update a MaterialInstanceConstant cleanly (clears any legacy texture overrides)."""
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
    mel.update_material_instance(inst)
    eal.save_asset(path)
    log('mi', path)
    return inst


# ==============================================================================
# A. New Minimalist Obsidian Diorama Material Instances (11)
# ==============================================================================
mi('MI_KW3L_VoidGrid', M_VOID,
   {'GridSize': 900.0, 'LineWidth': 0.012, 'LineSoftness': 0.016,
    'VignetteRadius': 15000.0, 'VignetteStrength': 0.32,
    'EmissiveLift': 0.95, 'Roughness': 0.94, 'Specular': 0.04},
   {'BgColor': col('voidBg'), 'GridColor': col('voidGrid')})

mi('MI_KW3L_LaneRoad', M_STONE,
   {'Roughness': 0.62, 'RoughnessVariation': 0.05, 'AlbedoVariation': 0.045,
    'SlopeContrast': 0.14, 'Metallic': 0.16, 'Specular': 0.44},
   {'BaseColor': col('laneRoad')})

mi('MI_KW3L_JungleFloor', M_STONE,
   {'Roughness': 0.70, 'RoughnessVariation': 0.06, 'AlbedoVariation': 0.055,
    'SlopeContrast': 0.14, 'Metallic': 0.10, 'Specular': 0.38},
   {'BaseColor': col('jungleFloor')})

mi('MI_KW3L_RockWall', M_STONE,
   {'Roughness': 0.66, 'RoughnessVariation': 0.07, 'AlbedoVariation': 0.065,
    'SlopeContrast': 0.28, 'Metallic': 0.14, 'Specular': 0.42},
   {'BaseColor': col('rockWall')})

mi('MI_KW3L_RockCap', M_STONE,
   {'Roughness': 0.52, 'RoughnessVariation': 0.05, 'AlbedoVariation': 0.050,
    'SlopeContrast': 0.30, 'Metallic': 0.20, 'Specular': 0.48},
   {'BaseColor': col('rockCap')})

mi('MI_KW3L_PerimeterFrame', M_STONE,
   {'Roughness': 0.54, 'RoughnessVariation': 0.04, 'AlbedoVariation': 0.035,
    'SlopeContrast': 0.28, 'Metallic': 0.22, 'Specular': 0.48},
   {'BaseColor': col('perimeterFrame')})

mi('MI_KW3L_PitFloor', M_STONE,
   {'Roughness': 0.68, 'RoughnessVariation': 0.05, 'AlbedoVariation': 0.050,
    'SlopeContrast': 0.14, 'Metallic': 0.12, 'Specular': 0.40},
   {'BaseColor': col('pitFloor')})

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
   {'Roughness': 0.72, 'Metallic': 0.02, 'Specular': 0.30,
    'RimStrength': 0.48, 'FresnelExp': 2.2, 'RimEmissive': 0.10, 'Fade': 1.0},
   {'BaseColor': col('brushDark'), 'RimColor': col('brushRim')})


# ==============================================================================
# B. Backward-Compatible Material Instances (27, reparented to 0-texture minimalist masters)
# ==============================================================================
# --- Terrain / Lanes / Jungle / Cliffs (matte obsidian stone, zero wet puddles)
mi('MI_KW3L_WetAlloy_Lane', M_STONE,
   {'Roughness': 0.62, 'RoughnessVariation': 0.05, 'AlbedoVariation': 0.045,
    'SlopeContrast': 0.14, 'Metallic': 0.16, 'Specular': 0.44},
   {'BaseColor': col('laneRoad')})

mi('MI_KW3L_WetAlloy_Jungle', M_STONE,
   {'Roughness': 0.70, 'RoughnessVariation': 0.06, 'AlbedoVariation': 0.055,
    'SlopeContrast': 0.14, 'Metallic': 0.10, 'Specular': 0.38},
   {'BaseColor': col('jungleFloor')})

mi('MI_KW3L_WetAlloy_JungleDire', M_STONE,
   {'Roughness': 0.70, 'RoughnessVariation': 0.06, 'AlbedoVariation': 0.055,
    'SlopeContrast': 0.14, 'Metallic': 0.10, 'Specular': 0.38},
   {'BaseColor': lin('#2C2832')})

mi('MI_KW3L_WetAlloy_Cliff', M_STONE,
   {'Roughness': 0.66, 'RoughnessVariation': 0.07, 'AlbedoVariation': 0.065,
    'SlopeContrast': 0.28, 'Metallic': 0.14, 'Specular': 0.42},
   {'BaseColor': col('rockWall')})

# --- Radiant (SW / Red spawn) Base: Matte Cool Obsidian + Ice-Cyan (#38D4FF / #64E4FF)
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

# --- Dire (NE / Blue spawn) Base: Matte Dark Obsidian + Warm Amber-Orange (#FF7A38 / #FFB067)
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

# --- River, Bridges, Bushes, Accents (100% Opaque, zero translucent overdraw)
mi('MI_KW3L_PlasmaCoolant', M_RIVER,
   {'WaveLength': 1400.0, 'CrossWaveLength': 820.0, 'FlowSpeed': 0.16, 'BankWidth': 1180.0,
    'Roughness': 0.20, 'Metallic': 0.08, 'Specular': 0.62,
    'EmissiveMin': 0.32, 'EmissiveMax': 0.60, 'EmissiveScale': 1.0},
   {'DeepColor': col('riverDeep'), 'MidColor': col('riverMid'),
    'GlowColor': col('riverGlow'), 'BrightColor': col('riverBright')})

mi('MI_KW3L_EnergyBridge_Cyan', M_STONE,
   {'Roughness': 0.58, 'RoughnessVariation': 0.04, 'AlbedoVariation': 0.040,
    'SlopeContrast': 0.22, 'Metallic': 0.18, 'Specular': 0.46},
   {'BaseColor': col('radiantBody')})

mi('MI_KW3L_EnergyDeck_River', M_STONE,
   {'Roughness': 0.64, 'RoughnessVariation': 0.05, 'AlbedoVariation': 0.045,
    'SlopeContrast': 0.18, 'Metallic': 0.14, 'Specular': 0.42},
   {'BaseColor': lin('#2E3B4C')})

mi('MI_KW3L_Foliage_Radiant', M_BRUSH,
   {'Roughness': 0.72, 'Metallic': 0.02, 'Specular': 0.30,
    'RimStrength': 0.48, 'FresnelExp': 2.2, 'RimEmissive': 0.10, 'Fade': 1.0},
   {'BaseColor': col('brushDark'), 'RimColor': col('brushRim')})

mi('MI_KW3L_Foliage_Dire', M_BRUSH,
   {'Roughness': 0.72, 'Metallic': 0.02, 'Specular': 0.30,
    'RimStrength': 0.46, 'FresnelExp': 2.2, 'RimEmissive': 0.09, 'Fade': 1.0},
   {'BaseColor': lin('#2D3E4A'), 'RimColor': lin('#54707E')})

mi('MI_KW3L_DarkAlloy', M_STONE,
   {'Roughness': 0.62, 'RoughnessVariation': 0.05, 'AlbedoVariation': 0.045,
    'SlopeContrast': 0.22, 'Metallic': 0.18, 'Specular': 0.44},
   {'BaseColor': col('darkAlloy')})

mi('MI_KW3L_TreeBark', M_STONE,
   {'Roughness': 0.72, 'RoughnessVariation': 0.06, 'AlbedoVariation': 0.055,
    'SlopeContrast': 0.20, 'Metallic': 0.08, 'Specular': 0.34},
   {'BaseColor': lin('#313A49')})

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

log('DONE m01_materials')
