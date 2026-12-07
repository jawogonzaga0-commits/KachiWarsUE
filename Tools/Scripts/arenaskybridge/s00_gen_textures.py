"""Deterministic 1024x1024 seamless PBR + VFX texture generator for Skybridge ARAM (L_Arena_Skybridge).

Generates 8 mathematically tileable (100% periodic in U and V) 1024x1024 PNGs in:
  <ProjectRoot>/Tools/Assets/SkybridgeTextures/

Sets:
  1. Skybridge Highway Deck (T_KW_SkyDeck_{D,N,R}.png)
     - Sleek dark charcoal-slate polished cyber-road/alloy deck (#1C222D..#2A3242),
       subtle longitudinal brushed steel-asphalt grain, fine dark expansion seams,
       crisp recessed geometric circuit-trace grooves with subtle silver-slate inlays,
       DirectX Y-down normal map, satin-glossy roughness (0.22..0.48 deck, 0.68..0.82 seams).
  2. Bridge Structural Hull & Sci-Fi Skyscraper Armor (T_KW_SkyHull_{D,N,R}.png)
     - Dark metallic sci-fi girder/skyscraper cladding (#17202E..#273448),
       bold horizontal structural ribs, crisp vertical panel joints, beveled armor frames,
       recessed glowing-capable tech slits, DirectX Y-down normal map, linear roughness (0.28..0.68).
  3. Digital Holographic Data-Waterfall Mask (T_KW_SkyWaterfall_A.png)
     - Seamless vertical-scrolling 1024x1024 grayscale mask: dense luminous vertical energy
       columns with pixelated/segmented holographic data dashes, misty spray streaks, and
       periodic bright surging cascade crest.
  4. Billowing Cloud Sea Noise Mask (T_KW_SkyCloud_A.png)
     - Seamless multi-octave domain-warped Perlin-Worley cumulus cloud height/density texture
       with soft puffed cloud billows and crevices.

Normal map convention: DirectX tangent-space (Y-down: +R right/+U, +G down/+V, +B out/+Z).
Import into UE with flip_green_channel=False, TC_NORMALMAP, sRGB=False.

Run:
  python Tools/Scripts/arenaskybridge/s00_gen_textures.py
"""
from __future__ import annotations

import math
import os
import sys
import numpy as np
from PIL import Image

SIZE = 1024
OUT_DIR = os.path.abspath(
    os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Assets", "SkybridgeTextures")
)


# ---------------------------------------------------------------------------
# Periodic Math & Signal Helpers (100% seamless on [0, 1) x [0, 1))
# ---------------------------------------------------------------------------

def smoothstep(e0: float | np.ndarray, e1: float | np.ndarray, x: np.ndarray) -> np.ndarray:
    t = np.clip((x - e0) / np.maximum(e1 - e0, 1e-8), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def quintic(t: np.ndarray) -> np.ndarray:
    return t * t * t * (t * (t * 6.0 - 15.0) + 10.0)


def hex_rgb(h: str) -> np.ndarray:
    s = h.lstrip("#")
    return np.array([int(s[0:2], 16), int(s[2:4], 16), int(s[4:6], 16)], dtype=np.float64) / 255.0


def periodic_perlin(px: int, py: int, rng: np.random.Generator, size: int = SIZE) -> np.ndarray:
    """Mathematically seamless 2D gradient noise with integer periods (px, py) on size x size."""
    angles = rng.uniform(0.0, 2.0 * math.pi, size=(py, px))
    gx = np.cos(angles)
    gy = np.sin(angles)

    ys = np.arange(size, dtype=np.float64) * (py / size)
    xs = np.arange(size, dtype=np.float64) * (px / size)
    X, Y = np.meshgrid(xs, ys)

    x0 = np.floor(X).astype(np.int64) % px
    y0 = np.floor(Y).astype(np.int64) % py
    x1 = (x0 + 1) % px
    y1 = (y0 + 1) % py

    fx = X - np.floor(X)
    fy = Y - np.floor(Y)
    u = quintic(fx)
    v = quintic(fy)

    n00 = gx[y0, x0] * fx + gy[y0, x0] * fy
    n10 = gx[y0, x1] * (fx - 1.0) + gy[y0, x1] * fy
    n01 = gx[y1, x0] * fx + gy[y1, x0] * (fy - 1.0)
    n11 = gx[y1, x1] * (fx - 1.0) + gy[y1, x1] * (fy - 1.0)

    nx0 = n00 + u * (n10 - n00)
    nx1 = n01 + u * (n11 - n01)
    val = nx0 + v * (nx1 - nx0)
    return np.clip(val * 1.41421356, -1.0, 1.0)


def periodic_fbm(
    octaves: list[tuple[int, int, float]],
    rng: np.random.Generator,
    size: int = SIZE,
) -> np.ndarray:
    """Weighted sum of periodic gradient noise octaves, normalized to [-1, 1]."""
    acc = np.zeros((size, size), dtype=np.float64)
    wsum = 0.0
    for px, py, w in octaves:
        acc += w * periodic_perlin(px, py, rng, size)
        wsum += abs(w)
    return acc / max(wsum, 1e-8)


def sample_periodic_bilinear(field: np.ndarray, u: np.ndarray, v: np.ndarray) -> np.ndarray:
    """Exact toroidal bilinear interpolation of a periodic 2D field at UV coordinates in [0, 1)."""
    h, w = field.shape
    x = (u % 1.0) * w - 0.5
    y = (v % 1.0) * h - 0.5
    x0 = np.floor(x).astype(np.int64) % w
    y0 = np.floor(y).astype(np.int64) % h
    x1 = (x0 + 1) % w
    y1 = (y0 + 1) % h
    fx = x - np.floor(x)
    fy = y - np.floor(y)
    c00 = field[y0, x0]
    c10 = field[y0, x1]
    c01 = field[y1, x0]
    c11 = field[y1, x1]
    return (c00 * (1.0 - fx) + c10 * fx) * (1.0 - fy) + (c01 * (1.0 - fx) + c11 * fx) * fy


def periodic_cloud_puffs(
    nx: int,
    ny: int,
    rng: np.random.Generator,
    u: np.ndarray,
    v: np.ndarray,
    radius: float = 0.88,
    jitter: float = 0.78,
) -> np.ndarray:
    """Strictly compact-support C2 smooth-union cloud puff domes (ZERO cell-boundary seams!).

    Uses (max(0, 1 - (d/r)^2))^3 with r <= 0.98 so value, 1st, and 2nd derivatives are
    identically 0.0 before reaching the +/-2 cell boundary -> 100% smooth over 3x3 neighborhood.
    """
    pad = 0.5 * (1.0 - jitter)
    pts_x = rng.uniform(pad, 1.0 - pad, size=(ny, nx))
    pts_y = rng.uniform(pad, 1.0 - pad, size=(ny, nx))
    pts_w = rng.uniform(0.65, 1.20, size=(ny, nx))
    # Guarantee r <= 0.98 so compact support stays strictly inside 3x3 neighborhood!
    pts_r = np.minimum(radius * rng.uniform(0.76, 1.12, size=(ny, nx)), 0.98)

    gx = u * nx
    gy = v * ny
    ix = np.floor(gx).astype(np.int64) % nx
    iy = np.floor(gy).astype(np.int64) % ny
    fx = gx - np.floor(gx)
    fy = gy - np.floor(gy)

    acc = np.zeros_like(u)
    for oy in (-1, 0, 1):
        cy = (iy + oy) % ny
        for ox in (-1, 0, 1):
            cx = (ix + ox) % nx
            dx = (ox + pts_x[cy, cx]) - fx
            dy = (oy + pts_y[cy, cx]) - fy
            r = pts_r[cy, cx]
            q = np.clip(1.0 - (dx * dx + dy * dy) / (r * r), 0.0, 1.0)
            # C2 compactly-supported plump cumulus puff kernel (exact 0 at d >= r)
            puff = (q * q * q) * pts_w[cy, cx]
            acc += puff

    return 1.0 - np.exp(-1.55 * acc)


def periodic_gaussian_blur(arr: np.ndarray, sigma: float) -> np.ndarray:
    """Exact circular/toroidal Gaussian blur via FFT — zero edge discontinuity."""
    if sigma <= 0.0:
        return arr.copy()
    h, w = arr.shape
    fy = np.fft.fftfreq(h)[:, None]
    fx = np.fft.rfftfreq(w)[None, :]
    kernel = np.exp(-2.0 * (math.pi ** 2) * (sigma ** 2) * (fx * fx + fy * fy))
    return np.fft.irfft2(np.fft.rfft2(arr) * kernel, s=(h, w))


def periodic_motion_blur_v(arr: np.ndarray, sigma_y: float, sigma_x: float = 0.0) -> np.ndarray:
    """Exact anisotropic toroidal Gaussian blur via FFT."""
    h, w = arr.shape
    fy = np.fft.fftfreq(h)[:, None]
    fx = np.fft.rfftfreq(w)[None, :]
    kernel = np.exp(-2.0 * (math.pi ** 2) * ((sigma_x * fx) ** 2 + (sigma_y * fy) ** 2))
    return np.fft.irfft2(np.fft.rfft2(arr) * kernel, s=(h, w))


def height_to_directx_normal(height: np.ndarray, strength: float) -> np.ndarray:
    """Convert periodic scalar heightmap to uint8 RGB DirectX tangent-space normal map.

    DirectX / UE convention (flip_green_channel=False):
      +R (X) = Right (+U), +G (Y) = Down (+V), +B (Z) = Out (+N).
    For surface z = strength * h(x, y):
      normal ~ (-dh/dx * strength, -dh/dy * strength, 1.0).
    Uses periodic Scharr 3x3 filter (np.roll) for rotationally accurate, zero-seam gradients.
    """
    h = height.astype(np.float64)
    dh_dx = (
        3.0 * np.roll(np.roll(h, -1, axis=1), -1, axis=0)
        + 10.0 * np.roll(h, -1, axis=1)
        + 3.0 * np.roll(np.roll(h, -1, axis=1), 1, axis=0)
        - 3.0 * np.roll(np.roll(h, 1, axis=1), -1, axis=0)
        - 10.0 * np.roll(h, 1, axis=1)
        - 3.0 * np.roll(np.roll(h, 1, axis=1), 1, axis=0)
    ) / 32.0

    dh_dy = (
        3.0 * np.roll(np.roll(h, -1, axis=0), -1, axis=1)
        + 10.0 * np.roll(h, -1, axis=0)
        + 3.0 * np.roll(np.roll(h, -1, axis=0), 1, axis=1)
        - 3.0 * np.roll(np.roll(h, 1, axis=0), -1, axis=1)
        - 10.0 * np.roll(h, 1, axis=0)
        - 3.0 * np.roll(np.roll(h, 1, axis=0), 1, axis=1)
    ) / 32.0

    nx = -dh_dx * strength
    ny = -dh_dy * strength
    nz = np.ones_like(h)
    inv_len = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz)
    nx *= inv_len
    ny *= inv_len
    nz *= inv_len

    rgb = np.empty((h.shape[0], h.shape[1], 3), dtype=np.uint8)
    rgb[..., 0] = np.clip(np.rint(nx * 127.5 + 127.5), 0, 255).astype(np.uint8)
    rgb[..., 1] = np.clip(np.rint(ny * 127.5 + 127.5), 0, 255).astype(np.uint8)
    rgb[..., 2] = np.clip(np.rint(nz * 127.5 + 127.5), 0, 255).astype(np.uint8)
    return rgb


