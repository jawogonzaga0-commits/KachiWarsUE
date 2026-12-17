# Weapon layer on top of kb_anim for the 15 new heroes: guns and bows aimed along the fingers, and real two-handed grips.
# Hand frame (rest pose = T-pose, palm down): the handle runs through the fist with the weapon's head on the THUMB side; the cutting edge,
# gun barrel and arrow point where the FINGERS point.
# Extra pose channels, on top of kb_anim.apply():
#   aim_<s> (yaw, pitch, cant)   instead of wrist_<s>: the fingers (barrel / arrow) point at yaw (+left) and pitch (+up), thumb up, cant = top leaning right
#   two  (metres)                the left hand holds the same handle this far from the right one (+ towards the head, - towards the butt)
#   fore (forward, up)           the left hand carries the barrel from below at this offset from the right fist (needs aim_r)
#   two_w 0..1                   how much of that grip is on (0 = the authored left hand)
import math
import bpy
import numpy as np
from kb_anim import V, Mtx, FPS, cs, ease, lerp

FIST = (0.068, 0.018)            # wrist -> centre of the closed fist: along the fingers, towards the palm


def euler_of(R):
    """rotation matrix -> (yaw, pitch, roll) of kb_anim's wrist channel"""
    e = R.to_euler('YXZ'); return (math.degrees(e.z), -math.degrees(e.x), -math.degrees(e.y))


def mat_of(w):
    return Mtx.Rotation(math.radians(w[0]), 3, V((0, 0, 1))) @ Mtx.Rotation(math.radians(w[1]), 3, cs((1, 0, 0))) @ Mtx.Rotation(math.radians(w[2]), 3, cs((0, 1, 0)))


def frame(s, fingers, thumb):
    """hand rotation (Blender space) that turns the rest fingers / thumb to these directions"""
    F = fingers.normalized(); T = (thumb - F * thumb.dot(F)).normalized(); f, t = cs((1 if s == "r" else -1, 0, 0)), cs((0, 1, 0))
    return Mtx((F, T, F.cross(T))).transposed() @ Mtx((f, t, f.cross(t)))


def aim_matrix(s, a, rifle=False):
    """rifle: the weapon sits across the fist like SM_KachiWeapon_EnergyRifle (muzzle on the thumb side, top on the back of the hand)"""
    if rifle: return mat_of((a[0], a[1], a[2]))
    y, p, c = (math.radians(x) for x in a)
    F = cs((-math.sin(y) * math.cos(p), math.cos(y) * math.cos(p), math.sin(p))); up = cs((math.sin(y) * math.sin(p), -math.cos(y) * math.sin(p), math.cos(p)))
    return frame(s, F, Mtx.Rotation(c, 3, F) @ up)


def wrist_offset(s, R):
    return R @ cs((1 if s == "r" else -1, 0, 0)) * FIST[0] + R @ cs((0, 0, -1)) * FIST[1]


def weapon_axis(P):
    """direction of the weapon in the right hand (character space of the yawed body, Blender axes)"""
    return mat_of(P["wrist_r"]) @ cs((1, 0, 0) if "aim_r" in P and "rifle" not in P else (0, 1, 0))


class Stats(dict):
    def worst(s, k, v): s[k] = max(s.get(k, 0.0), v)


