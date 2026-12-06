# Builds /Game/KachiWars/Characters/Test/L_KachiLocomotion: Kachi heroes (2.66 m, like gameplay) patrolling back and forth
# at walk / hero / hasted speeds, moved like AI path following (velocity only, zero input acceleration).
# Lanes (along X, x = -900 .. +900): y=0 hero base 660 cm/s, y=-450 walk 300 cm/s, y=450 hasted 1100 cm/s.
# Side camera for the y=0 lane:  -Cam "0,-1100,190,-4,90"   (each KWShowcase log line reports the planted-foot slide).
import unreal, os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import kc_stage as S

LEVEL = "/Game/KachiWars/Characters/Test/L_KachiLocomotion"
S.fresh_level(LEVEL)
S.stage(floor_scale=60)
S.key_light((0, -900, 300), (0, -15, 90), intensity=3.0)
gear = "nogear" not in sys.argv
for y, speed, cls in ((0, 660, "kachi"), (-450, 300, "ryuji"), (450, 1100, "kage")):
    S.showcase(cls, (-900, y, 0), yaw=0, speed=speed, offset=(1800, 0, 0), gear=gear)
    S.label("%d cm/s" % speed, (-1100, y, 300), size=30)
S.save()
