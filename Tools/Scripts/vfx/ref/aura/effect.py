"""NS_AuraShield_Loop: crackling hexagon outlines rise round the body and erode; static double outline and inner hexagon on the ground."""
from refkit import *

KEY = "aura"
NAME = "NS_AuraShield_Loop"
MOMENTS = [0.15, 0.5, 0.9, 1.2, 1.7, 2.3, 3.0, 3.6, 4.4]   # loop: map_post.py staggers the pads and recolours them
SPACING = 640

# Hexagon outline as a distance field: stays crisp at any size and can be bent by animated noise.
HEX = r"""
float2 p = (UV - 0.5) * 2.0;
float seed = PR * 5.37;
float tq = floor(T * CrackleFps) / max(CrackleFps, 0.01);
float2 o = frac(float2(tq * 3.713, tq * 5.291));
float3 n1 = Texture2DSample(Noise, NoiseSampler, p * 0.55 + seed + o).rgb - 0.5;
float3 n2 = Texture2DSample(Noise, NoiseSampler, p * 1.7 + seed * 2.0 - o).rgb - 0.5;
float where = Texture2DSample(Noise, NoiseSampler, p * 0.22 + seed + T * float2(0.11, 0.07)).g;
float patch = lerp(0.12, 1.0, smoothstep(0.45, 0.8, where));
float2 dis = (n1.rg * 0.65 + n2.gr * 0.35) * Disp * patch;
float2 q = abs(p + dis), q2 = abs(p - dis * 1.35 + 0.004);
float d = max(dot(q, float2(0.8660254, 0.5)), q.y) - Size * 0.8660254;
float d2 = max(dot(q2, float2(0.8660254, 0.5)), q2.y) - Size * 0.8660254;
float a = atan2(p.y, p.x);
float k1 = pow(saturate(cos(a - T * KnotSpeed - seed) * 0.5 + 0.5), 90.0);
float k2 = pow(saturate(cos(a + T * KnotSpeed * 0.7 - seed * 3.0) * 0.5 + 0.5), 160.0);
float knot = (k1 + k2) * Knots;
float w = Width * (1.0 + knot * 1.2);
float line1 = exp(-d * d / (w * w));
float line2 = exp(-d2 * d2 / (w * w * 0.3)) * patch * Strand;
float outer = exp(-abs(d) / Glow);
float inner = (d < 0) ? exp(-abs(d) / max(InGlow, 0.001)) : 0;
float edge = saturate((0.99 - max(abs(p.x), abs(p.y))) * 12.0);
float gap = lerp(1.0, smoothstep(0.0, 0.45, Texture2DSample(Noise, NoiseSampler, p * 0.6 + seed * 1.3).r + 0.15), Gaps);
float er = Texture2DSample(Noise, NoiseSampler, p * 0.9 + seed * 1.9).r * 0.75 + (n2.b + 0.5) * 0.25;
float th = (1.0 - PA) * 1.15 - 0.15;
float keep = lerp(PA, smoothstep(th, th + 0.15, er), Erode);
float burn = Erode * smoothstep(th + 0.3, th + 0.12, er) * step(0.02, 1.0 - PA) * 0.8;
float core = saturate(line1 + line2) * gap;
float3 white = lerp(PC.rgb / max(max(PC.r, max(PC.g, PC.b)), 0.001), float3(1, 1, 1), CoreWhite);
float vary = lerp(1.0, 0.35 + 1.3 * Texture2DSample(Noise, NoiseSampler, p * 0.45 + seed + T * float2(-0.04, 0.06)).r, Vary);
float3 c = PC.rgb * (outer * GlowAmt * (1.0 + knot * 1.5) * vary + inner * InAmt * (0.75 + 0.5 * where) * vary + core * (1.0 + burn) * lerp(1.0, vary, 0.5 * Vary))
         + white * pow(core, 3.0) * CoreAmt * (0.75 + knot);
return c * keep * edge * DF;
"""
HEX_S = dict(Size=0.8, Width=0.012, Glow=0.05, GlowAmt=0.5, InGlow=0.15, InAmt=0.1, Disp=0.1, Strand=0.8, CrackleFps=11,
             KnotSpeed=1.6, Knots=1, Gaps=0, Erode=1, CoreWhite=0.6, CoreAmt=0.9, Vary=0, DepthFade=3)

