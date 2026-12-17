"""Shared Blender helpers of the new-hero icon / portrait renders (Blender 5.2, headless)."""
import math, os
import bpy
from mathutils import Matrix, Vector, Euler

SRC = r"C:\Users\My PC\Documents\RanOnline_Ref\Episode 11\Kachi_15_Rigged_Characters\Kachi_GLB_Characters"
HEROES = {  # id: (glb, colour)
    "reaper": ("Assassin_Crimson_Reaper", "B91C1C"), "vanguard": ("Brawler_Titan_Mech", "F1F5F9"),
    "havoc": ("Gunner_POW_Heavy_Cannon", "84A332"), "azure": ("Swordsman_Azure_Knight", "2563EB"),
    "shogun": ("Swordsman_Dragon_Samurai", "DC2626"), "sylvan": ("Archer_Emerald_Ranger", "22C55E"),
    "glacia": ("Archer_Frost_Hunter", "7DD3FC"), "nightshade": ("Assassin_Nightshade", "7C3AED"),
    "tigra": ("Brawler_Tiger_Claw", "F97316"), "maverick": ("Gunner_DEX_Dual_Pistols", "D4A017"),
    "pulsar": ("Gunner_INT_Plasma_Rifle", "22D3EE"), "stella": ("Magician_Arcane_Star", "3B82F6"),
    "ember": ("Magician_Ember_Flame", "FB923C"), "jade": ("Shaman_Jade_Spirit", "10B981"),
    "raven": ("Shaman_Raven_Spirit", "A78BFA"),
}


def rgb(h):
    return tuple((int(h[i:i + 2], 16) / 255) ** 2.2 for i in (0, 2, 4))


def load(cid):
    """Fresh scene with the hero in its rest pose. Returns (armature, {name: mesh})."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=os.path.join(SRC, "Kachi_%s.glb" % HEROES[cid][0]))
    arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    if arm.animation_data:
        arm.animation_data_clear()
    for b in arm.pose.bones:
        b.matrix_basis = Matrix()
    for o in list(bpy.data.objects):
        if o.name.startswith("Icosphere"):
            bpy.data.objects.remove(o)
    bpy.context.view_layer.update()
    return arm, {o.name: o for o in bpy.data.objects if o.type == "MESH"}


def setup(res, transparent=True, samples=32):
    s = bpy.context.scene
    for e in ("BLENDER_EEVEE", "BLENDER_EEVEE_NEXT"):
        try:
            s.render.engine = e
            break
        except TypeError:
            pass
    s.eevee.taa_render_samples = samples
    s.render.resolution_x = s.render.resolution_y = res
    s.render.film_transparent = transparent
    s.render.image_settings.file_format = "PNG"
    s.render.image_settings.color_mode = "RGBA" if transparent else "RGB"
    s.view_settings.view_transform = "Standard"
    s.world = s.world or bpy.data.worlds.new("w")
    s.world.use_nodes = True
    return s


def world(col, strength):
    n = next(n for n in bpy.context.scene.world.node_tree.nodes if n.type == "BACKGROUND")
    n.inputs[0].default_value = (*col, 1)
    n.inputs[1].default_value = strength


def look_at(o, loc, target, roll=0.0):
    o.location = loc
    q = (Vector(target) - Vector(loc)).to_track_quat("-Z", "Y")
    o.rotation_euler = (q.to_matrix() @ Matrix.Rotation(roll, 3, "Z")).to_euler()


def light(kind, loc, target, energy, col=(1, 1, 1), size=1.0):
    d = bpy.data.lights.new("L", kind)
    d.energy, d.color = energy, col
    if kind == "AREA":
        d.size = size
    if kind == "SUN":
        d.angle = 0.1
    o = bpy.data.objects.new("L", d)
    bpy.context.scene.collection.objects.link(o)
    look_at(o, loc, target)
    return o


def camera(ortho=None, lens=50):
    d = bpy.data.cameras.new("C")
    if ortho:
        d.type, d.ortho_scale = "ORTHO", ortho
    else:
        d.lens = lens
    o = bpy.data.objects.new("C", d)
    bpy.context.scene.collection.objects.link(o)
    bpy.context.scene.camera = o
    return o


def shoot(path):
    bpy.context.scene.render.filepath = path
    bpy.ops.render.render(write_still=True)


def swing(arm, bone, rest_dir, to_dir, twist=0.0):
    """Rotate a bone (armature space) so that rest_dir points to to_dir. Call parents first."""
    pb = arm.pose.bones[bone]
    a, b = Vector(rest_dir).normalized(), Vector(to_dir).normalized()
    q = a.rotation_difference(b)
    R = Matrix.Rotation(math.radians(twist), 4, b) @ q.to_matrix().to_4x4()
    rest = pb.bone.matrix_local.to_3x3().to_4x4()
    head = pb.matrix.translation.copy()
    pb.matrix = Matrix.Translation(head) @ R @ rest
    bpy.context.view_layer.update()
