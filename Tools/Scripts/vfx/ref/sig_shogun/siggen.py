"""Texture / mesh helpers for the hero signature effects (system Python). Identical copy in every sig_* folder.
Re-uses the painter of meteor/paint.py (read only). Channel layout: R erosion priority, G heat, B dark body, A shading."""
import math
import os
import random
import sys
import numpy as np

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "meteor"))
from paint import *   # noqa: F401,F403  (nz, ridge, grid, blur, save, stroke, flame_cell, atlas, puff_cell, write_mesh, Mesh, smooth)

SIG = os.path.dirname(os.path.abspath(sys.modules["__main__"].__file__))   # the sig_* folder of the running gen.py
TX, MS = os.path.join(SIG, "textures"), os.path.join(SIG, "meshes")
assert os.path.basename(SIG).startswith("sig_"), SIG


def strip_mesh(name, seg=8):
    """Flat 100 x 100 cm strip in XY, centred. V runs along X: v = 0 at +X (front / dash end), 1 at -X (back / start).
    U runs across (Y). Subdivided along X so DepthFade and vertex noise behave."""
    m = Mesh()
    rows = []
    for i in range(seg + 1):
        t = i / seg
        x = 50 - 100 * t
        rows.append((m.vert((x, -50, 0), (0.0, t), (0, 0, 1)), m.vert((x, 50, 0), (1.0, t), (0, 0, 1))))
    for (a, b), (c, d) in zip(rows[:-1], rows[1:]):
        m.tri(a, b, d); m.tri(a, d, c)
    write_mesh(m, MS, name)


def needle_spark(name):
    """Needle spark, tip up (v = 0 leads), and a soft ember dot."""
    x, y = grid(128, 512)
    v = (y + 1) / 2
    w = .30 * np.sin(np.pi * np.clip(v, 0, 1) ** .6) ** 1.3
    f = np.clip(1 - np.abs(x) / np.maximum(w, 1e-3), 0, 1)
    save(TX, name + "Spark", f, smooth(0, .9, f) * (1.1 - .75 * v), smooth(0, .4, f) * .3, np.ones_like(f))
    x, y = grid(128)
    r = np.sqrt(x * x + y * y)
    g = np.exp(-r * r * 26) + .30 * np.exp(-r * r * 5) * smooth(1, .5, r)
    save(TX, name + "Ember", np.clip(1 - r, 0, 1), g, np.exp(-r * r * 30) * .6, np.ones_like(g))


def star4(name, n=512, lx=.97, ly=.97, wx=.10, wy=.10, core=.10, body=.25):
    """Four-point flare; arm lengths lx (horizontal) / ly (vertical)."""
    X, Y = grid(n)
    r = np.sqrt(X * X + Y * Y)

    def ray(a, b, L, w):
        t = np.abs(a) / L
        return np.clip(1 - np.abs(b) / np.maximum(w * np.clip(1 - t, 0, 1) ** 2.0, 1e-4), 0, 1) * (t < 1)
    f = np.maximum(ray(X, Y, lx, wx), ray(Y, X, ly, wy))
    heat = np.clip(smooth(0, .6, f) * 1.0 + np.exp(-(r / core) ** 2) + .25 * np.exp(-(r / .3) ** 2), 0, 1)
    save(TX, name, np.clip(1 - r * .8, 0, 1), heat, np.clip(smooth(0, .5, f) * body + np.exp(-(r / core) ** 2) * body, 0, 1), np.ones_like(r))
