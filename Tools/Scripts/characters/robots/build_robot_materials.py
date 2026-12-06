"""Step 2: textures + master robot material (team glow) + per-robot material instances, assigned to the meshes.
Usage: kw_run.ps1 py build_robot_materials.py"""
import unreal, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kw_robots_common as C

AT = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary

def import_tex(src, dest_folder, name, kind):
    path = f"{dest_folder}/{name}"
    t = unreal.AssetImportTask()
    t.set_editor_property('filename', src); t.set_editor_property('destination_path', dest_folder)
    t.set_editor_property('destination_name', name); t.set_editor_property('automated', True)
    t.set_editor_property('replace_existing', True); t.set_editor_property('save', False)
    AT.import_asset_tasks([t])
    tex = unreal.load_asset(path)
    if kind == 'Normal':
        tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property('srgb', False)
        tex.set_editor_property('flip_green_channel', True)   # glTF normals are OpenGL (+Y); Unreal expects DirectX
    elif kind == 'RM':
        tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_MASKS)
        tex.set_editor_property('srgb', False)
    C.save(path)
    return tex

# ---------------- textures first ----------------
TEX = {}
for robot, cfg in C.ROBOTS.items():
    TEX[robot] = {k: import_tex(v, f"{cfg['folder']}/Textures", f"T_{robot}_{k}", k) for k, v in cfg['tex'].items()}

# ---------------- master material ----------------
mpath = C.MASTER_MAT
mfolder, mname = mpath.rsplit('/', 1)
# idempotent: keep the asset (so instances / meshes keep their references) and rebuild its graph
mat = unreal.load_asset(mpath) if C.asset_exists(mpath) else AT.create_asset(mname, mfolder, unreal.Material, unreal.MaterialFactoryNew())
MEL.delete_all_material_expressions(mat)
mat.set_editor_property('used_with_skeletal_mesh', True)

def E(cls, x, y, **props):
    e = MEL.create_material_expression(mat, cls, x, y)
    for k, v in props.items(): e.set_editor_property(k, v)
    return e
def link(a, ao, b, bi):
    MEL.connect_material_expressions(a, ao, b, bi)
def scalar(name, val, x, y, group='Robot'):
    return E(unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=val, group=group)
def vector(name, col, x, y, group='Robot'):
    return E(unreal.MaterialExpressionVectorParameter, x, y, parameter_name=name, default_value=unreal.LinearColor(*col), group=group)

default_tex = TEX['MinionRobot']['BaseColor']
base = E(unreal.MaterialExpressionTextureSampleParameter2D, -1600, -200, parameter_name='BaseColorTex', group='Textures')
if default_tex: base.set_editor_property('texture', default_tex)
tint = vector('BaseTint', (1, 1, 1, 1), -1600, 50)
base_t = E(unreal.MaterialExpressionMultiply, -1300, -150); link(base, 'RGB', base_t, 'A'); link(tint, '', base_t, 'B')

# ---- glow mask = smoothstep(MaskLow, MaskHigh, chroma * value) on the albedo ----
r = E(unreal.MaterialExpressionComponentMask, -1300, 200, r=True, g=False, b=False, a=False); link(base, 'RGB', r, '')
g = E(unreal.MaterialExpressionComponentMask, -1300, 280, r=False, g=True, b=False, a=False); link(base, 'RGB', g, '')
b = E(unreal.MaterialExpressionComponentMask, -1300, 360, r=False, g=False, b=True, a=False); link(base, 'RGB', b, '')
mx1 = E(unreal.MaterialExpressionMax, -1150, 220); link(r, '', mx1, 'A'); link(g, '', mx1, 'B')
mx = E(unreal.MaterialExpressionMax, -1000, 240); link(mx1, '', mx, 'A'); link(b, '', mx, 'B')
mn1 = E(unreal.MaterialExpressionMin, -1150, 340); link(r, '', mn1, 'A'); link(g, '', mn1, 'B')
mn = E(unreal.MaterialExpressionMin, -1000, 360); link(mn1, '', mn, 'A'); link(b, '', mn, 'B')
chroma = E(unreal.MaterialExpressionSubtract, -850, 300); link(mx, '', chroma, 'A'); link(mn, '', chroma, 'B')
cv = E(unreal.MaterialExpressionMultiply, -700, 300); link(chroma, '', cv, 'A'); link(mx, '', cv, 'B')
mlow = scalar('MaskLow', 0.25, -850, 450, 'Glow'); mhigh = scalar('MaskHigh', 0.5, -850, 530, 'Glow')
num = E(unreal.MaterialExpressionSubtract, -550, 330); link(cv, '', num, 'A'); link(mlow, '', num, 'B')
den = E(unreal.MaterialExpressionSubtract, -550, 450); link(mhigh, '', den, 'A'); link(mlow, '', den, 'B')
div = E(unreal.MaterialExpressionDivide, -420, 380); link(num, '', div, 'A'); link(den, '', div, 'B')
mask = E(unreal.MaterialExpressionSaturate, -300, 380); link(div, '', mask, '')

