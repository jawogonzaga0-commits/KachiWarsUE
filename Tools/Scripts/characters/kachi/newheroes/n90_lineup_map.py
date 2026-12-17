# Test line-up /Game/KachiWars/Characters/Test/L_KachiNewHeroes (never cooked): rows front / back / side in live idle; last column = nova (gun hold reference).
# hero i stands at x = i * 320 (order of newhero_defs.HEROES), rows at y = 0, 2500, 5000; camera looks along +Y.
import unreal, os, sys
H = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [H, os.path.join(H, "..", "common")]
import kc_stage as S
from newhero_defs import HEROES
S.fresh_level("/Game/KachiWars/Characters/Test/L_KachiNewHeroes"); S.stage(floor_scale=120, dark=False)
for a in S.eas.get_all_level_actors():
    if isinstance(a, unreal.DirectionalLight): a.set_actor_rotation(unreal.Rotator(roll=0, pitch=-38, yaw=65), False)      # lit from the camera side
for r, yaw in enumerate((-90, 90, 180)):
    for i, cid in enumerate(list(HEROES) + ["nova"]):
        if unreal.EditorAssetLibrary.does_asset_exist("/Game/KachiWars/Characters/Kachi/Classes/SKM_Kachi_" + cid): S.showcase(cid, (i * 320, 2500 * r, 0), yaw=yaw, height=266)
S.save()
