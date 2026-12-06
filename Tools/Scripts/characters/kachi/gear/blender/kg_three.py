# Kachi class gear - geometry kernel (Blender bmesh).
# Authoring space = the web build's VRM raw-bone space (metres, +X = character's right, +Y up, -Z forward), so the numbers from
# heroModels.js (buildKachiClassGearBundle) port 1:1.  Everything is converted to the Kachi rig scene (Kachi_rig.blend:
# metres, +Z up, faces -Y, right side at -X, VRM x 1.0301) when baked.  three.js primitive conventions are reproduced exactly
# (cylinders along Y, torus in XY, Euler 'XYZ' = Rx*Ry*Rz, extrude along +Z) but with higher tessellation, real thickness
# instead of single-sided shells, bevels and smoothing by angle.
import bmesh, math, mathutils
from mathutils import Matrix, Vector

RIG_SCALE = 1.0301407724   # kachi_skeleton.json "scale" (rig = VRM x this)
# VRM (x, y, z) -> rig (-x, z, y)  (a proper rotation)
VRM_TO_RIG = Matrix(((-1, 0, 0, 0), (0, 0, 1, 0), (0, 1, 0, 0), (0, 0, 0, 1))) @ Matrix.Scale(RIG_SCALE, 4)

# VRM 0.0 joint positions of Kachi_Final.vrm (heroModels.js VRM_BONE_LAYOUT, accumulated) and the SK_Kachi bone each drives.
_LAYOUT = [
    ("hips", None, (0.0, 0.8992, -0.0038)), ("spine", "hips", (0.0, 0.0598, -0.0133)), ("chest", "spine", (0.0, 0.1148, -0.0037)),
    ("upperChest", "chest", (0.0, 0.1086, 0.0147)), ("neck", "upperChest", (0.0, 0.1283, 0.0372)), ("head", "neck", (0.0, 0.0754, -0.0094)),
    ("leftShoulder", "upperChest", (-0.0217, 0.1025, 0.0291)), ("leftUpperArm", "leftShoulder", (-0.0824, -0.0117, 0.0)),
    ("leftLowerArm", "leftUpperArm", (-0.2031, 0.0, 0.0)), ("leftHand", "leftLowerArm", (-0.1955, 0.0, -0.0003)),
    ("rightShoulder", "upperChest", (0.0217, 0.1025, 0.0291)), ("rightUpperArm", "rightShoulder", (0.0824, -0.0117, 0.0)),
    ("rightLowerArm", "rightUpperArm", (0.2031, 0.0, 0.0)), ("rightHand", "rightLowerArm", (0.1955, 0.0, -0.0003)),
    ("leftUpperLeg", "hips", (-0.0747, -0.0386, 0.0035)), ("leftLowerLeg", "leftUpperLeg", (0.0, -0.3558, 0.0074)),
    ("leftFoot", "leftLowerLeg", (0.0, -0.4114, 0.0249)),
    ("rightUpperLeg", "hips", (0.0747, -0.0386, 0.0035)), ("rightLowerLeg", "rightUpperLeg", (0.0, -0.3558, 0.0074)),
    ("rightFoot", "rightLowerLeg", (0.0, -0.4114, 0.0249)),
]
VRM_JOINT = {}
for _n, _p, _o in _LAYOUT:
    base = VRM_JOINT[_p] if _p else Vector((0, 0, 0))
    VRM_JOINT[_n] = base + Vector(_o)
UE_BONE = {"hips": "pelvis", "spine": "spine_02", "chest": "spine_04", "upperChest": "spine_05", "neck": "neck_01", "head": "head",
           "leftShoulder": "clavicle_l", "rightShoulder": "clavicle_r", "leftUpperArm": "upperarm_l", "rightUpperArm": "upperarm_r",
           "leftLowerArm": "lowerarm_l", "rightLowerArm": "lowerarm_r", "leftHand": "hand_l", "rightHand": "hand_r",
           "leftUpperLeg": "thigh_l", "rightUpperLeg": "thigh_r", "leftLowerLeg": "calf_l", "rightLowerLeg": "calf_r",
           "leftFoot": "foot_l", "rightFoot": "foot_r"}


def euler_xyz(rx, ry, rz):
    """three.js Euler order 'XYZ' (matrix = Rx * Ry * Rz)"""
    return Matrix.Rotation(rx, 4, 'X') @ Matrix.Rotation(ry, 4, 'Y') @ Matrix.Rotation(rz, 4, 'Z')


