"""Posed hero sprites for the icon painter (poses authored here by hand, no clip is used).
blender -b --python bl_bodies.py -- <outdir> [hero_pose ...]"""
import sys, os, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
from mathutils import Matrix, Vector, Euler
import bl_common as B

# Directions are in character space: x = her left, -y = forward, z = up.
# lean: euler deg of the torso (x>0 = forward). arms/legs: upper dir, lower dir. w = weapon direction (right hand), wl left hand.
DASH = dict(lean=(38, 0, 18), head=(8, 0, 0), ra=((-.5, .75, -.1), (-.5, .8, .15)), la=((.4, -.5, -.6), (-.3, -.9, .2)),
            rl=((-.1, .55, -1), (-.1, 1, -.35)), ll=((.1, -1, -.25), (.05, .25, -1)), w=(-.3, .9, .35), wl=(.3, -.6, .7), cam=(-1, -.62, .12))
LEAP = dict(lean=(22, 0, -12), head=(5, 0, 0), ra=((-.6, .15, .8), (-.2, -.2, 1)), la=((.8, -.4, .1), (.6, -.8, .2)),
            rl=((-.2, -.9, -.2), (-.1, .7, -.8)), ll=((.15, .75, -.7), (.1, 1, .1)), w=(0, -.75, .7), wl=(.5, -.6, .6), cam=(-1, -.8, -.1))
POSES = {
    "reaper_dash": dict(DASH, w=(-.35, -.35, .9), ra=((-.6, .5, .2), (-.5, -.2, .8))),
    "nightshade_dash": dict(DASH, lean=(50, 0, 20), w=(-.2, .95, .1), wl=(.1, -1, .1)),
    "pulsar_dash": dict(DASH, w=(-.2, -1, .15), ra=((-.4, .5, -.7), (-.1, -.9, .1))),
    "tigra_dash": dict(LEAP, lean=(55, 0, 0), ra=((-.5, -.9, .4), (-.1, -1, .25)), la=((.5, -.8, -.4), (.1, -1, -.2)),
                       rl=((-.1, -.6, -.8), (-.1, .9, -.4)), ll=((.1, .9, -.4), (.1, 1, .2))),
    "ember_dash": dict(DASH, w=(-.3, .9, .5)),
    "azure_dash": dict(DASH, lean=(32, 0, -25), ra=((-.35, -.9, .1), (-.05, -1, .05)), w=(0, -1, .02), la=((.6, .6, -.4), (.3, .8, .2))),
    "havoc_back": dict(LEAP, lean=(-18, 0, 0), ra=((-.5, -.2, -.8), (0, -1, 0)), la=((.3, -.7, -.6), (-.5, -.8, .1)),
                       rl=((-.15, -.9, .1), (-.1, -.6, -.8)), ll=((.15, -.3, -1), (.1, .9, -.6)), w=(0, -1, -.12), cam=(-1, -.55, .05)),
    "sylvan_leap": dict(LEAP, lean=(-12, 0, 10), la=((.35, -.9, .15), (.1, -1, .1)), ra=((-.7, .5, .2), (.2, -.9, .3)),
                        rl=((-.15, -.8, -.3), (-.1, .5, -.9)), ll=((.2, .6, -.8), (.1, .9, -.5)), cam=(-1, -.5, 0), bow=1),
    "glacia_slide": dict(lean=(5, 0, 25), head=(0, 0, -10), la=((.5, -.8, .25), (.1, -1, .1)), ra=((-.8, .35, .1), (.35, -.8, .2)),
                         rl=((-.25, -.75, -.45), (-.1, .15, -1)), ll=((.5, .75, -.55), (.35, .75, -.5)), cam=(-1, -.7, .05), bow=1),
    "vanguard_power": dict(lean=(-8, 0, 0), head=(-12, 0, 0), ra=((-.9, .05, -.25), (-.5, -.35, .85)), la=((.9, .05, -.25), (.5, -.35, .85)),
                           rl=((-.4, -.1, -1), (-.2, .15, -1)), ll=((.4, -.1, -1), (.2, .15, -1)), cam=(0, -1, -.12)),
    "tigra_power": dict(lean=(14, 0, 0), head=(5, 0, 0), ra=((-.9, -.1, -.45), (-.55, -.8, .35)), la=((.9, -.1, -.45), (.55, -.8, .35)),
                        rl=((-.55, -.4, -.8), (-.25, .25, -1)), ll=((.55, -.4, -.8), (.25, .25, -1)), cam=(0, -1, 0)),
    "stella_fly": dict(LEAP, lean=(60, 0, 0), ra=((-.3, -1, .5), (0, -1, .45)), la=((.6, .7, .1), (.3, 1, .1)), w=(0, -.9, .5),
                       rl=((-.1, .8, -.6), (-.1, 1, -.1)), ll=((.1, .5, -.8), (.1, 1, 0)), cam=(-1, -.5, 0)),
    "jade_step": dict(LEAP, lean=(12, 0, 0), ra=((-.8, .3, .1), (-.6, .3, .7)), la=((.7, -.6, .3), (.5, -.8, .4)), w=(-.2, .3, .95),
                      rl=((-.1, -1, -.1), (-.1, .2, -1)), ll=((.1, .5, -.95), (.1, .9, -.6)), cam=(-1, -.8, 0)),
    "raven_leap": dict(LEAP, lean=(10, 0, 0), ra=((-.8, 0, .5), (-.5, -.5, .8)), w=(.35, -.5, -.8), la=((.9, 0, .4), (.7, -.2, .6)),
                       rl=((-.25, -.7, -.5), (-.1, .7, -.8)), ll=((.25, -.1, -1), (.15, .8, -.6)), cam=(-.1, -1, -.15)),
    "nightshade_power": dict(lean=(5, 0, 0), head=(10, 0, 0), ra=((-.6, 0, -.7), (.5, -.8, .35)), la=((.6, 0, -.7), (-.5, -.8, .35)),
                             w=(.7, -.1, .7), wl=(-.7, -.1, .7), rl=((-.3, -.1, -1), (-.1, .1, -1)), ll=((.3, -.1, -1), (.1, .1, -1)), cam=(0, -1, 0)),
    "maverick_tumble": dict(LEAP, lean=(75, 0, 15), head=(25, 0, 0), ra=((-.4, -.8, -.5), (-.2, -1, 0)), la=((.5, -.9, 0), (.1, -1, .1)), w=(0, -1, .1),
                            wl=(0, -1, .25), rl=((-.15, -.8, -.6), (-.1, .9, -.5)), ll=((.1, .2, -1), (.1, 1, -.1)), cam=(-1, -.6, 0)),
}


