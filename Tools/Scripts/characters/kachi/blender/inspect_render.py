import bpy, sys, os
sys.path.insert(0, os.path.dirname(__file__))
from kb_common import *
clear_scene()
bpy.ops.import_scene.gltf(filepath=SRC_GLB)
os.makedirs(WORK + r"\renders", exist_ok=True)
render_views(WORK + r"\renders\src", views=("front", "side", "back"))
# hair only
for o in bpy.data.objects:
    if o.type == 'MESH' and o.name != 'Hair': o.hide_render = True
render_views(WORK + r"\renders\srchair", views=("side", "back"), target=(0,0,1.2), ortho_scale=1.0)
