"""Build sig_reaper sig_shogun sig_tigra (or the keys given) in one editor launch (needs -AllowRender for materials)."""
import os, sys, traceback
B = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "build_ref.py")
keys = [a for a in sys.argv[1:] if not a.startswith("--")] or ["sig_reaper", "sig_shogun", "sig_tigra"]
flags = [a for a in sys.argv[1:] if a.startswith("--")]
bad = []
for k in keys:
    sys.argv = [B, k] + flags
    try:
        exec(compile(open(B, encoding="utf-8").read(), B, "exec"), {"__file__": B, "__name__": "__main__"})
    except Exception:
        bad.append(k)
        traceback.print_exc()
        print("[kwref] FAILED", k, traceback.format_exc()[-1500:].replace("\n", " | "))
if bad:
    raise RuntimeError("failed: " + " ".join(bad))