def sd_chamfer_box(px: np.ndarray, py: np.ndarray, bx: float, by: float, ch: float) -> np.ndarray:
    """Signed distance to axis-aligned rectangle centered at (0,0) with 45-deg chamfered corners."""
    ax = np.abs(px)
    ay = np.abs(py)
    dx = ax - bx
    dy = ay - by
    outside = np.hypot(np.maximum(dx, 0.0), np.maximum(dy, 0.0))
    inside = np.minimum(np.maximum(dx, dy), 0.0)
    d_box = outside + inside
    d_diag = (ax + ay - (bx + by - ch)) * 0.70710678
    return np.maximum(d_box, d_diag)


def sd_segment_periodic(
    u: np.ndarray,
    v: np.ndarray,
    x0: float,
    y0: float,
    x1: float,
    y1: float,
) -> np.ndarray:
    """Periodic unsigned distance from (u, v) on [0,1)^2 to line segment (x0,y0)-(x1,y1)."""
    # Wrap query relative to segment midpoint so segments crossing 0/1 stay exact!
    mx = 0.5 * (x0 + x1)
    my = 0.5 * (y0 + y1)
    du = ((u - mx + 0.5) % 1.0) - 0.5
    dv = ((v - my + 0.5) % 1.0) - 0.5

    ax, ay = x0 - mx, y0 - my
    bx, by = x1 - mx, y1 - my
    pax, pay = du - ax, dv - ay
    bax, bay = bx - ax, by - ay
    denom = bax * bax + bay * bay
    if denom < 1e-12:
        return np.hypot(pax, pay)
    h = np.clip((pax * bax + pay * bay) / denom, 0.0, 1.0)
    return np.hypot(pax - bax * h, pay - bay * h)


def sd_circle_periodic(u: np.ndarray, v: np.ndarray, cx: float, cy: float) -> np.ndarray:
    du = ((u - cx + 0.5) % 1.0) - 0.5
    dv = ((v - cy + 0.5) % 1.0) - 0.5
    return np.hypot(du, dv)


def add_bolt_recess(
    height: np.ndarray,
    albedo_mul: np.ndarray,
    rough: np.ndarray,
    u: np.ndarray,
    v: np.ndarray,
    cx: float,
    cy: float,
    r_outer: float,
    r_head: float,
    depth: float = 0.24,
    slot_angle: float = 0.785398,
) -> None:
    """In-place adds a crisp recessed circular socket + raised slotted titanium fastener (periodic)."""
    du = ((u - cx + 0.5) % 1.0) - 0.5
    dv = ((v - cy + 0.5) % 1.0) - 0.5
    r = np.hypot(du, dv)

    socket = 1.0 - smoothstep(r_outer * 0.78, r_outer * 1.15, r)
    head = 1.0 - smoothstep(r_head * 0.70, r_head * 1.02, r)
    gap = np.clip(socket - head, 0.0, 1.0)

    ca, sa = math.cos(slot_angle), math.sin(slot_angle)
    lu = du * ca + dv * sa
    lv = -du * sa + dv * ca
    slot = (1.0 - smoothstep(r_head * 0.14, r_head * 0.25, np.abs(lv))) * (
        1.0 - smoothstep(r_head * 0.52, r_head * 0.70, np.abs(lu))
    )

    crown = np.clip(1.0 - (r / max(r_head, 1e-6)) ** 2, 0.0, 1.0)
    height += -depth * socket + (depth * 0.72 + depth * 0.14 * crown) * head - depth * 0.34 * slot * head
    albedo_mul *= 1.0 - 0.44 * gap - 0.32 * slot * head + 0.10 * head * (1.0 - slot)
    rough[:] = rough * (1.0 - socket) + np.clip(
        rough * (1.0 - gap) + 0.66 * gap - 0.10 * head * (1.0 - slot) + 0.20 * slot * head,
        0.24,
        0.78,
    ) * socket


def save_gray(path: str, arr01: np.ndarray) -> None:
    u8 = np.clip(np.rint(arr01 * 255.0), 0, 255).astype(np.uint8)
    Image.fromarray(u8, mode="L").save(path, format="PNG", optimize=True)


