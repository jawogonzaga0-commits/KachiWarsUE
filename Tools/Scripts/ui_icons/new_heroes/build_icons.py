"""Paint the 90 skill icons. python build_icons.py <sprite dir> <out dir> [id | id_slot ...]
Sprites come from bl_weapons.py and bl_bodies.py (Blender)."""
import os, sys, traceback, zlib
from concurrent.futures import ProcessPoolExecutor

COL = dict(reaper="B91C1C", vanguard="F1F5F9", havoc="84A332", azure="2563EB", shogun="DC2626", sylvan="22C55E", glacia="7DD3FC", nightshade="7C3AED",
           tigra="F97316", maverick="D4A017", pulsar="22D3EE", stella="3B82F6", ember="FB923C", jade="10B981", raven="A78BFA")


def one(job):
    name, spr, out = job
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import importlib, paint
    paint.SPR = spr
    for m in ("icons_str", "icons_agi", "icons_int"):
        try:
            f = getattr(importlib.import_module(m), name, None)
        except ModuleNotFoundError:
            continue
        if f:
            try:
                ic = paint.Icon(zlib.crc32(name.encode()), COL[name[:-2]])
                f(ic)
                ic.save(os.path.join(out, "T_Skill_%s.png" % name))
                return name, "ok"
            except Exception:
                return name, traceback.format_exc()[-700:]
    return name, "MISSING"


if __name__ == "__main__":
    spr, out, want = sys.argv[1], sys.argv[2], sys.argv[3:]
    names = [w for w in want if w[-2:-1] == "_"] + ["%s_%s" % (c, s) for c in COL if c in want or not want for s in "qwedrf"]
    with ProcessPoolExecutor(min(8, os.cpu_count() or 4)) as ex:
        bad = [r for r in ex.map(one, [(n, spr, out) for n in names]) if r[1] != "ok"]
    for n, e in bad:
        print(n, e)
    print("painted %d/%d" % (len(names) - len(bad), len(names)))
