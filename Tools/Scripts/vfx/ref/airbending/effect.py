"""NS_AirTornado: gather -> brush-stroke column (light body, deep contrast strokes, warm slivers) -> thins out to warm spirals."""
from refkit import *

KEY = "airbending"
NAME = "NS_AirTornado"
MOMENTS = [0.2, 0.42, 0.58, 0.75, 1.15, 1.6, 2.1, 2.55, 2.85]
SPACING = 2000

# One painterly material for every layer. Premultiplied (AlphaComposite): the same strokes can glow or darken.
CODE = r"""
float3 Nz = float3(N.xy + 0.0001, 0); float3 Vz = float3(V.xy + 0.0001, 0);
float facing = dot(normalize(Nz), normalize(Vz));
float u = UV.x, v = UV.y;
float2 uv;
float clipx = 1;
if (Sweep > 0.5)
{
    float e = 1 - (1 - RT) * (1 - RT);
    float head = e * (1 + SweepLen);
    uv = float2((u - head + SweepLen) / SweepLen, v);
    clipx = step(0.0, uv.x) * step(uv.x, 1.0);
}
else
{
    uv = float2(u * TileU + v * Shear + PR * 7.31, v * TileV - T * PanV + PR * 3.7);
}
float n = Texture2DSample(Noise, NoiseSampler, float2(u + PR * 5.1, v * 0.8 - T * 0.5)).r;
if (Sweep < 0.5) uv += (n - 0.5) * Warp * float2(1, 0.4);
float3 s = Texture2DSampleBias(Tex, TexSampler, uv, Blur).rgb;
float m = dot(s, Ch.rgb);
float2 uv2 = (Sweep > 0.5) ? uv : uv * float2(1, 0.8) + float2(0.37, 0.53 + T * PanV * 0.35);
float3 s2 = Texture2DSampleBias(Tex, TexSampler, uv2, Blur).rgb;
float env = lerp(1, smoothstep(0.0, EdgeHi, facing), EdgeAmt);
float vf = (VLo > 0 ? smoothstep(0, VLo, v) : 1) * (VHi > 0 ? smoothstep(0, VHi, 1 - v) : 1);
env *= lerp(vf, sqrt(vf), VSoft);
env *= lerp(1, smoothstep(0.15, 0.75, n), Patch);
float life = saturate(PA * env);
float mask = saturate((m - (1 - life * Cover)) / Soft) * clipx * saturate(life * 8);
float tone = saturate(s2.r * 0.75 + s.r * 0.25 + saturate(facing) * CoreAmt * life + ToneBias + BaseLift * (1 - v) * (1 - v) * life);
float3 lo = PC.rgb * ShadowK;
float3 hi = lerp(PC.rgb, float3(1, 1, 1), HiWhite) * HiK;
float3 col = lerp(lo, PC.rgb, smoothstep(0.05, 0.55, tone));
col = lerp(col, hi, smoothstep(0.55, 1.0, tone));
col = lerp(col, Warm.rgb, saturate(WarmAmt * (s2.g * 1.5 + WarmAll)));
float op = mask * Opacity * DF * lerp(1, vf, VSoft);
return float4(col * op, op * Occlude);
"""
SCAL = dict(Sweep=0, SweepLen=0.6, TileU=1, TileV=0.8, Shear=0.4, PanV=0.9, Warp=0.06, Blur=0, EdgeAmt=0, EdgeHi=0.7,
            VLo=0, VHi=0, Patch=0, Cover=1, Soft=0.3, CoreAmt=0, ToneBias=0, ShadowK=0.25, HiWhite=0.6, HiK=1.0,
            WarmAmt=0, WarmAll=0, Opacity=1, Occlude=1, VSoft=0, BaseLift=0, DepthFade=30)


