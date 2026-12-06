import unreal, sys
paths = sys.argv[1:] or ["/Game/KachiWars/Characters/Kachi/Anims/Retargeted/MM_Idle"]
AL = unreal.AnimationLibrary
for p in paths:
    a = unreal.load_asset(p)
    print("KW anim", p, a, "len", a.get_play_length(), "frames", AL.get_num_frames(a), "skel", a.get_skeleton().get_path_name())
    names = AL.get_animation_track_names(a)
    print("KW tracks", len(names), [str(n) for n in names][:12])
    for b in ["root", "pelvis", "spine_01", "upperarm_l", "hand_r", "foot_l", "head", "ponytail_01"]:
        try:
            t = AL.get_bone_pose_for_frame(a, b, 0, True)
            print("KW  ", b, t.translation, t.rotation, t.scale3d)
        except Exception as e:
            print("KW  ", b, "ERR", e)
