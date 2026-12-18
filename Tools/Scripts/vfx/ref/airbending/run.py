"""Build several reference effects in one editor launch:  run.py "airbending [--no-assets]" "aura"  (args joined, split on ',')"""
import os, sys, traceback
REFD = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
jobs = [j.split() for j in " ".join(sys.argv[1:]).split(",") if j.strip()]
src = open(os.path.join(REFD, "build_ref.py"), encoding="utf-8").read()
for j in jobs:
    sys.argv = ["build_ref.py"] + j
    exec(compile(src, "build_ref.py", "exec"), {"__file__": os.path.join(REFD, "build_ref.py"), "__name__": "build_ref"})
    post = os.path.join(REFD, j[0], "map_post.py")
    if os.path.exists(post):
        exec(compile(open(post, encoding="utf-8").read(), post, "exec"), {"__file__": post, "__name__": "map_post"})