# Vertical sheets: u round the body, v up. RimOnly keeps them at the silhouette so the body stays clear.
SHEET = r"""
float facing = abs(dot(normalize(N.xy + 0.0001), normalize(V.xy + 0.0001)));
float n = Texture2DSample(Noise, NoiseSampler, float2(UV.x * 3.0 + PR, UV.y * 0.6 - T * 0.35)).r;
float2 uv = float2(UV.x * TileU + PR * 3.1 + (n - 0.5) * 0.02, UV.y);
float3 s = Texture2DSample(Tex, TexSampler, uv).rgb;
float m = dot(s, Ch.rgb) * lerp(1.0, smoothstep(0.35, 0.85, n), Patch);
m *= lerp(1.0, pow(saturate(1.0 - facing), 1.3), RimOnly);
float v = UV.y;
m *= lerp(1.0, pow(v, 2.2), TopBias) * smoothstep(0.0, 0.05, v) * lerp(smoothstep(1.0, 0.55, v), 1.0, TopBias);
return PC.rgb * (m + pow(saturate(m), 3.0) * 0.6) * PA * Amount * DF;
"""
SHEET_S = dict(TileU=1, Patch=1, RimOnly=0, TopBias=0, Amount=1, DepthFade=5)

# Full-body barrier: a clear sphere that only glows at its silhouette (fresnel), with a thin bright edge line and a slow
# wobble from noise, so the hero inside stays fully visible.
BUBBLE = r"""
float f = 1.0 - abs(dot(normalize(N), normalize(V)));
float t = T * Flow;
float n1 = Texture2DSample(Noise, NoiseSampler, float2(UV.x * 2.0 + t * 0.07, UV.y * 1.2 - t * 0.11) + PR).r;
float n2 = Texture2DSample(Noise, NoiseSampler, float2(UV.x * 5.0 - t * 0.05, UV.y * 3.0 + t * 0.09) + PR * 2.0).g;
float ff = saturate(f + (n1 - 0.5) * Wobble + (n2 - 0.5) * Wobble * 0.4);
float rim = pow(ff, RimPow) * RimAmt;
float edge = pow(ff, LinePow) * LineAmt;
float sheen = pow(saturate(n1 * 0.6 + n2 * 0.4), 3.0) * Sheen * (0.3 + 0.7 * ff);
float3 white = lerp(PC.rgb / max(max(PC.r, max(PC.g, PC.b)), 0.001), float3(1, 1, 1), 0.45);
return (PC.rgb * (rim + sheen + Fill) + white * edge) * PA * DF;
"""
BUBBLE_S = dict(RimPow=3.0, RimAmt=1.8, LinePow=9.0, LineAmt=1.4, Wobble=0.12, Sheen=0.2, Fill=0.015, Flow=1, DepthFade=25)