def R(e):
    return Euler([math.radians(v) for v in e]).to_matrix()


def absrot(arm, name, rot):
    pb = arm.pose.bones[name]
    pb.matrix = Matrix.Translation(pb.matrix.translation.copy()) @ rot.to_4x4() @ pb.bone.matrix_local.to_3x3().to_4x4()
    bpy.context.view_layer.update()


def aim(arm, name, rest, to, base):
    a, b = (base @ Vector(rest)).normalized(), Vector(to).normalized()
    r = a.rotation_difference(b).to_matrix() @ base
    absrot(arm, name, r)
    return r


def pose(arm, p, cid):
    T = R(p["lean"])
    half = R([v * .5 for v in p["lean"]])
    absrot(arm, "Bip01_Pelvis", half)
    absrot(arm, "Bip01_Spine", half)
    absrot(arm, "Bip01_Spine1", T)
    absrot(arm, "Bip01_Spine2", T)
    H = R([v * .35 + h for v, h in zip(p["lean"], p.get("head", (0, 0, 0)))])
    absrot(arm, "Bip01_Neck", R([v * .7 for v in p["lean"]]))
    absrot(arm, "Bip01_Head", H)
    for s, sx in (("R", -1), ("L", 1)):
        up, lo = p[s.lower() + "a"]
        aim(arm, "Bip01_%s_UpperArm" % s, (sx, 0, 0), up, T)
        r = aim(arm, "Bip01_%s_Forearm" % s, (sx, 0, 0), lo, T)
        w = p.get("w" if s == "R" else "wl")
        if p.get("bow") and s == "L":         # bow arm: keep the bow upright, perpendicular to the arm
            f = Vector(lo).normalized()
            up_ = Vector((0, 0, 1)); up_ = (up_ - up_.dot(f) * f).normalized()
            rest = Matrix((Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1)))).transposed()
            tgt = Matrix((f, -up_, f.cross(-up_))).transposed()
            r = tgt @ rest.inverted()
            absrot(arm, "Bip01_L_Hand", r)
        elif w and cid not in ("vanguard", "tigra"):
            gun = cid in ("havoc", "pulsar", "maverick")      # barrels run along the hand
            f, w = Vector(lo).normalized(), Vector(w).normalized()
            if gun:
                z = Vector((0, 0, 1)); z = (z - z.dot(w) * w).normalized()
                tgt = Matrix((w, z, w.cross(z))).transposed()
                rest = Matrix((Vector((sx, 0, 0)), Vector((0, 0, 1)), Vector((sx, 0, 0)).cross(Vector((0, 0, 1))))).transposed()
            else:
                f = (f - f.dot(w) * w).normalized()
                tgt = Matrix((f, w, f.cross(w))).transposed()
                rest = Matrix((Vector((sx, 0, 0)), Vector((0, -1, 0)), Vector((sx, 0, 0)).cross(Vector((0, -1, 0))))).transposed()
            r = tgt @ rest.inverted()
            absrot(arm, "Bip01_%s_Hand" % s, r)
        if cid not in ("vanguard", "tigra"):
            for n in "1234":
                for seg, d in (("", (.25 * sx, 0, -1)), ("1", (-1, 0, -.3) if sx > 0 else (1, 0, -.3)), ("2", (-.5 * sx, 0, .8))):
                    aim(arm, "Bip01_%s_Finger%s%s" % (s, n, seg), (sx, 0, 0), r @ Vector(d), r)
        up, lo = p[s.lower() + "l"]
        r = aim(arm, "Bip01_%s_Thigh" % s, (0, 0, -1), up, half)
        r = aim(arm, "Bip01_%s_Calf" % s, (0, 0, -1), lo, half)
        absrot(arm, "Bip01_%s_Foot" % s, R((35, 0, 0)) @ r)


