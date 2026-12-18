"""Private masters for the blizzard / lightning studies (editor Python).

M_FX      unlit, premultiplied ("alpha composite"): emissive AND occlusion in one material, so a layer can glow, stay
          mid-tone on a bright floor, or be pure dark smoke. Texture packing: R body, G highlights, B erosion order.
M_Crystal unlit masked ice: flat facets, edge lines from per-facet UVs, parallax veins, height gradient, dissolve.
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
float3 hotc = lerp(PC.rgb, float3(1, 1, 1) * max(PC.r, max(PC.g, PC.b)), HotWhite);
float3 rgb = PC.rgb * body * Intensity + hotc * smp.g * HotAmt + hotc * edge;
return float4(rgb * w, saturate(body * Opacity) * w);
"""

CRYSTAL_CODE = r"""
float3 N = normalize(VN);
float3 V = normalize(CV);
float id = floor(UV.x);
float u = frac(UV.x);
float v = UV.y;
float a = saturate(PA);
float3 hi = lerp(PC.rgb, float3(1, 1, 1), 0.62);
float3 vio = lerp(PC.rgb, PC.brg, 0.55) * 0.95;
float l1 = saturate(dot(N, normalize(float3(-0.45, 0.35, 0.75))) * 0.6 + 0.4);
float l2 = saturate(dot(N, normalize(float3(0.8, 0.5, -0.1))));
float fres = pow(1 - saturate(abs(dot(N, V))), 2.5);
float2 p = float2(u * 0.35 + id * 0.27, v * 0.55 + id * 0.41) + V.xy * 0.22;
float n1 = Texture2DSample(Noise, NoiseSampler, p).r;
float n2 = Texture2DSample(Noise, NoiseSampler, p * float2(2.6, 0.9) - V.yx * 0.15).g;
float vein = smoothstep(0.50, 0.56, n2) * (1 - smoothstep(0.56, 0.68, n2));
float s = l1 * 0.75 + (n1 - 0.5) * 0.9 + (frac(id * 0.37) - 0.4) * 0.2;
float3 deep = PC.rgb * float3(0.22, 0.30, 0.48);
float3 mid = lerp(PC.rgb * 0.62, vio * 0.7, saturate(l2 * 1.2 + (n1 - 0.45)));
float3 c = lerp(deep, mid, smoothstep(0.12, 0.42, s));
c = lerp(c, hi, smoothstep(0.64, 0.98, s) * 0.68);
float lines = pow(abs(u * 2 - 1), 14);
c += hi * (lines * 0.75 + vein * 0.25 + fres * 0.30);
c = lerp(c, hi * 1.2, smoothstep(0.70, 1.0, v) * 0.45);
c += hi * exp(-v * 7.0) * BaseGlow;
float flash = saturate(1 - RT * FlashRate);
c += hi * flash * FlashAmt;
float nz = Texture2DSample(Noise, NoiseSampler, float2(u * 0.6 + id * 0.3, v * 1.2)).b;
float keep = nz * 0.75 + (1 - v) * 0.25 - (1 - a) * 1.05;
c += hi * 2.0 * smoothstep(0.12, 0.0, keep) * step(a, 0.98);
return float4(c * Intensity, keep + 0.5);
"""


def fx_master(key):
    m = material_private(key, "M_FX")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    BA.niagara_usage(m)
    g = BA.G(m)
    e = lambda c: g.e(getattr(unreal, "MaterialExpression" + c))
    df = e("DepthFade")
    MEL.connect_material_expressions(g.scalar("DepthFade", 20.0), "", df, "FadeDistance")
    pc = e("ParticleColor")
    ins = [("UV", (e("TextureCoordinate"), "")), ("PC", (pc, "")), ("PA", (pc, "A")), ("PR", (e("ParticleRandom"), "")),
           ("T", (e("Time"), "")), ("Tex", (g.texobj("Tex", f"{ROOT}/Textures/T_KW_Glow"), "")),
           ("Noise", (g.texobj("Noise", f"{ROOT}/Textures/T_KW_Noise"), "")), ("DF", (df, ""))]
    for n, d in [("FlipV", 0), ("RotSpeed", 0), ("RandRot", 0), ("NoiseScale", 1), ("NoisePan", 0), ("NoiseAmt", 0),
                 ("GX", 1), ("GY", 1), ("FlipHz", 0), ("EroNoise", 0), ("Erode", 1), ("Soft", 0.25), ("BodyPow", 1),
                 ("EdgeGlow", 0), ("HotWhite", 0.8), ("HotAmt", 1), ("Intensity", 1), ("Opacity", 0.5)]:
        ins.append((n, (g.scalar(n, float(d)), "")))
    _finish(m, g, FX_CODE, ins, unreal.MaterialProperty.MP_OPACITY)
    EAL.save_asset(f"{ROOT}/Materials/{key}/M_FX")


def crystal_master(key):
    m = material_private(key, "M_Crystal")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    m.set_editor_property("opacity_mask_clip_value", 0.5)
    BA.niagara_usage(m)
    g = BA.G(m)
    e = lambda c: g.e(getattr(unreal, "MaterialExpression" + c))
    pc = e("ParticleColor")
    ins = [("UV", (e("TextureCoordinate"), "")), ("PC", (pc, "")), ("PA", (pc, "A")), ("RT", (e("ParticleRelativeTime"), "")),
           ("VN", (e("VertexNormalWS"), "")), ("CV", (e("CameraVectorWS"), "")),
           ("Noise", (g.texobj("Noise", f"{ROOT}/Textures/T_KW_Noise"), ""))]
    for n, d in [("Intensity", 1), ("BaseGlow", 1), ("FlashRate", 6), ("FlashAmt", 0.6)]:
        ins.append((n, (g.scalar(n, float(d)), "")))
    _finish(m, g, CRYSTAL_CODE, ins, unreal.MaterialProperty.MP_OPACITY_MASK)
    EAL.save_asset(f"{ROOT}/Materials/{key}/M_Crystal")


def _finish(m, g, code, ins, alpha_prop):
    c = g.custom(code, ins, unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    rgb = g.e(unreal.MaterialExpressionComponentMask, x=-100, r=True, g=True, b=True, a=False)
    al = g.e(unreal.MaterialExpressionComponentMask, x=-100, r=False, g=False, b=False, a=True)
    MEL.connect_material_expressions(c, "", rgb, "")
    MEL.connect_material_expressions(c, "", al, "")
    MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(al, "", alpha_prop)
    MEL.recompile_material(m)


# quaternion HLSL builders (strings)
def qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    J = lambda *t: "(" + " + ".join(f"({x})*({y})" if s > 0 else f"(-1.0)*({x})*({y})" for s, x, y in t) + ")"
    return (J((1, aw, bx), (1, ax, bw), (1, ay, bz), (-1, az, by)), J((1, aw, by), (-1, ax, bz), (1, ay, bw), (1, az, bx)),
            J((1, aw, bz), (1, ax, by), (-1, ay, bx), (1, az, bw)), J((1, aw, bw), (-1, ax, bx), (-1, ay, by), (-1, az, bz)))


def qx(t):
    return (f"sin(0.5*({t}))", "0.0", "0.0", f"cos(0.5*({t}))")


def qz(t):
    return ("0.0", "0.0", f"sin(0.5*({t}))", f"cos(0.5*({t}))")


def q4(q):
    return "float4(" + ", ".join(q) + ")"