def master(name, code, defaults, extra):
    m = material_private(KEY, name)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    BA.niagara_usage(m)
    g = BA.G(m)
    pc = g.e(unreal.MaterialExpressionParticleColor)
    df = g.e(unreal.MaterialExpressionDepthFade)
    MEL.connect_material_expressions(g.scalar("DepthFade", defaults["DepthFade"]), "", df, "FadeDistance")
    ins = [("UV", (g.e(unreal.MaterialExpressionTextureCoordinate), "")), ("PC", (pc, "")), ("PA", (pc, "A")),
           ("PR", (g.e(unreal.MaterialExpressionParticleRandom), "")), ("T", (g.e(unreal.MaterialExpressionTime), "")), ("DF", (df, "")),
           ("Noise", (g.texobj("Noise", f"{ROOT}/Textures/{KEY}/T_AU_Noise"), ""))]
    if extra:
        ins += [("N", (g.e(unreal.MaterialExpressionVertexNormalWS), "")), ("V", (g.e(unreal.MaterialExpressionCameraVectorWS), "")),
                ("Tex", (g.texobj("Tex", f"{ROOT}/Textures/{KEY}/T_AU_Wisp"), "")), ("Ch", (g.vector("Ch", unreal.LinearColor(1, 0, 0, 0)), ""))]
    ins += [(k, (g.scalar(k, d), "")) for k, d in defaults.items() if k != "DepthFade"]
    c = g.custom(code, ins, unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(m)
    EAL.save_asset(f"{ROOT}/Materials/{KEY}/{name}")


def assets():
    import_private(KEY, tiling=("T_AU_Noise", "T_AU_Wisp"))
    master("M_AU_Hex", HEX, HEX_S, False)
    master("M_AU_Sheet", SHEET, SHEET_S, True)
    master("M_AU_Bubble", BUBBLE, BUBBLE_S, True)
    mi_private(KEY, "MI_AU_Bubble", f"{KEY}/M_AU_Bubble", {})
    h = lambda n, **k: mi_private(KEY, n, f"{KEY}/M_AU_Hex", k)
    h("MI_AU_Rise", Disp=0.24, Width=0.014, Glow=0.06, GlowAmt=0.8, InAmt=0.06, Knots=2.2, KnotSpeed=2.2, Gaps=0.35)
    h("MI_AU_Outline", Size=0.86, Width=0.014, Glow=0.06, GlowAmt=0.4, Disp=0.08, Strand=0.4, InGlow=0.3, InAmt=0.5, Gaps=0.7, Vary=1,
      CoreAmt=0.25, Erode=0, Knots=0.6, KnotSpeed=0.9)
    h("MI_AU_Outline2", Size=0.86, Width=0.007, Glow=0.03, GlowAmt=0.2, Disp=0.03, Vary=1, Strand=0, InAmt=0, Gaps=1, CoreAmt=0.1, Erode=0, Knots=0)
    h("MI_AU_Inner", Size=0.7, Width=0.02, Glow=0.10, GlowAmt=0.6, Disp=0.24, InGlow=0.6, InAmt=0.55, Erode=0, Knots=0.8, Vary=0.8)
    sh = lambda n, ch, **k: mi_private(KEY, n, f"{KEY}/M_AU_Sheet", k, None, {"Ch": ch})
    sh("MI_AU_Curtain", (0, 1, 0, 0), TileU=2, TopBias=1, Amount=0.35)
    sh("MI_AU_Wings", (1, 0, 0, 0), TileU=1, RimOnly=1, Patch=0.85, Amount=0.4)
    mi_private(KEY, "MI_AU_Dark", "M_KW_FX_Trans", {"Intensity": 0.0, "Shade": 1, "Opacity": 0.55, "UseA": 0, "DepthFade": 2}, {"Tex": "T_KW_Glow"})
    mi_private(KEY, "MI_AU_Pool", "M_KW_FX_Add", {"Intensity": 1, "HotCore": 0, "DepthFade": 3, "NoiseMul": 0.5}, {"Tex": "T_KW_Glow"})
    mi_private(KEY, "MI_AU_Mote", "M_KW_FX_Add", {"Intensity": 1.6, "HotCore": 0.8, "HotPower": 3, "DepthFade": 5}, {"Tex": "T_KW_Glow"})


SIN2 = "(sin(@A * 3.14159) * sin(@A * 3.14159))"     # two overlapping particles always add up to 1


@system(NAME, 2.4, color=(0.02, 0.20, 1.0), bounds=(300, 300, 400), looping=True)
def _(s, c, L):
    D = 270.0        # plane size: outline radius = D/2 * Size
    H = 190.0
    P = dict(r="mesh", loop=L, local=True)
    flat = dict(P, mesh=PLANE)
    still = dict(flat, cycle=1.2, count=1, life=2.4)
    E(s, "Dark", mat=f"{KEY}/MI_AU_Dark", size=1.5 * D, pos="float3(0,0,2)", color=f"float4(0,0,0,{SIN2})", sort=0, **still)
    E(s, "Outline", mat=f"{KEY}/MI_AU_Outline", size=D, pos="float3(0,0,4)", color=col(1.0, SIN2), sort=2, **still)
    E(s, "Outline2", mat=f"{KEY}/MI_AU_Outline2", size=1.14 * D, pos="float3(0,0,3)", color=col(0.9, SIN2), sort=1, **still)
    E(s, "Pool", mat=f"{KEY}/MI_AU_Pool", size=0.75 * D, pos="float3(0,0,5)", color=colmix(0.55, 0.15, SIN2), sort=2, **still)
    E(s, "Inner", mat=f"{KEY}/MI_AU_Inner", size=0.62 * D, pos="float3(0,0,6)", color=col(1.0, SIN2), sort=3, **still)

    # full-body barrier: a clear sphere (2.6 m across) round the whole hero, glowing only at its outline
    E(s, "Bubble", mesh=f"{KEY}/SM_AU_Bubble", mat=f"{KEY}/MI_AU_Bubble", size=260, pos="float3(0,0,100)",
      grow="(1.0 + 0.012 * sin(@AGE * 3.0))", color=col(1.0, SIN2), sort=7, **dict(P, cycle=1.2, count=1, life=2.4))

    rise = "(1.0 - pow(1.0 - @A, 1.7))"
    E(s, "Rise", mat=f"{KEY}/MI_AU_Rise", cycle=0.8, count=1, life=1.7, size=D, pos="float3(0,0,5)", grow=f"(0.92 + 0.08 * saturate(@A * 6.0) + 0.05 * @A)",
      color=col(1.2, "saturate(@A * 14.0) * saturate((1.0 - @A) * 1.7)"), sort=5,
      update=[("Particles.Position", "pos", f"float3(0, 0, (5.0 + {H} * {rise}) * @S)")], **flat)
    r0 = D * 0.8       # prism corner radius 50 -> size = diameter of the outline
    E(s, "Curtain", mesh=f"{KEY}/SM_AU_Prism", mat=f"{KEY}/MI_AU_Curtain", cycle=0.8, count=1, life=1.7, size=r0, pos="float3(0,0,5)",
      axes=f"float3(1, 1, {H / r0:.3f} * {rise} + 0.02)", color=col(1.0, "saturate(@A * 5.0) * saturate((1.0 - @A) * 1.6)"), sort=4, **P)
    E(s, "Wings", mesh=f"{KEY}/SM_AU_Skirt", mat=f"{KEY}/MI_AU_Wings", size=1.0 * D, axes="float3(1, 1, 0.75 + 0.25 * @A)", pos="float3(0,0,3)", rot=True, spin=0.25,
      color=col(0.9, SIN2), sort=4, cycle=0.8, count=1, life=1.6, **P)

    E(s, "Motes", mat=f"{KEY}/MI_AU_Mote", cycle=2.4, loop=L, local=True, rate=18, life=(1.0, 2.0), size=(5, 12),
      pos=f"{RINGDIR} * {D * 0.4} * (0.45 + 0.65 * @R) * @S + float3(0,0,110.0 * @Q * @S)", vel="float3(0, 0, 45.0 + 55.0 * rand(1.0)) * @S", curl=(60, 0.02), drag=0.4,
      color=colmix(1.3, 0.25, "saturate(@A * 8.0) * saturate((1.0 - @A) * 2.0) * (0.65 + 0.35 * sin(@AGE * 17.0 + @M * 6.0))"), sort=6)
    ph = "((@EA + step(0.55, @R) * 0.8) / 1.7)"
    hexr = f"({D * 0.5 * 0.8 * 0.866:.2f} / cos(fmod(@M * @TAU, 1.0472) - 0.5236))"
    E(s, "Sparks", mat=f"{KEY}/MI_AU_Mote", cycle=0.8, loop=L, local=True, rate=60, life=(0.2, 0.5), size=(5, 10),
      pos=f"float3(cos(@M * @TAU), sin(@M * @TAU), 0) * {hexr} * (0.97 + 0.06 * @Q) * @S + float3(0,0,(5.0 + {H} * (1.0 - pow(1.0 - {ph}, 1.7))) * @S)",
      vel="(float3(cos(@M * @TAU), sin(@M * @TAU), 0) * (15.0 + 50.0 * @Q) + float3(0,0,25.0 + 60.0 * @R)) * @S", drag=2.5,
      color=colmix(1.6, 0.45, "saturate((1.0 - @A) * 2.5) * (0.5 + 0.5 * sin(@AGE * 45.0 + @M * 30.0))"), sort=6)
    E(s, "Light", r="light", loop=L, local=True, cycle=1.2, count=1, life=2.4, size=380, pos="float3(0,0,50)", hq=True, color=f"float4(@C.rgb * 2.4 * {SIN2}, 1.0)")