if __name__ == "__main__":
    a = sys.argv[sys.argv.index("--") + 1:]
    OUT, want = a[0], a[1:]
    for name, p in POSES.items():
        if want and name not in want:
            continue
        cid = name.split("_")[0]
        arm, M = B.load(cid)
        if p.get("bow"):                      # the painter adds the bow itself
            for n in ("Weapon", "Bowstring"):
                bpy.data.objects.remove(M.pop(n))
        pose(arm, p, cid)
        B.setup(1024)
        col = B.rgb(B.HEROES[cid][1])
        B.world((.35, .42, .6), .55)
        d = Vector(p["cam"]).normalized()
        dg = bpy.context.evaluated_depsgraph_get()
        pts = [o.matrix_world @ v.co for o in M.values() for v in o.evaluated_get(dg).data.vertices]
        rt = (-d).cross(Vector((0, 0, 1))).normalized(); up = rt.cross(-d)
        xs, ys = [q.dot(rt) for q in pts], [q.dot(up) for q in pts]
        cx, cy = (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2
        size = max(max(xs) - min(xs), max(ys) - min(ys)) * 1.04
        tgt = rt * cx + up * cy
        B.look_at(B.camera(ortho=size), tgt + d * 8, tgt)
        B.light("SUN", tgt + d * 3 + rt * 1.5 + up * 3, tgt, 3.0, (1, .95, .88))
        B.light("SUN", tgt - d * 2 + rt * 3, tgt, 6, col)
        B.light("SUN", tgt - d * 2 - rt * 3 + up, tgt, 6, col)
        B.shoot(os.path.join(OUT, "%s.png" % name))
        print("KWICON body", name)
