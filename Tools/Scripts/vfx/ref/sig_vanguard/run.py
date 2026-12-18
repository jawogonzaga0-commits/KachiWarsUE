"""Build several signature effects in one editor launch:  run.py "sig_vanguard [--no-assets], sig_nightshade, sig_raven"
(jobs split on ','). Each build is followed by that key's map_post.py. Errors in one job do not stop the others."""
import os, sys, traceback
REFD = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
jobs = [j.split() for j in " ".join(sys.argv[1:]).split(",") if j.strip()]
src = open(os.path.join(REFD, "build_ref.py"), encoding="utf-8").read()
ok = []
for j in jobs:
    try:
        sys.argv = ["build_ref.py"] + j
        for k in [k for k in list(sys.modules) if k in ("effect", "fxmat", "genlib")]:
            del sys.modules[k]
        exec(compile(src, "build_ref.py", "exec"), {"__file__": os.path.join(REFD, "build_ref.py"), "__name__": "build_ref"})
        post = os.path.join(REFD, j[0], "map_post.py")
        if os.path.exists(post):
            exec(compile(open(post, encoding="utf-8").read(), post, "exec"), {"__file__": post, "__name__": "map_post"})
        ok.append(j[0])
    except Exception:
        print("[kwref] JOB FAILED", j, traceback.format_exc())
print("[kwref] run.py done", ok)
