"""Editor side of the hero signature effects (identical copy in every sig_* folder, so each key stays self-contained).

One premultiplied-alpha master per key, derived from meteor/paintkit.py (painted RGBA textures: R erosion priority,
G heat, B dark-body opacity, A shading) plus a REVEAL so a stroke can be drawn along its length:
  Dynamic parameter: x = heat gain on painted heat, y = erosion 0..1, z = whole-body heat, w = reveal 0..1 (1 = fully drawn)
  RevOn 1 enables the reveal; RevAxis 0 = along V, 1 = along U, 2 = from the V centre outwards; RevFlip reverses it.
  HeadHeat adds a hot band at the reveal front while the stroke is being drawn.
Emission ramps deep -> User.Color hue -> hotter hue -> white over heat; the dark body is SmokeTint (alpha), so every
layer keeps a dark, non-additive part that still reads on the bright arena floor.
"""
from refkit import *

CODE = r"""
float3 DP3 = float3(DX, DY, DZ);
float2 uv = UV;
float n  = Texture2DSample(Noise, NoiseSampler, UV * NoiseScale + float2(PanU, PanV) * T + PR * float2(3.17, 1.73)).r;
float n2 = Texture2DSample(Noise, NoiseSampler, UV * NoiseScale * 2.3 + float2(PanU, PanV) * T * 1.6 + PR * float2(1.31, 5.2)).g;
uv += (float2(n, n2) - 0.5) * Warp;
uv = clamp(uv, 0.003, 0.997);
float2 uv0 = uv;
if (Cols * Rows > 1.5)
{
    float f = floor(frac(PR * 7.31) * Cols * Rows * 0.999);
    uv = (uv + float2(fmod(f, Cols), floor(f / Cols))) / float2(Cols, Rows);
}
float4 s = Texture2DSample(Tex, TexSampler, uv);
float rc = (RevAxis > 1.5) ? abs(UV.y * 2.0 - 1.0) : ((RevAxis > 0.5) ? UV.x : UV.y);
rc = (RevFlip > 0.5) ? 1.0 - rc : rc;
rc = saturate(rc + (n - 0.5) * RevNoise);
float rv = 1.0; float hd = 0.0;
if (RevOn > 0.5)
{
    float fr0 = DW * (1.0 + RevSoft);
    rv = saturate((fr0 - rc) / RevSoft);
    hd = saturate(1.0 - abs(fr0 - RevSoft * 0.6 - rc) / (RevSoft * 1.5)) * saturate((1.0 - DW) * 8.0);
}
float er = saturate(lerp(s.r, n * 0.6 + n2 * 0.4, NoiseErode));
float e = DP3.y * (1.0 + Soft);
float k = saturate((er + Soft - e) / Soft) * rv;
float edge = k * (1.0 - k) * 4.0 * saturate(DP3.y * 6.0);
float body = s.b;
float h = s.g * DP3.x * lerp(1.0, 0.4 + 1.2 * n, HeatNoise) + body * (0.30 + 0.70 * s.a) * DP3.z * lerp(1.0, 0.45 + 1.1 * n2, HeatNoise)
        + edge * EdgeHeat * body * saturate(DP3.x + DP3.z) + hd * HeadHeat * saturate(s.b + s.g);
float g = max(max(PC.r, PC.g), max(PC.b, 0.0001));
float3 hue = PC.rgb / g;
float3 deep = pow(hue, DeepPow) * 0.45;
float3 hot = pow(hue + 0.002, HotPow);
float3 c = lerp(deep, hue, smoothstep(0.05, 0.45, h));
c = lerp(c, hot, smoothstep(0.40, 0.85, h));
c = lerp(c, float3(1, 1, 1), smoothstep(0.85, 1.25, h) * White);
float3 em = c * (saturate(h * 1.6) * 0.75 + h * h * 0.6) * Bright * g;
float3 sm = SmokeTint.rgb * lerp(float3(1, 1, 1), hue, TintHue) * lerp(Shade, 1.0, s.a);
float op = saturate(body * Opacity) * k * PA * DF;
return float4(em * k * PA * DF + sm * op, op);
"""