def resolve(rig, P, st, prev):
    """aim / two / fore -> plain wrist_<s> + grip / hand targets of kb_anim"""
    P = dict(P)
    for s in "lr":
        if "aim_" + s in P: P["wrist_" + s] = euler_of(aim_matrix(s, P["aim_" + s], "rifle" in P and s == "r"))
    w = P.get("two_w", 1.0) if ("two" in P or "fore" in P) else 0.0
    if w <= 0: return P, prev
    base = {k: v for k, v in P.items() if k not in ("grip_l", "grip_r", "hand_l", "hand_r", "wrist_l", "wrist_r")}
    rig.apply(base); inv = rig.Rroot.transposed(); J = lambda n: inv @ rig.pb[n].matrix.to_translation()
    ShR, ShL, Pel, Che = J("upperarm_r"), J("upperarm_l"), J("pelvis"), J("spine_05")
    reach = (rig.head["lowerarm_r"] - rig.head["upperarm_r"]).length + (rig.head["hand_r"] - rig.head["lowerarm_r"]).length
    Rr = mat_of(P["wrist_r"]); G = cs(P["grip_r"]); G0 = G.copy(); offR = wrist_offset("r", Rr)
    gun = "fore" in P; A = weapon_axis(P); up = Rr @ cs((0, 0, 1) if "rifle" in P else (0, 1, 0)) if gun else None
    def left(G): return G + A * P["fore"][0] + up * P["fore"][1] if gun else G + A * P["two"]
    for _ in range(14):
        L = left(G)
        # the off hand may roll around the handle: its fingers continue the arm; under a barrel the palm looks up
        d = L - ShL; d -= A * d.dot(A); pref = (cs((.9, 0, -.25)) if gun else cs((0, 0, -1))); pref -= A * pref.dot(A)
        F = d.normalized() * min(1.0, d.length / .25) * (.45 if gun else 1.0) + pref.normalized() * (1.0 if gun else .35)
        Rl = frame("l", F, A); offL = wrist_offset("l", Rl)
        if not gun or P.get("keep_out"):
            for q in (G, L):                           # handle out of the torso
                ab = Che - Pel; c = Pel + ab * max(0, min(1, (q - Pel).dot(ab) / ab.dot(ab))); o = q - c; lim = .165
                if o.length < lim: G = G + o.normalized() * (lim - o.length) * w
        for Sh, off, g in ((ShL, offL, left), (ShR, offR, lambda x: x)):
            d = g(G) - off - Sh
            if d.length > reach * .985: G = G - d.normalized() * (d.length - reach * .985) * w
    st.worst("pull_cm", (G - G0).length * 100)
    P["grip_r"] = (-G.x, -G.y, G.z); hl = left(G) - offL
    if w < 1:
        if "grip_l" in P: Ra = mat_of(P["wrist_l"]); ha = cs(P["grip_l"]) - wrist_offset("l", Ra)
        else: ha = cs(P["hand_l"]); Ra = mat_of(P["wrist_l"]) if "wrist_l" in P else Rl
        hl = ha.lerp(hl, w); Rl = Ra.to_quaternion().slerp(Rl.to_quaternion(), w).to_matrix()
    P.pop("grip_l", None); P["hand_l"] = (-hl.x, -hl.y, hl.z); P["wrist_l"] = euler_of(Rl)
    return P, Rl @ cs((-1, 0, 0))


def _twist(rest, par, ch):
    """twist of ch about its bone axis (Y) relative to par, measured from the rest pose; arrays of 3x3"""
    M = np.einsum("ji,...kj,...kl->...il", rest, par, ch); tr = M[..., 0, 0] + M[..., 1, 1] + M[..., 2, 2]
    return (np.degrees(2 * np.arctan2(M[..., 0, 2] - M[..., 2, 0], 1 + tr)) + 180) % 360 - 180


