"""Private masters for the signature effects sig_sylvan / sig_glacia / sig_jade (editor Python). Same file in each key folder.

M_FX     unlit premultiplied ("alpha composite"): glow AND occlusion in one material (technique of blizzard/fxmat.py).
         Texture packing: R body, G highlights (or ink when InkAmt > 0), B erosion order (low goes first).
         Particle alpha drives erosion. PaperAmt swaps the body tint for a fixed paper colour (talismans).
M_Solid  LIT masked mesh material for grown / risen solids (vines, totem, crystals). Base colour from User.Color,
         real sun shading, emissive rim / tip / grooves on top, so it reads on the bright arena floor.
         Particle alpha = growth (Dissolve 0: visible where UV.y < alpha) or life (Dissolve 1: noise dissolve).
         UV.x integer part = part id (frac = across); id >= Thorn ids get ThornK tint (thorns, eyes ...).
"""
from refkit import *

FX_CODE = r"""
float2 uv = UV;
uv.y = lerp(uv.y, 1 - uv.y, FlipV);
float ang = RotSpeed * T + PR * 6.2831 * RandRot;
float sn = sin(ang), cs = cos(ang);
float2 dd = uv - 0.5;
uv = float2(dd.x * cs - dd.y * sn, dd.x * sn + dd.y * cs) + 0.5;
float4 ns = Texture2DSample(Noise, NoiseSampler, UV * NoiseScale + float2(0.37, 0.21) * NoisePan * T + PR * 3.17);
uv += (ns.rg - 0.5) * NoiseAmt;
float inside = step(0.0, uv.x) * step(uv.x, 1.0) * step(0.0, uv.y) * step(uv.y, 1.0);
float fr = floor(frac(PR * 7.31 + floor(T * FlipHz + PR * 5.0) * 0.381966) * GX * GY);
float2 cell = float2(fmod(fr, GX), floor(fr / GX));
float4 smp = Texture2DSample(Tex, TexSampler, (clamp(uv, 0.003, 0.997) + cell) / float2(GX, GY));
float a = saturate(PA);
float ero = lerp(smp.b, ns.r, EroNoise);
float mask = saturate((ero - (1 - a) * Erode * (1 + Soft)) / Soft + 1);
float w = mask * lerp(a, 1, Erode) * DF * inside;
float body = pow(saturate(smp.r), BodyPow);
float edge = 4 * mask * (1 - mask) * EdgeGlow * saturate(body * 2);
float3 tint = lerp(PC.rgb, float3(PaperR, PaperG, PaperB), PaperAmt);
float3 hotc = lerp(PC.rgb, float3(1, 1, 1) * max(PC.r, max(PC.g, PC.b)), HotWhite);
float3 rgb = tint * body * Intensity + hotc * smp.g * HotAmt + hotc * edge;
rgb = lerp(rgb, PC.rgb * InkK, saturate(smp.g * InkAmt));
float op = saturate(body * Opacity + smp.g * InkAmt * Opacity);
return float4(rgb * w, op * w);
"""

SOLID_KEEP = r"""
float v = UV.y; float u = frac(UV.x); float id = floor(UV.x);
float a = saturate(PA);
float nz = Texture2DSample(Noise, NoiseSampler, float2(u * 0.7 + id * 0.37, v * NV + PR * 1.7)).b;
float front = a * (1 + TipLen);
float keepG = front - v - (nz - 0.5) * FrontNoise;
float keepD = nz * 0.7 + (1 - v) * 0.3 - (1 - a) * 1.05;
float keep = lerp(keepG, keepD, Dissolve);
float4 tx = Texture2DSample(Tex, TexSampler, float2(UV.x * TU, v * TV));
float isT = step(ThornId - 0.5, id);
"""

SOLID_BASE = SOLID_KEEP + r"""
float3 c = PC.rgb;
float lum = dot(c, float3(0.3, 0.59, 0.11));
float3 cs = max(lerp(float3(lum, lum, lum), c, Sat), 0);
float3 base = cs * lerp(BaseLo, BaseHi, tx.r);
base = lerp(base, cs * ThornK, isT);
base *= lerp(1, 0.35, saturate(1 - v * 6) * GroundDark);
return float4(base, keep + 0.5);
"""

SOLID_EMIS = SOLID_KEEP + r"""
float3 N = normalize(VN);
float3 V = normalize(CV);
float fres = pow(1 - saturate(abs(dot(N, V))), FresExp);
float3 hot = lerp(PC.rgb, float3(1, 1, 1), HotWhite);
float tip = exp(-max(keepG, 0) / max(TipW, 0.001)) * (1 - Dissolve);
float burn = saturate(1 - keepD / 0.12) * Dissolve * step(a, 0.985);
float fl = saturate(1 - RT * FlashRate) * FlashAmt;
float3 e = PC.rgb * (fres * RimK + tx.g * GrooveK) + hot * (tip * TipK + burn * BurnK + fl);
e += hot * isT * ThornGlow;
return e * Intensity;
"""

FX_PARAMS = [("FlipV", 0), ("RotSpeed", 0), ("RandRot", 0), ("NoiseScale", 1), ("NoisePan", 0), ("NoiseAmt", 0),
             ("GX", 1), ("GY", 1), ("FlipHz", 0), ("EroNoise", 0), ("Erode", 1), ("Soft", 0.25), ("BodyPow", 1),
             ("EdgeGlow", 0), ("HotWhite", 0.8), ("HotAmt", 1), ("Intensity", 1), ("Opacity", 0.5),
             ("PaperAmt", 0), ("PaperR", 0.9), ("PaperG", 0.8), ("PaperB", 0.6), ("InkAmt", 0), ("InkK", 0.3)]
