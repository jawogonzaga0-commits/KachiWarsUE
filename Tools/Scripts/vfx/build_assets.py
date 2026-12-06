"""Kachi Wars VFX — import procedural textures/meshes and build master materials + instances.

Run:  kw_run.ps1 py <this file>
Inputs: Tools/Scripts/vfx/textures/*.png (gen_textures.py), Tools/Scripts/vfx/meshes/*.obj (gen_meshes.py)
Outputs: /Game/KachiWars/VFX/{Textures,Meshes,Materials}
Idempotent: re-imports (replace) and rebuilds master materials from scratch.
"""
import os
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = "/Game/KachiWars/VFX"
TEX = f"{ROOT}/Textures"
MESH = f"{ROOT}/Meshes"
MAT = f"{ROOT}/Materials"
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()

TILING = {"T_KW_Noise", "T_KW_Hex"}


def log(*a):
    print("[kwvfx]", *a)


# ------------------------------------------------------------------ import
def import_files(folder, dest, ext):
    tasks = []
    for f in sorted(os.listdir(folder)):
        if not f.lower().endswith(ext):
            continue
        t = unreal.AssetImportTask()
        t.filename = os.path.join(folder, f)
        t.destination_path = dest
        t.destination_name = os.path.splitext(f)[0]
        t.replace_existing = True
        t.automated = True
        t.save = False
        tasks.append(t)
    AT.import_asset_tasks(tasks)
    return [os.path.splitext(os.path.basename(t.filename))[0] for t in tasks]


def setup_textures():
    names = import_files(os.path.join(HERE, "textures"), TEX, ".png")
    for n in names:
        p = f"{TEX}/{n}"
        t = unreal.load_asset(p)
        if not t:
            log("texture import failed", p); continue
        t.set_editor_property("srgb", False)
        t.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_EFFECTS)
        if n not in TILING:
            t.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
            t.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
        EAL.save_asset(p)
    log("textures", names)


def setup_meshes():
    names = import_files(os.path.join(HERE, "meshes"), MESH, ".obj")
    for n in names:
        p = f"{MESH}/{n}"
        m = unreal.load_asset(p)
        if not isinstance(m, unreal.StaticMesh):
            log("mesh import failed / unexpected", p, m); continue
        try:
            ns = m.get_editor_property("nanite_settings")
            ns.set_editor_property("enabled", False)
            m.set_editor_property("nanite_settings", ns)
        except Exception as e:
            log("nanite", e)
        try:
            bs = m.get_editor_property("body_setup")
            if bs:
                bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
        except Exception as e:
            pass
        b = m.get_bounding_box()
        log("mesh", n, "bounds", b.min, b.max)
        EAL.save_asset(p)
    # drop any materials the OBJ importer may have created next to the meshes
    for a in EAL.list_assets(MESH, recursive=False):
        o = unreal.load_asset(a)
        if isinstance(o, (unreal.Material, unreal.MaterialInstance)):
            EAL.delete_asset(a)


# ------------------------------------------------------------------ materials
def new_material(name):
    """Create, or clear and reuse (keeps references from instances/systems intact)."""
    p = f"{MAT}/{name}"
    if EAL.does_asset_exist(p):
        m = unreal.load_asset(p)
        MEL.delete_all_material_expressions(m)
        return m
    return AT.create_asset(name, MAT, unreal.Material, unreal.MaterialFactoryNew())


def niagara_usage(m):
    for prop in ("used_with_niagara_sprites", "used_with_niagara_ribbons", "used_with_niagara_mesh_particles"):
        try:
            m.set_editor_property(prop, True)
        except Exception as e:
            log("usage", prop, e)


class G:
    """Tiny graph helper."""

    def __init__(self, m):
        self.m = m
        self.y = 0

    def e(self, cls, x=-900, **props):
        ex = MEL.create_material_expression(self.m, cls, x, self.y)
        self.y += 90
        for k, v in props.items():
            ex.set_editor_property(k, v)
        return ex

    def scalar(self, name, default):
        return self.e(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=default)

    def vector(self, name, default):
        return self.e(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=default)

    def texobj(self, name, tex):
        return self.e(unreal.MaterialExpressionTextureObjectParameter, parameter_name=name, texture=unreal.load_asset(tex))

    def custom(self, code, inputs, out_type, x=-300):
        c = MEL.create_material_expression(self.m, unreal.MaterialExpressionCustom, x, 0)
        c.set_editor_property("code", code)
        c.set_editor_property("output_type", out_type)
        ins = []
        for n, _ in inputs:
            ci = unreal.CustomInput()
            ci.set_editor_property("input_name", n)
            ins.append(ci)
        c.set_editor_property("inputs", ins)
        for n, (src, out) in inputs:
            ok = MEL.connect_material_expressions(src, out, c, n)
            if not ok:
                log("connect failed", n, out)
        return c