def fit_arms(rig, frames, hits=(), sides="lr", roll=True):
    """Choose, over the whole clip at once, the elbow swing (phi) and how far each fist rolls around its handle, so that wrists stay inside what a
    wrist can do: the weapon keeps its line, the cutting edge may lean a little, the off hand may take the handle from any side."""
    PHI = np.arange(-120, 121, 10.0); n3 = lambda v: v / np.maximum(1e-9, np.linalg.norm(v, axis=-1, keepdims=True)); over = lambda v, lim, k: (np.maximum(0, np.abs(v) - lim) / k) ** 2
    rest = lambda c, p: np.array(rig.rest_anim[p].to_3x3().inverted() @ rig.rest_anim[c].to_3x3()); snap = []
    for P in frames:
        rig.apply(P); g = lambda b: rig.pb[b].matrix
        snap.append({s: (np.array(g("upperarm_" + s).to_translation()), np.array(g("clavicle_" + s).to_3x3().normalized()), np.array(rig.Rroot)) for s in "lr"} | {"tor": (np.array(g("pelvis").to_translation()), np.array(g("spine_05").to_translation()))})
    for s in sides:
        a, b = (rig.head["lowerarm_" + s] - rig.head["upperarm_" + s]).length, (rig.head["hand_" + s] - rig.head["lowerarm_" + s]).length; H0 = np.array(rig.rest_anim["hand_" + s].to_3x3().normalized())
        rU, rH = rest("upperarm_" + s, "clavicle_" + s), rest("hand_" + s, "lowerarm_" + s); x = 1 if s == "r" else -1
        held = any("grip_" + s in P and "aim_" + s not in P for P in frames) or (s == "l" and any(("two" in P or "fore" in P) and P.get("two_w", 1) > 0 for P in frames))
        DEL = np.arange(-180, 180, 15.0) if held and roll else np.zeros(1); C = []
        for fi, (P, sn) in enumerate(zip(frames, snap)):
            S, clav, Rr = sn[s]; wr = P.get("wrist_" + s); pole = np.array(cs(P.get("elbow_" + s, (x, -.4, -1.0)))) @ Rr.T
            if "hand_" + s not in P and "grip_" + s not in P: C.append(np.zeros((len(DEL), len(PHI))) + (PHI / 60) ** 2 + (DEL[:, None] / 10) ** 2); continue
            if wr is None: Rs, T = None, np.repeat((Rr @ np.array(cs(P["hand_" + s])))[None], len(DEL), 0)
            else:
                R = Rr @ np.array(mat_of(wr)); ax = R @ np.array(cs((0, 1, 0))); off = np.array(cs((x, 0, 0))) * FIST[0] + np.array(cs((0, 0, -1))) * FIST[1]
                F = Rr @ np.array(cs(P["grip_" + s])) if "grip_" + s in P else Rr @ np.array(cs(P["hand_" + s])) + R @ off
                Rs = np.array([np.array(Mtx.Rotation(math.radians(d), 3, V(ax))) @ R for d in DEL]); T = F - Rs @ off
            d = T - S; L = np.linalg.norm(d, axis=1); u = d / L[:, None]; far = np.maximum(0, L - (a + b) * .995); Lc = np.minimum(L, (a + b) * .999); along = (a * a - b * b + Lc ** 2) / (2 * Lc); hgt = np.sqrt(np.maximum(0, a * a - along ** 2))
            q = T + pole * .6 - S; q = n3(q - u * (q * u).sum(1, keepdims=True)); w = np.cross(u, q); c, si = np.cos(np.radians(PHI)), np.sin(np.radians(PHI))
            out = q[:, None] * c[None, :, None] + w[:, None] * si[None, :, None]; E = S + u[:, None] * along[:, None, None] + out * hgt[:, None, None]
            def fr(y):
                y = n3(y); z = -n3(out - y * (out * y).sum(-1, keepdims=True)); return np.stack((np.cross(y, z), y, z), -1)
            U, Lo = fr(E - S), fr(T[:, None] - E); cost = over(_twist(rU, clav[None, None], U), 75, 15) + (PHI / 55) ** 2 + (far[:, None] / .012) ** 2
            p0, p1 = sn["tor"]; ab = p1 - p0; t = np.clip(((E - p0) @ ab) / (ab @ ab), 0, 1); cost = cost + over(np.minimum(0, np.linalg.norm(E - p0 - t[..., None] * ab, axis=-1) - .17), 0, .02)
            if Rs is not None:
                Hm = Rs @ H0; cost = cost + over(_twist(rH, Lo, np.broadcast_to(Hm[:, None], Lo.shape)), 70, 12); bend = np.degrees(np.arccos(np.clip((Lo[..., :, 1] * Hm[:, None, :, 1]).sum(-1), -1, 1))); cost = cost + over(bend, 30, 18)
            on = s == "l" and ("two" in P or "fore" in P) and P.get("two_w", 1) >= 1; cost = cost + ((DEL[:, None] / (400 if on and "two" in P else 45 if on else 28 if any(abs(fi / FPS - h) < .05 for h in hits) else 60)) ** 2); C.append(cost)
        mp = ((PHI[:, None] - PHI[None]) / 18) ** 2; dd = np.abs(DEL[:, None] - DEL[None]); dd = np.minimum(dd, 360 - dd) if len(DEL) == 24 else dd; md = (dd / 18) ** 2; best = C[0]; back = []
        for row in C[1:]:
            t1 = best[:, :, None] + mp[None]; kp = t1.argmin(1); v1 = t1.min(1); t2 = v1[:, None, :] + md[:, :, None]; kd = t2.argmin(0); back.append((kp, kd)); best = t2.min(0) + row
        i, j = np.unravel_index(best.argmin(), best.shape); path = [(i, j)]
        for kp, kd in back[::-1]:
            i2 = kd[i, j]; j2 = kp[i2, j]; i, j = i2, j2; path.append((i, j))
        path = path[::-1]; K = np.array([1, 2, 3, 4, 3, 2, 1]) / 16; sm = lambda v: np.convolve(np.pad(v, 3, mode="edge"), K, "valid")
        ph = sm(PHI[[p[1] for p in path]]); de = sm(np.degrees(np.unwrap(np.radians(DEL[[p[0] for p in path]]))))
        for P, f, d in zip(frames, ph, de):
            P["phi_" + s] = float(f)
            if held and roll and P.get("wrist_" + s) is not None and abs(d) > .01:
                R = mat_of(P["wrist_" + s]); R2 = Mtx.Rotation(math.radians(d), 3, R @ cs((0, 1, 0))) @ R
                if "grip_" + s not in P: h = cs(P["hand_" + s]) + wrist_offset(s, R) - wrist_offset(s, R2); P["hand_" + s] = (-h.x, -h.y, h.z)
                P["wrist_" + s] = euler_of(R2)


