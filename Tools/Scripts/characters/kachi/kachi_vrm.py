# Stdlib-only helpers to read Kachi_Final.vrm (glTF binary): material table + embedded PNGs.
import json, struct, os

VRM = r"C:\Users\My PC\Documents\Simso Project\PCWorthMobaArena\public\assets\models\Kachi_Final.vrm"
WORK = r"C:\Users\My PC\Documents\Kachi Wars\UnrealRig\Kachi"

# VRM material name -> Unreal material slot name (same table as blender/k10_build_kachi.py)
MAT_RENAME = {
    "N00_000_00_FaceMouth_00_FACE": "Kachi_FaceMouth", "N00_000_00_EyeIris_00_EYE": "Kachi_EyeIris",
    "N00_000_00_EyeHighlight_00_EYE": "Kachi_EyeHighlight", "N00_000_00_Face_00_SKIN": "Kachi_FaceSkin",
    "N00_000_00_EyeWhite_00_EYE": "Kachi_EyeWhite", "N00_000_00_FaceBrow_00_FACE": "Kachi_Brow",
    "N00_000_00_FaceEyeline_00_FACE": "Kachi_Eyeline", "N00_000_00_Body_00_SKIN": "Kachi_BodySkin",
    "N00_006_01_Shoes_01_CLOTH": "Kachi_Shoes", "N00_010_01_Onepiece_00_CLOTH_01": "Kachi_Cloth01",
    "Shirt_NewLogo": "Kachi_Shirt", "N00_001_01_Bottoms_01_CLOTH": "Kachi_Shorts",
    "N00_010_01_Onepiece_00_CLOTH_03": "Kachi_Cloth03", "N00_010_01_Onepiece_00_CLOTH_04": "Kachi_Cloth04",
    "N00_000_00_HairBack_00_HAIR": "Kachi_HairBack", "N00_000_Hair_00_HAIR": "Kachi_Hair"}

def _load():
    f = open(VRM, "rb").read()
    l = struct.unpack("<I", f[12:16])[0]
    j = json.loads(f[20:20 + l])
    off = 20 + l
    bl = struct.unpack("<I", f[off:off + 4])[0]
    binchunk = f[off + 8: off + 8 + bl]
    return j, binchunk

def tex_name(img_name):
    return "T_Kachi_" + img_name.strip("_").replace(" ", "_")

def extract_textures(out_dir):
    j, b = _load()
    os.makedirs(out_dir, exist_ok=True)
    out = {}
    for im in j["images"]:
        if im["name"] in ("Thumbnail", "Shader_NoneBlack", "Shader_NoneNormal", "MatcapWarp"):
            continue
        bv = j["bufferViews"][im["bufferView"]]
        data = b[bv.get("byteOffset", 0): bv.get("byteOffset", 0) + bv["byteLength"]]
        p = os.path.join(out_dir, tex_name(im["name"]) + ".png")
        open(p, "wb").write(data)
        out[im["name"]] = p
    return out

def material_table():
    """slot name -> dict(main, normal, emission (image names or None), emission_color, cull_off, blend, shade_color)"""
    j, _ = _load()
    imgs, texs = j["images"], j["textures"]
    res = {}
    for m in j["extensions"]["VRM"]["materialProperties"]:
        base = m["name"].replace(" (Instance)", "")
        slot = MAT_RENAME.get(base)
        if not slot: continue
        tp = m["textureProperties"]
        def img(k):
            if k not in tp: return None
            n = imgs[texs[tp[k]]["source"]]["name"]
            return None if n.startswith("Shader_None") or n == "MatcapWarp" else n
        fp, vp = m["floatProperties"], m["vectorProperties"]
        res[slot] = {"main": img("_MainTex"), "normal": img("_BumpMap"), "emission": img("_EmissionMap"),
                     "emission_color": vp.get("_EmissionColor", [0, 0, 0, 1]), "shade_color": vp.get("_ShadeColor", [1, 1, 1, 1]),
                     "cull_off": fp.get("_CullMode", 2) == 0, "blend": int(fp.get("_BlendMode", 0)),
                     "cutoff": fp.get("_Cutoff", 0.5)}
    return res

if __name__ == "__main__":
    print(extract_textures(os.path.join(WORK, "textures_all")))
    for k, v in material_table().items(): print(k, v)