def save_rgb(path: str, arr01: np.ndarray) -> None:
    if arr01.ndim == 2:
        arr01 = np.repeat(arr01[..., None], 3, axis=2)
    u8 = np.clip(np.rint(arr01 * 255.0), 0, 255).astype(np.uint8)
    Image.fromarray(u8, mode="RGB").save(path, format="PNG", optimize=True)


def save_u8_rgb(path: str, u8: np.ndarray) -> None:
    Image.fromarray(u8, mode="RGB").save(path, format="PNG", optimize=True)


def verify_seamless(name: str, arr: np.ndarray) -> None:
    """Measure opposite-border difference vs interior adjacent pixel step for periodic sanity check."""
    a = arr.astype(np.float64)
    lr_diff = float(np.mean(np.abs(a[:, 0] - a[:, -1])))
    tb_diff = float(np.mean(np.abs(a[0, :] - a[-1, :])))
    int_lr = float(np.mean(np.abs(a[:, 1:] - a[:, :-1])))
    int_tb = float(np.mean(np.abs(a[1:, :] - a[:-1, :])))
    print(f"  [seam] {name:24s} lr={lr_diff:.3f} (int={int_lr:.3f})  tb={tb_diff:.3f} (int={int_tb:.3f})")


# ---------------------------------------------------------------------------
# 1. SKYBRIDGE HIGHWAY DECK: T_KW_SkyDeck_{D,N,R}
# ---------------------------------------------------------------------------

