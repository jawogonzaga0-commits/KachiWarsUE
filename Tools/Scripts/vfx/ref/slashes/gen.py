from genlib import *


def slash(name, y0=0.16, wash=0.62, seed=1, lines=0, lk=1.0):
    """Sword arc: razor outer line swelling toward the head, streaky wash trailing inward, frayed tail."""
    x, y = uv(1024, 256)
    tip = np.clip((1 - x) / 0.10, 0, 1) ** 0.6
    w = (0.012 + 0.10 * x ** 2.4) * tip + 1e-4
    line = np.exp(-((y - y0) / w) ** 2) * smooth(0.0, 0.55, x) ** 0.8
    d = (y - y0) / (wash * x ** 1.3 * np.clip((1 - x) / 0.38, 0, 1) ** 0.75 + 1e-3)
    s = strands(x, y, 1.6, 12, seed)
    wa = np.where((d > 0) & (d < 1), (1 - np.clip(d, 0, 1)) ** 1.5, 0) * (0.15 + 0.85 * s) * smooth(0.08, 0.8, x)
    m = line * lk + 0.62 * wa
    rr = np.random.default_rng(seed)
    for k in range(lines):
        c = y0 + rr.uniform(0.08, 0.7); st = rr.uniform(0, 0.5)
        m = np.maximum(m, 0.7 * np.exp(-((y - c) / 0.008) ** 2) * smooth(st, st + 0.15, x) * smooth(st + 0.48, st + 0.3, x))
    save(name, fit_edges(np.clip(m, 0, 1)))


def crescent():
    """Finisher: broad body, bright on the outside, dark brushed inside; pointed tail."""
    x, y = uv(1024, 256)
    tip = np.clip((1 - x) / 0.22, 0, 1) ** 0.6
    W = 0.85 * np.clip(x, 0, 1) ** 1.6 * tip + 1e-3
    d = (y - 0.10) / W
    s = strands(x, y, 1.2, 14, 8)
    body = smooth(-0.06, 0.12, d) * np.clip(1 - d, 0, 1) ** 1.1 * (d < 1)
    edge = np.exp(-((d - 0.15) / 0.12) ** 2) * smooth(0, 0.4, x)
    m = edge * 0.95 + body * (0.3 + 0.7 * s) * smooth(0.05, 0.6, x) * 0.85
    save("T_VS_Crescent", fit_edges(np.clip(m, 0, 1)))


def smokearc():
    x, y = uv(1024, 256)
    w = 0.06 + 0.32 * np.sin(np.pi * x ** 0.7) ** 1.3
    d = np.abs(y - 0.45) / w
    m = smooth(1, 0.55, d) * (0.45 + 0.55 * strands(x, y, 1.2, 6, 4)) * smooth(0, 0.2, x) * smooth(1, 0.85, x)
    save("T_VS_SmokeArc", fit_edges(m))


slash("T_VS_Slash"); slash("T_VS_Wash", 0.12, 0.85, 6, lines=6, lk=0.22); crescent(); smokearc()
save("T_VS_Star", star(512, 23, 12, width=0.034, core=0.09))
save("T_VS_StarB", star(512, 13, 31, lmin=0.5, width=0.075, core=0.16, halo=0.3))
save("T_VS_Comet", comet(128, 512, 0.4))
arc("SM_VS_Arc", 320, 50, 33, dish=3)
arc("SM_VS_Crescent", 320, 50, 30, seg=128, dish=3)
needle("SM_VS_Needle", 0.5, 1.0, 1.0, seg=16, rings=32, x0=-50.0)
if len(sys.argv) > 1: preview(sys.argv[1])
