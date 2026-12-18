"""Private master for spear / slashes: alpha-composite FX material (emissive + own darkening, so colour stays saturated).

Mode 0  texture sprite / plane          m = Tex(UV)
Mode 1  painted stroke on an arc strip   u = along the sweep (0 tail, 1 head), v = across; texture is anchored to the moving head
Mode 2  revolved mesh (needle, tube)     v = along, soft silhouettes from |N.V| (no hard edges)
Sweep (modes 1, 2): head runs 0 -> HeadEnd during the first SweepT of life (ease-out); Tail = stroke length;
the tail catches up from CatchStart to 1 by the amount Catch. Erosion by noise from ErStart to 1.
Ramp: low mask values take the hue-rotated (HueShift rad), dark secondary colour, high ones User.Color, the top HotCore.
"""
from refkit import *

CODE = r"""
float rt = saturate(RT);
float s = 1; float ins = 1; float m = 0;
float isS = step(0.5, Mode);
float along = (Mode > 1.5) ? UV.y : UV.x;
if (Mode > 0.5)
{
    float h = HeadEnd * (1 - pow(1 - saturate(rt / max(SweepT, 0.001)), 2.2));
    float tl = max(Tail * (1 - Catch * smoothstep(CatchStart, 1.0, rt)), 0.002);
    s = 1 - (h - along) / tl;
    ins = step(0, s) * step(s, 1);
    s = saturate(s);
}
float2 nuv = float2(UV.x * NU, UV.y * NV) - T * Pan * ((Mode > 1.5) ? float2(0, 1) : float2(1, 0)) + PR * float2(3.17, 1.73);
float nn = Texture2DSample(Noise, NoiseSampler, nuv).r;
if (Mode < 0.5) { m = Texture2DSample(Tex, TexSampler, UV + (nn - 0.5) * Warp).r; }
else if (Mode < 1.5) { m = Texture2DSample(Tex, TexSampler, float2(s, UV.y + (nn - 0.5) * Warp)).r * ins; }
else
{
    float face = abs(dot(normalize(N), normalize(V)));
    m = pow(saturate(face), FacePow) * ins * pow(s, TailPow) * smoothstep(0, max(HeadSoft, 0.001), 1 - s);
}
m *= lerp(1, saturate(nn * nn * 2.6), NoiseMul);
float en = Texture2DSample(Noise, NoiseSampler, UV * float2(ErU, ErV) + PR * float2(7.3, 2.9)).g;
float th = smoothstep(ErStart, 1.0, rt) * (1 + ErSoft) - ErSoft;
m *= smoothstep(th, th + ErSoft, saturate(en * 0.65 + m * 0.35) + 0.0001);
m = saturate(m);
float3 K = float3(0.57735, 0.57735, 0.57735);
float3 c = PC.rgb;
float3 c2 = max(c * cos(HueShift) + cross(K, c) * sin(HueShift) + K * dot(K, c) * (1 - cos(HueShift)), 0);
c2 = max(c2 - min(c2.r, min(c2.g, c2.b)) * 0.9, 0);
c2 *= max(c.r, max(c.g, c.b)) / max(max(c2.r, max(c2.g, c2.b)), 0.001) * SecGain;
float3 col = lerp(c2, c, smoothstep(RampLo, RampHi, m)) * m * Intensity;
col += lerp(float3(1, 1, 1), c, HotSat) * pow(m, HotPower) * HotCore;
float f = PA * DF;
return float4(col * f, saturate(saturate(m * Opac) * f));
"""

PARAMS = dict(Mode=0, SweepT=0.3, HeadEnd=1, Tail=1, Catch=0, CatchStart=0.4, HeadSoft=0.1, TailPow=0.7, FacePow=1.5,
              NU=1, NV=1, Pan=0, NoiseMul=0, Warp=0, ErU=2, ErV=1, ErStart=0.98, ErSoft=0.25, HueShift=0, RampLo=0.05,
              RampHi=0.6, Intensity=1.2, HotCore=0.4, HotPower=4, HotSat=0.3, SecGain=0.8, Opac=0.6)


def master(key, name):
    m = material_private(key, name)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    BA.niagara_usage(m)
    g = BA.G(m)
    uv = g.e(unreal.MaterialExpressionTextureCoordinate)
    pc = g.e(unreal.MaterialExpressionParticleColor)
    rt = g.e(unreal.MaterialExpressionParticleRelativeTime)
    pr = g.e(unreal.MaterialExpressionParticleRandom)
    t = g.e(unreal.MaterialExpressionTime)
    n = g.e(unreal.MaterialExpressionVertexNormalWS)
    v = g.e(unreal.MaterialExpressionCameraVectorWS)
    tex = g.texobj("Tex", f"{ROOT}/Textures/T_KW_Glow")
    noise = g.texobj("Noise", f"{ROOT}/Textures/T_KW_Noise")
    dd = g.scalar("DepthFade", 20.0)
    df = g.e(unreal.MaterialExpressionDepthFade)
    MEL.connect_material_expressions(dd, "", df, "FadeDistance")
    ins = [("UV", (uv, "")), ("PC", (pc, "")), ("PA", (pc, "A")), ("RT", (rt, "")), ("PR", (pr, "")), ("T", (t, "")),
           ("N", (n, "")), ("V", (v, "")), ("Tex", (tex, "")), ("Noise", (noise, "")), ("DF", (df, ""))]
    for k, d in PARAMS.items():
        ins.append((k, (g.scalar(k, float(d)), "")))
    c = g.custom(CODE, ins, unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    rgb = g.e(unreal.MaterialExpressionComponentMask, x=-100, r=True, g=True, b=True, a=False)
    al = g.e(unreal.MaterialExpressionComponentMask, x=-100, r=False, g=False, b=False, a=True)
    MEL.connect_material_expressions(c, "", rgb, "")
    MEL.connect_material_expressions(c, "", al, "")
    MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(al, "", unreal.MaterialProperty.MP_OPACITY)
    MEL.recompile_material(m)
    EAL.save_asset(f"{ROOT}/Materials/{key}/{name}")


def qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)


def yaw_mul(yaw, q):
    """HLSL quat: rotate constant quat q (python tuple) by yaw expression (rad) about Z."""
    x, y, z, w = [f"({c:.5f})" for c in q]
    c, s = f"cos(0.5 * ({yaw}))", f"sin(0.5 * ({yaw}))"
    return f"float4({c} * {x} - {s} * {y}, {c} * {y} + {s} * {x}, {c} * {z} + {s} * {w}, {c} * {w} - {s} * {z})"
