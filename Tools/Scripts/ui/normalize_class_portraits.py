"""Crop the wide studio captures so every class face has the same size and sits at the same spot.
1. kw_run.ps1 shot /Game/KachiWars/Characters/Test/L_PortraitStudio <dummy.png> -Seconds 6 -Res 1400x1400 -GameArgs "-KWPortraitDir=<dir>"
2. python Tools/Scripts/ui/normalize_class_portraits.py <dir>      (writes Tools/Assets/Portraits/portrait_<cid>.png, 512x512)
3. kw_run.ps1 py Tools/Scripts/ui/import_class_portraits.py
"""
import os, sys
from PIL import Image

IDS = "kachi ryuji aegis seraphina vex nova kage freya ignis volt titan brutus".split()
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Assets", "Portraits")
EYE_GAP, EYE_Y, SIZE = 84.0, 0.37, 512      # distance between the eyes / their height in the final portrait
MANUAL = {"nova": (709, 682, 168), "titan": (673, 640, 176)}  # eye covered: middle x, y, gap in a 1400 px capture


def eyes(img):
    """Middle and gap of the two white eye highlights."""
    px, (w, h) = img.load(), img.size
    x0, x1, y0, y1 = int(w * .3), int(w * .7), int(h * .27), int(h * .6)
    seen, blobs = set(), []
    for y in range(y0, y1):
        for x in range(x0, x1):
            if (x, y) in seen or min(px[x, y]) < 205:
                continue
            todo, pts = [(x, y)], []
            seen.add((x, y))
            while todo:
                q = todo.pop()
                pts.append(q)
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    r = (q[0] + dx, q[1] + dy)
                    if x0 <= r[0] < x1 and y0 <= r[1] < y1 and r not in seen and min(px[r]) >= 205:
                        seen.add(r)
                        todo.append(r)
            blobs.append((len(pts), sum(p[0] for p in pts) / len(pts), sum(p[1] for p in pts) / len(pts)))
    (_, ax, ay), (_, bx, by) = sorted(blobs, reverse=True)[:2]
    gap = abs(ax - bx) * 1400 / w
    assert 130 < gap < 220 and abs(ay - by) < 20, "eyes not found: %s" % blobs[:4]
    return (ax + bx) / 2, (ay + by) / 2, abs(ax - bx)


for cid in IDS:
    img = Image.open(os.path.join(sys.argv[1], "portrait_%s.png" % cid)).convert("RGB")
    k = img.size[0] / 1400.0
    mx, my, gap = [v * k for v in MANUAL[cid]] if cid in MANUAL else eyes(img)
    side = gap * SIZE / EYE_GAP
    x, y = mx - side / 2, my - side * EYE_Y
    x, y = min(max(x, 0), img.size[0] - side), min(max(y, 0), img.size[1] - side)
    img.resize((SIZE, SIZE), Image.LANCZOS, box=(x, y, x + side, y + side)).save(os.path.join(OUT, "portrait_%s.png" % cid))
    print("%-10s eyes (%.0f, %.0f) gap %.0f crop %.0f" % (cid, mx, my, gap, side))