def trs(pos=None, rot=None, scale=None):
    m = Matrix.Identity(4)
    if pos:
        m = Matrix.Translation(Vector(pos))
    if rot:
        m = m @ euler_xyz(*rot)
    if scale is not None:
        if isinstance(scale, (int, float)):
            scale = (scale, scale, scale)
        m = m @ Matrix.Diagonal((scale[0], scale[1], scale[2], 1.0))
    return m


# ---------------------------------------------------------------------------------------------------------------- primitives
# Each builder returns a fresh bmesh in local three.js-style coordinates.

def _bm():
    return bmesh.new()


def _ring(bm, center_y, r, segs, t0=0.0, tl=math.tau, closed=True):
    vs = []
    n = segs if closed else segs + 1
    for i in range(n):
        th = t0 + tl * i / segs
        vs.append(bm.verts.new((r * math.sin(th), center_y, r * math.cos(th))))
    return vs


def _bridge(bm, a, b, closed=True, flip=False):
    n = len(a)
    for i in range(n if closed else n - 1):
        j = (i + 1) % n
        q = (a[i], a[j], b[j], b[i]) if not flip else (b[i], b[j], a[j], a[i])
        try:
            bm.faces.new(q)
        except ValueError:
            pass


def _cap(bm, ring, flip=False):
    try:
        bm.faces.new(list(reversed(ring)) if flip else ring)
    except ValueError:
        pass


