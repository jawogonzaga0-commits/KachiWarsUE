import bpy, sys
SRC = r"C:\Users\My PC\Documents\Kachi Wars\UnrealRig\Kachi\Kachi_Final.glb"
bpy.ops.import_scene.gltf(filepath=SRC)
for o in bpy.data.objects:
    print("OBJ", o.name, o.type, o.parent.name if o.parent else None, [round(v,3) for v in o.location], [round(v,3) for v in o.rotation_euler], [round(v,3) for v in o.scale], len(o.data.vertices) if o.type=='MESH' else '')
    if o.type=='MESH':
        import mathutils
        bb=[o.matrix_world @ mathutils.Vector(c) for c in o.bound_box]
        print("   bbox min", [round(min(v[i] for v in bb),3) for i in range(3)], "max", [round(max(v[i] for v in bb),3) for i in range(3)])
        print("   mats", [m.name for m in o.data.materials])
        print("   shapekeys", [k.name for k in o.data.shape_keys.key_blocks] if o.data.shape_keys else None)
        print("   vgroups", len(o.vertex_groups))
arm=[o for o in bpy.data.objects if o.type=='ARMATURE'][0]
for b in arm.data.bones:
    h=arm.matrix_world@b.head_local
    print("BONE", b.name, b.parent.name if b.parent else None, [round(v,4) for v in h])