SOLID_PARAMS = [("NV", 1), ("TipLen", 0.08), ("FrontNoise", 0.05), ("Dissolve", 0), ("TU", 1), ("TV", 1), ("ThornId", 50),
                ("Sat", 1), ("BaseLo", 0.08), ("BaseHi", 0.35), ("ThornK", 0.6), ("GroundDark", 0)]
SOLID_EPARAMS = [("NV", 1), ("TipLen", 0.08), ("FrontNoise", 0.05), ("Dissolve", 0), ("TU", 1), ("TV", 1), ("ThornId", 50),
                 ("FresExp", 3), ("HotWhite", 0.4), ("TipW", 0.05), ("RimK", 0.4), ("GrooveK", 0), ("TipK", 1.5),
                 ("BurnK", 2), ("FlashRate", 6), ("FlashAmt", 0), ("ThornGlow", 0), ("Intensity", 1)]


def _e(g, c):
    return g.e(getattr(unreal, "MaterialExpression" + c))


def fx_master(key):
    m = material_private(key, "M_FX")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    BA.niagara_usage(m)
    g = BA.G(m)
    df = _e(g, "DepthFade")
    MEL.connect_material_expressions(g.scalar("DepthFade", 20.0), "", df, "FadeDistance")
    pc = _e(g, "ParticleColor")
    ins = [("UV", (_e(g, "TextureCoordinate"), "")), ("PC", (pc, "")), ("PA", (pc, "A")), ("PR", (_e(g, "ParticleRandom"), "")),
           ("T", (_e(g, "Time"), "")), ("Tex", (g.texobj("Tex", f"{ROOT}/Textures/T_KW_Glow"), "")),
           ("Noise", (g.texobj("Noise", f"{ROOT}/Textures/T_KW_Noise"), "")), ("DF", (df, ""))]
    for n, d in FX_PARAMS:
        ins.append((n, (g.scalar(n, float(d)), "")))
    c = g.custom(FX_CODE, ins, unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    rgb = g.e(unreal.MaterialExpressionComponentMask, x=-100, r=True, g=True, b=True, a=False)
    al = g.e(unreal.MaterialExpressionComponentMask, x=-100, r=False, g=False, b=False, a=True)
    MEL.connect_material_expressions(c, "", rgb, "")
    MEL.connect_material_expressions(c, "", al, "")
    MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(al, "", unreal.MaterialProperty.MP_OPACITY)
    MEL.recompile_material(m)
    EAL.save_asset(f"{ROOT}/Materials/{key}/M_FX")


def solid_master(key):
    m = material_private(key, "M_Solid")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    m.set_editor_property("two_sided", True)
    m.set_editor_property("opacity_mask_clip_value", 0.5)
    BA.niagara_usage(m)
    g = BA.G(m)
    pc = _e(g, "ParticleColor")
    uv, pr, rt = _e(g, "TextureCoordinate"), _e(g, "ParticleRandom"), _e(g, "ParticleRelativeTime")
    noise = g.texobj("Noise", f"{ROOT}/Textures/T_KW_Noise")
    tex = g.texobj("Tex", f"{ROOT}/Textures/T_KW_Noise")
    sc = {}

    def S(n, d):
        if n not in sc:
            sc[n] = g.scalar(n, float(d))
        return sc[n]
    common = [("UV", (uv, "")), ("PC", (pc, "")), ("PA", (pc, "A")), ("PR", (pr, "")), ("Noise", (noise, "")), ("Tex", (tex, ""))]
    bins = common + [(n, (S(n, d), "")) for n, d in SOLID_PARAMS]
    eins = common + [("RT", (rt, "")), ("VN", (_e(g, "VertexNormalWS"), "")), ("CV", (_e(g, "CameraVectorWS"), ""))] + \
        [(n, (S(n, d), "")) for n, d in SOLID_EPARAMS]
    b = g.custom(SOLID_BASE, bins, unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    e = g.custom(SOLID_EMIS, eins, unreal.CustomMaterialOutputType.CMOT_FLOAT3, x=-300)
    rgb = g.e(unreal.MaterialExpressionComponentMask, x=-100, r=True, g=True, b=True, a=False)
    al = g.e(unreal.MaterialExpressionComponentMask, x=-100, r=False, g=False, b=False, a=True)
    MEL.connect_material_expressions(b, "", rgb, "")
    MEL.connect_material_expressions(b, "", al, "")
    MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(al, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    MEL.connect_material_property(e, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(S("Roughness", 0.6), "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(S("Specular", 0.5), "", unreal.MaterialProperty.MP_SPECULAR)
    MEL.recompile_material(m)
    EAL.save_asset(f"{ROOT}/Materials/{key}/M_Solid")


def shadows_on(s, name):
    """Let a mesh emitter cast shadows (grounds solids under the arena sun)."""
    try:
        s.renderer_data(name, 0, {"bCastShadows": True})
    except Exception as ex:
        print("[kwref] shadows", name, ex)


def qz(yaw):
    return f"float4(0, 0, sin(0.5 * ({yaw})), cos(0.5 * ({yaw})))"