def generate_sky_deck() -> None:
    print("Generating Skybridge Highway Deck PBR set (T_KW_SkyDeck_{D,N,R})...")
    rng = np.random.default_rng(71024)
    coords = (np.arange(SIZE, dtype=np.float64) + 0.5) / SIZE
    u, v = np.meshgrid(coords, coords)  # u = longitudinal highway axis, v = transverse bridge width

    # Sleek charcoal-slate cyber-road palette (#1C222D .. #2A3242)
    col_seam_dark = hex_rgb("#0D1119")     # deep recessed expansion seam trough
    col_deck_dark = hex_rgb("#1C222D")     # dark charcoal-slate outer alloy
    col_deck_mid  = hex_rgb("#222937")     # main polished cyber-asphalt/alloy slab
    col_deck_hi   = hex_rgb("#2A3242")     # subtle specular-sheen raised deck plates
    col_chamfer   = hex_rgb("#3A455A")     # crisp machined bevel catchlight
    col_trace_bg  = hex_rgb("#121824")     # recessed circuit channel bed
    col_trace_in  = hex_rgb("#7486A2")     # delicate silver-white metallic circuit filament inlay

    # --- 2x2 Precision Highway Deck Panels ---
    # u = 0.0, 0.5: transverse bridge expansion seams
    # v = 0.0, 0.5: longitudinal highway deck joints
    pu = (u * 2.0) % 1.0
    pv = (v * 2.0) % 1.0
    pcx = pu - 0.5
    pcy = pv - 0.5

    # Per-panel subtle architectural alloy variation (periodic)
    bi = (u >= 0.5).astype(np.int64)
    bj = (v >= 0.5).astype(np.int64)
    panel_tone = np.array([[+0.025, -0.020], [-0.018, +0.022]], dtype=np.float64)[bj, bi]
    panel_rgh_off = np.array([[-0.022, +0.018], [+0.015, -0.020]], dtype=np.float64)[bj, bi]

    # Distance to primary longitudinal & transverse expansion seams (razor-sleek modern highway joints!)
    du_exp = np.minimum(pu, 1.0 - pu)  # transverse seams at u = 0, 0.5
    dv_exp = np.minimum(pv, 1.0 - pv)  # longitudinal seams at v = 0, 0.5

    seam_d = np.minimum(du_exp, dv_exp)
    # Fine sleek architectural expansion seam (narrow & razor sharp!)
    seam_w = 0.0038
    bevel_w = 0.0115
    seam_open = smoothstep(seam_w - 0.0012, seam_w + 0.0015, seam_d)
    bevel_ramp = smoothstep(seam_w, bevel_w, seam_d)
    bevel_crest = np.exp(-((seam_d - (bevel_w + 0.0022)) / 0.0035) ** 2)

    # Subtle refined recessed bridge expansion anchor tabs spaced cleanly along transverse seams (2 per bay)
    tab_v = np.minimum(np.abs(pv - 0.25), np.abs(pv - 0.75))
    exp_tabs = (
        (1.0 - smoothstep(0.018, 0.024, tab_v))
        * (1.0 - smoothstep(0.012, 0.017, du_exp))
        * smoothstep(seam_w + 0.001, seam_w + 0.004, du_exp)
    )

    # Subtle secondary inner deck plate frame (very clean wide traffic lanes!)
    sd_sub = sd_chamfer_box(pcx, pcy, bx=0.440, by=0.425, ch=0.045)
    sub_groove = 1.0 - smoothstep(0.0013, 0.0034, np.abs(sd_sub))
    sub_plate = 1.0 - smoothstep(-0.004, 0.004, sd_sub)
    sub_lip = np.exp(-((np.abs(sd_sub) - 0.0048) / 0.0028) ** 2)

    # --- Crisp Recessed Geometric Cyber-Circuit Trace Grooves (100% periodic, strictly non-crossing!) ---
    # Two symmetrical longitudinal cyber-circuit buses running seamlessly along U,
    # positioned in the side-lane shoulder bands (leaving center highway bands sleek & glassy!).
    trace_segs: list[tuple[float, float, float, float]] = []
    node_pts: list[tuple[float, float, float]] = []

    for base_v, sgn in ((0.130, 1.0), (0.370, -1.0), (0.630, 1.0), (0.870, -1.0)):
        # Primary continuous periodic trace rail with crisp 45-deg geometric dogleg jogs
        dy_j = 0.030 * sgn
        pts = [
            (0.00, base_v),
            (0.14, base_v),
            (0.17, base_v + dy_j),
            (0.32, base_v + dy_j),
            (0.35, base_v),
            (0.64, base_v),
            (0.67, base_v + dy_j),
            (0.82, base_v + dy_j),
            (0.85, base_v),
            (1.00, base_v),
        ]
        for (x0, y0), (x1, y1) in zip(pts[:-1], pts[1:]):
            trace_segs.append((x0, y0, x1, y1))

        # Companion strictly-parallel offset trace on the outer shoulder (zero line crossings!)
        off_v = base_v - 0.022 * sgn
        trace_segs.append((0.065, off_v, 0.149, off_v))
        trace_segs.append((0.149, off_v, 0.179, off_v + dy_j))
        trace_segs.append((0.179, off_v + dy_j, 0.255, off_v + dy_j))

        trace_segs.append((0.565, off_v, 0.649, off_v))
        trace_segs.append((0.649, off_v, 0.679, off_v + dy_j))
        trace_segs.append((0.679, off_v + dy_j, 0.755, off_v + dy_j))

        # Crisp 45-deg inward spur branching cleanly from the outer bend toward the highway interior
        trace_segs.append((0.35, base_v, 0.392, base_v + 0.042 * sgn))
        trace_segs.append((0.85, base_v, 0.892, base_v + 0.042 * sgn))

        # Circular relay node terminals at trace ends
        node_pts.extend([
            (0.065, off_v, 0.0080),
            (0.255, off_v + dy_j, 0.0085),
            (0.392, base_v + 0.042 * sgn, 0.0090),
            (0.565, off_v, 0.0080),
            (0.755, off_v + dy_j, 0.0085),
            (0.892, base_v + 0.042 * sgn, 0.0090),
        ])

    # Crisp subtle centerline dashed highway guide groove along v = 0.25 and v = 0.75
    for vc in (0.25, 0.75):
        trace_segs.append((0.055, vc, 0.205, vc))
        trace_segs.append((0.295, vc, 0.445, vc))
        trace_segs.append((0.555, vc, 0.705, vc))
        trace_segs.append((0.795, vc, 0.945, vc))

    d_trace = np.full((SIZE, SIZE), 10.0, dtype=np.float64)
    for x0, y0, x1, y1 in trace_segs:
        d_trace = np.minimum(d_trace, sd_segment_periodic(u, v, x0, y0, x1, y1))

    d_node_ring = np.full((SIZE, SIZE), 10.0, dtype=np.float64)
    d_node_core = np.full((SIZE, SIZE), 10.0, dtype=np.float64)
    for nx, ny, nr in node_pts:
        r = sd_circle_periodic(u, v, nx, ny)
        d_node_ring = np.minimum(d_node_ring, np.abs(r - nr))
        d_node_core = np.minimum(d_node_core, r - nr * 0.42)

    # Groove profiles: crisp recessed V-channel + bright thin metallic silver centerline filament!
    trace_ch = (1.0 - smoothstep(0.0018, 0.0044, d_trace)) * seam_open
    trace_core = (1.0 - smoothstep(0.0005, 0.0020, d_trace)) * seam_open
    trace_lip = np.exp(-((d_trace - 0.0056) / 0.0026) ** 2) * seam_open

    node_ring = (1.0 - smoothstep(0.0014, 0.0036, d_node_ring)) * seam_open
    node_core_m = (1.0 - smoothstep(0.0004, 0.0020, d_node_core)) * seam_open
    node_lip = np.exp(-((d_node_ring - 0.0048) / 0.0024) ** 2) * seam_open

    all_groove = np.clip(np.maximum(trace_ch, node_ring), 0.0, 1.0)
    all_inlay = np.clip(np.maximum(trace_core, node_core_m), 0.0, 1.0)
    all_lip = np.clip(np.maximum(trace_lip, node_lip), 0.0, 1.0)

    # --- Subtle Longitudinal Brushed Steel-Asphalt Grain & Wet-Satin Sheen ---
    # Low px, high py => long fine brushed grain running along U (longitudinal bridge length!)
    brush_long = periodic_fbm([(4, 48, 0.45), (8, 96, 0.35), (16, 192, 0.20)], rng)
    sheen_bands = periodic_fbm([(2, 12, 0.60), (4, 24, 0.40)], rng)
    mottle = periodic_fbm([(2, 2, 0.45), (4, 4, 0.35), (8, 8, 0.20)], rng)
    asphalt_micro = periodic_fbm([(64, 64, 0.45), (128, 128, 0.35), (256, 256, 0.20)], rng)
    ultra_fine = periodic_perlin(256, 256, rng) * 0.55 + periodic_perlin(512, 512, rng) * 0.45

    # Glossy center-lane highway polish profile along V (smoother specular reflections near v=0.25 & v=0.75!)
    lane_polish = 0.5 + 0.5 * np.cos(2.0 * math.pi * (v * 2.0 - 0.5))  # 1.0 at v=0.25/0.75, 0.0 at v=0/0.5

    # ---------------- Height Field ----------------
    height = np.zeros((SIZE, SIZE), dtype=np.float64)
    height += 1.00 * bevel_ramp
    height += 0.022 * sub_plate * seam_open
    height -= 0.16 * sub_groove * seam_open
    height -= 0.10 * exp_tabs
    # Crisp recessed circuit-trace channels + micro-raised metallic trace inlay at groove bottom
    height -= 0.26 * all_groove
    height += 0.06 * all_inlay
    # Subtle longitudinal brushed steel-asphalt micro-relief
    height += (
        0.016 * brush_long
        + 0.010 * asphalt_micro
        + 0.007 * ultra_fine
        + 0.008 * mottle
    ) * seam_open * (1.0 - 0.6 * all_groove)

    # ---------------- Albedo (Sleek Charcoal-Slate #1C222D .. #2A3242) ----------------
    # Smooth gradient between dark charcoal-slate & slightly brighter glossy alloy sheen
    t_sheen = np.clip(
        0.48
        + 0.22 * lane_polish
        + 0.18 * sheen_bands
        + 0.14 * mottle
        + 0.14 * brush_long
        + 0.06 * asphalt_micro
        + panel_tone * 2.8,
        0.0,
        1.0,
    )
    # Smooth gradient across dark charcoal-slate (#1C222D .. #2A3242)
    deck_rgb = (
        col_deck_dark * (1.0 - t_sheen[..., None])
        + col_deck_hi * t_sheen[..., None]
    ) * (1.0 + 0.045 * brush_long[..., None] + 0.028 * asphalt_micro[..., None] + 0.015 * ultra_fine[..., None])
    deck_rgb += 0.008 * sub_plate[..., None]

    # Expansion seam shading + crisp machined bevel shoulder
    bevel_shade = 0.62 + 0.38 * bevel_ramp[..., None]
    albedo = col_seam_dark * (1.0 - seam_open[..., None]) + (deck_rgb * bevel_shade) * seam_open[..., None]
    albedo = albedo * (1.0 - 0.30 * bevel_crest[..., None]) + col_chamfer * (0.30 * bevel_crest[..., None])
    albedo = albedo * (1.0 - 0.16 * sub_lip[..., None]) + col_chamfer * (0.16 * sub_lip[..., None])
    albedo *= 1.0 - 0.34 * sub_groove[..., None]
    albedo *= 1.0 - 0.24 * exp_tabs[..., None]

    # Circuit trace channel darkening + crisp bevel shoulder + subtle silver-white filament inlay
    albedo = albedo * (1.0 - 0.26 * all_lip[..., None]) + col_chamfer * (0.26 * all_lip[..., None])
    albedo = albedo * (1.0 - 0.75 * all_groove[..., None]) + col_trace_bg * (0.75 * all_groove[..., None])
    albedo = albedo * (1.0 - 0.68 * all_inlay[..., None]) + col_trace_in * (0.68 * all_inlay[..., None])

    # ---------------- Roughness (0.22..0.48 glossy-satin deck + 0.68..0.82 matte seams) ----------------
    # Center lane polish gives rich wet-satin reflections (~0.24..0.34), outer brushed bands (~0.36..0.46)
    rough = (
        0.375
        - 0.088 * lane_polish
        + panel_rgh_off
        + 0.048 * sheen_bands
        + 0.042 * mottle
        + 0.036 * brush_long
        + 0.024 * asphalt_micro
        - 0.035 * bevel_crest
        - 0.025 * all_lip
    )
    rough = np.clip(rough, 0.22, 0.48)

    # Matte recessed expansion seams (0.72..0.82) & bevel transition
    rough = (0.78 + 0.03 * asphalt_micro) * (1.0 - seam_open) + (
        0.66 * (1.0 - bevel_ramp) + rough * bevel_ramp
    ) * seam_open
    # Sub-panel groove matte
    rough = np.maximum(rough, 0.72 * sub_groove)
    rough = np.maximum(rough, 0.68 * exp_tabs)
    # Circuit trace channel walls matte (~0.70..0.76), metallic inlay satin-gloss (~0.26)
    rough = rough * (1.0 - all_groove) + (0.74 + 0.03 * asphalt_micro) * all_groove
    rough = rough * (1.0 - all_inlay) + 0.26 * all_inlay

    albedo = np.clip(albedo, 0.03, 0.92)
    rough = np.clip(rough, 0.22, 0.82)

    height_n = periodic_gaussian_blur(height, 0.55)
    normal_rgb = height_to_directx_normal(height_n, strength=14.0)

    save_rgb(os.path.join(OUT_DIR, "T_KW_SkyDeck_D.png"), albedo)
    save_u8_rgb(os.path.join(OUT_DIR, "T_KW_SkyDeck_N.png"), normal_rgb)
    save_gray(os.path.join(OUT_DIR, "T_KW_SkyDeck_R.png"), rough)

    deck_only = (seam_d > 0.020) & (all_groove < 0.05) & (sub_groove < 0.05)
    seam_only = seam_d < 0.0038
    mean_hex = "#{:02X}{:02X}{:02X}".format(
        int(albedo[deck_only, 0].mean() * 255),
        int(albedo[deck_only, 1].mean() * 255),
        int(albedo[deck_only, 2].mean() * 255),
    )
    print(
        f"  [stats] SkyDeck_D deck_mean={mean_hex} | SkyDeck_R "
        f"deck=[{rough[deck_only].min():.2f}..{rough[deck_only].max():.2f}] (mean={rough[deck_only].mean():.2f}) "
        f"seam={rough[seam_only].mean():.2f}"
    )
    verify_seamless("T_KW_SkyDeck_D", albedo * 255.0)
    verify_seamless("T_KW_SkyDeck_N", normal_rgb)
    verify_seamless("T_KW_SkyDeck_R", rough * 255.0)