SC = [("NoiseScale", .7), ("PanU", 0.), ("PanV", 0.), ("Warp", 0.), ("Cols", 1.), ("Rows", 1.), ("NoiseErode", .35),
      ("Soft", .18), ("HeatNoise", 0.), ("EdgeHeat", 0.), ("DeepPow", 1.7), ("HotPow", .45), ("White", .6), ("Bright", 1.6),
      ("TintHue", .2), ("Shade", .3), ("Opacity", 1.), ("RevOn", 0.), ("RevAxis", 0.), ("RevFlip", 0.), ("RevSoft", .08),
      ("RevNoise", 0.), ("HeadHeat", 0.)]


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
    dyn.set_editor_property("default_value", unreal.LinearColor(1, 0, 0, 1))
    outs = [str(x) for x in dyn.get_editor_property("param_names")]
    for i, nm in enumerate(("DX", "DY", "DZ", "DW")):
        ins.append((nm, (dyn, outs[i])))
    for nm, dv in SC:
        ins.append((nm, (g.scalar(nm, dv), "")))
    ins.append(("SmokeTint", (g.vector("SmokeTint", unreal.LinearColor(.03, .025, .025, 1)), "")))
    c = g.custom(CODE, ins, unreal.CustomMaterialOutputType.CMOT_FLOAT4)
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


def ramp(a, b, x="@A"):
    """0 before a, 1 after b (smooth). VM-safe smoothstep (the VectorVM has no smoothstep op)."""
    t = f"saturate(({x} - {float(a)}) / {float(b) - float(a)})"
    return f"({t} * {t} * (3.0 - 2.0 * {t}))"


def P(s, name, heat="1.0", erode="0.0", fill="0.0", reveal="1.0", update=(), **kw):
    """E() plus the dynamic material parameter (heat, erosion, body heat, reveal)."""
    up = list(update) + [("Particles.DynamicMaterialParameter", "vec4", f"float4({heat}, {erode}, {fill}, {reveal})")]
    return E(s, name, update=up, **kw)


def C_(k, a="1.0"):
    return f"float4(@C.rgb * {k}, {a})"


def CW_(k, w, a="1.0"):
    """User.Color pushed toward white by w (petals, glints)."""
    return f"float4(lerp(@C.rgb, float3(1,1,1), {w}) * {k}, {a})"


def MK(key, prefix, master):
    """mk(name, tex, tint=(r,g,b,a), **scalars) -> MI_<prefix>_<name> on the private master."""
    def mk(n, tex, **sc):
        tint = sc.pop("tint", None)
        mi_private(key, f"MI_{prefix}_{n}", f"{key}/{master}", sc, {"Tex": f"{key}/T_{prefix}_{tex}"}, {"SmokeTint": tint} if tint else None)
    return mk


OUT3 = "(1.0 - pow(1.0 - @A, 3.0))"
OUT5 = "(1.0 - pow(1.0 - @A, 5.0))"
# path helpers for DashStart effects (origin = dash start on the ground, @TGT = dash end on the ground)
P1 = "(@TGT * float3(1,1,0) + float3(0, 0, Engine.Owner.Position.z))"
DIR = f"normalize({P1} - Engine.Owner.Position + float3(0.001, 0, 0))"
LEN = f"max(length({P1} - Engine.Owner.Position), 50.0)"
SIDE = f"cross(float3(0,0,1), {DIR})"
FACE = "normalize(Engine.Owner.SystemXAxis * float3(1,1,0) + float3(0.0001, 0, 0))"


def flat_q(d):
    """Quaternion turning +X onto the flat direction expression d (about Z)."""
    return f"float4(0, 0, sin(0.5 * atan2({d}.y, {d}.x)), cos(0.5 * atan2({d}.y, {d}.x)))"
