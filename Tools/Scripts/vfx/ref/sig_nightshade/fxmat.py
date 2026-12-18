"""Private master for the hero signature effects (copied per key: sig_vanguard / sig_nightshade / sig_raven).

M_<P>_FX: unlit ALPHA-COMPOSITE FX material, so one pass carries both a glow (emissive, little alpha) and a dark
contrast body (alpha, little emissive). That is what keeps the effect readable on the bright arena floor.
Texture channels (Chan 0):  R = glow mask   G = dark body mask   B = secondary-hue mask
Chan 1 (smoke flipbook T_KW_Smoke_4x4, Grid 4): body = density (A), glow = soft rim of the density.
Colours: c = particle colour (User.Color * k), optionally hue-rotated by Hue (rad); the secondary colour is c rotated by
SecHue (pi gives the complementary hue: sky blue -> molten orange). Erode 1: particle alpha drives a noise threshold.
"""
from refkit import *

CODE = r"""
float a = PA;
float2 uv = UV;
float ang = RotSpeed * T + PR * 6.2831 * RandRot;
float sn = sin(ang), cs = cos(ang);
float2 dd = (uv - 0.5) / max(UVScale, 0.01);
uv = float2(dd.x * cs - dd.y * sn, dd.x * sn + dd.y * cs) + 0.5;
float2 nuv = UV * float2(NU, NV) + float2(PanU, PanV) * T + PR * float2(3.17, 1.73);
float n = Texture2DSample(Noise, NoiseSampler, nuv).r;
uv += (n - 0.5) * Warp;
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
smp *= step(0.0, uv.x) * step(uv.x, 1.0) * step(0.0, uv.y) * step(uv.y, 1.0);
float g = smp.r; float b = smp.g; float s = smp.b;
if (Chan > 0.5)
{
    float d = smp.a;
    b = d;
    g = saturate(d * (1 - d) * 4.0) * RimA * saturate(1 - smp.g * RimLit) + d * smp.r * HeatA;
    s = 0;
}
float en = Texture2DSample(Noise, NoiseSampler, UV * float2(ErU, ErV) + PR * float2(7.3, 2.9)).g;
float em = lerp(1.0, en * 1.7, ErNoise);
float th = (1 - a) * Erode;
float dv = max(1 - th, 0.05);
g = saturate((g * em - th) / dv);
b = saturate((b * lerp(1.0, en * 1.7, ErNoise * 1.2) - th) / dv);
s = saturate((s * em - th) / dv);
float fade = lerp(a, 1, Erode);
float3 K = float3(0.57735, 0.57735, 0.57735);
float3 c0 = PC.rgb;
float mx = max(c0.r, max(c0.g, c0.b));
float3 c = max(c0 * cos(Hue) + cross(K, c0) * sin(Hue) + K * dot(K, c0) * (1 - cos(Hue)), 0);
c = max(c - min(c.r, min(c.g, c.b)) * HueSat, 0);
c *= mx / max(max(c.r, max(c.g, c.b)), 0.0001);
float3 c2 = max(c * cos(SecHue) + cross(K, c) * sin(SecHue) + K * dot(K, c) * (1 - cos(SecHue)), 0);
c2 = max(c2 - min(c2.r, min(c2.g, c2.b)) * 0.9, 0);
c2 *= mx / max(max(c2.r, max(c2.g, c2.b)), 0.0001);
float3 col = c * g * Intensity + lerp(float3(1, 1, 1), c, HotSat) * pow(saturate(g), HotPower) * HotCore;
col += lerp(c, BodyTint.rgb * mx, BodyTintAmt) * b * BodyK;
col += c2 * s * SecK + lerp(float3(1, 1, 1), c2, 0.4) * pow(saturate(s), HotPower) * SecHot;
float op = saturate(g * Opac + b * BodyOpac + s * SecOpac);
float f = fade * DF;
return float4(col * f, op * f);
"""