# ---------------------------------------------------------------------------
# 2. BRIDGE STRUCTURAL HULL & SKYSCRAPER ARMOR: T_KW_SkyHull_{D,N,R}
# ---------------------------------------------------------------------------

def generate_sky_hull() -> None:
    print("Generating Bridge Hull & Skyscraper Armor PBR set (T_KW_SkyHull_{D,N,R})...")
    rng = np.random.default_rng(72024)
    coords = (np.arange(SIZE, dtype=np.float64) + 0.5) / SIZE
    u, v = np.meshgrid(coords, coords)  # u = horizontal structural span, v = vertical tier

    # Dark metallic sci-fi girder/skyscraper cladding (#17202E .. #273448)
    col_recess   = hex_rgb("#0B1018")   # deep panel joint & slit cavity
    col_hull_dk  = hex_rgb("#17202E")   # recessed dark armor backing
    col_hull_mid = hex_rgb("#1F2A3C")   # primary metallic girder cladding
    col_hull_hi  = hex_rgb("#273448")   # raised horizontal structural ribs & armor bezels
    col_bevel    = hex_rgb("#3B4D68")   # crisp machined titanium bevel edge glint
    col_slit_bg  = hex_rgb("#080D15")   # deep tech-slit recess
    col_slit_bar = hex_rgb("#4C6682")   # subtle cool-steel inner slit mullion / glowing-capable core

    # --- Bold Horizontal Structural Ribs (4 tiers in V: major girders at v=0, 0.5; minor ribs at v=0.25, 0.75) ---
    dv_major = np.minimum(v % 0.5, 0.5 - (v % 0.5))       # 0 at v=0.0, 0.5
    dv_minor = np.minimum((v + 0.25) % 0.5, 0.5 - ((v + 0.25) % 0.5))  # 0 at v=0.25, 0.75

    # Major structural I-beam girder flange: half-width ~0.044 (90 px tall band!)
    maj_rib = 1.0 - smoothstep(0.036, 0.046, dv_major)
    maj_rib_bevel = np.exp(-((dv_major - 0.041) / 0.0055) ** 2)
    # Recessed twin flange channel down the center of the major horizontal girder
    maj_web_ch = (1.0 - smoothstep(0.009, 0.015, dv_major))
    maj_rib_seam = 1.0 - smoothstep(0.0018, 0.0046, np.abs(dv_major - 0.048))

    # Secondary horizontal stiffening rib at v=0.25, 0.75 (half-width ~0.022)
    min_rib = 1.0 - smoothstep(0.016, 0.024, dv_minor)
    min_rib_bevel = np.exp(-((dv_minor - 0.020) / 0.0042) ** 2)
    min_rib_seam = 1.0 - smoothstep(0.0016, 0.0042, np.abs(dv_minor - 0.026))

    any_h_rib = np.clip(np.maximum(maj_rib, min_rib), 0.0, 1.0)

    # --- Crisp Vertical Structural Panel Joints (4 cladding bays across U) ---
    du_col = np.minimum(u % 0.5, 0.5 - (u % 0.5))         # major vertical stanchions at u=0.0, 0.5
    du_bay = np.minimum(u % 0.25, 0.25 - (u % 0.25))      # all 4 vertical bay panel joints

    v_joint = 1.0 - smoothstep(0.0022, 0.0055, du_bay)
    v_bevel = np.exp(-((du_bay - 0.0085) / 0.0040) ** 2) * (1.0 - any_h_rib * 0.4)
    # Raised vertical bulkhead stanchion straps at u=0.0, 0.5 (running cleanly between major girders)
    v_stanchion = (1.0 - smoothstep(0.016, 0.023, du_col)) * (1.0 - maj_rib)
    v_stanchion_bevel = np.exp(-((du_col - 0.0195) / 0.0038) ** 2) * (1.0 - maj_rib)

    # --- Armor Cladding Sub-Panels & Beveled Frames inside each 4x4 Bay ---
    bu = (u * 4.0) % 1.0
    bv = (v * 4.0) % 1.0
    bcx = bu - 0.5
    bcy = bv - 0.5
    bi = np.floor(u * 4.0).astype(np.int64) % 4
    bj = np.floor(v * 4.0).astype(np.int64) % 4

    # Subtle per-panel cast metallic tint & roughness variation (periodic)
    panel_lut = np.array([
        [+0.028, -0.020, +0.016, -0.024],
        [-0.018, +0.024, -0.015, +0.020],
        [+0.020, -0.026, +0.026, -0.014],
        [-0.022, +0.018, -0.020, +0.022],
    ], dtype=np.float64)
    panel_tone = panel_lut[bj, bi]
    panel_rgh_off = -panel_tone * 1.1

    # Crisp chamfered armor frame inside each bay (stays clear of horizontal ribs & vertical stanchions!)
    sd_panel = sd_chamfer_box(bcx, bcy, bx=0.365, by=0.295, ch=0.065)
    panel_groove = (1.0 - smoothstep(0.005, 0.014, np.abs(sd_panel))) * (1.0 - any_h_rib) * (1.0 - v_stanchion)
    panel_face = (1.0 - smoothstep(-0.014, 0.012, sd_panel)) * (1.0 - any_h_rib) * (1.0 - v_stanchion)
    panel_lip = np.exp(-((sd_panel + 0.018) / 0.012) ** 2) * panel_face

    # --- Recessed Glowing-Capable Tech Slits (Horizontal Armor Slits + Vertical Stanchion Slits) ---
    # 1) Crisp horizontal twin tech-slit recessed housing inside each armor panel!
    slit_housing = np.zeros((SIZE, SIZE), dtype=np.float64)
    slit_bevel = np.zeros((SIZE, SIZE), dtype=np.float64)
    slit_aperture = np.zeros((SIZE, SIZE), dtype=np.float64)
    slit_mullion = np.zeros((SIZE, SIZE), dtype=np.float64)

    # Recessed outer slit frame centered at bcy = 0.0 in bays (staggered width across columns for architectural richness)
    wide_bay = ((bi + bj) % 2 == 0).astype(np.float64)
    slit_w = 0.225 * wide_bay + 0.165 * (1.0 - wide_bay)
    # Distance to horizontal recessed housing box
    sd_hs = sd_chamfer_box(bcx, bcy, bx=0.245, by=0.095, ch=0.022)
    # Apply bay-dependent width cleanly via scaled coordinates
    dx_slit = np.abs(bcx) - slit_w
    dy_slit = np.abs(bcy) - 0.088
    d_hs = np.hypot(np.maximum(dx_slit, 0.0), np.maximum(dy_slit, 0.0)) + np.minimum(np.maximum(dx_slit, dy_slit), 0.0)
    housing_in = (1.0 - smoothstep(-0.008, 0.008, d_hs)) * panel_face
    housing_lip = np.exp(-((d_hs - 0.010) / 0.007) ** 2) * panel_face

    # Twin crisp horizontal narrow tech slits inside the dark housing
    s1 = (1.0 - smoothstep(0.010, 0.018, np.abs(bcy - 0.028)))
    s2 = (1.0 - smoothstep(0.010, 0.018, np.abs(bcy + 0.028)))
    sx_clip = 1.0 - smoothstep(slit_w - 0.032, slit_w - 0.018, np.abs(bcx))
    # Subtle vertical micro-mullion dividers segmenting the slits cleanly like skyscraper/hull vents
    mull_gap = smoothstep(0.012, 0.022, np.abs(((bcx + 0.5) * 6.0 % 1.0) - 0.5))
    twin_slits = np.clip(s1 + s2, 0.0, 1.0) * sx_clip * housing_in
    slit_cores = twin_slits * mull_gap

    slit_housing = np.maximum(slit_housing, housing_in)
    slit_bevel = np.maximum(slit_bevel, housing_lip)
    slit_aperture = np.maximum(slit_aperture, twin_slits)
    slit_mullion = np.maximum(slit_mullion, slit_cores)

    # 2) Narrow vertical tech-slit recessed channels centered on the vertical bulkhead stanchions
    v_slit_h = (1.0 - smoothstep(0.0045, 0.0075, du_col)) * (1.0 - smoothstep(0.115, 0.145, np.abs(bcy))) * v_stanchion
    v_slit_c = (1.0 - smoothstep(0.0018, 0.0038, du_col)) * (1.0 - smoothstep(0.095, 0.120, np.abs(bcy))) * v_stanchion
    slit_housing = np.maximum(slit_housing, v_slit_h)
    slit_aperture = np.maximum(slit_aperture, v_slit_c)
    slit_mullion = np.maximum(slit_mullion, v_slit_c)

    # 3) Horizontal vent notches along the major structural girder web channel!
    web_notch = (1.0 - smoothstep(0.004, 0.008, dv_major)) * (
        1.0 - smoothstep(0.12, 0.16, np.abs(((u * 8.0) % 1.0) - 0.5))
    )

    # --- Brushed Metallic Alloy & Girder Micro-Grain ---
    brush_h = periodic_fbm([(6, 64, 0.55), (12, 128, 0.45)], rng)   # horizontal brushed steel along girders
    brush_v = periodic_fbm([(64, 6, 0.55), (128, 12, 0.45)], rng)   # vertical brushed cladding on armor plates
    mottle = periodic_fbm([(4, 4, 0.45), (8, 8, 0.35), (16, 16, 0.20)], rng)
    fine_metal = periodic_fbm([(64, 64, 0.45), (128, 128, 0.35), (256, 256, 0.20)], rng)

    # ---------------- Height Field ----------------
    height = np.full((SIZE, SIZE), 0.45, dtype=np.float64)
    # Raised beveled armor cladding panels
    height += 0.16 * panel_face
    height -= 0.16 * panel_groove
    # Vertical bulkhead stanchions
    height = np.maximum(height, 0.45 + 0.24 * v_stanchion)
    # Bold horizontal structural ribs (highest structural members!)
    height = np.maximum(height, 0.45 + 0.36 * min_rib)
    height = np.maximum(height, 0.45 + 0.48 * maj_rib)
    # Recessed I-beam web channel & vent notches inside major horizontal girders
    height -= 0.22 * maj_web_ch
    height -= 0.14 * web_notch
    # Crisp structural separation seams (keep major horizontal girders solid & continuous!)
    height -= 0.26 * v_joint * (1.0 - maj_rib * 0.88)
    height -= 0.22 * maj_rib_seam
    height -= 0.18 * min_rib_seam
    # Deeply recessed glowing-capable tech-slit housings & inner slit apertures
    height -= 0.24 * slit_housing
    height -= 0.14 * slit_aperture
    height += 0.04 * slit_mullion
    # Directional brushed alloy micro-relief
    grain_h = brush_h * any_h_rib + (0.65 * brush_v + 0.35 * fine_metal) * (1.0 - any_h_rib)
    height += (0.016 * grain_h + 0.010 * mottle) * (1.0 - 0.7 * slit_housing)

    # ---------------- Albedo (#17202E .. #273448 Dark Sci-Fi Steel) ----------------
    t_var = np.clip(0.5 + 0.22 * mottle + 0.18 * grain_h + panel_tone * 3.5, 0.0, 1.0)
    # Base recessed armor backing (#17202E) -> cladding face (#1F2A3C) -> structural ribs (#273448)
    base_col = col_hull_dk * (1.0 - 0.45 * t_var[..., None]) + col_hull_mid * (0.45 * t_var[..., None])
    panel_col = col_hull_mid * (1.0 - 0.55 * t_var[..., None]) + col_hull_hi * (0.55 * t_var[..., None])
    rib_col = (col_hull_hi * 0.92 + col_bevel * 0.08) * (0.94 + 0.09 * brush_h[..., None] + 0.05 * mottle[..., None])

    albedo = base_col * (1.0 - panel_face[..., None]) + panel_col * panel_face[..., None]
    albedo = albedo * (1.0 - v_stanchion[..., None]) + (col_hull_hi * (0.92 + 0.08 * brush_v[..., None])) * v_stanchion[..., None]
    albedo = albedo * (1.0 - min_rib[..., None]) + (rib_col * 0.94) * min_rib[..., None]
    albedo = albedo * (1.0 - maj_rib[..., None]) + rib_col * maj_rib[..., None]

    # Major girder web channel darkened
    albedo = albedo * (1.0 - 0.65 * maj_web_ch[..., None]) + col_hull_dk * (0.65 * maj_web_ch[..., None])
    albedo = albedo * (1.0 - 0.78 * web_notch[..., None]) + col_recess * (0.78 * web_notch[..., None])

    # Crisp machined metallic bevel highlights on structural ribs, stanchions, armor frames, slit rims
    edge_hi = np.clip(
        0.58 * maj_rib_bevel + 0.45 * min_rib_bevel + 0.36 * v_stanchion_bevel
        + 0.28 * v_bevel + 0.32 * panel_lip + 0.36 * slit_bevel,
        0.0,
        0.75,
    )
    albedo = albedo * (1.0 - edge_hi[..., None]) + col_bevel * edge_hi[..., None]

    # Darken structural panel seams & armor frame grooves
    albedo = albedo * (1.0 - 0.72 * v_joint[..., None] * (1.0 - maj_rib[..., None] * 0.85)) + col_recess * (
        0.72 * v_joint[..., None] * (1.0 - maj_rib[..., None] * 0.85)
    )
    albedo *= 1.0 - 0.58 * maj_rib_seam[..., None]
    albedo *= 1.0 - 0.48 * min_rib_seam[..., None]
    albedo *= 1.0 - 0.46 * panel_groove[..., None]

    # Recessed glowing-capable tech slits (dark recessed housing + crisp steel-blue reflector slit cores)
    albedo = albedo * (1.0 - 0.78 * slit_housing[..., None]) + col_slit_bg * (0.78 * slit_housing[..., None])
    albedo = albedo * (1.0 - 0.68 * slit_mullion[..., None]) + col_slit_bar * (0.68 * slit_mullion[..., None])

    # ---------------- Roughness (Linear 0.28 .. 0.68) ----------------
    rough = (
        0.44
        + panel_rgh_off
        + 0.045 * mottle
        + 0.038 * grain_h
        + 0.020 * fine_metal
        - 0.075 * maj_rib
        - 0.055 * min_rib
        - 0.045 * v_stanchion
        - 0.065 * edge_hi
    )
    rough = np.clip(rough, 0.28, 0.54)
    # Matte shadow channels, joints & recessed slit pockets (up to 0.68!)
    rough = np.maximum(rough, 0.60 * maj_web_ch)
    rough = np.maximum(rough, 0.66 * web_notch)
    rough = np.maximum(rough, 0.66 * v_joint * (1.0 - maj_rib * 0.4))
    rough = np.maximum(rough, 0.64 * maj_rib_seam)
    rough = np.maximum(rough, 0.62 * min_rib_seam)
    rough = np.maximum(rough, 0.60 * panel_groove)
    rough = rough * (1.0 - slit_housing) + 0.65 * slit_housing
    rough = rough * (1.0 - slit_mullion) + 0.30 * slit_mullion  # sleek glass/metal reflector core inside slit

    # ---------------- Structural Rivet/Fastener Bolts along Major Horizontal Ribs ----------------
    bolt_mul = np.ones((SIZE, SIZE), dtype=np.float64)
    for vy_rib in (0.0, 0.5):
        for dy_b in (-0.027, 0.027):
            cy = (vy_rib + dy_b) % 1.0
            for k in range(8):
                cx = (k + 0.5) / 8.0
                add_bolt_recess(
                    height, bolt_mul, rough, u, v, cx, cy,
                    r_outer=0.0082, r_head=0.0046, depth=0.18, slot_angle=0.0
                )

    albedo = np.clip(albedo * bolt_mul[..., None], 0.03, 0.85)
    rough = np.clip(rough, 0.28, 0.68)

    height_n = periodic_gaussian_blur(height, 0.55)
    normal_rgb = height_to_directx_normal(height_n, strength=14.5)

    save_rgb(os.path.join(OUT_DIR, "T_KW_SkyHull_D.png"), albedo)
    save_u8_rgb(os.path.join(OUT_DIR, "T_KW_SkyHull_N.png"), normal_rgb)
    save_gray(os.path.join(OUT_DIR, "T_KW_SkyHull_R.png"), rough)

    cladding_mask = (any_h_rib < 0.1) & (slit_housing < 0.1) & (v_joint < 0.1)
    mean_hex = "#{:02X}{:02X}{:02X}".format(
        int(albedo[cladding_mask, 0].mean() * 255),
        int(albedo[cladding_mask, 1].mean() * 255),
        int(albedo[cladding_mask, 2].mean() * 255),
    )
    print(
        f"  [stats] SkyHull_D cladding_mean={mean_hex} | SkyHull_R "
        f"range=[{rough.min():.2f}..{rough.max():.2f}] (mean={rough.mean():.2f})"
    )
    verify_seamless("T_KW_SkyHull_D", albedo * 255.0)
    verify_seamless("T_KW_SkyHull_N", normal_rgb)
    verify_seamless("T_KW_SkyHull_R", rough * 255.0)


