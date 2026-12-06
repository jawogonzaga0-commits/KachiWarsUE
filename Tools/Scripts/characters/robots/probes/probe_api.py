import unreal
def dump(name):
    c = getattr(unreal, name, None)
    if c is None:
        print("PROBE", name, "MISSING"); return
    print("PROBE", name, [m for m in dir(c) if not m.startswith('_')])
for n in ["SkeletonModifier","SkinWeightModifier","SkeletalMeshEditorSubsystem","MeshDescriptionBase","SkeletalMeshDescription",
          "AnimationDataController","AnimationDataModel","AnimSequence","AnimMontage","AnimationLibrary","SkeletalMesh","Skeleton",
          "SkeletalMeshLODSettings","SkeletalMeshBuildSettings","AnimationBlueprintLibrary","ControlRigBlueprint","AnimBlueprintFactory",
          "SkeletalMeshFactory","MeshUtilitiesBase", "InterchangeGenericAssetsPipeline","FbxImportUI","SkeletalMeshImportData", "PhysicsAssetFactory","AnimMontageFactory","AnimSequenceFactory","SkeletonFactory"]:
    dump(n)
