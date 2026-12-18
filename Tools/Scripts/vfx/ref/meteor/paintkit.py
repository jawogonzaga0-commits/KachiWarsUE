"""Editor side of the painted look: one premultiplied-alpha master per effect folder plus a thin wrapper round E().

Every layer is a painted RGBA texture (see paint.py). Emission comes from a colour RAMP over the heat channel
(deep -> User.Color -> hotter hue -> white) so one particle can burn, cool to black smoke with glowing veins and dissolve.
Dynamic parameter: x = heat gain on the painted heat, y = erosion 0..1, z = whole-body heat, w = free (frame blend)
"""
from refkit import *

PAINT = r"""
float2 uv = UV;
float n  = Texture2DSample(Noise, NoiseSampler, UV * NoiseScale + float2(PanU, PanV) * T + PR * float2(3.17, 1.73)).r;
float n2 = Texture2DSample(Noise, NoiseSampler, UV * NoiseScale * 2.3 + float2(PanU, PanV) * T * 1.6 + PR * float2(1.31, 5.2)).g;
uv += (float2(n, n2) - 0.5) * Warp;
uv = clamp(uv, 0.003, 0.997);
if (Flip > 0.5 && PR > 0.5) uv.x = 1.0 - uv.x;
if (Cols * Rows > 1.5)
{
    float f = floor(frac(PR * 7.31) * Cols * Rows * 0.999);
    uv = (uv + float2(fmod(f, Cols), floor(f / Cols))) / float2(Cols, Rows);
}
float4 s = Texture2DSample(Tex, TexSampler, uv);
float er = saturate(lerp(s.r, n * 0.6 + n2 * 0.4, NoiseErode));
float e = DP.y * (1.0 + Soft);
float k = saturate((er + Soft - e) / Soft);
float edge = k * (1.0 - k) * 4.0 * saturate(DP.y * 6.0);
float body = s.b;
float fr = pow(saturate(FR), RimPow) * RimAmt;
float h = s.g * DP.x * lerp(1.0, 0.4 + 1.2 * n, HeatNoise) + body * (0.30 + 0.70 * s.a) * DP.z * lerp(1.0, 0.45 + 1.1 * n2, HeatNoise)
        + edge * EdgeHeat * body * saturate(DP.x + DP.z) + fr * DP.x * (0.5 + n);
float g = max(max(PC.r, PC.g), max(PC.b, 0.0001));
float3 hue = PC.rgb / g;
float3 deep = pow(hue, DeepPow) * 0.45;
float3 hot = pow(hue + 0.002, HotPow);
float3 c = lerp(deep, hue, smoothstep(0.05, 0.45, h));
c = lerp(c, hot, smoothstep(0.40, 0.85, h));
c = lerp(c, float3(1, 1, 1), smoothstep(0.85, 1.25, h) * White);
float3 em = c * (saturate(h * 1.6) * 0.75 + h * h * 0.6) * Bright * g;
float3 sm = SmokeTint.rgb * lerp(float3(1, 1, 1), hue, TintHue) * lerp(Shade, 1.0, s.a);
float rf = saturate(1.0 + pow(saturate(FR), RimPow) * min(RimOp, 0.0));   // negative RimOp: silhouettes fade out (no hard shell edge)
float op = saturate(body * Opacity + fr * max(RimOp, 0.0)) * k * PA * DF * rf;
return float4(em * k * PA * DF * rf + sm * op, op);
"""

SC = [("NoiseScale", .7), ("PanU", 0.), ("PanV", 0.), ("Warp", 0.), ("Flip", 0.), ("Cols", 1.), ("Rows", 1.), ("NoiseErode", .35),
      ("Soft", .18), ("HeatNoise", 0.), ("EdgeHeat", 0.), ("RimAmt", 0.), ("RimPow", 2.), ("RimOp", 0.), ("DeepPow", 1.7),
      ("HotPow", .45), ("White", .6), ("Bright", 1.6), ("TintHue", .2), ("Shade", .3), ("Opacity", 1.)]


