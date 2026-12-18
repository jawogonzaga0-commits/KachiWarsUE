"""Slash sync probe (read-only): weapon-tip path of each slash skill's montage, in the hero's frame, in game time.

kw_run.ps1 py <this file>   ->  prints KWSWING lines and writes swings.json next to this file.

Frame: X = hero facing, Y = hero right, Z = up from the feet (cm, after the hero's mesh scale).
Mesh: SK_Kachi clips play on a mesh turned -90 yaw (component +Y = facing), scaled to ClassDef.Height.
Tip: GetWeaponTipLocation = socket(WeaponSocket) * (RefSocket^-1 * WeaponTip) (fist offset of the grip body ignored, a few cm).
Times: montage seconds / play rate (1.25 skills, 1.15 R/F). The skill's VFX layers spawn at the first Hit notify.
"""
import unreal, json, os, math

ROOT = "/Game/KachiWars/Characters/Kachi"
AUTH = ROOT + "/Anims/Authored"
MONT = ROOT + "/Montages"
AL = unreal.AnimationLibrary
APE = unreal.AnimPoseExtensions
SPACE_CS = unreal.AnimPoseSpaces.WORLD          # component space for an anim pose
log = lambda *a: print("KWSWING", *a)

# hero, slot, clip, rate, height m
SKILLS = [
    ("reaper", "Q", "ScytheSpin", 1.25, 2.80), ("reaper", "E", "ScytheReap", 1.25, 2.80), ("reaper", "F", "ScytheReap", 1.15, 2.80),
    ("azure", "Q", "KnightThrust", 1.25, 2.82),
    ("shogun", "E", "OdachiDraw", 1.25, 2.80), ("shogun", "F", "OdachiCuts", 1.15, 2.80),
    ("nightshade", "Q", "TwinDash", 1.25, 2.58), ("nightshade", "W", "TwinUlt", 1.25, 2.58), ("nightshade", "F", "TwinUlt", 1.15, 2.58),
    ("tigra", "W", "TigerUlt", 1.25, 2.66), ("tigra", "R", "TigerPounce", 1.15, 2.66),
    ("raven", "Q", "SpearSweep", 1.25, 2.68), ("raven", "R", "SpearUlt", 1.15, 2.68),
]

V = lambda v: (v.x, v.y, v.z)
sub = lambda a, b: (a[0] - b[0], a[1] - b[1], a[2] - b[2])
add = lambda a, b: (a[0] + b[0], a[1] + b[1], a[2] + b[2])
mul = lambda a, k: (a[0] * k, a[1] * k, a[2] * k)
dot = lambda a, b: a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
cross = lambda a, b: (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
norm = lambda a: math.sqrt(dot(a, a))
unit = lambda a: mul(a, 1.0 / max(1e-9, norm(a)))


def gear_rows():
    dt = unreal.load_asset(ROOT + "/Gear/DT_KachiClassGear")
    names = [str(n) for n in unreal.DataTableFunctionLibrary.get_data_table_row_names(dt)]
    cols = {}
    for c in ("WeaponSocket", "WeaponTip"):
        cols[c] = list(unreal.DataTableFunctionLibrary.get_data_table_column_as_string(dt, c))
    out = {}
    for i, n in enumerate(names):
        out[n.lower()] = (cols["WeaponSocket"][i], cols["WeaponTip"][i])
    return out


def parse_vec(s):
    d = {}
    for part in s.strip("()").split(","):
        if "=" in part:
            k, v = part.split("=")
            d[k.strip().upper()] = float(v)
    return (d.get("X", 0.0), d.get("Y", 0.0), d.get("Z", 0.0))


SOCK = {}


def socket_cs(pose, sock):
    """component-space transform of a mesh socket (relative transform * bone) or of a bone"""
    if sock not in SOCK:
        so = kachi.find_socket(sock)
        SOCK[sock] = (str(so.get_editor_property("bone_name")), unreal.Transform(so.get_editor_property("relative_location"),
                      so.get_editor_property("relative_rotation"), so.get_editor_property("relative_scale"))) if so else (sock, unreal.Transform())
    bone, rel = SOCK[sock]
    return rel.multiply(APE.get_bone_pose(pose, bone, SPACE_CS))


rows = gear_rows()
kachi = unreal.load_asset(ROOT + "/SKM_Kachi")
skel = unreal.load_asset(ROOT + "/SK_Kachi")
opts = unreal.AnimPoseEvaluationOptions()
try:
    opts.set_editor_property("optional_skeletal_mesh", kachi)
except Exception as e:
    log("no optional mesh", e)
ref = APE.get_reference_pose(skel)
results = []
for hero, slot, clip, rate, hm in SKILLS:
    seq = unreal.load_asset(AUTH + "/Kachi_" + clip)
    mon = unreal.load_asset(MONT + "/AM_Kachi_" + clip)
    if not seq:
        log("MISSING", clip); continue
    body = unreal.load_asset(ROOT + "/Classes/SKM_Kachi_" + hero) or kachi
    b = body.get_bounds()
    minz = b.origin.z - b.box_extent.z
    scale = hm * 100.0 / max(1.0, b.box_extent.z * 2.0)
    sock, tipref = rows.get(hero, ("weapon_r", "(X=0,Y=0,Z=0)"))
    tipref = parse_vec(tipref)
    rs = socket_cs(ref, sock)
    tip_local = V(rs.inverse_transform_location(unreal.Vector(*tipref)))
    log("socket", sock, SOCK.get(sock), "ref", rs.translation, rs.rotation.rotator(), "tip local", tip_local)
    hits = sorted((str(e.get_editor_property("notify").get_editor_property("notify_name")), round(AL.get_anim_notify_event_trigger_time(e), 3))
                  for e in AL.get_animation_notify_events(mon)) if mon else []
    hit_t = min([t for n, t in hits if n in ("Hit", "Release")] or [0.6])
    L = seq.get_play_length()
    fps = 120.0
    n = int(L * fps) + 1
    pts = []
    for i in range(n):
        t = min(L, i / fps)
        pose = APE.get_anim_pose_at_time(seq, t, opts)
        st = socket_cs(pose, sock)
        tip = V(st.transform_location(unreal.Vector(*tip_local)))
        hand = V(socket_cs(pose, "hand_r").translation)
        handl = V(socket_cs(pose, "hand_l").translation)
        conv = lambda p: (p[1] * scale, -p[0] * scale, (p[2] - minz) * scale)   # component -> hero frame
        pts.append((t / rate, conv(tip), conv(hand), conv(handl)))
    log("%s %s %s rate %.2f len %.2f s (game %.2f) hit %.3f (game %.3f) socket %s tipref %s scale %.3f" % (
        hero, slot, clip, rate, L, L / rate, hit_t, hit_t / rate, sock, tipref, scale))
    results.append(dict(hero=hero, slot=slot, clip=clip, rate=rate, len=L / rate, hit=hit_t / rate, notifies=hits, socket=sock,
                        scale=scale, samples=[dict(t=p[0], tip=p[1], hand=p[2], handl=p[3]) for p in pts]))

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "swings.json")
json.dump(results, open(out, "w"), indent=0)
log("wrote", out, len(results))
