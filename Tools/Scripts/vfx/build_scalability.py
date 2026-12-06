"""Kachi Wars VFX — Niagara Effect Types (distance culling / instance caps) and assignment to every slice system.

  EFT_KW_Burst : one-shot gameplay bursts. Cull beyond 60 m (Epic/High) / 45 m (Med/Low), max 24 instances,
                 instant cull reaction (bursts tolerate it).
  EFT_KW_Loop  : looping status/aura effects. Cull beyond 70 m, max 16 instances, 'Asleep' (deactivate, particles fade,
                 and RESUME when back in range — plain Deactivate killed loops for good if they spawned off-camera).
  EFT_KW_Hero  : big hero moments (core explosion, meteor) — never culled by distance below 150 m, max 4.
Run after build_systems.py (it rebuilds systems; rerun this afterwards).  kw_run.ps1 py <this file>
"""
import os
import sys
import json

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kwfx import System, ref, obj_path, tool
import unreal

ROOT = "/Game/KachiWars/VFX"
EAL = unreal.EditorAssetLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()

HERO = {"NS_CoreExplosion", "NS_MeteorCrash", "NS_BossTelegraph_Circle"}


def make_eft(name, max_dist, max_inst, cull_reaction):
    p = f"{ROOT}/{name}"
    if EAL.does_asset_exist(p):   # update in place (systems reference it; deleting referenced assets can crash)
        eft = unreal.load_asset(p)
    else:
        fac = unreal.NiagaraEffectTypeFactoryNew() if hasattr(unreal, "NiagaraEffectTypeFactoryNew") else None
        eft = AT.create_asset(name, ROOT, unreal.NiagaraEffectType, fac)
    try:
        eft.set_editor_property("cull_reaction", cull_reaction)
    except Exception as e:
        print("[kwvfx] cull_reaction", e)
    try:
        arr = eft.get_editor_property("system_scalability_settings")
        settings = arr.get_editor_property("settings")
        new = []
        for i, st in enumerate(settings if settings else [unreal.NiagaraSystemScalabilitySettings()]):
            for k, v in (("cull_by_distance", True), ("max_distance", float(max_dist)),
                         ("cull_max_instance_count", True), ("max_instances", int(max_inst))):
                try:
                    st.set_editor_property(k, v)
                except Exception as e:
                    print("[kwvfx] eft prop", k, e)
            new.append(st)
        arr.set_editor_property("settings", new)
        eft.set_editor_property("system_scalability_settings", arr)
    except Exception as e:
        print("[kwvfx] eft settings", e)
    EAL.save_asset(p)
    print("[kwvfx] effect type", name, "ok")
    return obj_path(p)


def main():
    burst = make_eft("EFT_KW_Burst", 6000, 24, unreal.NiagaraCullReaction.DEACTIVATE_IMMEDIATE)
    loop = make_eft("EFT_KW_Loop", 7000, 16, unreal.NiagaraCullReaction.DEACTIVATE_RESUME)
    hero = make_eft("EFT_KW_Hero", 15000, 4, unreal.NiagaraCullReaction.DEACTIVATE)
    for a in EAL.list_assets(ROOT, recursive=False):
        name = a.split("/")[-1].split(".")[0]
        if not name.startswith("NS_"):
            continue
        eft = hero if name in HERO else (loop if name.endswith("_Loop") else burst)
        s = System(a.split(".")[0])
        try:
            s.system_data({"EffectType": ref(eft)})
            s.save()
            print("[kwvfx] effect type assigned", name, eft.split(".")[-1])
        except Exception as e:
            print("[kwvfx] assign failed", name, e)


main()