def build_master(key, name):
    m = material_private(key, name)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    BA.niagara_usage(m)
    g = BA.G(m)
    pc = g.e(unreal.MaterialExpressionParticleColor)
    ins = [("UV", (g.e(unreal.MaterialExpressionTextureCoordinate), "")), ("PC", (pc, "")), ("PA", (pc, "A")),
           ("PR", (g.e(unreal.MaterialExpressionParticleRandom), "")), ("T", (g.e(unreal.MaterialExpressionTime), "")),
           ("Tex", (g.texobj("Tex", f"{ROOT}/Textures/T_KW_Glow"), "")), ("Noise", (g.texobj("Noise", f"{ROOT}/Textures/T_KW_Noise"), ""))]
    df = g.e(unreal.MaterialExpressionDepthFade)
    MEL.connect_material_expressions(g.scalar("DepthFade", 40.), "", df, "FadeDistance")
    ins.append(("DF", (df, "")))
    dyn = g.e(unreal.MaterialExpressionDynamicParameter)
    dyn.set_editor_property("default_value", unreal.LinearColor(1, 0, 0, 0))
    outs = [str(x) for x in dyn.get_editor_property("param_names")]
    for i, nm in enumerate(("DX", "DY", "DZ")):
        ins.append((nm, (dyn, outs[i])))
    fr = g.e(unreal.MaterialExpressionFresnel)
    fr.set_editor_property("exponent", 1.0)
    fr.set_editor_property("base_reflect_fraction", 0.0)
    ins.append(("FR", (fr, "")))
    for nm, dv in SC:
        ins.append((nm, (g.scalar(nm, dv), "")))
    ins.append(("SmokeTint", (g.vector("SmokeTint", unreal.LinearColor(.03, .025, .025, 1)), "")))
    c = g.custom("float3 DP = float3(DX, DY, DZ);\n" + PAINT, ins, unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    rgb = g.e(unreal.MaterialExpressionComponentMask, x=-100, r=True, g=True, b=True, a=False)
    al = g.e(unreal.MaterialExpressionComponentMask, x=-100, r=False, g=False, b=False, a=True)
    MEL.connect_material_expressions(c, "", rgb, "")
    MEL.connect_material_expressions(c, "", al, "")
    MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(al, "", unreal.MaterialProperty.MP_OPACITY)
    MEL.recompile_material(m)
    EAL.save_asset(f"{ROOT}/Materials/{key}/{name}")
    print("[kwref] master", name, "dyn outputs", outs)


def bc7(key):
    """Independent channels need BC7 (DXT would bleed one mask into another)."""
    for a in EAL.list_assets(f"{ROOT}/Textures/{key}", recursive=False):
        t = unreal.load_asset(a)
        if isinstance(t, unreal.Texture2D):
            t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
            EAL.save_asset(a.split(".")[0], only_if_is_dirty=False)


_SS = __import__("re").compile(r"smoothstep\(\s*([-\d.]+)\s*,\s*([-\d.]+)\s*,\s*(@A|@AGE|@EA)\s*\)")


def vm_safe(e):
    """The CPU VectorVM has no smoothstep(): rewrite constant-edge calls as saturate() polynomials."""
    if not isinstance(e, str):
        return e
    return _SS.sub(lambda m: ramp(float(m.group(1)), float(m.group(2)), m.group(3)), e)


def P(s, name, heat="1.0", erode="0.0", fill="0.0", update=(), **kw):
    """E() plus the dynamic material parameter that drives the painted look."""
    up = [(n, t, vm_safe(e)) for (n, t, e) in update] + [("Particles.DynamicMaterialParameter", "vec4", vm_safe(f"float4({heat}, {erode}, {fill}, 0.0)"))]
    kw = {k: vm_safe(v) for k, v in kw.items()}
    return E(s, name, update=up, **kw)


def C_(k, a="1.0"):
    return f"float4(@C.rgb * {k}, {a})"


def ramp(a, b, x="@A"):
    """0 before a, 1 after b (smooth). VM-safe smoothstep (the VectorVM has no smoothstep op)."""
    t = f"saturate(({x} - {float(a)}) / {float(b) - float(a)})"
    return f"({t} * {t} * (3.0 - 2.0 * {t}))"


OUT3 = "(1.0 - pow(1.0 - @A, 3.0))"
OUT5 = "(1.0 - pow(1.0 - @A, 5.0))"
