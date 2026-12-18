"""Builds /Game/KachiWars/VFX/Materials/swordtrail/M_KW_SwordTrail: the material of the sword trail ribbon
(UKWWeaponTrailComponent). Shading follows the owner's Unity "SwordSlashVFX" shader (procedural, no textures):
stretched Voronoi speed lines + fBm wisps, a hot core near the blade tip side, ragged edges eroded by noise that thin
out along the tail, and a ramp deep -> edge -> mid -> white core, all derived from the hero colour.

Mesh contract (written by the component):
  UV0.x  0 at the blade (newest sample) .. 1 at the end of the trail (oldest)
  UV0.y  0 at the hilt side .. 1 at the blade tip
  UV1.x  distance travelled by the tip, in metres (noise sticks to the swing instead of sliding)
  Vertex colour R: swing intensity 0..1 (tip speed)
Parameters: Color (hero colour), Emission (default 1.6).

Run: kw_run.ps1 py <this file> -AllowRender
"""
import unreal

MEL = unreal.MaterialEditingLibrary
DIR = "/Game/KachiWars/VFX/Materials/swordtrail"
NAME = "M_KW_SwordTrail"

CODE = r"""
struct FKWTrail
{
    float2 H2(float2 p)
    {
        p = float2(dot(p, float2(127.1, 311.7)), dot(p, float2(269.5, 183.3)));
        return frac(sin(p) * 43758.5453);
    }
    float H1(float2 p) { return frac(sin(dot(p, float2(12.9898, 78.233))) * 43758.5453); }
    float Vor(float2 p)
    {
        float2 i = floor(p); float2 f = frac(p); float md = 8.0;
        for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++)
        {
            float2 g = float2(x, y);
            float2 r = g + H2(i + g) - f;
            md = min(md, dot(r, r));
        }
        return sqrt(md);
    }
    float VN(float2 p)
    {
        float2 i = floor(p); float2 f = frac(p);
        float2 u = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(H1(i), H1(i + float2(1, 0)), u.x), lerp(H1(i + float2(0, 1)), H1(i + float2(1, 1)), u.x), u.y);
    }
    float Fbm(float2 p)
    {
        float v = 0.0; float a = 0.5;
        for (int o = 0; o < 3; o++) { v += VN(p) * a; p *= 2.03; a *= 0.5; }
        return v / 0.875;
    }
};
FKWTrail T;

float age = saturate(UV.x);
float v = saturate(UV.y);
float d = Dist;

// speed lines and wisps live on the swept path (distance), with a slow crawl so they feel alive
float cells = T.Vor(float2(d * 1.6 - Time * 0.8, v * 9.0));
float lines = pow(saturate(1.0 - cells), 5.0);
float n = T.Fbm(float2(d * 1.1 - Time * 0.5, v * 4.0));
float wisps = saturate((n - 0.35) / 0.55) * 0.5;
float tex = saturate(lines * 1.6 + wisps);

// across the blade: core sits toward the tip (0.68 like the original)
float c = 0.68;
float dd = v < c ? (c - v) / c : (v - c) / (1.0 - c);
float core = 1.0 - dd;

// ragged edges eroding harder toward the end of the tail
float streak = T.Fbm(float2(d * 0.9 - Time * 0.6, v * 9.0));
float shape = core + (streak - 0.5) * 0.45 + lines * 0.25;
float thr = lerp(0.02, 0.85, pow(age, 1.3) * 0.55 + 0.45 * age * 0.5);
float shapeMask = saturate((shape - thr) / 0.3);
shapeMask = shapeMask * shapeMask * (3.0 - 2.0 * shapeMask);

// the newest edge (the blade itself) is sharp; the very end dies out
float headMask = saturate(age / 0.015 + 0.6);
float tailMask = saturate((1.0 - age) / 0.12);
float mask = shapeMask * headMask * tailMask * saturate(Intensity);

float heat = pow(1.0 - age, 0.8);
float headSpot = exp(-age * 9.0) * core * 1.3;
float x = saturate((tex * 0.55 + core * core * 0.7) * heat + headSpot) * mask;

// ramp from the hero colour: dark body (contrast on the bright arena) -> saturated edge -> light mid -> white core
float3 cc = max(Col, 0.001);
float3 deepC = cc * 0.18;
float3 edgeC = cc * 1.25;
float3 midC = lerp(cc, float3(1, 1, 1), 0.45) * 2.0;
float3 coreC = float3(3.5, 3.5, 3.5);
float3 col = lerp(deepC, edgeC, saturate((x - 0.08) / 0.27));
col = lerp(col, midC, saturate((x - 0.35) / 0.30));
col = lerp(col, coreC, saturate((x - 0.72) / 0.23));
col *= Emission;

float alpha = mask * saturate(0.45 + x * 1.4) * lerp(1.0, 0.55, age);
return float4(col, saturate(alpha));
"""


def main():
    path = f"{DIR}/{NAME}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, DIR, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)

    e = lambda cls, x, y: MEL.create_material_expression(m, cls, x, y)
    uv0 = e(unreal.MaterialExpressionTextureCoordinate, -900, -200)
    uv1 = e(unreal.MaterialExpressionTextureCoordinate, -900, 0)
    uv1.set_editor_property("coordinate_index", 1)
    uv1m = e(unreal.MaterialExpressionComponentMask, -700, 0)
    uv1m.set_editor_property("r", True)
    MEL.connect_material_expressions(uv1, "", uv1m, "")
    vc = e(unreal.MaterialExpressionVertexColor, -900, 150)
    col = e(unreal.MaterialExpressionVectorParameter, -900, 300)
    col.set_editor_property("parameter_name", "Color")
    col.set_editor_property("default_value", unreal.LinearColor(0.15, 0.45, 1.0, 1.0))
    emi = e(unreal.MaterialExpressionScalarParameter, -900, 450)
    emi.set_editor_property("parameter_name", "Emission")
    emi.set_editor_property("default_value", 1.6)
    tm = e(unreal.MaterialExpressionTime, -900, 550)

    c = e(unreal.MaterialExpressionCustom, -400, 0)
    c.set_editor_property("code", CODE)
    c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    ins = []
    for n in ["UV", "Dist", "Intensity", "Col", "Emission", "Time"]:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        ins.append(ci)
    c.set_editor_property("inputs", ins)
    MEL.connect_material_expressions(uv0, "", c, "UV")
    MEL.connect_material_expressions(uv1m, "", c, "Dist")
    MEL.connect_material_expressions(vc, "R", c, "Intensity")
    MEL.connect_material_expressions(col, "", c, "Col")
    MEL.connect_material_expressions(emi, "", c, "Emission")
    MEL.connect_material_expressions(tm, "", c, "Time")

    rgb = e(unreal.MaterialExpressionComponentMask, -150, -50)
    for k in ("r", "g", "b"):
        rgb.set_editor_property(k, True)
    a = e(unreal.MaterialExpressionComponentMask, -150, 100)
    a.set_editor_property("a", True)
    MEL.connect_material_expressions(c, "", rgb, "")
    MEL.connect_material_expressions(c, "", a, "")
    MEL.connect_material_property(rgb, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(a, "", unreal.MaterialProperty.MP_OPACITY)

    MEL.recompile_material(m)
    unreal.EditorAssetLibrary.save_asset(path)
    unreal.log(f"kwvfx: built {path}")
    print("kwswordtrail: built OK")


main()