team = vector('TeamColor', (0.62, 0.008, 0.01, 1), -700, 650, 'Glow')        # #CF151A (linear)
glow_i = scalar('GlowIntensity', 8.0, -700, 750, 'Glow')
boost = scalar('GlowBoost', 0.0, -700, 830, 'Glow')         # driven by the attack anim curve (material curve)
rim_i = scalar('RimIntensity', 0.35, -700, 910, 'Glow')
rim_e = scalar('RimExponent', 3.0, -700, 990, 'Glow')
flash = scalar('HitFlash', 0.0, -700, 1070, 'Glow')        # gameplay: 0..1 white hit flash
tint_amt = scalar('TeamTintAlbedo', 0.85, -700, 560, 'Glow')

# albedo: recolor the glow regions toward the team colour
lum_team = E(unreal.MaterialExpressionMultiply, -450, 560); link(team, '', lum_team, 'A'); link(mx, '', lum_team, 'B')
mt = E(unreal.MaterialExpressionMultiply, -300, 520); link(mask, '', mt, 'A'); link(tint_amt, '', mt, 'B')
base_final = E(unreal.MaterialExpressionLinearInterpolate, -150, -100); link(base_t, '', base_final, 'A'); link(lum_team, '', base_final, 'B'); link(mt, '', base_final, 'Alpha')

# emissive = mask*team*glow*(1+3*boost) + fresnel*team*rim*(1+2*boost) + flash
three = E(unreal.MaterialExpressionConstant, -550, 900, r=3.0)
b3 = E(unreal.MaterialExpressionMultiply, -450, 850); link(boost, '', b3, 'A'); link(three, '', b3, 'B')
one = E(unreal.MaterialExpressionConstant, -550, 980, r=1.0)
b1 = E(unreal.MaterialExpressionAdd, -350, 850); link(one, '', b1, 'A'); link(b3, '', b1, 'B')
e1 = E(unreal.MaterialExpressionMultiply, -250, 650); link(mask, '', e1, 'A'); link(team, '', e1, 'B')
e2 = E(unreal.MaterialExpressionMultiply, -100, 650); link(e1, '', e2, 'A'); link(glow_i, '', e2, 'B')
e3 = E(unreal.MaterialExpressionMultiply, 50, 650); link(e2, '', e3, 'A'); link(b1, '', e3, 'B')
fres = E(unreal.MaterialExpressionFresnel, -450, 1050); link(rim_e, '', fres, 'ExponentIn')
f1 = E(unreal.MaterialExpressionMultiply, -250, 1000); link(fres, '', f1, 'A'); link(team, '', f1, 'B')
f2 = E(unreal.MaterialExpressionMultiply, -100, 1000); link(f1, '', f2, 'A'); link(rim_i, '', f2, 'B')
f3 = E(unreal.MaterialExpressionMultiply, 50, 1000); link(f2, '', f3, 'A'); link(b1, '', f3, 'B')
flash_col = E(unreal.MaterialExpressionConstant3Vector, -250, 1150, constant=unreal.LinearColor(4.0, 3.6, 3.2, 1))
fl = E(unreal.MaterialExpressionMultiply, -100, 1150); link(flash, '', fl, 'A'); link(flash_col, '', fl, 'B')
s1 = E(unreal.MaterialExpressionAdd, 200, 700); link(e3, '', s1, 'A'); link(f3, '', s1, 'B')
s2 = E(unreal.MaterialExpressionAdd, 350, 750); link(s1, '', s2, 'A'); link(fl, '', s2, 'B')

