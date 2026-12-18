"""Shared kit for the reference-study effects (Tools/Scripts/vfx/ref). Runs inside the headless editor.

Re-uses the main VFX toolchain (E(), helpers, material masters) without touching its assets:
  from refkit import *      -> everything in build_systems_common (E, flash, sparks, system, ...) plus
  BA                        -> build_assets.py namespace (new_material, G, common_inputs, niagara_usage, mi, ...)
  import_private(key)       -> imports ref/<key>/textures/*.png and ref/<key>/meshes/*.obj into private sub-folders
  mi_private(key, name, parent, scalars, textures, vectors) -> instance at Materials/<key>/<name>
In E() use mat="<key>/MI_x" and mesh="<key>/SM_x" for private assets.
"""
import os
import sys

REF = os.path.dirname(os.path.abspath(__file__))
VFX = os.path.dirname(REF)
for _p in (VFX, REF):
    if _p not in sys.path:
        sys.path.insert(0, _p)
from build_systems_common import *   # noqa
import systems_more                  # noqa: F401
import unreal

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary


class _NS:
    pass


def _load_build_assets():
    """build_assets.py runs main() when imported; load its functions without that call."""
    p = os.path.join(VFX, "build_assets.py")
    src = open(p, encoding="utf-8").read().rstrip()
    assert src.endswith("\nmain()"), "build_assets.py layout changed"
    d = {"__file__": p, "__name__": "build_assets_lib"}
    exec(compile(src[: -len("main()")], p, "exec"), d)
    n = _NS()
    n.__dict__.update(d)
    n.raw = d
    return n


BA = _load_build_assets()


def _mkdir(d):
    if not EAL.does_directory_exist(d):
        EAL.make_directory(d)


def import_private(key, tiling=()):
    tex_src, mesh_src = os.path.join(REF, key, "textures"), os.path.join(REF, key, "meshes")
    tdir, mdir = f"{ROOT}/Textures/{key}", f"{ROOT}/Meshes/{key}"
    if os.path.isdir(tex_src):
        _mkdir(tdir)
        for n in BA.import_files(tex_src, tdir, ".png"):
            t = unreal.load_asset(f"{tdir}/{n}")
            if not t:
                print("[kwref] texture import FAILED", n)
                continue
            t.set_editor_property("srgb", False)
            t.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_EFFECTS)
            if n not in tiling:
                t.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
                t.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
            EAL.save_asset(f"{tdir}/{n}")
    if os.path.isdir(mesh_src):
        _mkdir(mdir)
        for n in BA.import_files(mesh_src, mdir, ".obj"):
            m = unreal.load_asset(f"{mdir}/{n}")
            if not isinstance(m, unreal.StaticMesh):
                print("[kwref] mesh import FAILED", n, m)
                continue
            try:
                ns = m.get_editor_property("nanite_settings")
                ns.set_editor_property("enabled", False)
                m.set_editor_property("nanite_settings", ns)
            except Exception as e:
                print("[kwref] nanite", e)
            b = m.get_bounding_box()
            print("[kwref] mesh", n, b.min, b.max)
            EAL.save_asset(f"{mdir}/{n}")


def mi_private(key, name, parent, scalars=None, textures=None, vectors=None):
    """parent: master name ('M_KW_FX_Add', or '<key>/M_x'). textures: {'Tex': 'T_KW_Glow'} or '<key>/T_x'."""
    _mkdir(f"{ROOT}/Materials/{key}")
    p = f"{ROOT}/Materials/{key}/{name}"
    if EAL.does_asset_exist(p):
        inst = unreal.load_asset(p)
        MEL.clear_all_material_instance_parameters(inst)
    else:
        inst = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, f"{ROOT}/Materials/{key}", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    inst.set_editor_property("parent", unreal.load_asset(f"{ROOT}/Materials/{parent}"))
    for k, v in (scalars or {}).items():
        MEL.set_material_instance_scalar_parameter_value(inst, k, float(v))
    for k, v in (textures or {}).items():
        MEL.set_material_instance_texture_parameter_value(inst, k, unreal.load_asset(f"{ROOT}/Textures/{v}"))
    for k, v in (vectors or {}).items():
        MEL.set_material_instance_vector_parameter_value(inst, k, unreal.LinearColor(*v))
    MEL.update_material_instance(inst)
    EAL.save_asset(p)


def material_private(key, name):
    """New or emptied Material at Materials/<key>/<name> (then use BA.G / BA.common_inputs as build_add_master does)."""
    _mkdir(f"{ROOT}/Materials/{key}")
    p = f"{ROOT}/Materials/{key}/{name}"
    if EAL.does_asset_exist(p):
        m = unreal.load_asset(p)
        MEL.delete_all_material_expressions(m)
        return m
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, f"{ROOT}/Materials/{key}", unreal.Material, unreal.MaterialFactoryNew())