def cylinder(rt, rb, h, segs=24, open_ended=False, t0=0.0, tl=math.tau, thickness=0.004):
    """three.js CylinderGeometry along Y. open/partial -> a real shell with `thickness` (inward)."""
    bm = _bm()
    full = abs(tl - math.tau) < 1e-6
    if not open_ended and full:
        top = _ring(bm, h / 2, rt, segs)
        bot = _ring(bm, -h / 2, rb, segs)
        _bridge(bm, bot, top)
        _cap(bm, top, flip=False)
        _cap(bm, bot, flip=True)
    else:
        ot = _ring(bm, h / 2, rt, segs, t0, tl, full)
        ob = _ring(bm, -h / 2, rb, segs, t0, tl, full)
        it = _ring(bm, h / 2, max(1e-4, rt - thickness), segs, t0, tl, full)
        ib = _ring(bm, -h / 2, max(1e-4, rb - thickness), segs, t0, tl, full)
        _bridge(bm, ob, ot, full)
        _bridge(bm, it, ib, full)
        _bridge(bm, ot, it, full)
        _bridge(bm, ib, ob, full)
        if not full:
            for a, b, c, d in ((ob[0], ot[0], it[0], ib[0]), (ib[-1], it[-1], ot[-1], ob[-1])):
                try:
                    bm.faces.new((a, b, c, d))
                except ValueError:
                    pass
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def cone(r, h, segs=16):
    bm = _bm()
    base = _ring(bm, -h / 2, r, segs)
    apex = bm.verts.new((0, h / 2, 0))
    for i in range(segs):
        bm.faces.new((base[i], base[(i + 1) % segs], apex))
    _cap(bm, base, flip=True)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def torus(R, r, radial=12, tubular=48, arc=math.tau):
    """three.js TorusGeometry: ring in the XY plane around +Z. Partial arcs get round end caps."""
    bm = _bm()
    full = abs(arc - math.tau) < 1e-6
    n = tubular if full else tubular + 1
    rings = []
    for j in range(n):
        u = arc * j / tubular
        cu, su = math.cos(u), math.sin(u)
        ring = []
        for i in range(radial):
            v = math.tau * i / radial
            ring.append(bm.verts.new(((R + r * math.cos(v)) * cu, (R + r * math.cos(v)) * su, r * math.sin(v))))
        rings.append(ring)
    for j in range(n if full else n - 1):
        a, b = rings[j], rings[(j + 1) % n]
        for i in range(radial):
            k = (i + 1) % radial
            bm.faces.new((a[i], b[i], b[k], a[k]))
    if not full:
        _cap(bm, rings[0])
        _cap(bm, rings[-1], flip=True)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def sphere(r, wsegs=32, hsegs=16, phi0=0.0, phil=math.tau, th0=0.0, thl=math.pi, thickness=0.0):
    """three.js SphereGeometry (theta from +Y down). Partial dome + thickness -> shell."""
    bm = _bm()
    full_phi = abs(phil - math.tau) < 1e-6

    def grid(rad):
        rows = []
        for j in range(hsegs + 1):
            th = th0 + thl * j / hsegs
            row = []
            for i in range(wsegs if full_phi else wsegs + 1):
                ph = phi0 + phil * i / wsegs
                row.append(bm.verts.new((-rad * math.cos(ph) * math.sin(th), rad * math.cos(th), rad * math.sin(ph) * math.sin(th))))
            rows.append(row)
        return rows

    def skin(rows, flip):
        w = len(rows[0])
        for j in range(hsegs):
            for i in range(w if full_phi else w - 1):
                k = (i + 1) % w
                q = (rows[j][i], rows[j + 1][i], rows[j + 1][k], rows[j][k])
                try:
                    bm.faces.new(tuple(reversed(q)) if flip else q)
                except ValueError:
                    pass

    outer = grid(r)
    skin(outer, False)
    if thickness > 0:
        inner = grid(r - thickness)
        skin(inner, True)
        if full_phi:
            _bridge(bm, outer[-1], inner[-1])
            if th0 > 1e-4:
                _bridge(bm, inner[0], outer[0])
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def octahedron(r):
    bm = _bm()
    p = [bm.verts.new(v) for v in ((r, 0, 0), (-r, 0, 0), (0, r, 0), (0, -r, 0), (0, 0, r), (0, 0, -r))]
    for a, b, c in ((0, 2, 4), (2, 1, 4), (1, 3, 4), (3, 0, 4), (2, 0, 5), (1, 2, 5), (3, 1, 5), (0, 3, 5)):
        bm.faces.new((p[a], p[b], p[c]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def icosphere(r, detail=1):
    bm = _bm()
    bmesh.ops.create_icosphere(bm, subdivisions=max(1, detail + 1), radius=r)
    return bm


def box(w, h, d, bevel=0.0):
    bm = _bm()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=(w, h, d), verts=bm.verts)
    if bevel > 0:
        bevel_edges(bm, min(bevel, w * 0.3, h * 0.3, d * 0.3), 2)
    return bm


def _extrude_polygon(pts, depth, center=True, bevel=0.0, segs=2):
    bm = _bm()
    bot = [bm.verts.new((x, y, 0.0)) for x, y in pts]
    top = [bm.verts.new((x, y, depth)) for x, y in pts]
    f0 = bm.faces.new(list(reversed(bot)))
    f1 = bm.faces.new(top)
    _bridge(bm, bot, top)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    if bevel > 0:
        bevel_edges(bm, bevel, segs)
    # triangulate the (possibly concave) caps
    caps = [f for f in bm.faces if len(f.verts) > 4]
    if caps:
        bmesh.ops.triangulate(bm, faces=caps, quad_method='BEAUTY', ngon_method='BEAUTY')
    if center:
        bb_min = Vector((min(v.co.x for v in bm.verts), min(v.co.y for v in bm.verts), min(v.co.z for v in bm.verts)))
        bb_max = Vector((max(v.co.x for v in bm.verts), max(v.co.y for v in bm.verts), max(v.co.z for v in bm.verts)))
        bmesh.ops.translate(bm, vec=-(bb_min + bb_max) / 2, verts=bm.verts)
    return bm


def plate(w, h, d, chamfer=0.014, bevel=0.006):
    """createBeveledPlateGeo: chamfered rectangle extruded along Z, centred."""
    hw, hh = w / 2, h / 2
    c = min(chamfer, hw * 0.45, hh * 0.45)
    pts = [(-hw + c, -hh), (hw - c, -hh), (hw, -hh + c), (hw, hh - c), (hw - c, hh), (-hw + c, hh), (-hw, hh - c), (-hw, -hh + c)]
    return _extrude_polygon(pts, max(0.004, d), True, min(bevel, d * 0.45, c * 0.9 if c > 0 else bevel))


def hex_plate(rx, ry, d, bevel=0.012):
    pts = [(0, ry), (rx, ry * 0.52), (rx * 0.92, -ry * 0.52), (0, -ry), (-rx * 0.92, -ry * 0.52), (-rx, ry * 0.52)]
    pts = list(reversed(pts))   # counter-clockwise
    return _extrude_polygon(pts, max(0.005, d), True, min(bevel, d * 0.45))


def ribbon(points, thickness=0.008, bevel=0.0025):
    """createRibbonGeo: polygon in XY extruded by thickness, centred in Z only."""
    pts = list(points)
    area = sum(pts[i][0] * pts[(i + 1) % len(pts)][1] - pts[(i + 1) % len(pts)][0] * pts[i][1] for i in range(len(pts)))
    if area < 0:
        pts = list(reversed(pts))
    bm = _extrude_polygon(pts, thickness, False, min(bevel, thickness * 0.45), 1)
    bmesh.ops.translate(bm, vec=(0, 0, -thickness / 2), verts=bm.verts)
    return bm


def bevel_edges(bm, width, segs=2, angle_deg=30.0):
    edges = [e for e in bm.edges if len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(angle_deg)]
    if edges and width > 1e-5:
        bmesh.ops.bevel(bm, geom=edges, offset=width, offset_type='OFFSET', segments=segs, profile=0.5,
                        affect='EDGES', clamp_overlap=True)


def curved_panel(w0, w1, length, thick=0.008, curve=0.0, nx=8, ny=4, flare=0.0):
    """Cloth panel hanging from y=0 down to y=-length (local), width w0 -> w1, bent around the body by `curve`
    (edges pushed toward -Z = toward the wearer) and flared out (+Z) along its length."""
    bm = _bm()
    front, back = [], []
    for j in range(ny + 1):
        t = j / ny
        w = w0 + (w1 - w0) * t
        rf, rb = [], []
        for i in range(nx + 1):
            s = i / nx * 2 - 1
            x = s * w / 2
            z = -curve * (s * s) + flare * t
            rf.append(bm.verts.new((x, -length * t, z + thick / 2)))
            rb.append(bm.verts.new((x, -length * t, z - thick / 2)))
        front.append(rf)
        back.append(rb)
    for j in range(ny):
        for i in range(nx):
            bm.faces.new((front[j][i], front[j + 1][i], front[j + 1][i + 1], front[j][i + 1]))
            bm.faces.new((back[j][i + 1], back[j + 1][i + 1], back[j + 1][i], back[j][i]))
    for j in range(ny):
        bm.faces.new((front[j][0], back[j][0], back[j + 1][0], front[j + 1][0]))
        bm.faces.new((front[j + 1][nx], back[j + 1][nx], back[j][nx], front[j][nx]))
    for i in range(nx):
        bm.faces.new((front[0][i + 1], back[0][i + 1], back[0][i], front[0][i]))
        bm.faces.new((front[ny][i], back[ny][i], back[ny][i + 1], front[ny][i + 1]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


# ---------------------------------------------------------------------------------------------------------------- scene graph
class Group:
    """three.js-like Object3D. `target` routes every descendant mesh: ('armor', bone) default from the attach group,
    ('piece', name) for a separate static mesh (its pivot = this group's origin), ('chain', name, k) for cloth segments."""

    def __init__(self, parent=None, pos=None, rot=None, scale=None, name="", target=None):
        self.parent = parent
        self.local = trs(pos, rot, scale)
        self.name = name
        self.target = target
        self.children = []
        if parent is not None:
            parent.children.append(self)

    def world(self):
        return (self.parent.world() if self.parent else Matrix.Identity(4)) @ self.local

    def route(self):
        g = self
        while g is not None:
            if g.target is not None:
                return g.target, g
            g = g.parent
        return None, None


class Part:
    __slots__ = ("bm", "matrix", "role", "energy", "group", "smooth_angle")

    def __init__(self, bm, matrix, role, energy, group, smooth_angle):
        self.bm, self.matrix, self.role, self.energy, self.group, self.smooth_angle = bm, matrix, role, energy, group, smooth_angle


class Scene:
    """Collects parts for one class."""

    def __init__(self):
        self.parts = []
        self.attach = {}

    def get_attach(self, vrm_bone):
        g = self.attach.get(vrm_bone)
        if g is None:
            g = Group(None, tuple(VRM_JOINT[vrm_bone]), name=vrm_bone, target=("armor", UE_BONE[vrm_bone]))
            self.attach[vrm_bone] = g
        return g

    def add(self, parent, bm, role, pos=None, rot=None, scale=None, energy=False, smooth_angle=35.0):
        self.parts.append(Part(bm, parent.world() @ trs(pos, rot, scale), role, energy, parent, smooth_angle))
        return parent

    def group(self, parent, pos=None, rot=None, scale=None, name="", target=None):
        return Group(parent, pos, rot, scale, name, target)


def vrm_to_rig_point(p):
    return (VRM_TO_RIG @ Vector((p[0], p[1], p[2], 1.0))).to_3d()


def vrm_to_rig_dir(d):
    return (VRM_TO_RIG.to_3x3() @ Vector(d)).normalized()


def rig_to_ue_point(p):
    """rig metres -> SKM_Kachi mesh space cm (ue_kachi_skeleton.json check: hand_r rig (-0.5179, 0.0233, 1.3117) = UE (-51.79, -2.33, 131.17))"""
    return (p[0] * 100.0, -p[1] * 100.0, p[2] * 100.0)


def rig_to_ue_dir(d):
    return (d[0], -d[1], d[2])