def wrist_limit(rig, frames, s, lim):
    """past `lim` degrees of bend the whole hand (and what it holds) turns towards the forearm around the middle of the fist"""
    ex, axs = [], []
    for P in frames:
        rig.apply(P); h, f = rig.pb["hand_" + s], rig.pb["lowerarm_" + s]; a, b = h.tail - h.head, f.tail - f.head; inv = rig.Rroot.transposed()
        on = P.get("wrist_" + s) is not None and "aim_" + s not in P; ex.append(max(0.0, math.degrees(a.angle(b)) - lim) if on else 0.0); axs.append(inv @ a.cross(b).normalized())
    ex = np.array(ex); 
    if ex.max() <= 0: return False
    pad = np.pad(ex, 2, mode="edge"); ex = np.max([pad[i:len(pad) - 4 + i] for i in (1, 2, 3)], 0) if len(ex) > 4 else ex; ex = np.convolve(np.pad(ex, 2, mode="edge"), np.array([1, 2, 3, 2, 1]) / 9, "valid")
    for P, e, ax in zip(frames, ex, axs):
        if e < .5 or P.get("wrist_" + s) is None: continue
        R = mat_of(P["wrist_" + s]); R2 = Mtx.Rotation(math.radians(e), 3, ax) @ R
        if "grip_" + s not in P: h = cs(P["hand_" + s]) + wrist_offset(s, R) - wrist_offset(s, R2); P["hand_" + s] = (-h.x, -h.y, h.z)
        P["wrist_" + s] = euler_of(R2)
    return True


def body_fit(rig, P):
    """both soles stay reachable (the hips sink a little, then the foot gives way), and a free hand never passes through its own shoulder"""
    P = dict(P); bare = lambda: rig.apply({k: v for k, v in P.items() if k[:-2] not in ("grip", "wrist", "hand")}); bare(); inv = rig.Rroot.transposed(); J = lambda n: inv @ rig.pb[n].matrix.to_translation(); L = ((rig.head["calf_l"] - rig.head["thigh_l"]).length + (rig.head["foot_l"] - rig.head["calf_l"]).length) * .985
    down = 0.0
    for s in "lr":
        f = P.get("foot_" + s)
        if f is None or f[2] > .2: continue
        d = J("thigh_" + s) - cs(f); flat = math.hypot(d.x, d.y)
        if d.length > L: down = max(down, d.z - math.sqrt(max(0, L * L - flat * flat)))
    down = min(down, .07)
    if down > 0: q = P["pelvis"]; P["pelvis"] = (q[0], q[1], q[2] - down); bare()
    for s in "lr":
        f = P.get("foot_" + s)
        if f is None: continue
        hip = J("thigh_" + s); d = cs(f) - hip
        if d.length > L:
            r = math.sqrt(max(0, L * L - d.z * d.z)) / max(1e-6, math.hypot(d.x, d.y)) if abs(d.z) < L else 0; t = hip + V((d.x * r, d.y * r, d.z)); P["foot_" + s] = (-t.x, -t.y, t.z)
        if "grip_" + s not in P and "hand_" + s in P:
            sh = J("upperarm_" + s); h = cs(P["hand_" + s]); d = h - sh
            if d.length < .24: h = sh + (d + cs(((.10 if s == "r" else -.10), .02, -.10)) * (1 - d.length / .24)).normalized() * .24; P["hand_" + s] = (-h.x, -h.y, h.z)
    return P