def brush_master():
    m = material_private(KEY, "M_AB_Brush")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    BA.niagara_usage(m)
    g = BA.G(m)
    pc = g.e(unreal.MaterialExpressionParticleColor)
    df = g.e(unreal.MaterialExpressionDepthFade)
    MEL.connect_material_expressions(g.scalar("DepthFade", SCAL["DepthFade"]), "", df, "FadeDistance")
    ins = [("UV", (g.e(unreal.MaterialExpressionTextureCoordinate), "")), ("PC", (pc, "")), ("PA", (pc, "A")),
           ("RT", (g.e(unreal.MaterialExpressionParticleRelativeTime), "")), ("PR", (g.e(unreal.MaterialExpressionParticleRandom), "")),
           ("T", (g.e(unreal.MaterialExpressionTime), "")), ("N", (g.e(unreal.MaterialExpressionVertexNormalWS), "")),
           ("V", (g.e(unreal.MaterialExpressionCameraVectorWS), "")), ("DF", (df, "")),
           ("Tex", (g.texobj("Tex", f"{ROOT}/Textures/{KEY}/T_AB_Brush"), "")),
           ("Noise", (g.texobj("Noise", f"{ROOT}/Textures/{KEY}/T_AB_Noise"), "")),
           ("Ch", (g.vector("Ch", unreal.LinearColor(1, 0, 0, 0)), "")),
           ("Warm", (g.vector("Warm", unreal.LinearColor(1.0, 0.72, 0.36, 1)), ""))]
    ins += [(k, (g.scalar(k, d), "")) for k, d in SCAL.items() if k != "DepthFade"]
    c = g.custom(CODE, ins, unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    for mask, prop in (((1, 1, 1, 0), unreal.MaterialProperty.MP_EMISSIVE_COLOR), ((0, 0, 0, 1), unreal.MaterialProperty.MP_OPACITY)):
        cm = g.e(unreal.MaterialExpressionComponentMask, x=-100, r=bool(mask[0]), g=bool(mask[1]), b=bool(mask[2]), a=bool(mask[3]))
        MEL.connect_material_expressions(c, "", cm, "")
        MEL.connect_material_property(cm, "", prop)
    MEL.recompile_material(m)
    EAL.save_asset(f"{ROOT}/Materials/{KEY}/M_AB_Brush")


CH_R, CH_G, CH_B = (1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0)


def inst(name, ch=CH_R, tex="T_AB_Brush", warm=None, **sc):
    v = {"Ch": ch}
    if warm:
        v["Warm"] = warm
    mi_private(KEY, name, f"{KEY}/M_AB_Brush", sc, {"Tex": f"{KEY}/{tex}"}, v)


def assets():
    import_private(KEY, tiling=("T_AB_Brush", "T_AB_Noise"))
    brush_master()
    col = dict(EdgeAmt=1, VLo=0.08, VHi=0.5, VSoft=1)
    # column layers, inside -> outside
    inst("MI_AB_Small", TileU=1, TileV=0.55, Shear=0.55, PanV=0.8, Blur=1, Cover=1.15, Soft=0.5, CoreAmt=0.3, ToneBias=0.05, BaseLift=0.5,
         ShadowK=0.3, HiWhite=0.55, HiK=0.95, Opacity=0.95, Occlude=0.95, EdgeHi=0.8, **col)
    inst("MI_AB_Big", TileU=1, TileV=0.7, Shear=0.42, PanV=1.0, Blur=1.5, Cover=0.98, Soft=0.45, BaseLift=0.35, ShadowK=0.4, HiWhite=0.35,
         HiK=0.9, Opacity=0.85, Occlude=0.85, EdgeHi=0.45, Patch=0.2, **col)
    inst("MI_AB_Dark", CH_B, TileU=1.5, TileV=0.75, Shear=0.5, PanV=1.15, Cover=1.12, Soft=0.3, ShadowK=1, HiWhite=0, HiK=1,
         Opacity=0.9, Occlude=1, EdgeHi=0.3, Patch=0.3, **dict(col, VLo=0.22))
    inst("MI_AB_Warm", CH_G, TileU=1, TileV=0.7, Shear=0.45, PanV=1.05, Cover=1.0, Soft=0.4, WarmAmt=1, WarmAll=1, Opacity=1,
         Occlude=0.8, EdgeHi=0.6, **col)
    inst("MI_AB_Fine", CH_G, TileU=1.2, TileV=0.9, Shear=0.8, PanV=1.4, Cover=1.0, Soft=0.5, HiWhite=0.5, ToneBias=0.3, BaseLift=0.2, Opacity=0.35,
         Occlude=0.4, EdgeHi=0.25, **col)
    # foot
    inst("MI_AB_Skirt", TileU=2, TileV=0.35, Shear=1.1, PanV=0.5, Cover=0.9, Soft=0.35, EdgeAmt=1, EdgeHi=0.5, VLo=0.02, VHi=0.75,
         ShadowK=0.3, HiWhite=0.5, Opacity=0.8, Occlude=0.8, Patch=0.4)
    inst("MI_AB_Ground", TileU=3, TileV=0.35, Shear=1.5, PanV=0.35, Cover=0.75, Soft=0.5, VLo=0.3, VHi=0.65, ShadowK=0.4, HiWhite=0.3,
         Opacity=0.6, Occlude=0.5, DepthFade=3, Patch=0.8)
    inst("MI_AB_GroundDark", TileU=2, TileV=0.35, Shear=1.2, PanV=0.2, Cover=1.1, Soft=0.8, VLo=0.2, VHi=0.6, ShadowK=1, HiWhite=0, HiK=1,
         Opacity=0.75, Occlude=1, DepthFade=3)
    # travelling streaks
    st = dict(tex="T_AB_Streak", Sweep=1, Cover=1.0, Soft=0.8, DepthFade=10)
    inst("MI_AB_Wisp", SweepLen=0.75, Patch=0.85, ToneBias=0.15, HiWhite=0.65, ShadowK=0.4, Opacity=0.95, Occlude=0.6, **st)
    inst("MI_AB_WispDark", SweepLen=0.7, ShadowK=1, HiWhite=0, Opacity=0.85, Occlude=1, **st)
    inst("MI_AB_Helix", SweepLen=0.8, Patch=0.5, WarmAmt=1, WarmAll=1, Opacity=0.95, Occlude=0.6, **st)
    # flying squares, lit slabs, soft light
    inst("MI_AB_Paper", TileU=0.15, TileV=0.1, Shear=0, PanV=0, Cover=4, Soft=0.3, ToneBias=0.2, HiWhite=0.7, ShadowK=0.5, DepthFade=3)
    mi_private(KEY, "MI_AB_Slab", "M_KW_FX_Debris", {"EmberAmt": 0, "Roughness": 0.9})
    mi_private(KEY, "MI_AB_Soft", "M_KW_FX_Add", {"Intensity": 1, "HotCore": 0, "DepthFade": 120}, {"Tex": "T_KW_Glow"})
    mi_private(KEY, "MI_AB_SoftGround", "M_KW_FX_Add", {"Intensity": 1, "HotCore": 0, "DepthFade": 3, "NoiseMul": 0.4}, {"Tex": "T_KW_Glow"})
    mi_private(KEY, "MI_AB_Spark", "M_KW_FX_Add", {"Intensity": 1.5, "HotCore": 0.6, "HotPower": 2, "DepthFade": 8}, {"Tex": "T_KW_Spark"})


R2 = "2.0 * @RAD / @S"          # meshes are authored with ground radius 50


def env(i, o):
    return f"saturate(@A / {i}) * saturate((1.0 - @A) / {o})"


def C_(k, a):
    return f"float4(@C.rgb * {k}, {a})"


@system(NAME, 3.3, user=("Color", "Scale", "Radius"), color=(0.10, 0.60, 0.46), radius=300.0, bounds=(800, 800, 1000))
def _(s, c, L):
    T, HOLD = 0.5, 2.3                  # burst time, column life
    P = dict(r="mesh", cycle=c, loop=L, pos="@O")
    up = "(1.0 - pow(saturate(1.0 - @A * 11.0), 3.0))"          # 0.2 s ease-out rise
    thin = "(1.0 - 0.35 * saturate((@A - 0.72) / 0.28))"
    axes = f"float3({thin} * (1.55 - 0.4 * {up}), {thin} * (1.55 - 0.4 * {up}), 0.2 + 0.8 * {up} + 0.1 * @A)"

    # ---- ground
    E(s, "GroundDark", mesh=f"{KEY}/SM_AB_Disc", mat=f"{KEY}/MI_AB_GroundDark", t0=0.05, life=2.9, size=R2, spin=-1.0,
      color=C_(0.06, env(0.2, 0.25)), sort=0, **dict(P, pos="@O + float3(0,0,3)"))
    E(s, "GroundGlow", mesh=PLANE, mat=f"{KEY}/MI_AB_SoftGround", t0=0.1, life=2.8, size="3.6 * @RAD / @S",
      color=C_(0.7, env(0.22, 0.3)), sort=1, **dict(P, pos="@O + float3(0,0,5)"))
    E(s, "GroundSwirl", mesh=f"{KEY}/SM_AB_Disc", mat=f"{KEY}/MI_AB_Ground", t0=0.0, life=3.0, size="2.4 * @RAD / @S", spin=-2.6,
      color=C_(0.6, env(0.15, 0.3)), sort=2, **dict(P, pos="@O + float3(0,0,7)"))
    for k in range(3):
        tx, ty, sn, cs = "(-sin(@M * @TAU))", "cos(@M * @TAU)", f"sin(0.5 * (0.18 + 0.55 * @R) * {'saturate(@AGE * 8.0)'})", f"cos(0.5 * (0.18 + 0.55 * @R) * {'saturate(@AGE * 8.0)'})"
        ys, yc = "sin(@Q * 3.0)", "cos(@Q * 3.0)"
        h = "(-34.0 + 46.0 * (1.0 - pow(1.0 - saturate(@AGE * 6.0), 3.0)) + 14.0 * sin(saturate(@AGE * 4.0) * 3.14159) - 44.0 * saturate((@A - 0.62) / 0.3))"
        E(s, f"Slab{k}", r="mesh", mesh=f"{KEY}/SM_AB_Slab{k+1}", mat=f"{KEY}/MI_AB_Slab", cycle=c, loop=L, t0=T - 0.03 + 0.03 * k, count=7, life=2.55,
          size="lerp(0.24, 0.48, rand(1.0)) * @RAD / @S", keep_pos=True, pos=f"@O + {RINGDIR} * @RAD * (0.52 + 0.55 * @Q)",
          axes="float3(1.0, 1.0, 1.4)", color="float4(0.15, 0.17, 0.17, 1.0)",
          update=[("Particles.Position", "pos", f"@P0 + float3(0,0,{h} * @S)"),
                  ("Particles.MeshOrientation", "quat",
                   f"float4({sn} * ({tx} * {yc} + {ty} * {ys}), {sn} * ({ty} * {yc} - {tx} * {ys}), {cs} * {ys}, {cs} * {yc})")])

    # ---- gather: wind lines close in, paper squares orbit
    E(s, "Gather", mesh=f"{KEY}/SM_AB_ArcFlat", mat=f"{KEY}/MI_AB_Wisp", bursts=[(2, 0.0), (2, 0.1), (2, 0.2), (1, 0.3)], life=(0.4, 0.55),
      size=R2, axes="float3(1, 1, 1.2)", grow="(1.15 - 0.6 * @A) * (0.75 + 0.4 * @R)", rot=True, spin=-3.0,
      color=C_(1.1, "saturate((1.0 - @A) * 4.0)"), sort=7, **dict(P, pos="@O + float3(0, 0, 15.0 + 110.0 * rand(1.0))"))
    orb = "(@M * @TAU - 5.0 * @AGE)"
    E(s, "Paper", r="mesh", mesh=PLANE, mat=f"{KEY}/MI_AB_Paper", cycle=c, loop=L, t0=0.0, count=14, life=(0.5, 0.75), size=(10, 30),
      axes="float3(1.0, 0.7, 1.0)", color=C_(1.3, env(0.15, 0.2)), sort=8,
      update=[("Particles.Position", "pos", f"@O + float3(cos({orb}), sin({orb}), 0) * @RAD * (0.25 + 0.75 * (1.0 - @A)) * (0.6 + 0.5 * @R) + float3(0,0, (40.0 + 190.0 * @Q + 90.0 * @A) * @S)"),
              ("Particles.MeshOrientation", "quat", "float4(normalize(float3(@M - 0.5, @R - 0.5, @Q - 0.5)) * sin(3.0 * @AGE + @M * 6.0), cos(3.0 * @AGE + @M * 6.0))")])

    # ---- column
    E(s, "Halo", mat=f"{KEY}/MI_AB_Soft", cycle=c, loop=L, t0=T - 0.05, count=1, life=HOLD, size="2.3 * @RAD / @S", aspect=1.7,
      pos="@O + float3(0,0, 1.1 * @RAD)", color=C_(0.45, env(0.1, 0.35)), sort=1)
    E(s, "BaseGlow", mat=f"{KEY}/MI_AB_Soft", cycle=c, loop=L, t0=T - 0.02, count=1, life=HOLD - 0.1, size="1.9 * @RAD / @S", aspect=0.7,
      pos="@O + float3(0,0, 0.4 * @RAD)", color=f"float4(lerp(@C.rgb, float3(1,1,1), 0.4) * 1.15, {env(0.08, 0.35)})", sort=2)
    E(s, "ColSmall", mesh=f"{KEY}/SM_AB_ColSmall", mat=f"{KEY}/MI_AB_Small", t0=T, life=HOLD - 0.1, size=R2, axes=axes, spin=-5.0,
      color=C_(1.3, env(0.05, 0.32)), sort=3, **P)
    E(s, "ColBig", mesh=f"{KEY}/SM_AB_ColBig", mat=f"{KEY}/MI_AB_Big", t0=T, life=HOLD, size=R2, axes=axes, spin=-3.5,
      color=C_(1.1, env(0.06, 0.35)), sort=4, **P)
    E(s, "ColDark", mesh=f"{KEY}/SM_AB_ColBig", mat=f"{KEY}/MI_AB_Dark", t0=T + 0.06, life=HOLD - 0.15, size="2.06 * @RAD / @S", axes=axes, spin=-4.2,
      color=C_(0.2, env(0.08, 0.3)), sort=8, **P)
    E(s, "ColWarm", mesh=f"{KEY}/SM_AB_ColSmall", mat=f"{KEY}/MI_AB_Warm", t0=T + 0.05, life=HOLD + 0.1, size="2.25 * @RAD / @S", axes=axes, spin=-4.6,
      color=C_(1.0, env(0.06, 0.25)), sort=6, **P)
    E(s, "ColFine", mesh=f"{KEY}/SM_AB_ColBig", mat=f"{KEY}/MI_AB_Fine", t0=T + 0.02, life=HOLD, size="2.25 * @RAD / @S", axes=axes, spin=-5.5,
      color=C_(1.1, env(0.05, 0.35)), sort=7, **P)

    # ---- foot
    foot = "float3(0.8 + 0.5 * @A, 0.8 + 0.5 * @A, 0.5 + 0.5 * @R)"
    E(s, "Skirt", mesh=f"{KEY}/SM_AB_Skirt", mat=f"{KEY}/MI_AB_Skirt", bursts=[(1, T), (1, T + 0.5), (1, T + 1.0), (1, T + 1.45)], life=0.85, size="2.3 * @RAD / @S",
      axes=foot, spin=-4.0, color=C_(1.3, env(0.2, 0.6)), sort=6, **P)
    E(s, "FootDark", mesh=f"{KEY}/SM_AB_Arc", mat=f"{KEY}/MI_AB_WispDark", bursts=[(2, T), (2, T + 0.35), (2, T + 0.7), (2, T + 1.05), (2, T + 1.4)], life=(0.5, 0.75),
      size="(1.2 + 0.5 * rand(1.0)) * @RAD / @S", axes="float3(1,1,1.5)", rot=True, spin=-3.0, color=C_(0.07, "saturate((1.0 - @A) * 3.0)"), sort=8,
      **dict(P, pos="@O + float3(0,0, 10.0 + 30.0 * rand(1.0))"))

    # ---- orbiting crescents, tilted
    tilt = "0.5 * 0.45 * (@R - 0.35)"
    yaw = "0.5 * (@M * @TAU - 3.0 * @AGE)"
    E(s, "Wisps", r="mesh", mesh=f"{KEY}/SM_AB_Arc", mat=f"{KEY}/MI_AB_Wisp", cycle=c, loop=L, rate=6, t0=T, t1=T + 1.75, life=(0.45, 0.8),
      size="(0.95 + 0.5 * rand(1.0)) * @RAD / @S", axes="float3(1, 1, 0.8 + @Q)", pos="@O + float3(0,0, (0.1 + 1.7 * rand(1.0)) * @RAD)",
      update=[("Particles.MeshOrientation", "quat", f"float4(sin({tilt}) * cos({yaw}), sin({tilt}) * sin({yaw}), cos({tilt}) * sin({yaw}), cos({tilt}) * cos({yaw}))")],
      color=C_(0.75, "saturate(@A * 6.0) * saturate((1.0 - @A) * 2.0)"), sort=9)

    # ---- flecks + sparks carried round the column
    orb2 = "(@M * @TAU - (4.0 + 3.0 * @R) * @AGE)"
    E(s, "Flecks", r="mesh", mesh=PLANE, mat=f"{KEY}/MI_AB_Paper", cycle=c, loop=L, rate=16, t0=T, t1=T + 1.6, life=(0.6, 1.0), size=(8, 22),
      axes="float3(1.0, 0.5, 1.0)", color=C_(0.08, env(0.1, 0.15)), sort=8,
      update=[("Particles.Position", "pos", f"@O + float3(cos({orb2}), sin({orb2}), 0) * @RAD * (0.5 + 0.3 * @R + 0.2 * @A) + float3(0,0, (0.1 + 1.2 * @Q + 1.2 * @A) * @RAD)"),
              ("Particles.MeshOrientation", "quat", "float4(normalize(float3(@M - 0.5, @R - 0.5, @Q - 0.5)) * sin(4.0 * @AGE + @M * 6.0), cos(4.0 * @AGE + @M * 6.0))")])
    E(s, "Sparks", mat=f"{KEY}/MI_AB_Spark", cycle=c, loop=L, rate=26, t0=T, t1=T + 1.8, life=(0.4, 0.8), size=(6, 12), aspect=3.0, align="vel",
      pos=f"@O + {RINGDIR} * @RAD * (0.35 + 0.35 * @R) + float3(0,0, 1.6 * @Q * @RAD)",
      vel="(float3(sin(@M * @TAU), -cos(@M * @TAU), 0) * 420.0 + float3(0,0,260.0)) * @S", drag=0.8,
      color=f"float4(lerp(@C.rgb, float3(1,1,1), 0.5), {FADE})", sort=9)

    # ---- dissolve: warm spiral lines, then nothing
    E(s, "Helix", mesh=f"{KEY}/SM_AB_Helix", mat=f"{KEY}/MI_AB_Helix", bursts=[(1, T + 1.55), (1, T + 1.75)], life=(0.75, 0.9), size="0.95 * @RAD / @S",
      axes="float3(1, 1, 1.7)", rot=True, spin=-2.5, color=C_(1.0, "saturate((1.0 - @A) * 3.0)"), sort=8, **P)
    E(s, "Light", r="light", cycle=c, loop=L, t0=T - 0.1, count=1, life=HOLD, size="3.0 * @RAD / @S", pos="@O + float3(0,0, 0.5 * @RAD)", hq=True,
      color=f"float4(@C.rgb * 9.0 * {env(0.1, 0.35)}, 1.0)")
