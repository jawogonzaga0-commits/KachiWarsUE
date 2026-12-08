"""3-Lane Arena Step 1: Author new 3-lane PBR, wet-reflective, Radiant/Dire, plasma-coolant,
energy-bridge, holographic foliage, flickering black-market sign, orbital sky, and FogOfWar materials
under /Game/KachiWars/Arena3Lane/Materials/.

Reuses existing textures from /Game/KachiWars/Environment/Textures and pairs seamlessly with
existing /Game/KachiWars/Environment/Materials/Instances/MI_KW_*.
Run: .\Tools\kw_run.ps1 py "C:/Users/My PC/Documents/Unreal Projects/KachiWarsUE/Tools/Scripts/arena3lane/m01_materials.py"
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else
                r'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\arena3lane')
import unreal
from kw3l_common import *

mel = unreal.MaterialEditingLibrary
MP = unreal.MaterialProperty
GLOW = 6.0

ensure_dir(A3L)
ensure_dir(MAT3L)


class G:
    """Material-graph builder (proven UE 5.8 API)."""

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

    def tex(self, name, texpath, uv=None, normal=False, out='RGB'):
        t = self.e('TextureSampleParameter2D', parameter_name=name, group='Textures')
        t.set_editor_property('texture', unreal.load_asset(texpath))
        if normal:
            t.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        if uv is not None:
            self.c(uv, t, 'UVs')
        return (t, out)

    def mask(self, src, chans):
        m = self.e('ComponentMask', r='r' in chans, g='g' in chans, b='b' in chans, a='a' in chans)
        self.c(src, m, 'Input')
        return m

    def const(self, v):
        return self.e('Constant', r=float(v))

    def const3(self, r, g, b):
        return self.e('Constant3Vector', constant=unreal.LinearColor(r, g, b, 1.0))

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


def world_xy(g, tile_param):
    wp = g.e('WorldPosition')
    return g.div(g.mask(wp, 'rg'), tile_param)


def build_wet_alloy():
    """World-aligned cyber tech floor with wet puddle specular/roughness variation for Lumen reflections."""
    g = G(MAT3L + '/M_KW3L_WetAlloy')
    tile = g.scalar('TileSize', 900.0, 'Tiling')
    uv = world_xy(g, tile)
    alb = g.tex('BaseColorTex', ENV_TEX + '/T_KW_TechFloor_D', uv)
    nrm = g.tex('NormalTex', ENV_TEX + '/T_KW_TechFloor_N', uv, normal=True)

    # Large-scale wet puddle mask from rotated/scaled plaza texture
    puddle_uv = g.mul(uv, g.scalar('PuddleScale', 0.173, 'Wet'))
    puddle_tex = g.tex('PuddleTex', ENV_TEX + '/T_KW_TechPlaza_D', puddle_uv)
    puddle_lum = g.mask(g.un('Desaturation', puddle_tex), 'r')
    # Smoothly sharpen puddle mask around 0.25 -> 0..1 wetness
    wet_raw = g.un('Saturate', g.mul(g.sub(puddle_lum, g.scalar('PuddleThreshold', 0.14, 'Wet')), g.scalar('PuddleContrast', 5.0, 'Wet')))
    wet = g.mul(wet_raw, g.scalar('Wetness', 0.85, 'Wet'))

    tint = g.vec('Tint', col('wetRoad'))
    bright = g.scalar('Brightness', 1.1)
    # Wet puddles slightly darken albedo while becoming mirror-smooth
    albedo_wet_mul = g.lerp(g.const(1.0), g.const(0.68), wet)
    g.out(g.mul(g.mul(alb, tint), g.mul(bright, albedo_wet_mul)), MP.MP_BASE_COLOR)

    flat = g.const3(0, 0, 1)
    # Wet puddles flatten normal slightly for crisp reflections
    n_strength = g.mul(g.scalar('NormalStrength', 0.85), g.lerp(g.const(1.0), g.const(0.35), wet))
    g.out(g.lerp(flat, nrm, n_strength), MP.MP_NORMAL)

    rough = g.lerp(g.scalar('DryRoughness', 0.42, 'Wet'), g.scalar('WetRoughness', 0.08, 'Wet'), wet)
    g.out(rough, MP.MP_ROUGHNESS)
    g.out(g.scalar('Metallic', 0.45), MP.MP_METALLIC)
    g.out(g.lerp(g.const(0.5), g.const(0.85), wet), MP.MP_SPECULAR)

    # Subtle glowing tech pips tinted by EmissiveColor
    pip = g.op('Max', g.sub(alb, g.scalar('PipThreshold', 0.26, 'Glow')), g.const(0.0))
    em_col = g.vec('EmissiveTint', col('cyan'), 'Glow')
    g.out(g.mul(g.mul(pip, em_col), g.scalar('PipGlow', 18.0, 'Glow')), MP.MP_EMISSIVE_COLOR)
    return g.done()


def build_plasma_river():
    """Sunken glowing cyan/teal plasma-coolant liquid canal with scrolling caustics & wet reflections."""
    g = G(MAT3L + '/M_KW3L_PlasmaRiver')
    wp = g.e('WorldPosition')
    xy = g.mask(wp, 'rg')
    t = g.e('Time')

    # Flow along the NW -> SE diagonal (+1, +1)
    uv1 = g.add(g.div(xy, g.const(850.0)), g.mul(t, g.e('Constant2Vector', r=-0.12, g=-0.12)))
    uv2 = g.add(g.div(xy, g.const(520.0)), g.mul(t, g.e('Constant2Vector', r=-0.19, g=-0.07)))
    s1 = g.tex('FlowTexA', ENV_TEX + '/T_KW_TechPlaza_D', uv1)
    s2 = g.tex('FlowTexB', ENV_TEX + '/T_KW_TechFloor_D', uv2)
    n1 = g.tex('FlowNormA', ENV_TEX + '/T_KW_TechPlaza_N', uv1, normal=True)

    l1 = g.mask(g.un('Desaturation', s1), 'r')
    l2 = g.mask(g.un('Desaturation', s2), 'r')
    caustic = g.power(g.un('Saturate', g.mul(g.add(l1, l2), g.const(2.2))), g.const(2.4))

    deep_col = g.vec('DeepColor', lin('#03222E'))
    mid_col = g.vec('MidColor', col('teal'))
    hot_col = g.vec('HotColor', col('plasmaCore'))

    base_c = g.lerp(deep_col, mid_col, g.un('Saturate', g.mul(l1, g.const(2.5))))
    g.out(base_c, MP.MP_BASE_COLOR)
    g.out(g.lerp(g.const3(0, 0, 1), n1, g.const(0.35)), MP.MP_NORMAL)
    g.out(g.const(0.06), MP.MP_ROUGHNESS)
    g.out(g.const(0.15), MP.MP_METALLIC)
    g.out(g.const(0.9), MP.MP_SPECULAR)

    # Pulse + caustic emissive veins
    s = g.e('Sine', period=1.0)
    g.c(g.mul(t, g.const(0.45)), s, 'Input')
    pulse = g.add(g.const(0.9), g.mul(s, g.const(0.15)))
    em_base = g.lerp(g.mul(mid_col, g.const(0.45)), hot_col, caustic)
    g.out(g.mul(g.mul(em_base, g.scalar('EmissiveIntensity', 1.45 * GLOW)), pulse), MP.MP_EMISSIVE_COLOR)
    return g.done()


def build_energy_bridge():
    """Translucent glowing hexagonal/grid energy bridge & river walkway deck."""
    g = G(MAT3L + '/M_KW3L_EnergyBridge',
          blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT,
          shading_model=unreal.MaterialShadingModel.MSM_UNLIT,
          two_sided=True)
    wp = g.e('WorldPosition')
    xy = g.mask(wp, 'rg')
    t = g.e('Time')
    uv = g.div(xy, g.scalar('GridScale', 240.0))
    grid_tex = g.tex('GridTex', ENV_TEX + '/T_KW_TechFloor_D', uv)
    grid_l = g.mask(g.un('Desaturation', grid_tex), 'r')

    # Crisp edge scan sweep along diagonal
    sweep = g.un('Frac', g.sub(g.div(g.add(g.mask(wp, 'r'), g.mask(wp, 'g')), g.const(1800.0)), g.mul(t, g.const(0.35))))
    sweep_band = g.power(sweep, g.const(7.0))

    fres = g.e('Fresnel')
    g.c(g.const(2.2), fres, 'ExponentIn')

    colr = g.vec('Color', col('cyan'))
    em_mask = g.add(g.add(g.const(0.35), g.mul(grid_l, g.const(2.6))), g.add(g.mul(sweep_band, g.const(1.8)), g.mul(fres, g.const(1.2))))
    g.out(g.mul(g.mul(colr, g.scalar('Intensity', 1.35 * GLOW)), em_mask), MP.MP_EMISSIVE_COLOR)

    opac_base = g.scalar('Opacity', 0.34)
    opac = g.un('Saturate', g.add(opac_base, g.mul(grid_l, g.const(0.45))))
    g.out(opac, MP.MP_OPACITY)
    return g.done()


def build_holo_foliage():
    """Glowing translucent energy-shield cyber-foliage canopy & juke-bush material."""
    g = G(MAT3L + '/M_KW3L_HoloFoliage',
          blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT,
          shading_model=unreal.MaterialShadingModel.MSM_UNLIT,
          two_sided=True)
    wp = g.e('WorldPosition')
    t = g.e('Time')
    fres = g.e('Fresnel')
    g.c(g.const(2.4), fres, 'ExponentIn')

    # Animated vertical energy scanlines
    scan = g.un('Frac', g.sub(g.div(g.mask(wp, 'b'), g.const(26.0)), g.mul(t, g.const(0.65))))
    scan_hi = g.power(scan, g.const(5.0))

    c_main = g.vec('PrimaryColor', col('emerald'))
    c_rim = g.vec('RimColor', col('cyan'))
    mixed = g.lerp(c_main, c_rim, fres)
    em = g.mul(mixed, g.mul(g.scalar('Intensity', 1.3 * GLOW), g.add(g.const(0.45), g.add(g.mul(fres, g.const(1.4)), g.mul(scan_hi, g.const(0.7))))))
    g.out(em, MP.MP_EMISSIVE_COLOR)
    g.out(g.un('Saturate', g.add(g.scalar('Opacity', 0.28), g.mul(fres, g.const(0.45)))), MP.MP_OPACITY)
    return g.done()


def build_flicker_sign():
    """Flickering black-market holographic neon sign for Secret Shop alcoves."""
    g = G(MAT3L + '/M_KW3L_FlickerSign',
          blend_mode=unreal.BlendMode.BLEND_ADDITIVE,
          shading_model=unreal.MaterialShadingModel.MSM_UNLIT,
          two_sided=True)
    t = g.e('Time')
    wp = g.e('WorldPosition')
    s1 = g.e('Sine', period=1.0)
    g.c(g.mul(t, g.const(7.3)), s1, 'Input')
    s2 = g.e('Sine', period=1.0)
    g.c(g.mul(t, g.const(19.1)), s2, 'Input')
    # Subtle cyber glitch dip without ever going completely dark
    flicker = g.add(g.const(0.78), g.mul(g.mul(s1, s2), g.const(0.26)))
    scan = g.un('Frac', g.sub(g.div(g.mask(wp, 'b'), g.const(14.0)), g.mul(t, g.const(1.5))))
    scan_l = g.add(g.const(0.65), g.mul(g.power(scan, g.const(4.0)), g.const(0.85)))
    colr = g.vec('Color', col('magenta'))
    g.out(g.mul(g.mul(colr, g.scalar('Intensity', 2.2 * GLOW)), g.mul(flicker, scan_l)), MP.MP_EMISSIVE_COLOR)
    return g.done()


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
    tex.set_editor_property('texture', unreal.load_asset(ENV_TEX + '/T_KW_TechFloor_D'))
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


M_WET = build_wet_alloy()
M_PLASMA = build_plasma_river()
M_BRIDGE = build_energy_bridge()
M_FOLIAGE = build_holo_foliage()
M_FLICKER = build_flicker_sign()
M_FOW = build_fog_of_war()

# Reuse proven existing master materials from /Game/KachiWars/Environment/Materials/
M_METAL = unreal.load_asset(ENV_MAT + '/M_KW_Metal')
M_GLOW = unreal.load_asset(ENV_MAT + '/M_KW_Glow')
M_HOLO = unreal.load_asset(ENV_MAT + '/M_KW_Holo')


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
    for k, v in (textures or {}).items():
        mel.set_material_instance_texture_parameter_value(inst, k, unreal.load_asset(v))
    mel.update_material_instance(inst)
    eal.save_asset(path)
    log('mi', path)
    return inst


# --- Wet-Reflective Surfaces (Lanes, Jungle, Cliffs)
mi('MI_KW3L_WetAlloy_Lane', M_WET,
   {'TileSize': 800, 'DryRoughness': 0.30, 'WetRoughness': 0.06, 'Wetness': 0.92, 'Metallic': 0.60,
    'Brightness': 1.75, 'PipGlow': 20.0, 'PipThreshold': 0.25},
   {'Tint': lin('#223244'), 'EmissiveTint': col('cyan')})

mi('MI_KW3L_WetAlloy_Jungle', M_WET,
   {'TileSize': 1100, 'DryRoughness': 0.44, 'WetRoughness': 0.11, 'Wetness': 0.72, 'Metallic': 0.35,
    'Brightness': 1.55, 'PipGlow': 14.0, 'PipThreshold': 0.30},
   {'Tint': lin('#162A34'), 'EmissiveTint': col('emerald')})

mi('MI_KW3L_WetAlloy_JungleDire', M_WET,
   {'TileSize': 1100, 'DryRoughness': 0.44, 'WetRoughness': 0.11, 'Wetness': 0.74, 'Metallic': 0.40,
    'Brightness': 1.45, 'PipGlow': 16.0, 'PipThreshold': 0.28},
   {'Tint': lin('#241A2E'), 'EmissiveTint': col('direCrimson')})

mi('MI_KW3L_WetAlloy_Cliff', M_WET,
   {'TileSize': 950, 'DryRoughness': 0.35, 'WetRoughness': 0.09, 'Wetness': 0.80, 'Metallic': 0.52,
    'Brightness': 1.65, 'PipGlow': 18.0, 'PipThreshold': 0.28},
   {'Tint': lin('#24384A'), 'EmissiveTint': col('cyan')},
   {'BaseColorTex': ENV_TEX + '/T_KW_TechPlaza_D', 'NormalTex': ENV_TEX + '/T_KW_TechPlaza_N'})

# --- Radiant (SW / Red) Citadel: Clean White Titanium, Warm Gold, Bright Cyan
mi('MI_KW3L_Radiant_Deck', M_WET,
   {'TileSize': 1050, 'DryRoughness': 0.26, 'WetRoughness': 0.08, 'Wetness': 0.65, 'Metallic': 0.32,
    'Brightness': 2.1, 'PipGlow': 32.0, 'PipThreshold': 0.35},
   {'Tint': col('radiantDeck'), 'EmissiveTint': col('radiantCyan')},
   {'BaseColorTex': ENV_TEX + '/T_KW_TechPlaza_D', 'NormalTex': ENV_TEX + '/T_KW_TechPlaza_N'})

mi('MI_KW3L_Radiant_White', M_METAL,
   {'Metallic': 0.28, 'Roughness': 0.24, 'RoughnessVariation': 0.12},
   {'BaseColor': col('radiantWhite')})

mi('MI_KW3L_Radiant_Gold', M_METAL,
   {'Metallic': 0.92, 'Roughness': 0.22, 'RoughnessVariation': 0.10, 'EmissiveStrength': 0.35},
   {'BaseColor': col('radiantTrim'), 'EmissiveColor': col('gold')})

mi('MI_KW3L_Radiant_Glow', M_GLOW,
   {'Intensity': 1.75 * GLOW, 'PulseAmp': 0.16, 'PulseSpeed': 1.4},
   {'Color': col('radiantCyan')})

mi('MI_KW3L_Radiant_TeamGlow', M_GLOW,
   {'Intensity': 1.35 * GLOW, 'PulseAmp': 0.18, 'PulseSpeed': 1.8},
   {'Color': col('gold')})

mi('MI_KW3L_Radiant_Conduit', M_GLOW,
   {'Intensity': 1.55 * GLOW, 'PulseAmp': 0.20, 'PulseSpeed': 2.0, 'FlowAmount': 0.75, 'FlowSpeed': 0.55, 'FlowLength': 1200},
   {'Color': col('radiantCyan')})

# --- Dire (NE / Blue) Citadel: Dark Volcanic Obsidian, Industrial Steel, Glowing Crimson
mi('MI_KW3L_Dire_Deck', M_WET,
   {'TileSize': 1050, 'DryRoughness': 0.32, 'WetRoughness': 0.08, 'Wetness': 0.85, 'Metallic': 0.55,
    'Brightness': 1.55, 'PipGlow': 34.0, 'PipThreshold': 0.24},
   {'Tint': lin('#282236'), 'EmissiveTint': col('direCrimson')},
   {'BaseColorTex': ENV_TEX + '/T_KW_TechBase_D', 'NormalTex': ENV_TEX + '/T_KW_TechBase_N'})

mi('MI_KW3L_Dire_Obsidian', M_METAL,
   {'Metallic': 0.62, 'Roughness': 0.26, 'RoughnessVariation': 0.18},
   {'BaseColor': col('direObsidian')})

mi('MI_KW3L_Dire_Iron', M_METAL,
   {'Metallic': 0.78, 'Roughness': 0.38, 'RoughnessVariation': 0.22},
   {'BaseColor': col('direIron')})

mi('MI_KW3L_Dire_Glow', M_GLOW,
   {'Intensity': 1.35 * GLOW, 'PulseAmp': 0.22, 'PulseSpeed': 1.6},
   {'Color': col('direCrimson')})

mi('MI_KW3L_Dire_TeamGlow', M_GLOW,
   {'Intensity': 1.65 * GLOW, 'PulseAmp': 0.18, 'PulseSpeed': 1.8},
   {'Color': col('direBlue')})

mi('MI_KW3L_Dire_Conduit', M_GLOW,
   {'Intensity': 1.35 * GLOW, 'PulseAmp': 0.22, 'PulseSpeed': 2.0, 'FlowAmount': 0.75, 'FlowSpeed': -0.55, 'FlowLength': 1200},
   {'Color': col('direCrimson')})

# --- Plasma River, Energy Bridges, Foliage, Signs, Orbital Sky
mi('MI_KW3L_PlasmaCoolant', M_PLASMA,
   {'EmissiveIntensity': 0.52 * GLOW},
   {'DeepColor': lin('#021B28'), 'MidColor': lin('#007B8A'), 'HotColor': col('plasmaCore')})

mi('MI_KW3L_EnergyBridge_Cyan', M_BRIDGE,
   {'GridScale': 190.0, 'Intensity': 0.62 * GLOW, 'Opacity': 0.30},
   {'Color': col('cyan')})

mi('MI_KW3L_EnergyDeck_River', M_BRIDGE,
   {'GridScale': 340.0, 'Intensity': 0.22 * GLOW, 'Opacity': 0.12},
   {'Color': lin('#00A8B8')})

mi('MI_KW3L_Foliage_Radiant', M_FOLIAGE,
   {'Intensity': 0.44 * GLOW, 'Opacity': 0.34},
   {'PrimaryColor': lin('#00A878'), 'RimColor': col('cyan')})

mi('MI_KW3L_Foliage_Dire', M_FOLIAGE,
   {'Intensity': 0.44 * GLOW, 'Opacity': 0.34},
   {'PrimaryColor': lin('#7C2AE8'), 'RimColor': col('direCrimson')})

mi('MI_KW3L_SecretShop_Sign', M_FLICKER,
   {'Intensity': 2.2 * GLOW},
   {'Color': col('magenta')})

mi('MI_KW3L_SecretShop_SignCyan', M_FLICKER,
   {'Intensity': 2.0 * GLOW},
   {'Color': col('cyan')})

mi('MI_KW3L_Orbital_Metal', M_METAL,
   {'Metallic': 0.75, 'Roughness': 0.35, 'EmissiveStrength': 0.45},
   {'BaseColor': lin('#142030'), 'EmissiveColor': lin('#163A5C')})

mi('MI_KW3L_Orbital_Glow', M_GLOW,
   {'Intensity': 1.4 * GLOW, 'PulseAmp': 0.12, 'PulseSpeed': 0.4},
   {'Color': col('cyan')})

mi('MI_KW3L_DarkAlloy', M_METAL,
   {'Metallic': 0.72, 'Roughness': 0.32, 'RoughnessVariation': 0.18},
   {'BaseColor': col('darkAlloy')})

mi('MI_KW3L_TreeBark', M_METAL,
   {'Metallic': 0.48, 'Roughness': 0.46, 'RoughnessVariation': 0.25},
   {'BaseColor': lin('#161D26')})

log('DONE m01_materials')