# ---------------------------------------------------------------------------
# 3. DIGITAL HOLOGRAPHIC DATA-WATERFALL MASK: T_KW_SkyWaterfall_A
# ---------------------------------------------------------------------------

def generate_sky_waterfall() -> None:
    print("Generating Digital Holographic Data-Waterfall Mask (T_KW_SkyWaterfall_A)...")
    rng = np.random.default_rng(73024)
    coords = (np.arange(SIZE, dtype=np.float64) + 0.5) / SIZE
    u, v = np.meshgrid(coords, coords)  # u = waterfall width, v = vertical falling direction (scrolls seamlessly!)

    # 1) Periodic horizontal curtain clusters (lush dense streaming ribbons with atmospheric clefts)
    curtain_1d = np.zeros(SIZE, dtype=np.float64)
    for freq, amp in ((2, 0.26), (3, 0.24), (5, 0.26), (9, 0.22), (17, 0.16), (31, 0.12)):
        phase = rng.uniform(0.0, 2.0 * math.pi)
        curtain_1d += amp * np.cos(2.0 * math.pi * freq * coords + phase)
    curtain_1d = (curtain_1d - curtain_1d.min()) / max(curtain_1d.max() - curtain_1d.min(), 1e-8)
    # Lush bright primary curtains + clean darker gaps between bundles
    curtain = (0.20 + 0.80 * (curtain_1d ** 0.95))[None, :]

    # 2) Rich vertical misty spray veil (long continuous cascading curtains — 100% periodic!)
    mist_broad = 0.5 + 0.5 * periodic_fbm([(10, 1, 0.45), (20, 2, 0.35), (40, 4, 0.20)], rng)
    mist_fine  = 0.5 + 0.5 * periodic_fbm([(40, 2, 0.50), (80, 4, 0.35), (160, 8, 0.15)], rng)
    mist_veil = (0.58 * (mist_broad ** 1.15) + 0.42 * (mist_fine ** 1.35)) * curtain

    # 3) Dense bright vertical streaming energy columns (luminous filaments plunging downward)
    streams_med = 0.5 + 0.5 * periodic_fbm([(32, 1, 0.50), (64, 2, 0.35), (128, 4, 0.15)], rng)
    streams_hi  = 0.5 + 0.5 * periodic_fbm([(96, 2, 0.55), (192, 5, 0.45)], rng)
    energy_cols = (0.60 * (streams_med ** 1.70) + 0.40 * (streams_hi ** 2.00)) * (0.30 + 0.70 * curtain)

    # 4) Crisp pixelated / segmented holographic data dashes (100% periodic in U and V!)
    # Layer A: Bold holographic data columns (128 lanes -> 8 px pitch, 5 px active bar + 3 px dark gap)
    # Layer B: Crisp secondary pixel-code threads (256 lanes -> 4 px pitch, 2 px active bar + 2 px dark gap)
    data_layer = np.zeros((SIZE, SIZE), dtype=np.float64)
    data_heads = np.zeros((SIZE, SIZE), dtype=np.float64)

    for n_lanes, bar_w, min_len, max_len, density_mul, weight in (
        (128, 5, 22, 110, 1.35, 0.92),
        (256, 2,  8,  46, 1.25, 0.72),
    ):
        pitch = SIZE // n_lanes
        for lane in range(n_lanes):
            x0 = lane * pitch + (pitch - bar_w) // 2
            x1 = x0 + bar_w
            lane_u = (x0 + 0.5 * bar_w) / SIZE
            lane_curt = float(curtain[0, min(int(lane_u * SIZE), SIZE - 1)])

            n_dashes = int(rng.integers(7, 15) * (0.50 + 0.85 * lane_curt) * density_mul)
            for _ in range(n_dashes):
                y_head = int(rng.integers(0, SIZE))
                seg_len = int(rng.integers(min_len, max_len + 1))
                bright = float(rng.uniform(0.50, 1.00)) * (0.45 + 0.55 * lane_curt)
                dy = np.arange(seg_len, dtype=np.int64)
                ys = (y_head - dy) % SIZE
                t_tail = dy / max(seg_len - 1, 1)

                # Quantize tail into crisp holographic pixel dashes (every 5..7 px)
                tick_period = 6 if bar_w >= 4 else 4
                tick_mod = dy % tick_period
                tick_mask = np.where(tick_mod < (tick_period - 1), 1.0, 0.24)
                head_boost = np.exp(-((dy / max(bar_w * 1.6, 2.8)) ** 2))
                profile = bright * ((1.0 - t_tail) ** 1.15) * (0.38 + 0.62 * tick_mask)

                cur_slice = data_layer[ys, x0:x1]
                np.maximum(cur_slice, profile[:, None] * weight, out=cur_slice)
                data_layer[ys, x0:x1] = cur_slice

                h_slice = data_heads[ys, x0:x1]
                np.maximum(h_slice, (bright * head_boost)[:, None] * weight, out=h_slice)
                data_heads[ys, x0:x1] = h_slice

    # Vertical glowing trail bloom around the crisp pixel-dashes (cohesive luminous waterfall sheet!)
    data_halo = periodic_motion_blur_v(data_layer, sigma_y=8.5, sigma_x=1.8)

    # 5) Periodic Bright Cascading Top / Surge Crest (100% seamless across v = 0 / 1!)
    wave_warp = 0.024 * np.sin(2.0 * math.pi * (u * 3.0 + 0.15)) + 0.012 * np.cos(2.0 * math.pi * (u * 7.0 - 0.4))
    v_w = (v + wave_warp) % 1.0
    d_crest0 = np.minimum(v_w, 1.0 - v_w)
    crest_primary = np.exp(-((d_crest0 / 0.115) ** 2))
    d_crest1 = np.abs(v_w - 0.50)
    crest_secondary = 0.36 * np.exp(-((d_crest1 / 0.12) ** 2))

    froth = 0.5 + 0.5 * periodic_fbm([(24, 12, 0.45), (48, 24, 0.35), (96, 48, 0.20)], rng)
    crest_glow = (crest_primary + crest_secondary) * (0.50 + 0.50 * (froth ** 1.25)) * (0.45 + 0.55 * curtain)

    # 6) Composite lush luminous additive/translucent waterfall mask
    mask = (
        0.48 * mist_veil
        + 0.56 * energy_cols
        + 0.52 * data_halo
        + 0.64 * data_layer
        + 0.50 * data_heads
        + 0.68 * crest_glow
    )
    # Soft rolloff preserves hot bright pixel dashes while keeping lush luminous curtain body (mean ~0.30..0.38!)
    mask = np.clip((mask - 0.07) / 0.93, 0.0, 1.0)
    mask = np.clip(1.0 - np.exp(-1.45 * mask), 0.0, 1.0)
    # Re-inject razor-crisp hot digital pixel dashes & bright crest highlights on top!
    mask = np.clip(mask * 0.82 + 0.42 * data_layer * (0.5 + 0.5 * curtain) + 0.35 * data_heads + 0.28 * crest_glow, 0.0, 1.0)

    save_gray(os.path.join(OUT_DIR, "T_KW_SkyWaterfall_A.png"), mask)

    print(
        f"  [stats] SkyWaterfall_A min={mask.min():.3f} mean={mask.mean():.3f} "
        f"p90={np.percentile(mask, 90):.3f} max={mask.max():.3f}"
    )
    verify_seamless("T_KW_SkyWaterfall_A", mask * 255.0)


