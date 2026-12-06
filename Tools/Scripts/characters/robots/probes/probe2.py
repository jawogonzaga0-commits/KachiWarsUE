import unreal
for name, r in (('roll', unreal.Rotator(roll=20, pitch=0, yaw=0)), ('pitch', unreal.Rotator(roll=0, pitch=20, yaw=0)), ('yaw', unreal.Rotator(roll=0, pitch=0, yaw=20))):
    for v in ((1,0,0),(0,1,0),(0,0,1),(0,0,-1)):
        print('PROBE', name, v, '->', unreal.MathLibrary.greater_greater_vector_rotator(unreal.Vector(*v), r))
print('PROBE', unreal.AnimationDataController.set_bone_track_keys.__doc__)
print('PROBE', unreal.AnimationDataController.set_number_of_frames.__doc__)
print('PROBE', unreal.AnimationDataController.add_bone_curve.__doc__)
print('PROBE', unreal.AnimationLibrary.add_animation_notify_event.__doc__)
print('PROBE', unreal.AnimationLibrary.add_float_curve_keys.__doc__)
print('PROBE', unreal.AnimationLibrary.set_curve_meta_data_material.__doc__)
print('PROBE BS', [m for m in dir(unreal.BlendSpace1D) if not m.startswith('_')])
print('PROBE BSF', [c for c in dir(unreal) if 'BlendSpace' in c])
print('PROBE AnimPose', [c for c in dir(unreal) if 'AnimPose' in c])
print('PROBE', unreal.AnimPoseExtensions.get_ref_bone_pose.__doc__ if hasattr(unreal,'AnimPoseExtensions') else 'no ext')
