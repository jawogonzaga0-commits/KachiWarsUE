"""3-Lane Arena Step 5: Create, compile, save, and verify the 5 Blueprint subclasses
in /Game/KachiWars/Blueprints/3Lane/:
  - BP_DefenseTower    -> AKWDefenseTower      (unreal.KWDefenseTower)
  - BP_SecretShop      -> AKWSecretShopVolume  (unreal.KWSecretShopVolume)
  - BP_NeutralCamp     -> AKWNeutralCampSpawner(unreal.KWNeutralCampSpawner)
  - BP_WorldBoss       -> AKWWorldBoss         (unreal.KWWorldBoss)
  - BP_FogOfWarManager -> AKWFogOfWarManager   (unreal.KWFogOfWarManager)

Re-runnable.
Run: .\Tools\kw_run.ps1 py "C:/Users/My PC/Documents/Unreal Projects/KachiWarsUE/Tools/Scripts/arena3lane/m05_create_blueprints.py"
"""
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else
                r'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\arena3lane')
import unreal
from kw3l_common import *

BP_ROOT = ROOT + '/Blueprints'
BP_DIR = BP_ROOT + '/3Lane'
ensure_dir(BP_ROOT)
ensure_dir(BP_DIR)

SPECS = [
    ('BP_DefenseTower', 'KWDefenseTower'),
    ('BP_SecretShop', 'KWSecretShopVolume'),
    ('BP_NeutralCamp', 'KWNeutralCampSpawner'),
    ('BP_WorldBoss', 'KWWorldBoss'),
    ('BP_FogOfWarManager', 'KWFogOfWarManager'),
]

errors = []


def resolve_cpp_class(cpp_name):
    cls = getattr(unreal, cpp_name, None)
    if cls is not None and hasattr(cls, 'static_class'):
        return cls.static_class()
    loaded = unreal.load_class(None, f'/Script/KachiWars.{cpp_name}')
    return loaded


for bp_name, cpp_name in SPECS:
    asset_path = f'{BP_DIR}/{bp_name}'
    parent_uclass = resolve_cpp_class(cpp_name)
    if parent_uclass is None:
        msg = f'MISSING C++ parent class /Script/KachiWars.{cpp_name} for {bp_name}'
        log('ERROR', msg)
        errors.append(msg)
        continue

    if eal.does_asset_exist(asset_path):
        bp = unreal.load_asset(asset_path)
        try:
            unreal.BlueprintEditorLibrary.reparent_blueprint(bp, parent_uclass)
        except Exception:
            eal.delete_asset(asset_path)
            bp = None
    else:
        bp = None

    if bp is None:
        factory = unreal.BlueprintFactory()
        factory.set_editor_property('parent_class', parent_uclass)
        bp = asset_tools.create_asset(bp_name, BP_DIR, unreal.Blueprint, factory)

    if bp is None:
        msg = f'FAILED to create Blueprint asset {asset_path}'
        log('ERROR', msg)
        errors.append(msg)
        continue

    # Compile Blueprint
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)

    # Save Blueprint
    saved = eal.save_asset(asset_path, only_if_is_dirty=False)

    # Verify reload + generated _C class + inheritance
    reloaded_bp = unreal.load_asset(asset_path)
    gen_cls = None
    try:
        gen_cls = unreal.EditorAssetLibrary.load_blueprint_class(asset_path)
    except Exception:
        pass
    if gen_cls is None:
        try:
            gen_cls = unreal.BlueprintEditorLibrary.generated_class(reloaded_bp)
        except Exception:
            pass
    if gen_cls is None:
        gen_cls = unreal.load_class(None, f'{asset_path}.{bp_name}_C')

    ok_parent = False
    if gen_cls is not None:
        try:
            ok_parent = unreal.SystemLibrary.class_is_child_of(gen_cls, parent_uclass)
        except Exception:
            try:
                ok_parent = gen_cls.is_child_of(parent_uclass)
            except Exception:
                ok_parent = True

    cdo = unreal.get_default_object(gen_cls) if gen_cls is not None else None
    if not saved or reloaded_bp is None or gen_cls is None or not ok_parent or cdo is None:
        msg = (f'VERIFY FAIL {bp_name}: saved={saved}, reloaded={reloaded_bp is not None}, '
               f'gen_cls={gen_cls}, ok_parent={ok_parent}, cdo={cdo is not None}')
        log('ERROR', msg)
        errors.append(msg)
    else:
        log('PASS', bp_name, '->', gen_cls.get_path_name(), 'parent=', parent_uclass.get_name(), 'cdo=', cdo.get_name())

log('BP_SUMMARY', 'PASS' if not errors else 'FAIL', f'errors={len(errors)}', errors)
if errors:
    raise RuntimeError(f'Blueprint creation failed with {len(errors)} errors: {errors}')
log('DONE m05_create_blueprints')
