"""Private alpha-composite master for the signature effects (copied per key: sig_azure, sig_stella, sig_ember).

Tex RGB masks:  R glow (User.Color ramp, hot core toward white)   G dark body (tinted, alpha-blended)   B accent (Accent colour)
Pat             tileable pattern, panned (TU/TV tiling, PanU/PanV per s), multiplies glow (PatAmt) and body (PatBody)
Reveal          RevealT > 0: the shape is drawn along U over that fraction of life (RevealFlip draws from the other end)
Erosion         noise threshold from ErStart to the end of life; ErByA = 1 lets particle alpha drive the erosion instead of fading
Band mode       mesh UVs carry (band + local u, panel id + local v): panels appear band by band (BandT0 + band * BandDelay),
                flash on arrival (BandBoost), and switch off one by one in random order (DisT0 .. DisT0 + DisSpread)
EdgeSoft        fades mesh silhouettes (Fresnel) so no hard cylinder edge shows
"""
from refkit import *

CODE = r"""
float rt = saturate(RT);
float2 uv = UV;
float band = 0; float rid = 0;
if (BandMode > 0.5) { band = floor(uv.x); rid = floor(uv.y); uv = frac(uv); }
float2 nuv = uv * float2(NU, NV) + PR * float2(3.17, 1.73) - float2(0, 1) * NP * T;
float nn = Texture2DSample(Noise, NoiseSampler, nuv).r;
float3 tx = Texture2DSample(Tex, TexSampler, uv + (nn - 0.5) * float2(WarpU, Warp)).rgb;
float2 puv = uv * float2(TU, TV) + float2(PanU, PanV) * T + PR * RandPat * float2(0.73, 0.41);
float pat = Texture2DSample(Pat, PatSampler, puv).r;
float m = tx.r * lerp(1, pat * PatGain, PatAmt);
float b = tx.g * lerp(1, pat * PatGain, PatBody);
float w = tx.b;
if (RevealT > 0.001)
{
    float rv = saturate(rt / RevealT) * 1.2;
    float uu = lerp(uv.x, 1 - uv.x, RevealFlip);
    float rm = saturate((rv - uu) / 0.2);
    float hq = (rv - 0.1 - uu) / 0.08;
    float head = exp(-hq * hq) * step(rv, 1.15);
    m = m * rm + m * head * RevealHot; b *= rm; w *= rm;
}
float bandA = 1; float bandF = 0;
if (BandMode > 0.5)
{
    float ta = BandT0 + band * BandDelay + frac(rid * 0.618 + band * 0.31) * BandJit;
    bandA = saturate((rt - ta) / BandFade);
    float q1 = (rt - ta - BandFade) / BandFlash;
    bandF = exp(-q1 * q1);
    float td = DisT0 + frac(rid * 0.3819 + band * 0.173) * DisSpread;
    bandA *= saturate((td - rt) / 0.025);
    float q2 = (td - rt - 0.03) / 0.03;
    bandF += 0.6 * exp(-q2 * q2) * step(rt, td);
    float sc = frac(T * ScanRate + rid * 0.07) * (BandCount + 2) - 1;
    float q3 = (band + uv.y - sc) / 0.6;
    bandF += ScanK * exp(-q3 * q3);
}
float en = Texture2DSample(Noise, NoiseSampler, uv * float2(ErU, ErV) + PR * float2(7.3, 2.9)).g;
float th = max(smoothstep(ErStart, 1.0, rt), (1 - PA) * ErByA) * (1 + ErSoft) - ErSoft;
m *= smoothstep(th, th + ErSoft, saturate(en * 0.7 + m * 0.3) + 0.0001);
b *= smoothstep(th, th + ErSoft, saturate(en * 0.85 + b * 0.15) + 0.0001);
w *= smoothstep(th, th + ErSoft, saturate(en * 0.7 + w * 0.3) + 0.0001);
float edge = lerp(1, saturate((1 - FR) * EdgeK), EdgeSoft);
m = saturate(m) * edge; b = saturate(b) * edge; w = saturate(w) * edge;
float3 K = float3(0.57735, 0.57735, 0.57735);
float3 c = PC.rgb;
float3 c2 = max(c * cos(HueShift) + cross(K, c) * sin(HueShift) + K * dot(K, c) * (1 - cos(HueShift)), 0);
c2 = max(c2 - min(c2.r, min(c2.g, c2.b)) * 0.9, 0);
c2 *= max(c.r, max(c.g, c.b)) / max(max(c2.r, max(c2.g, c2.b)), 0.001) * SecGain;
float3 col = lerp(c2, c, smoothstep(RampLo, RampHi, m)) * m * Intensity;
col += lerp(float3(1, 1, 1), c, HotSat) * pow(m, HotPower) * HotCore;
col *= 1 + bandF * BandBoost;
float3 cb = c * lerp(float3(1, 1, 1), BodyTint.rgb, BodyMix) * BodyK;
col += cb * b;
col += Accent.rgb * w * AccentK;
float a = saturate(m * Opac + b * BodyOpac + w * AccOpac + bandF * BandBoost * m * Opac);
float f = lerp(PA, 1, ErByA) * DF * bandA;
return float4(col * f, saturate(a * f));
"""

