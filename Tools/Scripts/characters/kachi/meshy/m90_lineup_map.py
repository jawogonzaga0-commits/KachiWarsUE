# Test line-up /Game/KachiWars/Characters/Test/L_KachiOutfits: 12 heroes, front row live idle, back row mid-attack. Never cooked.
import unreal, os, sys
H = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [H, os.path.join(H, "..", "common")]
import kc_stage as S
from meshy_classes import CLASSES
A = "/Game/KachiWars/Characters/Kachi/Anims/Authored/"
CLIPS = [("Kachi_BasicAttack", .78), ("Kachi_W_WindCyclone", .45), ("Kachi_E_OneHandSmash", .41), ("Kachi_F_SupercyanAura", .75),
         ("Kachi_D_PowerEnhancement", .6), ("Kachi_BasicAttack", .19), ("Kachi_Q_FastestFist", .31), ("Kachi_BasicAttack", 1.42),
         ("Kachi_R_MeteorStrike", .9), ("Kachi_Parry", .19), ("Kachi_E_OneHandSmash", .2), ("Kachi_W_WindCyclone", .3)]
HT = dict(aegis=282, seraphina=258, vex=264, nova=262, kage=258, freya=264, ignis=282, titan=288, brutus=284)
S.fresh_level("/Game/KachiWars/Characters/Test/L_KachiOutfits"); S.stage(floor_scale=80, dark=False)
S.key_light((0, -1400, 500), (0, -20, 90), intensity=6.0, size=800.0, radius=5000.0)
for i, cid in enumerate(CLASSES):
    x = (i - 5.5) * 320; t = (0.62, 0.008, 0.01) if i % 2 == 0 else (0.012, 0.27, 0.75); h = HT.get(cid, 266)
    S.showcase(cid, (x, 0, 0), yaw=-90, height=h, team=t)
    S.showcase(cid, (x, 2500, 0), yaw=-90, height=h, team=t, pose_anim=A + CLIPS[i][0], pose_time=CLIPS[i][1])
S.save()
