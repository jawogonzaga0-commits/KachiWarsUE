# Makes the plain-mesh arrows (basic attacks of Sylvan and Glacia where Effekseer is missing: web, Linux) from the Effekseer arrows.
#   python gen_arrows.py "<folder of the effect library>"     writes the .obj and .png files next to this script; then run import_arrows.py in the editor
import os, struct, sys, shutil
from PIL import Image
SRC = sys.argv[1] if len(sys.argv) > 1 else "E:/Jawo Game Creation/Vfx"; OUT = os.path.dirname(os.path.abspath(__file__))
def obj(name, V, F):       # V = (position in cm with X forward and Z up, uv); the importer mirrors Y
    with open(f"{OUT}/{name}.obj", "w") as f:
        for p, _ in V: f.write("v %.3f %.3f %.3f\n" % (p[0], -p[1], p[2]))
        for _, t in V: f.write("vt %.5f %.5f\n" % (t[0], 1 - t[1]))
        for a, b, c in F: f.write("f %d/%d %d/%d %d/%d\n" % (a+1, a+1, b+1, b+1, c+1, c+1))
for d in ("BowArrow", "IceArrow"):
    b = open(f"{SRC}/{d}/Model/Arrow.efkmodel", "rb").read(); n = struct.unpack_from("<i", b, 8)[0]
    vs = [struct.unpack_from("<14f4B", b, 12 + i*60) for i in range(n)]; m = struct.unpack_from("<i", b, 12 + n*60)[0]
    fs = [struct.unpack_from("<3i", b, 16 + n*60 + i*12) for i in range(m)]; pal = sorted({v[14:18] for v in vs})
    im = Image.new("RGB", (32, 4)); [im.putpixel((x, y), pal[min(x, len(pal)-1)][:3]) for x in range(32) for y in range(4)]; im.save(f"{OUT}/T_KW_{d}.png")
    obj(f"SM_KW_{d}", [((v[2]*100, v[0]*100, v[1]*100), ((pal.index(v[14:18]) + .5) / 32, .5)) for v in vs], fs)
    V, F = [], []; L = 520; w = 46
    for k in range(2):      # two crossed ribbons, newest end (bottom of the picture) at the arrow
        for x, t in ((20, 1), (-L, 0)):
            for s in (-1, 1): V.append(((x, s*w*(1-k), s*w*k), ((s+1)/2, t)))
        F += [(4*k, 4*k+1, 4*k+2), (4*k+1, 4*k+3, 4*k+2)]
    obj(f"SM_KW_{d}Trail", V, F); shutil.copy(f"{SRC}/{d}/Texture/ArrowTrail_128x512.png", f"{OUT}/T_KW_{d}Trail.png")
    print(d, len(vs), "vertices", len(pal), "colours")