COMMON_SAMPLE = r"""
float2 uv = UV;
float ang = RotSpeed * T + PR * 6.2831 * RandRot;
float sn = sin(ang), cs = cos(ang);
float2 dd = (uv - 0.5) / max(UVScale, 0.01);
uv = float2(dd.x * cs - dd.y * sn, dd.x * sn + dd.y * cs) + 0.5;
float2 nuv = UV * NoiseScale + float2(0.37, 0.21) * NoisePan * T + PR * 3.17;
float n = Texture2DSample(Noise, NoiseSampler, nuv).r;
uv += (n - 0.5) * NoiseAmt;
float4 smp;
if (Grid > 0.5)
{
    float frames = Grid * Grid;
    float f = saturate(RT * FlipRate) * (frames - 1);
    float f0 = floor(f);
    float fl = f - f0;
    float f1 = min(f0 + 1, frames - 1);
    float2 cuv = clamp(uv, 0.002, 0.998) / Grid;
    float2 o0 = float2(fmod(f0, Grid), floor(f0 / Grid)) / Grid;
    float2 o1 = float2(fmod(f1, Grid), floor(f1 / Grid)) / Grid;
    smp = lerp(Texture2DSample(Tex, TexSampler, cuv + o0), Texture2DSample(Tex, TexSampler, cuv + o1), fl);
}
else
{
    smp = Texture2DSample(Tex, TexSampler, uv);
}
float inside = step(0.0, uv.x) * step(uv.x, 1.0) * step(0.0, uv.y) * step(uv.y, 1.0);
smp *= inside;
"""

ADD_CODE = COMMON_SAMPLE + r"""
float a = PA;
float m = 0;
if (Mode < 0.5)
{
    m = smp.r * lerp(1, n * 1.7, NoiseMul);
}
else if (Mode < 1.5)
{
    float u = lerp(UV.x, 1 - UV.x, FlipU);
    float across = pow(saturate(1 - abs(UV.y * 2 - 1)), AcrossPow);
    float along = pow(saturate(1 - u), TailPow) * saturate(u * 25);
    float streak = Texture2DSample(Noise, NoiseSampler, float2(UV.x * NoiseScale - T * NoisePan, UV.y * 0.35 + PR)).r;
    m = across * along * lerp(1, streak * 1.8, NoiseMul);
}
else
{
    float p = Texture2DSample(Tex, TexSampler, UV * Tiling + float2(PanU, PanV) * T).r;
    float vf = pow(saturate(sin(saturate(UV.y) * 3.14159)), 1.5);
    float vt = saturate(1 - UV.y);
    m = (FR * RimAmt + p * PatternAmt + PatternBase) * lerp(1, vf, VFade) * lerp(1, vt, VTop);
    m *= lerp(1, n * 1.7, NoiseMul);
}
float th = (1 - a) * Erode;
m = saturate((m - th) / max(1 - th, 0.05));
float fade = lerp(a, 1, Erode);
float3 col = PC.rgb * m + pow(saturate(m), HotPower) * HotCore * (normalize(PC.rgb + 0.001) * 0.35 + 0.65);
return col * fade * Intensity * DF;
"""

TRANS_CODE = COMMON_SAMPLE + r"""
float a = PA;
float dens = (UseA > 0.5) ? smp.a : smp.r;
float light = (UseA > 0.5) ? smp.g : 1.0;
dens *= lerp(1, n * 1.7, NoiseMul);
float th = (1 - a) * Erode;
dens = saturate((dens - th) / max(1 - th, 0.05));
float fade = lerp(a, 1, Erode);
float3 col = PC.rgb * lerp(Shade, 1.0, light) * Intensity;
float heat = (UseA > 0.5) ? smp.r : 0.0;
col += GlowColor.rgb * pow(saturate(heat * a), 2.0) * GlowAmt;
float op = saturate(dens * Opacity) * fade * DF;
return float4(col, op);
"""