def solve_guard(rig, P, opts):
    """the guard pose on its own: the same arms for the idle and for both ends of every attack"""
    import kb_relax
    raw = body_fit(rig, {k: v for k, v in P.items() if k != "root_yaw"}); st = Stats(); fs = [resolve(rig, raw, st, None)[0]]; plain = bool((opts or {}).get("plain")); fit_arms(rig, fs, (), "r", not plain)
    if not plain: wrist_limit(rig, fs, "r", 88)
    for c in ("grip_r", "wrist_r", "hand_r"):
        if c in fs[0]: raw[c] = fs[0][c]
    fs = [resolve(rig, raw, st, None)[0]]; fit_arms(rig, fs, (), "l"); return kb_relax.relax(rig, fs, (), (), None, mat_of, euler_of, opts)[0]


def build_clip(rig, keys, face=None, fps=FPS, hits=(), relax=True, opts=None):
    """kb_anim.build_clip with the weapon layer between the interpolated keys and the elbow search"""
    hide = [o for o in bpy.data.objects if o.type == 'MESH' and not o.hide_viewport]
    for o in hide: o.hide_viewport = True                # bones only while solving
    full, cur = [], {}
    for t, pose, e in keys:
        cur = dict(cur); cur.update(pose); full.append((t, cur, e))
    n = int(round(full[-1][0] * fps)); frames = []; raw = []; st = Stats()
    for i in range(n + 1):
        t = i / fps; k = 0
        while k + 1 < len(full) and full[k + 1][0] <= t + 1e-6: k += 1
        if k + 1 >= len(full): P = dict(full[-1][1])
        else:
            t0, P0, _ = full[k]; t1, P1, e1 = full[k + 1]; x = (t - t0) / max(1e-6, t1 - t0); w = (x ** 1.7 if e1 == "in" else 1 - (1 - x) ** 2.2 if e1 == "snap" else ease(e1, x)) if relax else ease(e1, x)      # 30 fps: a strike has to spread over its frames
            P = {c: lerp(P0.get(c, P1.get(c)), P1.get(c, P0.get(c)), w) for c in set(P0) | set(P1)}
        raw.append(body_fit(rig, P))
    for s in "lr":                                        # a free hand lags and settles softer than the weapon hand
        if any("grip_" + s in P or "hand_" + s not in P for P in raw): continue
        K = np.array([1, 2, 3, 2, 1]) / 9 if any("grip_" + o in P for P in raw for o in "lr") else np.array([0, 1, 2, 1, 0]) / 4
        a = np.pad(np.array([P["hand_" + s] for P in raw]), ((2, 2), (0, 0)), mode="edge")
        for i, P in enumerate(raw): P["hand_" + s] = tuple(float(x) for x in K @ a[i:i + 5])
    if relax:                                              # hips and chest get up to speed over a few frames (the guard poses stay)
        for c in ("pelvis_rot", "spine", "clav_l", "clav_r", "head"):
            if any(c not in P for P in raw): continue
            a = np.array([P[c] for P in raw], float); b = a.copy(); b[1:-1] = (a[:-2] + 2 * a[1:-1] + a[2:]) / 4
            for P, v in zip(raw, b): P[c] = tuple(float(x) for x in v)
        raw = [body_fit(rig, P) for P in raw]
    def settle(raw, plain):
        raw = [dict(P) for P in raw]; solve = lambda: [resolve(rig, P, st, None)[0] for P in raw]
        frames = solve(); fit_arms(rig, frames, hits, "r", not plain)      # plain: the authored roll of the main fist is kept
        if not plain: wrist_limit(rig, frames, "r", 88)
        for P, Q in zip(raw, frames):            # the main hand is settled: put it back and let the off hand find its place on the handle again
            for c in ("grip_r", "wrist_r", "hand_r"):
                if c in Q: P[c] = Q[c]
        frames = solve(); fit_arms(rig, frames, hits, "r", False); fit_arms(rig, frames, hits, "l", not plain or "two" in raw[0] or "fore" in raw[0])
        if not plain: wrist_limit(rig, frames, "l", 95); fit_arms(rig, frames, hits, "l", False)
        return frames
    if not relax: frames = settle(raw, False)
    else:                                                  # whole-clip solve of both arms (kb_relax.py) from two starting points; guard frames are shared by every clip of a hero
        import kb_relax
        same = lambda P: all(abs(x - y) < 1e-6 for c in full[0][1] if c != "root_yaw" for x, y in zip(*(v if isinstance(v, (tuple, list)) else (v,) for v in (full[0][1][c], P.get(c, full[0][1][c])))))
        pins = sorted({int(round(t * fps)) for t, P, _ in full if same(P)}); g = solve_guard(rig, full[0][1], opts); tries = []
        loop = (opts or {}).get("loop")
        if loop == "idle":                                 # breathing: the guard's arms ride on the body, nothing is searched anew per frame
            fs = []; arm = ("hand", "wrist", "elbow", "phi", "grip", "aim")
            for P in raw:
                q = {c: v for c, v in P.items() if c[:-2] not in arm}; q.update({c: v for c, v in g.items() if c[:-2] in ("hand", "wrist", "elbow", "phi")})
                for s in "lr":
                    c = "grip_" + s if "grip_" + s in P and "grip_" + s in raw[0] else "hand_" + s; src = "r" if s == "l" and ("two" in P or "fore" in P) else s
                    if src != s: c = "grip_r"
                    if c in P and "hand_" + s in q: q["hand_" + s] = tuple(x + y - z for x, y, z in zip(q["hand_" + s], P[c], raw[0][c]))
                fs.append(q)
            frames = kb_relax.relax(rig, fs, (), (), None, mat_of, euler_of, dict(opts, firm=12.0), st); tries = [(0, True, frames, st["relax"])]
        elif loop == "cycle":                              # walk / run: solve two periods, keep the middle one, so that the end meets the start
            m = len(raw) - 1; two = settle(raw[:m] * 2 + [raw[m]], True); fs = kb_relax.relax(rig, two, (), (), None, mat_of, euler_of, opts, st); h = m // 2; mid = fs[h:h + m]; fs = mid[m - h:] + mid[:m - h]; tries = [(0, True, fs + [fs[0]], st["relax"])]
        else:
          for plain in (True, False):
            lg = {}; fs = kb_relax.relax(rig, settle(raw, plain), hits, pins, g, mat_of, euler_of, opts, lg); tries.append((lg["cost"], plain, fs, lg["relax"]))
        tries.sort(key=lambda t: t[0]); frames = tries[0][2]; st["relax"] = " / ".join("%s %s" % ("plain" if t[1] else "fit", t[3]) for t in tries)
    samples = []
    for P in frames: rig.apply(P); samples.append(rig.sample_ue())
    curves = {}
    for cn in sorted({k for _, d in (face or []) for k in d}):
        pts = [(t, d.get(cn, 0.0)) for t, d in face]; vals = []
        for i in range(n + 1):
            t = i / fps; j = max([k for k in range(len(pts)) if pts[k][0] <= t] or [0])
            if j + 1 >= len(pts): vals.append(pts[-1][1]); continue
            (ta, va), (tb, vb) = pts[j], pts[j + 1]; vals.append(va + (vb - va) * ease("smooth", (t - ta) / (tb - ta)))
        curves[cn] = vals
    for o in hide: o.hide_viewport = False
    return frames, samples, curves, st
