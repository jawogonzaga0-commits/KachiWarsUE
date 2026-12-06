# Builds /Game/KachiWars/Characters/Test/L_KachiClasses: all 10 Kachi class forms side by side (AKWClassShowcaseCharacter +
# UKWClassEquipmentComponent), front row = live ABP_Kachi idle, back row = an authored attack frozen at its key frame.
# Everyone faces -Y.  Cameras (kw_run.ps1 shot ... -Cam "X,Y,Z,Pitch,Yaw"):
#   front      "0,-2350,260,-6,90"        3/4      "-2300,-1900,900,-17,40"      top-down (game-like) "0,-1250,2300,-58,90"
#   close L    "-960,-900,230,-5,90"      close R  "960,-900,230,-5,90"           (5 classes each)
import unreal, os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import kc_stage as S

LEVEL = "/Game/KachiWars/Characters/Test/L_KachiClasses"
A = "/Game/KachiWars/Characters/Kachi/Anims/Authored"
CLASSES = [  # id, label, height (spec), attack clip, key time (s)
    ("kachi", "Kachi Blaze", 266, A + "/Kachi_BasicAttack", 0.78),
    ("ryuji", "Kurogane", 266, A + "/Kachi_W_WindCyclone", 0.45),
    ("aegis", "Aegis", 282, A + "/Kachi_E_OneHandSmash", 0.41),
    ("seraphina", "Seraphina", 258, A + "/Kachi_F_SupercyanAura", 0.75),
    ("vex", "Chronos", 264, A + "/Kachi_D_PowerEnhancement", 0.60),
    ("nova", "Nova", 262, A + "/Kachi_BasicAttack", 0.19),
    ("kage", "Viper", 258, A + "/Kachi_Q_FastestFist", 0.31),
    ("freya", "Frost", 264, A + "/Kachi_BasicAttack", 1.42),
    ("ignis", "Ignis", 282, A + "/Kachi_R_MeteorStrike", 0.90),
    ("volt", "Volt", 266, A + "/Kachi_Parry", 0.19),
]
SPACING = 320.0
S.fresh_level(LEVEL)
S.stage(floor_scale=80, dark="bright" not in sys.argv)
S.key_light((0, -1400, 500), (0, -20, 90), intensity=6.0, size=800.0, radius=5000.0)
red = (0.62, 0.008, 0.01)
blue = (0.012, 0.27, 0.75)
for i, (cid, lbl, h, clip, t) in enumerate(CLASSES):
    x = (i - 4.5) * SPACING
    S.showcase(cid, (x, 0, 0), yaw=-90, height=h, team=red if i % 2 == 0 else blue)
    S.showcase(cid, (x + SPACING * 0.5, 700, 0), yaw=-90, height=h, team=blue if i % 2 == 0 else red, pose_anim=clip, pose_time=t)
    S.label(lbl, (x, -170, 6), size=28, color=(230, 230, 230), yaw=-90)
S.save()
