# Recolours the bare skin painted in an outfit's base texture to Kachi's face colour (user decision 2026-12-16), so every face
# keeps the original Kachi skin tone and neck / arms / legs match it. Only skin texels change; shading is kept but softened.
import bpy, numpy as np

_lin = lambda c: np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)
_srgb = lambda c: np.where(c <= 0.0031308, c * 12.92, 1.055 * np.maximum(c, 0) ** (1 / 2.4) - 0.055)
NO_BONES = {"seraphina": ("pelvis", "spine", "thigh", "calf", "foot", "ball", "clavicle", "upperarm"),   # cream robe is skin-like
            "nova": ("calf", "foot", "ball", "clavicle", "spine", "upperarm", "lowerarm", "hand"), "volt": ("calf", "foot", "ball"), "brutus": ("calf", "foot", "ball", "pelvis"),
            "aegis": ("foot", "ball"), "kage": ("calf", "foot", "ball")}

RADIUS = {"kage": 7, "brutus": 10}       # colour distance that still counts as skin (leopard fur / white dress are close)
CHROMA = {"brutus": 0.75}                 # least colourfulness compared with the skin tone (keeps white cloth out)
SMUDGED = {"kachi"}                       # large bare areas with painted blotches: take everything on the bare limbs
BARE = ("clavicle", "upperarm", "lowerarm", "hand", "neck", "foot", "ball", "index", "middle", "ring", "pinky", "thumb")


def lab(rgb):
    m = np.array([[.4124, .3576, .1805], [.2126, .7152, .0722], [.0193, .1192, .9505]], np.float32)
    t = np.cbrt(np.maximum(_lin(rgb) @ m.T / np.array([.9505, 1, 1.089], np.float32), 1e-6))
    return np.stack([116 * t[..., 1] - 16, 500 * (t[..., 0] - t[..., 1]), 200 * (t[..., 1] - t[..., 2])], -1)


def raster(UV, ids, h, w):
    """texels covered by the given triangles, plus a small border for the mip levels"""
    out = np.zeros((h, w), bool)
    for i in ids:
        p = UV[i] * (w, h) - .5; lo = np.floor(p.min(0)).astype(int) - 3; hi = np.ceil(p.max(0)).astype(int) + 4
        lo = np.maximum(lo, 0); hi = np.minimum(hi, (w, h))
        if (hi <= lo).any(): continue
        X, Y = np.meshgrid(np.arange(lo[0], hi[0]), np.arange(lo[1], hi[1])); ok = np.ones(X.shape, bool)
        A = (p[1] - p[0])[0] * (p[2] - p[0])[1] - (p[1] - p[0])[1] * (p[2] - p[0])[0]; s = 1 if A >= 0 else -1
        for a in range(3):
            q, r = p[a], p[(a + 1) % 3]; e = r - q; n = max(np.hypot(*e), 1e-6)
            ok &= s * (e[0] * (Y - q[1]) - e[1] * (X - q[0])) / n > -2.5
        out[lo[1]:hi[1], lo[0]:hi[0]] |= ok
    return out