PARAMS = dict(RotSpeed=0, RandRot=0, UVScale=1, NU=1, NV=1, PanU=0, PanV=0, Warp=0, Grid=0, FlipRate=1, Chan=0,
              RimA=1, RimLit=0, HeatA=0, ErU=2, ErV=2, ErNoise=1, Erode=0, Hue=0, HueSat=0, SecHue=3.14159,
              Intensity=1.2, HotCore=0.4, HotPower=4, HotSat=0.3, BodyK=0.05, BodyOpac=0, BodyTintAmt=0,
              SecK=0, SecHot=0, SecOpac=0, Opac=0.3)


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
    noise = g.texobj("Noise", f"{ROOT}/Textures/T_KW_Noise")
    dd = g.scalar("DepthFade", 20.0)
    df = g.e(unreal.MaterialExpressionDepthFade)
    MEL.connect_material_expressions(dd, "", df, "FadeDistance")
    ins = [("UV", (uv, "")), ("PC", (pc, "")), ("PA", (pc, "A")), ("RT", (rt, "")), ("PR", (pr, "")), ("T", (t, "")),
           ("Tex", (tex, "")), ("Noise", (noise, "")), ("DF", (df, ""))]
    for k, d in PARAMS.items():
        ins.append((k, (g.scalar(k, float(d)), "")))
    ins.append(("BodyTint", (g.vector("BodyTint", unreal.LinearColor(0.02, 0.02, 0.03, 1)), "")))
    c = g.custom(CODE, ins, unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    rgb = g.e(unreal.MaterialExpressionComponentMask, x=-100, r=True, g=True, b=True, a=False)
    al = g.e(unreal.MaterialExpressionComponentMask, x=-100, r=False, g=False, b=False, a=True)
    MEL.connect_material_expressions(c, "", rgb, "")
    MEL.connect_material_expressions(c, "", al, "")
    MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(al, "", unreal.MaterialProperty.MP_OPACITY)
    MEL.recompile_material(m)
    EAL.save_asset(f"{ROOT}/Materials/{key}/{name}")


FLOOR_CODE = r"""
float2 g = abs(frac(WP.xy / 400.0) - 0.5);
float l1 = step(0.485, max(g.x, g.y));
float l2 = step(0.43, max(g.x, g.y)) * (1 - step(0.44, max(g.x, g.y)));
return float3(0.036, 0.062, 0.165) * (1 - 0.55 * l1 - 0.25 * l2);
"""


def arena_floor(key):
    """Bright blue-grey tiled floor like the real arena (the default sheet floor is near-black)."""
    m = material_private(key, "M_SG_ArenaFloor")
    wp = MEL.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -600, 0)
    c = MEL.create_material_expression(m, unreal.MaterialExpressionCustom, -300, 0)
    c.set_editor_property("code", FLOOR_CODE)
    c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ci = unreal.CustomInput()
    ci.set_editor_property("input_name", "WP")
    c.set_editor_property("inputs", [ci])
    MEL.connect_material_expressions(wp, "", c, "WP")
    MEL.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = MEL.create_material_expression(m, unreal.MaterialExpressionConstant, -300, 200)
    rough.set_editor_property("r", 0.6)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.recompile_material(m)
    EAL.save_asset(f"{ROOT}/Materials/{key}/M_SG_ArenaFloor")


def map_post(key, alt_color=None, alt_pads=(), sun=6.0):
    """After build_ref: arena floor + stronger sun, move the harness pawn off pad 5, recolour some pads."""
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    fm = unreal.load_asset(f"{ROOT}/Materials/{key}/M_SG_ArenaFloor")
    na = []
    for a in eas.get_all_level_actors():
        if isinstance(a, unreal.StaticMeshActor):
            sm = a.static_mesh_component.static_mesh
            if sm and sm.get_name() == "Plane" and fm:
                a.static_mesh_component.set_material(0, fm)
        elif isinstance(a, unreal.PlayerStart):
            l = a.get_actor_location()
            a.set_actor_location(unreal.Vector(0, l.y * 4.0, 50), False, False)
        elif isinstance(a, unreal.DirectionalLight):
            a.light_component.set_editor_property("intensity", sun)
        elif isinstance(a, unreal.NiagaraActor):
            na.append(a)
    na.sort(key=lambda a: (round(a.get_actor_location().y), round(a.get_actor_location().x)))
    for i, a in enumerate(na):
        if alt_color and (i + 1) in alt_pads:
            a.niagara_component.set_variable_linear_color("Color", unreal.LinearColor(*alt_color, 1.0))
    print("[kwref] map_post", key, len(na), unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level())


def qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)


def yaw_quat(yaw):
    """HLSL quat for a rotation by yaw expression (rad) about Z."""
    return f"float4(0.0, 0.0, sin(0.5 * ({yaw})), cos(0.5 * ({yaw})))"