DEBRIS_CODE = r"""
float n = Texture2DSample(Noise, NoiseSampler, UV * 2.0 + PR).r;
return PC.rgb * (0.55 + 0.6 * n);
"""
DEBRIS_EMIS = r"""
float n = Texture2DSample(Noise2, Noise2Sampler, UV * 3.0 + PR * 1.7).g;
float cool = saturate(1 - RT * CoolRate);
return EmberColor.rgb * pow(saturate(n * 1.4), 4.0) * EmberAmt * cool * cool;
"""


def common_inputs(g, tex_default, extra_scalars):
    uv = g.e(unreal.MaterialExpressionTextureCoordinate)
    pc = g.e(unreal.MaterialExpressionParticleColor)
    rt = g.e(unreal.MaterialExpressionParticleRelativeTime)
    pr = g.e(unreal.MaterialExpressionParticleRandom)
    t = g.e(unreal.MaterialExpressionTime)
    tex = g.texobj("Tex", tex_default)
    noise = g.texobj("Noise", f"{TEX}/T_KW_Noise")
    df_dist = g.scalar("DepthFade", 40.0)
    df = g.e(unreal.MaterialExpressionDepthFade)
    MEL.connect_material_expressions(df_dist, "", df, "FadeDistance")
    ins = [("UV", (uv, "")), ("PC", (pc, "")), ("PA", (pc, "A")), ("RT", (rt, "")), ("PR", (pr, "")),
           ("T", (t, "")), ("Tex", (tex, "")), ("Noise", (noise, "")), ("DF", (df, ""))]
    for name, dv in [("RotSpeed", 0.0), ("RandRot", 0.0), ("UVScale", 1.0), ("NoiseScale", 1.0), ("NoisePan", 0.0),
                     ("NoiseAmt", 0.0), ("NoiseMul", 0.0), ("Grid", 0.0), ("FlipRate", 1.0), ("Erode", 0.0),
                     ("Intensity", 4.0)] + extra_scalars:
        ins.append((name, (g.scalar(name, dv), "")))
    return ins