# ---------------------------------------------------------------------------
# 4. BILLOWING CLOUD SEA NOISE MASK: T_KW_SkyCloud_A
# ---------------------------------------------------------------------------

def generate_sky_cloud() -> None:
    print("Generating Billowing Cloud Sea Noise Mask (T_KW_SkyCloud_A)...")
    rng = np.random.default_rng(74024)
    coords = (np.arange(SIZE, dtype=np.float64) + 0.5) / SIZE
    u, v = np.meshgrid(coords, coords)

    # 2-stage toroidal domain warping for organic swirling cumulus flow (ZERO Voronoi web lines!)
    w1_u = periodic_fbm([(2, 2, 0.60), (4, 4, 0.40)], rng) * 0.085
    w1_v = periodic_fbm([(2, 2, 0.60), (4, 4, 0.40)], rng) * 0.085
    u1 = (u + w1_u) % 1.0
    v1 = (v + w1_v) % 1.0

    # Second-stage swirling curl displacement sampled on the warped coordinates
    raw_w2_u = periodic_fbm([(3, 3, 0.50), (6, 6, 0.35), (12, 12, 0.15)], rng)
    raw_w2_v = periodic_fbm([(3, 3, 0.50), (6, 6, 0.35), (12, 12, 0.15)], rng)
    w2_u = sample_periodic_bilinear(raw_w2_u, u1, v1) * 0.042
    w2_v = sample_periodic_bilinear(raw_w2_v, u1, v1) * 0.042
    u2 = (u1 + w2_u) % 1.0
    v2 = (v1 + w2_v) % 1.0

    # Multi-octave periodic domain-warped Perlin cloud banks (soft volumetric foundation!)
    raw_macro = 0.5 + 0.5 * periodic_fbm([(2, 2, 0.52), (4, 4, 0.32), (8, 8, 0.16)], rng)
    raw_mid   = 0.5 + 0.5 * periodic_fbm([(4, 4, 0.42), (8, 8, 0.35), (16, 16, 0.23)], rng)
    raw_fine  = 0.5 + 0.5 * periodic_fbm([(12, 12, 0.42), (24, 24, 0.35), (48, 48, 0.23)], rng)

    p_macro = sample_periodic_bilinear(raw_macro, u1, v1)
    p_mid   = sample_periodic_bilinear(raw_mid, u2, v2)
    p_fine  = sample_periodic_bilinear(raw_fine, u2, v2)

    # Smooth-union cumulus puff domes (strictly C2 compact support — ZERO cell seams, plump billows!)
    puff_big  = periodic_cloud_puffs(3, 3, rng, u1, v1, radius=0.90, jitter=0.72)
    puff_med  = periodic_cloud_puffs(6, 6, rng, u2, v2, radius=0.88, jitter=0.76)
    puff_lobe = periodic_cloud_puffs(12, 12, rng, u2, v2, radius=0.86, jitter=0.80)
    puff_curl = periodic_cloud_puffs(24, 24, rng, u2, v2, radius=0.84, jitter=0.82)

    billow_stack = 0.36 * puff_big + 0.32 * puff_med + 0.21 * puff_lobe + 0.11 * puff_curl

    # Soft billowing cumulus composition:
    # Broad macro cloud banks sculpted into plump multi-tiered cumulus billows & soft shaded crevices!
    macro_bank = smoothstep(0.14, 0.88, 0.54 * p_macro + 0.46 * puff_big)
    mid_billow = 0.44 * p_mid + 0.56 * billow_stack
    cloud = (
        0.46 * macro_bank
        + 0.42 * mid_billow * (0.28 + 0.72 * macro_bank)
        + 0.12 * p_fine * (0.35 + 0.65 * mid_billow)
    )

    # Normalize cleanly across full [0, 1] cloud density/height range
    lo = float(np.percentile(cloud, 1.0))
    hi = float(np.percentile(cloud, 99.2))
    cloud = np.clip((cloud - lo) / max(hi - lo, 1e-6), 0.0, 1.0)

    # Plump sunlit cumulus tops + rich soft misty crevices (matches the reference cloud sea!)
    cloud = 0.62 * (cloud * cloud * (3.0 - 2.0 * cloud)) + 0.38 * (cloud ** 0.92)
    # Add fine wispy cotton edge curls at mid heights without introducing grit
    wisp_detail = (p_fine - 0.5) * 0.16 * (4.0 * cloud * (1.0 - cloud))
    cloud = np.clip(cloud + wisp_detail, 0.0, 1.0)

    # Gentle toroidal micro-smoothing keeps fluffy cumulus crispness without aliasing
    cloud = np.clip(periodic_gaussian_blur(cloud, 0.75), 0.0, 1.0)

    save_gray(os.path.join(OUT_DIR, "T_KW_SkyCloud_A.png"), cloud)

    print(
        f"  [stats] SkyCloud_A min={cloud.min():.3f} p10={np.percentile(cloud, 10):.3f} "
        f"mean={cloud.mean():.3f} p90={np.percentile(cloud, 90):.3f} max={cloud.max():.3f}"
    )
    verify_seamless("T_KW_SkyCloud_A", cloud * 255.0)


def main() -> int:
    os.makedirs(OUT_DIR, exist_ok=True)
    print(f"Output directory: {OUT_DIR}")
    generate_sky_deck()
    generate_sky_hull()
    generate_sky_waterfall()
    generate_sky_cloud()
    print("ALL 8 SKYBRIDGE TEXTURES GENERATED SUCCESSFULLY.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