PARAMS = dict(BandMode=0, NU=1, NV=1, NP=0, WarpU=0, Warp=0, TU=1, TV=1, PanU=0, PanV=0, RandPat=1, PatGain=1.6,
              PatAmt=0, PatBody=0, RevealT=0, RevealFlip=0, RevealHot=0,
              BandT0=0, BandDelay=0.05, BandJit=0, BandFade=0.03, BandFlash=0.04, DisT0=0.9, DisSpread=0.08,
              ScanRate=0, ScanK=0, BandCount=6, BandBoost=0,
              ErU=2, ErV=2, ErStart=0.98, ErSoft=0.25, ErByA=0, EdgeSoft=0, EdgeK=2.5,
              HueShift=0, SecGain=0.8, RampLo=0.05, RampHi=0.6, Intensity=1.2, HotCore=0.4, HotPower=4, HotSat=0.3,
              Opac=0.6, BodyK=0.3, BodyMix=0, BodyOpac=0, AccentK=0, AccOpac=0)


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
    tex = g.texobj("Tex", f"{ROOT}/Textures/T_KW_Glow")
    pat = g.texobj("Pat", f"{ROOT}/Textures/T_KW_Noise")
    noise = g.texobj("Noise", f"{ROOT}/Textures/T_KW_Noise")
    dd = g.scalar("DepthFade", 20.0)
    df = g.e(unreal.MaterialExpressionDepthFade)
    MEL.connect_material_expressions(dd, "", df, "FadeDistance")
    fe = g.scalar("FresnelExp", 2.0)
    fr = g.e(unreal.MaterialExpressionFresnel)
    MEL.connect_material_expressions(fe, "", fr, "ExponentIn")
    ins = [("UV", (uv, "")), ("PC", (pc, "")), ("PA", (pc, "A")), ("RT", (rt, "")), ("PR", (pr, "")), ("T", (t, "")),
           ("Tex", (tex, "")), ("Pat", (pat, "")), ("Noise", (noise, "")), ("DF", (df, "")), ("FR", (fr, ""))]
    for k, d in PARAMS.items():
        ins.append((k, (g.scalar(k, float(d)), "")))
    ins.append(("BodyTint", (g.vector("BodyTint", unreal.LinearColor(1, 1, 1, 1)), "")))
    ins.append(("Accent", (g.vector("Accent", unreal.LinearColor(1.0, 0.62, 0.18, 1)), "")))
    c = g.custom(CODE, ins, unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    rgb = g.e(unreal.MaterialExpressionComponentMask, x=-100, r=True, g=True, b=True, a=False)
    al = g.e(unreal.MaterialExpressionComponentMask, x=-100, r=False, g=False, b=False, a=True)
    MEL.connect_material_expressions(c, "", rgb, "")
    MEL.connect_material_expressions(c, "", al, "")
    MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(al, "", unreal.MaterialProperty.MP_OPACITY)
    MEL.recompile_material(m)
    EAL.save_asset(f"{ROOT}/Materials/{key}/{name}")


def floor_material(key, name, rgb=(0.085, 0.14, 0.30)):
    """Bright blue-grey lit floor so the test map looks like the arena tiles (map_post swaps it in)."""
    m = material_private(key, name)
    g = BA.G(m)
    v = g.e(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(*rgb, 1))
    r = g.e(unreal.MaterialExpressionConstant, r=0.55)
    MEL.connect_material_property(v, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.recompile_material(m)
    EAL.save_asset(f"{ROOT}/Materials/{key}/{name}")


def mk_mi(key, master_name):
    """mi(name, tex, pat=None, accent=None, tint=None, **scalars)"""
    def mi(n, tex=None, pat=None, accent=None, tint=None, **k):
        t = {}
        if tex:
            t["Tex"] = f"{key}/{tex}"
        if pat:
            t["Pat"] = f"{key}/{pat}"
        v = {}
        if accent:
            v["Accent"] = tuple(accent) + (1.0,)
        if tint:
            v["BodyTint"] = tuple(tint) + (1.0,)
        mi_private(key, n, f"{key}/{master_name}", k, t, v)
    return mi


def qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)