def build_add_master():
    m = new_material("M_KW_FX_Add")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    niagara_usage(m)
    g = G(m)
    ins = common_inputs(g, f"{TEX}/T_KW_Glow", [
        ("Mode", 0.0), ("HotCore", 1.0), ("HotPower", 4.0), ("FlipU", 0.0), ("AcrossPow", 1.5), ("TailPow", 1.0),
        ("Tiling", 1.0), ("PanU", 0.0), ("PanV", 0.0), ("RimAmt", 1.0), ("PatternAmt", 0.0), ("PatternBase", 0.0),
        ("VFade", 0.0), ("VTop", 0.0)])
    fr_exp = g.scalar("FresnelExp", 3.0)
    fr = g.e(unreal.MaterialExpressionFresnel)
    MEL.connect_material_expressions(fr_exp, "", fr, "ExponentIn")
    ins.append(("FR", (fr, "")))
    c = g.custom(ADD_CODE, ins, unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(m)
    EAL.save_asset(f"{MAT}/M_KW_FX_Add")


def build_trans_master():
    m = new_material("M_KW_FX_Trans")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    niagara_usage(m)
    g = G(m)
    ins = common_inputs(g, f"{TEX}/T_KW_Smoke_4x4", [("UseA", 1.0), ("Shade", 0.45), ("Opacity", 1.0), ("GlowAmt", 0.0)])
    ins.append(("GlowColor", (g.vector("GlowColor", unreal.LinearColor(4.0, 1.2, 0.2, 1)), "")))
    c = g.custom(TRANS_CODE, ins, unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    rgb = g.e(unreal.MaterialExpressionComponentMask, x=-100, r=True, g=True, b=True, a=False)
    al = g.e(unreal.MaterialExpressionComponentMask, x=-100, r=False, g=False, b=False, a=True)
    MEL.connect_material_expressions(c, "", rgb, "")
    MEL.connect_material_expressions(c, "", al, "")
    MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(al, "", unreal.MaterialProperty.MP_OPACITY)
    MEL.recompile_material(m)
    EAL.save_asset(f"{MAT}/M_KW_FX_Trans")


def build_debris_master():
    m = new_material("M_KW_FX_Debris")
    niagara_usage(m)
    g = G(m)
    uv = g.e(unreal.MaterialExpressionTextureCoordinate)
    pc = g.e(unreal.MaterialExpressionParticleColor)
    pr = g.e(unreal.MaterialExpressionParticleRandom)
    rt = g.e(unreal.MaterialExpressionParticleRelativeTime)
    noise = g.texobj("Noise", f"{TEX}/T_KW_Noise")
    c = g.custom(DEBRIS_CODE, [("UV", (uv, "")), ("PC", (pc, "")), ("PR", (pr, "")), ("Noise", (noise, ""))],
                 unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ec = g.vector("EmberColor", unreal.LinearColor(6.0, 1.6, 0.3, 1))
    ea = g.scalar("EmberAmt", 1.0)
    cr = g.scalar("CoolRate", 1.0)
    noise2 = g.texobj("Noise2", f"{TEX}/T_KW_Noise")
    e = g.custom(DEBRIS_EMIS,
                 [("UV", (uv, "")), ("PR", (pr, "")), ("RT", (rt, "")), ("Noise2", (noise2, "")),
                  ("EmberColor", (ec, "")), ("EmberAmt", (ea, "")), ("CoolRate", (cr, ""))],
                 unreal.CustomMaterialOutputType.CMOT_FLOAT3, x=-300)
    rough = g.scalar("Roughness", 0.85)
    MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(e, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.recompile_material(m)
    EAL.save_asset(f"{MAT}/M_KW_FX_Debris")


def build_decal_master():
    m = new_material("M_KW_FX_DecalScorch")
    m.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    g = G(m)
    tex = g.e(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name="Tex",
              texture=unreal.load_asset(f"{TEX}/T_KW_Scorch"))
    dc = None
    for cls in ("MaterialExpressionDecalColor",):
        if hasattr(unreal, cls):
            dc = g.e(getattr(unreal, cls))
    code = r"""
float a = DA;
float3 base = lerp(float3(0.06, 0.05, 0.045), float3(0.015, 0.012, 0.01), S.b);
return float4(base, saturate(S.a * a * Darkness));
"""
    ins = [("S", (tex, "RGBA"))]
    if dc:
        ins.append(("DA", (dc, "A")))
    else:
        one = g.e(unreal.MaterialExpressionConstant, r=1.0)
        ins.append(("DA", (one, "")))
    ins.append(("Darkness", (g.scalar("Darkness", 0.9), "")))
    c = g.custom(code, ins, unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    rgb = g.e(unreal.MaterialExpressionComponentMask, x=-100, r=True, g=True, b=True, a=False)
    al = g.e(unreal.MaterialExpressionComponentMask, x=-100, r=False, g=False, b=False, a=True)
    MEL.connect_material_expressions(c, "", rgb, "")
    MEL.connect_material_expressions(c, "", al, "")
    MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(al, "", unreal.MaterialProperty.MP_OPACITY)
    rough = g.e(unreal.MaterialExpressionConstant, r=0.95)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.recompile_material(m)
    EAL.save_asset(f"{MAT}/M_KW_FX_DecalScorch")
    log("decal color node:", bool(dc))


# ------------------------------------------------------------------ instances
def mi(name, parent, scalars=None, textures=None, vectors=None):
    p = f"{MAT}/{name}"
    if EAL.does_asset_exist(p):
        inst = unreal.load_asset(p)
        MEL.clear_all_material_instance_parameters(inst)
    else:
        inst = AT.create_asset(name, MAT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    inst.set_editor_property("parent", unreal.load_asset(f"{MAT}/{parent}"))
    for k, v in (scalars or {}).items():
        MEL.set_material_instance_scalar_parameter_value(inst, k, float(v))
    for k, v in (textures or {}).items():
        MEL.set_material_instance_texture_parameter_value(inst, k, unreal.load_asset(f"{TEX}/{v}"))
    for k, v in (vectors or {}).items():
        MEL.set_material_instance_vector_parameter_value(inst, k, unreal.LinearColor(*v))
    MEL.update_material_instance(inst)
    EAL.save_asset(p)


INSTANCES = [
    # additive sprites / flat meshes (Mode 0)
    ("MI_KW_Glow", "M_KW_FX_Add", {"Intensity": 3, "HotCore": 1.5, "DepthFade": 60}, {"Tex": "T_KW_Glow"}),
    ("MI_KW_Spark", "M_KW_FX_Add", {"Intensity": 6, "HotCore": 2.0, "HotPower": 2, "DepthFade": 10}, {"Tex": "T_KW_Spark"}),
    ("MI_KW_Flare", "M_KW_FX_Add", {"Intensity": 5, "HotCore": 2.0, "DepthFade": 30, "RandRot": 1}, {"Tex": "T_KW_Flare"}),
    ("MI_KW_Ring", "M_KW_FX_Add", {"Intensity": 4, "HotCore": 1.0, "HotPower": 3, "DepthFade": 8}, {"Tex": "T_KW_Ring"}),
    ("MI_KW_Shock", "M_KW_FX_Add", {"Intensity": 4, "HotCore": 1.2, "HotPower": 3, "NoiseMul": 0.6, "NoiseScale": 1.5,
                                    "Erode": 0.6, "DepthFade": 8, "RandRot": 1}, {"Tex": "T_KW_Shock"}),
    ("MI_KW_Slash", "M_KW_FX_Add", {"Intensity": 5, "HotCore": 2.0, "HotPower": 3, "NoiseMul": 0.4, "NoiseScale": 2.0,
                                    "Erode": 0.5, "DepthFade": 10}, {"Tex": "T_KW_Slash"}),
    ("MI_KW_Swirl", "M_KW_FX_Add", {"Intensity": 4, "HotCore": 1.0, "RotSpeed": -4, "NoiseMul": 0.5, "Erode": 0.4,
                                    "DepthFade": 10}, {"Tex": "T_KW_Swirl"}),
    ("MI_KW_Rune", "M_KW_FX_Add", {"Intensity": 4, "HotCore": 0.8, "HotPower": 3, "RotSpeed": 0.6, "DepthFade": 5},
     {"Tex": "T_KW_RuneCircle"}),
    ("MI_KW_RuneRev", "M_KW_FX_Add", {"Intensity": 4, "HotCore": 0.8, "HotPower": 3, "RotSpeed": -0.9, "DepthFade": 5,
                                      "UVScale": 1.0}, {"Tex": "T_KW_RuneCircle"}),
    ("MI_KW_Chevrons", "M_KW_FX_Add", {"Intensity": 5, "HotCore": 1.0, "DepthFade": 5}, {"Tex": "T_KW_Chevrons"}),
    ("MI_KW_Plus", "M_KW_FX_Add", {"Intensity": 4, "HotCore": 1.0, "DepthFade": 10}, {"Tex": "T_KW_Plus"}),
    ("MI_KW_FireAdd", "M_KW_FX_Add", {"Intensity": 5, "HotCore": 2.5, "HotPower": 2.5, "Grid": 4, "DepthFade": 60,
                                      "RandRot": 1}, {"Tex": "T_KW_Fire_4x4"}),
    ("MI_KW_CrackGlow", "M_KW_FX_Add", {"Intensity": 6, "HotCore": 1.5, "HotPower": 3, "DepthFade": 3, "Erode": 0.7,
                                        "RandRot": 1}, {"Tex": "T_KW_Scorch"}),
    ("MI_KW_GroundGlow", "M_KW_FX_Add", {"Intensity": 2, "HotCore": 0.3, "DepthFade": 3}, {"Tex": "T_KW_Glow"}),
    # ribbons (Mode 1)
    ("MI_KW_Trail", "M_KW_FX_Add", {"Mode": 1, "Intensity": 5, "HotCore": 1.5, "HotPower": 3, "NoiseMul": 0.5,
                                    "NoiseScale": 2.0, "NoisePan": 2.0, "TailPow": 1.2, "AcrossPow": 1.2, "DepthFade": 5}, {}),
    ("MI_KW_TrailSoft", "M_KW_FX_Add", {"Mode": 1, "Intensity": 3, "HotCore": 0.5, "NoiseMul": 0.8, "NoiseScale": 3.0,
                                        "NoisePan": 3.0, "TailPow": 0.8, "AcrossPow": 2.5, "DepthFade": 5}, {}),
    # meshes (Mode 2)
    ("MI_KW_Fresnel", "M_KW_FX_Add", {"Mode": 2, "Intensity": 4, "RimAmt": 1.2, "FresnelExp": 2.5, "NoiseMul": 0.5,
                                      "NoiseScale": 1.5, "NoisePan": 0.5, "Erode": 0.3, "HotCore": 0.8, "DepthFade": 30}, {}),
    ("MI_KW_HexShield", "M_KW_FX_Add", {"Mode": 2, "Intensity": 4, "RimAmt": 1.0, "FresnelExp": 2.0, "PatternAmt": 0.7,
                                        "Tiling": 4, "PanV": 0.05, "NoiseMul": 0.3, "NoisePan": 0.3, "HotCore": 0.6,
                                        "DepthFade": 40}, {"Tex": "T_KW_Hex"}),
    ("MI_KW_Wind", "M_KW_FX_Add", {"Mode": 2, "Intensity": 2.0, "RimAmt": 0.25, "FresnelExp": 1.5, "PatternAmt": 1.5,
                                   "Tiling": 3, "PanU": 1.6, "PanV": -0.4, "VFade": 1.0, "NoiseMul": 1.0, "NoiseScale": 2,
                                   "NoisePan": 1.0, "Erode": 0.75, "HotCore": 0.5, "DepthFade": 20}, {"Tex": "T_KW_Noise"}),
    ("MI_KW_ShockMesh", "M_KW_FX_Add", {"Mode": 2, "Intensity": 2.5, "RimAmt": 0.5, "FresnelExp": 1.0, "PatternAmt": 1.0,
                                        "PatternBase": 0.15, "Tiling": 1.5, "PanV": -1.5, "VFade": 1.0, "NoiseMul": 0.6,
                                        "NoiseScale": 2, "NoisePan": 1.5, "Erode": 0.6, "HotCore": 1.2, "DepthFade": 10},
     {"Tex": "T_KW_Noise"}),
    ("MI_KW_Beam", "M_KW_FX_Add", {"Mode": 2, "Intensity": 4, "RimAmt": 0.4, "FresnelExp": 0.8, "PatternAmt": 0.9,
                                   "PatternBase": 0.3, "Tiling": 1, "PanV": -2.0, "VFade": 0.0, "VTop": 1.0,
                                   "NoiseMul": 0.5, "NoisePan": 2.0, "Erode": 0.5, "HotCore": 1.5, "DepthFade": 30},
     {"Tex": "T_KW_Noise"}),
    # translucent
    ("MI_KW_Smoke", "M_KW_FX_Trans", {"Intensity": 1.0, "Shade": 0.35, "Opacity": 0.85, "UseA": 1, "Grid": 4,
                                      "DepthFade": 80, "RandRot": 1, "Erode": 0.5, "UVScale": 1.15}, {"Tex": "T_KW_Smoke_4x4"}),
    ("MI_KW_FireSmoke", "M_KW_FX_Trans", {"Intensity": 1.0, "Shade": 0.25, "Opacity": 0.9, "UseA": 1, "Grid": 4,
                                          "DepthFade": 80, "RandRot": 1, "Erode": 0.4, "GlowAmt": 1.5},
     {"Tex": "T_KW_Fire_4x4"}),
    ("MI_KW_Dust", "M_KW_FX_Trans", {"Intensity": 1.0, "Shade": 1.0, "Opacity": 0.6, "UseA": 0, "NoiseMul": 0.8,
                                     "NoiseScale": 1.2, "Erode": 0.6, "DepthFade": 60, "RandRot": 1}, {"Tex": "T_KW_Glow"}),
    ("MI_KW_DarkDisc", "M_KW_FX_Trans", {"Intensity": 0.0, "Shade": 1.0, "Opacity": 0.8, "UseA": 0, "DepthFade": 3},
     {"Tex": "T_KW_Glow"}),
    # lit debris
    ("MI_KW_Rock", "M_KW_FX_Debris", {"EmberAmt": 1.0, "CoolRate": 1.2}, {}),
]


def main():
    for d in (ROOT, TEX, MESH, MAT):
        if not EAL.does_directory_exist(d):
            EAL.make_directory(d)
    setup_textures()
    setup_meshes()
    build_add_master()
    build_trans_master()
    build_debris_master()
    build_decal_master()
    for (n, parent, sc, tx) in INSTANCES:
        mi(n, parent, sc, tx)
    log("instances", len(INSTANCES))
    EAL.save_directory(ROOT, only_if_is_dirty=True, recursive=True)


main()