def recolor(cid, png, tex, UV, col, area, bone, tri, skip, seed, face_lin, debug=None):
    """seed: polygons known to be bare skin; bone: main bone name per polygon; face_lin: target colour (linear)"""
    L = lab(col.astype(np.float32)); ch = np.hypot(L[:, 1], L[:, 2])
    ban = skip | np.array([b.startswith(NO_BONES.get(cid, ("-",))) for b in bone])
    seed = seed & ~ban if (seed & ~ban).sum() > 40 else seed
    s = L[seed]; order = np.argsort(s[:, 0])[len(s) // 4:]
    c = np.median(s[order], 0); tone_l = np.median(_lin(col[seed])[order], 0); cc = np.hypot(c[1], c[2])
    rad = RADIUS.get(cid, 13); lim = rad + (4 if rad < 9 else 7); low = CHROMA.get(cid, 0.55) * cc
    d = np.hypot(L[:, 1] - c[1], L[:, 2] - c[2]); poly = (d < rad) & (ch > low) & (L[:, 0] > 48) & ~ban
    # smudges: polygons enclosed by skin belong to it
    inner = np.zeros(len(poly), bool); edge = {}
    for i, t in enumerate(tri):
        for a in range(3): edge.setdefault(tuple(sorted((t[a], t[(a + 1) % 3]))), []).append(i)
    if cid in SMUDGED:
        inner = np.array([b.startswith(BARE) for b in bone]) & (d < 26) & (L[:, 0] > 35) & ~ban; poly |= inner
    for _ in range(4 if cid in SMUDGED else 0):
        cnt = np.zeros(len(poly), int)
        for e in edge.values():
            if len(e) == 2:
                cnt[e[0]] += poly[e[1]]; cnt[e[1]] += poly[e[0]]
        add = ~poly & ~ban & (cnt >= 2) & (L[:, 0] > 35) & (d < 26) & (ch > 0.55 * cc); poly |= add; inner |= add
    h, w = tex.shape[:2]; m = raster(UV, np.nonzero(poly)[0], h, w)
    yy, xx = np.nonzero(m); px = tex[yy, xx]; q = lab(px)
    d = np.hypot(q[:, 1] - c[1], q[:, 2] - c[2])
    wt = np.clip((lim - d) / (lim - rad + 1), 0, 1) * np.clip((q[:, 0] - 35) / 15, 0, 1); wt *= np.clip(np.hypot(q[:, 1], q[:, 2]) / low * 2.2 - 1.4, 0, 1)
    mi = raster(UV, np.nonzero(inner)[0], h, w)[yy, xx]; wt = np.where(mi, np.clip((34 - d) / 8, 0, 1), wt)
    wt = (wt * wt * (3 - 2 * wt))[:, None]
    r = _lin(px) / tone_l
    new = face_lin * r ** 0.55                      # keep soft shading, drop blotches
    out = _lin(px) * (1 - wt) + np.minimum(new, 1) * wt
    res = tex.copy(); res[yy, xx] = _srgb(out)
    if debug: res[yy, xx] = res[yy, xx] * (1 - wt) + np.array([0, .3, 1]) * wt
    im = bpy.data.images.new("skin", w, h, alpha=False); a = np.ones((h, w, 4), np.float32); a[:, :, :3] = np.clip(res, 0, 1)
    im.pixels.foreach_set(a.ravel()); im.filepath_raw = debug or png; im.file_format = "PNG"; im.save(); bpy.data.images.remove(im)
    print("KB   skin", cid, "from", np.round(_srgb(tone_l), 2), "to", np.round(_srgb(face_lin), 2), "polys", int(poly.sum()), "area %.3f" % area[poly].sum())
    return res


def clean_mark(tex, UV, ids):
    """Nova: a stray pink mark painted on the fringe; replaced by the hair colour around it."""
    h, w = tex.shape[:2]; m = raster(UV, ids, h, w); yy, xx = np.nonzero(m); px = tex[yy, xx]
    hair = np.median(px, 0); bad = (px[:, 2] - px[:, 1] > 0.09) & (px[:, 0] > hair[0] - 0.05)
    B = np.zeros((h, w), bool); B[yy[bad], xx[bad]] = True
    for _ in range(5): B[1:-1, 1:-1] |= B[:-2, 1:-1] | B[2:, 1:-1] | B[1:-1, :-2] | B[1:-1, 2:]
    print("KB   mark texels", int(bad.sum())); 
    R = B.copy()
    for _ in range(6): R[1:-1, 1:-1] |= R[:-2, 1:-1] | R[2:, 1:-1] | R[1:-1, :-2] | R[1:-1, 2:]
    ry, rx = np.nonzero(R & m & ~B); by, bx = np.nonzero(B & m); ring = tex[ry, rx]          # blend in from the rim
    for k in range(0, len(by), 500):
        w2 = 1 / ((by[k:k + 500, None] - ry) ** 2 + (bx[k:k + 500, None] - rx) ** 2 + 1.0) ** 1.5
        tex[by[k:k + 500], bx[k:k + 500]] = w2 @ ring / w2.sum(1, keepdims=True)
    return tex
