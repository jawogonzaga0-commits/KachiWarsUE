import unreal
def doc(obj, name):
    try:
        print("KW DOC", name, getattr(obj, name).__doc__)
    except Exception as e:
        print("KW DOC fail", name, e)
doc(unreal.IKRetargetBatchOperation, "run_batch_retarget")
doc(unreal.IKRetargetBatchOperation, "duplicate_and_retarget")
for s in dir(unreal):
    if "RetargetBatch" in s or "BatchRetarget" in s:
        print("KW SYM", s, [m for m in dir(getattr(unreal, s)) if not m.startswith("_")])
for m in ["add_default_ops", "auto_map_chains", "auto_align_all_bones", "set_ik_rig", "add_retarget_op", "snap_bone_to_ground",
          "set_preview_mesh", "get_op_controller", "assign_ik_rig_to_all_ops", "run_op_initial_setup", "create_retarget_pose", "set_retarget_chain_settings"]:
    doc(unreal.IKRetargeterController, m)
for m in ["apply_auto_generated_retarget_definition", "apply_auto_fbik", "set_skeletal_mesh", "add_retarget_chain", "set_retarget_root"]:
    doc(unreal.IKRigController, m)
doc(unreal.AnimGraphLibrary, "__init__")
print("KW AnimGraphLibrary", [m for m in dir(unreal.AnimGraphLibrary) if not m.startswith("_")])
print("KW PhysicsAssetToolset", [m for m in dir(unreal.PhysicsAssetToolset) if not m.startswith("_")])
for m in [m for m in dir(unreal.PhysicsAssetToolset) if not m.startswith("_") and m not in dir(unreal.Object)]:
    doc(unreal.PhysicsAssetToolset, m)
print("KW RetargetOps", [s for s in dir(unreal) if s.startswith("IKRetarget") and ("Op" in s)])