# roughness / metallic: RM map (glTF: G=roughness, B=metallic) or derived from albedo luminance
use_rm = E(unreal.MaterialExpressionStaticSwitchParameter, -150, 150, parameter_name='UseRMTexture', default_value=False, group='Textures')
rm = E(unreal.MaterialExpressionTextureSampleParameter2D, -700, 100, parameter_name='RMTex', group='Textures',
       sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
rm.set_editor_property('texture', TEX['MinionRobot']['RM'])
rough_mul = scalar('RoughnessScale', 1.0, -700, -20)
rr = E(unreal.MaterialExpressionMultiply, -450, 60); link(rm, 'G', rr, 'A'); link(rough_mul, '', rr, 'B')
rough_min = scalar('RoughnessMin', 0.28, -1000, 0); rough_max = scalar('RoughnessMax', 0.62, -1000, 80)
lumdot = E(unreal.MaterialExpressionDotProduct, -1000, -100)
lumc = E(unreal.MaterialExpressionConstant3Vector, -1150, -60, constant=unreal.LinearColor(0.3, 0.59, 0.11, 1))
link(base, 'RGB', lumdot, 'A'); link(lumc, '', lumdot, 'B')
lum_sat = E(unreal.MaterialExpressionSaturate, -880, -100); link(lumdot, '', lum_sat, '')
r_der = E(unreal.MaterialExpressionLinearInterpolate, -450, 200); link(rough_max, '', r_der, 'A'); link(rough_min, '', r_der, 'B'); link(lum_sat, '', r_der, 'Alpha')
link(rr, '', use_rm, 'True'); link(r_der, '', use_rm, 'False')
use_rm_m = E(unreal.MaterialExpressionStaticSwitchParameter, -150, 300, parameter_name='UseRMTexture', default_value=False, group='Textures')
metal = scalar('Metallic', 0.75, -450, 300)
mm = E(unreal.MaterialExpressionMultiply, -300, 260); link(rm, 'B', mm, 'A'); link(metal, '', mm, 'B')
link(mm, '', use_rm_m, 'True'); link(metal, '', use_rm_m, 'False')
# metal is less metallic where it glows
inv = E(unreal.MaterialExpressionOneMinus, -150, 400); link(mask, '', inv, '')
metal_f = E(unreal.MaterialExpressionMultiply, 0, 320); link(use_rm_m, '', metal_f, 'A'); link(inv, '', metal_f, 'B')

use_n = E(unreal.MaterialExpressionStaticSwitchParameter, -150, 500, parameter_name='UseNormalTex', default_value=False, group='Textures')
ntex = E(unreal.MaterialExpressionTextureSampleParameter2D, -450, 450, parameter_name='NormalTex', group='Textures',
         sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
nflat = E(unreal.MaterialExpressionConstant3Vector, -450, 600, constant=unreal.LinearColor(0, 0, 1, 1))
ntex.set_editor_property('texture', TEX['MinionRobot']['Normal'])
link(ntex, 'RGB', use_n, 'True'); link(nflat, '', use_n, 'False')

MEL.connect_material_property(base_final, '', unreal.MaterialProperty.MP_BASE_COLOR)
MEL.connect_material_property(use_rm, '', unreal.MaterialProperty.MP_ROUGHNESS)
MEL.connect_material_property(metal_f, '', unreal.MaterialProperty.MP_METALLIC)
MEL.connect_material_property(use_n, '', unreal.MaterialProperty.MP_NORMAL)
MEL.connect_material_property(s2, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
MEL.recompile_material(mat)
C.save(mpath)
C.log('master material', mpath)

# ---------------- per robot ----------------
inst = {
    'MinionRobot': dict(scalars={'MaskLow': 0.22, 'MaskHigh': 0.5, 'GlowIntensity': 16.0, 'RimIntensity': 0.45, 'Metallic': 1.0, 'RoughnessScale': 0.9},
                        switches={'UseRMTexture': True, 'UseNormalTex': True}),
    'GpuMonster': dict(scalars={'MaskLow': 0.2, 'MaskHigh': 0.38, 'GlowIntensity': 10.0, 'RimIntensity': 0.45, 'Metallic': 0.8,
                                'RoughnessMin': 0.25, 'RoughnessMax': 0.55, 'TeamTintAlbedo': 0.45},
                       switches={'UseRMTexture': False, 'UseNormalTex': False}),
}
for robot, cfg in C.ROBOTS.items():
    folder = cfg['folder']
    texf = f"{folder}/Textures"
    texs = TEX[robot]
    mi_path = f"{folder}/Materials/MI_{robot}"
    mi = unreal.load_asset(mi_path) if C.asset_exists(mi_path) else AT.create_asset(f"MI_{robot}", f"{folder}/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, mat)
    MEL.set_material_instance_texture_parameter_value(mi, 'BaseColorTex', texs['BaseColor'])
    if 'RM' in texs: MEL.set_material_instance_texture_parameter_value(mi, 'RMTex', texs['RM'])
    if 'Normal' in texs: MEL.set_material_instance_texture_parameter_value(mi, 'NormalTex', texs['Normal'])
    for k, v in inst[robot]['scalars'].items(): MEL.set_material_instance_scalar_parameter_value(mi, k, v)
    for k, v in inst[robot]['switches'].items(): MEL.set_material_instance_static_switch_parameter_value(mi, k, v)
    MEL.update_material_instance(mi)
    C.save(mi_path)
    mesh = unreal.load_asset(f"{folder}/SKM_{robot}")
    if mesh:
        mats = []
        for sm in mesh.get_editor_property('materials'):
            sm.set_editor_property('material_interface', mi)
            mats.append(sm)
        mesh.set_editor_property('materials', mats)
        C.log('mesh material now', mesh.get_editor_property('materials')[0].get_editor_property('material_interface').get_path_name())
        C.save(f"{folder}/SKM_{robot}")
    C.log('material instance', mi_path, 'slots', len(mats) if mesh else 0)
C.log('DONE materials')
