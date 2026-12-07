"""Deterministic 1024x1024 seamless PBR texture generator for Classic Coliseum (L_Arena).

Generates 9 mathematically tileable (periodic in both U and V) 1024x1024 PNGs in:
  <ProjectRoot>/Tools/Assets/TacticalTextures/

Sets:
  1. Floor  (T_KW_TacFloor_{D,N,R}.png)  - 420x420 cm neutral grayscale-centered tile + DirectX normal + roughness
  2. Walls  (T_KW_TacWall_{D,N,R}.png)   - 360x360 cm neutral architectural monolith panel grid (tri-planar safe)
  3. Pillar (T_KW_TacPillar_{D,N,R}.png) - Full-color armored fluted titanium-navy + crimson collar wrap for AKWPillar

Normal map convention: DirectX tangent-space (Y-down: +R right/+U, +G down/+V, +B out/+Z).
Import into UE with flip_green_channel=False, TC_NORMALMAP, sRGB=False.

Run:
  python Tools/Scripts/arena/gen_tac_textures.py
"""
from __future__ import annotations

import math
import os
import sys
import numpy as np
from PIL import Image

SIZE = 1024
OUT_DIR = os.path.abspath(
    os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Assets", "TacticalTextures")
)


# ---------------------------------------------------------------------------
# Math & Periodic Signal Helpers (100% seamless across [0, 1) x [0, 1))
# ---------------------------------------------------------------------------

def smoothstep(e0: float, e1: float, x: np.ndarray) -> np.ndarray:
    t = np.clip((x - e0) / max(e1 - e0, 1e-8), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def quintic(t: np.ndarray) -> np.ndarray:
    return t * t * t * (t * (t * 6.0 - 15.0) + 10.0)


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
    # Normalize roughly to [-1, 1]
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


def periodic_gaussian_blur(arr: np.ndarray, sigma: float) -> np.ndarray:
    """Exact circular/toroidal Gaussian blur via FFT — zero edge discontinuity."""
    if sigma <= 0.0:
        return arr.copy()
    h, w = arr.shape
    fy = np.fft.fftfreq(h)[:, None]
    fx = np.fft.rfftfreq(w)[None, :]
    kernel = np.exp(-2.0 * (math.pi ** 2) * (sigma ** 2) * (fx * fx + fy * fy))
    return np.fft.irfft2(np.fft.rfft2(arr) * kernel, s=(h, w))


def height_to_directx_normal(height: np.ndarray, strength: float) -> np.ndarray:
    """Convert periodic scalar heightmap to uint8 RGB DirectX tangent-space normal map.

    DirectX / UE convention (flip_green_channel=False):
      +R (X) = Right (+U), +G (Y) = Down (+V), +B (Z) = Out (+N).
    For surface z = strength * h(x, y):
      normal ~ (-dh/dx * strength, -dh/dy * strength, 1.0).
    Uses periodic Scharr 3x3 filter (np.roll) for clean, rotationally accurate, zero-seam gradients.
    """
    h = height.astype(np.float64)
    # Periodic Scharr derivative kernels (sum of positive weights = 16 -> divide by 32 for central diff)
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


def hex_rgb(h: str) -> np.ndarray:
    s = h.lstrip("#")
    return np.array([int(s[0:2], 16), int(s[2:4], 16), int(s[4:6], 16)], dtype=np.float64) / 255.0


def sd_chamfer_box(px: np.ndarray, py: np.ndarray, bx: float, by: float, ch: float) -> np.ndarray:
    """Signed distance to an axis-aligned rectangle centered at (0,0) with 45-deg chamfered corners.
    Negative inside, positive outside.
    """
    ax = np.abs(px)
    ay = np.abs(py)
    # Standard box SDF
    dx = ax - bx
    dy = ay - by
    outside = np.hypot(np.maximum(dx, 0.0), np.maximum(dy, 0.0))
    inside = np.minimum(np.maximum(dx, dy), 0.0)
    d_box = outside + inside
    # Diagonal chamfer half-plane cutting the corner by `ch`
    # Corner (bx, by) clipped by line (ax - (bx - ch)) + (ay - (by - ch)) <= ch  => ax + ay <= bx + by - ch
    d_diag = (ax + ay - (bx + by - ch)) * 0.70710678
    return np.maximum(d_box, d_diag)


def sd_hex_vertical(px: np.ndarray, py: np.ndarray, rx: float, ry: float, cap_ratio: float = 0.28) -> np.ndarray:
    """Signed distance to an elongated vertical tactical hexagon (flat vertical sides, pointed/chamfered top & bottom)."""
    ax = np.abs(px)
    ay = np.abs(py)
    d_side = ax - rx
    d_end = ay - ry
    # Diagonal bevel cutting top/bottom corners
    # Line passing through (rx, ry*(1-cap_ratio)) and (rx*(1-cap_ratio*1.4), ry)
    nx = 0.65
    ny = 0.76
    inv = 1.0 / math.hypot(nx, ny)
    nx *= inv
    ny *= inv
    c = nx * rx + ny * (ry * (1.0 - cap_ratio))
    d_diag = nx * ax + ny * ay - c
    return np.maximum(np.maximum(d_side, d_end), d_diag)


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
    depth: float = 0.28,
    slot_angle: float = 0.785398,
    aspect_x: float = 1.0,
) -> None:
    """In-place adds a recessed circular socket + raised slotted titanium bolt head (periodic wrap-aware)."""
    du = ((u - cx + 0.5) % 1.0) - 0.5
    dv = ((v - cy + 0.5) % 1.0) - 0.5
    du *= aspect_x
    r = np.hypot(du, dv)

    # Outer socket bevel
    socket = 1.0 - smoothstep(r_outer * 0.80, r_outer * 1.15, r)
    # Raised inner bolt cap
    head = 1.0 - smoothstep(r_head * 0.72, r_head * 1.02, r)
    # Recessed ring gap between socket wall and bolt cap
    gap = np.clip(socket - head, 0.0, 1.0)

    # Subtle machined driver slot across bolt head
    ca, sa = math.cos(slot_angle), math.sin(slot_angle)
    lu = du * ca + dv * sa
    lv = -du * sa + dv * ca
    slot = (1.0 - smoothstep(r_head * 0.14, r_head * 0.24, np.abs(lv))) * (
        1.0 - smoothstep(r_head * 0.55, r_head * 0.72, np.abs(lu))
    )

    # Update height: socket depressed, bolt head gently crowned back up, slot recessed
    crown = np.clip(1.0 - (r / max(r_head, 1e-6)) ** 2, 0.0, 1.0)
    dh = -depth * socket + (depth * 0.72 + depth * 0.14 * crown) * head - depth * 0.36 * slot * head
    height += dh

    # Update albedo multiplier (dark socket gap, crisp machined bolt head, dark slot)
    albedo_mul *= 1.0 - 0.42 * gap - 0.32 * slot * head + 0.06 * head * (1.0 - slot)
    # Update roughness (matte in recessed gap/slot, satin metallic on bolt head)
    rough[:] = rough * (1.0 - socket) + np.clip(
        rough * (1.0 - gap) + 0.80 * gap - 0.12 * head * (1.0 - slot) + 0.25 * slot * head,
        0.18,
        0.92,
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


def verify_seamless(name: str, arr: np.ndarray) -> float:
    """Measure max edge discontinuity across opposite borders for periodic sanity check."""
    a = arr.astype(np.float64)
    # Compare pixel 0 against pixel -1 (expected to be ~1-pixel step, never a hard jump)
    # Better: compare left/right jump vs interior median adjacent jump
    lr_diff = float(np.mean(np.abs(a[:, 0] - a[:, -1])))
    tb_diff = float(np.mean(np.abs(a[0, :] - a[-1, :])))
    int_lr = float(np.mean(np.abs(a[:, 1:] - a[:, :-1])))
    int_tb = float(np.mean(np.abs(a[1:, :] - a[:-1, :])))
    max_seam = max(lr_diff, tb_diff)
    print(f"  [seam] {name:24s} lr={lr_diff:.3f} (int={int_lr:.3f})  tb={tb_diff:.3f} (int={int_tb:.3f})")
    return max_seam


# ---------------------------------------------------------------------------
# 1. FLOOR: T_KW_TacFloor_{D,N,R} (420 cm x 420 cm tactical arena slab tile)
# ---------------------------------------------------------------------------

def generate_floor() -> None:
    print("Generating Floor PBR set (T_KW_TacFloor_{D,N,R})...")
    rng = np.random.default_rng(10420)
    coords = (np.arange(SIZE, dtype=np.float64) + 0.5) / SIZE
    u, v = np.meshgrid(coords, coords)
    cx = u - 0.5
    cy = v - 0.5

    # Distance to tile perimeter (seam at u=0/1, v=0/1)
    dx_edge = np.minimum(u, 1.0 - u)
    dy_edge = np.minimum(v, 1.0 - v)
    edge_d = np.minimum(dx_edge, dy_edge)
    # Corner diagonal distance for crisp mitered corner expansion notch
    corner_d = (dx_edge + dy_edge) * 0.70710678
    perim_d = np.minimum(edge_d, corner_d - 0.004)

    # Outer grout groove (d < 0.0115) + deep chamfered slab bevel (0.0115 .. 0.036)
    grout_w = 0.0115
    bevel_end = 0.036
    # 0 in grout bottom, smooth chamfer up to 1 on slab top
    grout_mask = smoothstep(grout_w - 0.0025, grout_w + 0.0030, perim_d)
    bevel_ramp = smoothstep(grout_w, bevel_end, perim_d)
    # Slight machined lip highlight right along the top shoulder of the perimeter bevel
    bevel_crest = np.exp(-((perim_d - (bevel_end + 0.003)) / 0.0065) ** 2)

    # Recessed hairline sub-panel border with 45-deg chamfered corners
    sd_inner = sd_chamfer_box(cx, cy, bx=0.392, by=0.392, ch=0.056)
    hairline_groove = 1.0 - smoothstep(0.0018, 0.0052, np.abs(sd_inner))
    hairline_lip = np.exp(-((np.abs(sd_inner) - 0.0072) / 0.0042) ** 2)
    # Subtle micro-elevation difference between inner center plate and outer frame band
    inner_plate = 1.0 - smoothstep(-0.005, 0.005, sd_inner)

    # Subtle recessed corner diagonal seam notches connecting outer corner bevel -> bolt socket cleanly
    # Stop cleanly before the circular bolt socket so the seam never cuts across the bolt head!
    in_corner_zone = smoothstep(0.004, 0.012, sd_inner) * smoothstep(bevel_end - 0.004, bevel_end + 0.006, perim_d)
    diag_dist = np.abs(dx_edge - dy_edge) * 0.70710678
    bolt_pos = 0.074
    bolt_clear = np.ones((SIZE, SIZE), dtype=np.float64)
    for bx_c, by_c in (
        (bolt_pos, bolt_pos),
        (1.0 - bolt_pos, bolt_pos),
        (bolt_pos, 1.0 - bolt_pos),
        (1.0 - bolt_pos, 1.0 - bolt_pos),
    ):
        r_b = np.hypot(u - bx_c, v - by_c)
        bolt_clear *= smoothstep(0.019, 0.023, r_b)
    corner_seam = (
        (1.0 - smoothstep(0.0014, 0.0038, diag_dist))
        * in_corner_zone
        * (1.0 - smoothstep(0.095, 0.118, np.maximum(dx_edge, dy_edge)))
        * bolt_clear
    )

    # Subtle registration tick notches centered on each tile edge (between bevel & hairline frame)
    mid_u = np.abs(u - 0.5)
    mid_v = np.abs(v - 0.5)
    tick_tb = (1.0 - smoothstep(0.022, 0.028, mid_u)) * (
        1.0 - smoothstep(0.0025, 0.0055, np.abs(dy_edge - 0.066))
    )
    tick_lr = (1.0 - smoothstep(0.022, 0.028, mid_v)) * (
        1.0 - smoothstep(0.0025, 0.0055, np.abs(dx_edge - 0.066))
    )
    reg_ticks = np.clip(tick_tb + tick_lr, 0.0, 1.0)

    # Multi-scale seamless composite grain & subtle tonal mottling
    mottle = periodic_fbm([(2, 2, 0.45), (4, 4, 0.35), (8, 8, 0.20)], rng)
    brushed_x = periodic_fbm([(8, 64, 0.55), (16, 128, 0.45)], rng)
    brushed_y = periodic_fbm([(64, 8, 0.55), (128, 16, 0.45)], rng)
    # Cross-brushed composite satin weave (very subtle, zero obvious grid artifacts)
    brushed = 0.62 * brushed_x + 0.38 * brushed_y
    micro = periodic_fbm([(64, 64, 0.45), (128, 128, 0.35), (256, 256, 0.20)], rng)
    ultra_fine = periodic_perlin(256, 256, rng) * 0.6 + periodic_perlin(512, 512, rng) * 0.4

    # ---------------- Height field ----------------
    height = np.zeros((SIZE, SIZE), dtype=np.float64)
    # Base slab height: 0.0 in grout, ramps smoothly to 1.0 across perimeter chamfer
    height += 1.00 * bevel_ramp
    # Very slight raised center inset slab (+0.025) so light subtly differentiates frame vs center
    height += 0.025 * inner_plate
    # Hairline recessed groove
    height -= 0.24 * hairline_groove
    # Corner diagonal seam notch & edge registration ticks
    height -= 0.16 * corner_seam
    height -= 0.14 * reg_ticks
    # Tactile composite surface micro-bump (suppressed inside deep grout)
    height += (0.018 * brushed + 0.022 * micro + 0.010 * ultra_fine + 0.012 * mottle) * grout_mask

    # ---------------- Albedo (neutral grayscale, main slab ~0.90) ----------------
    slab_albedo = (
        0.905
        + 0.020 * mottle
        + 0.014 * brushed
        + 0.012 * micro
        + 0.005 * ultra_fine
        + 0.010 * inner_plate  # tiny crisp lift inside inner panel
    )
    # Grout & perimeter chamfer shading
    grout_col = 0.255 + 0.025 * micro
    bevel_col = 0.72 + 0.185 * bevel_ramp
    albedo = grout_col * (1.0 - grout_mask) + (slab_albedo * bevel_col / 0.905) * grout_mask
    # Crisp edge highlight along chamfer crest & hairline lip
    albedo += 0.032 * bevel_crest * grout_mask
    albedo += 0.020 * hairline_lip * (1.0 - hairline_groove) * grout_mask
    # Darken hairline groove, corner seam notches, and registration ticks
    albedo *= 1.0 - 0.30 * hairline_groove
    albedo *= 1.0 - 0.24 * corner_seam
    albedo *= 1.0 - 0.20 * reg_ticks

    # ---------------- Roughness (0.38..0.60 slab face, 0.78..0.88 grout/bevels) ----------------
    # Slightly smoother worn satin in the central playable zone, slightly more matte near border
    radial_wear = smoothstep(0.10, 0.48, np.hypot(cx, cy))
    rough = (
        0.450
        + 0.050 * radial_wear
        + 0.050 * mottle
        + 0.042 * brushed
        + 0.032 * micro
        - 0.040 * bevel_crest
    )
    rough = np.clip(rough, 0.38, 0.60)
    # Grout & chamfer bevel roughness
    rough = 0.84 * (1.0 - grout_mask) + (
        0.80 * (1.0 - bevel_ramp) + rough * bevel_ramp
    ) * grout_mask
    # Grooves & ticks matte
    rough = np.maximum(rough, 0.79 * hairline_groove)
    rough = np.maximum(rough, 0.80 * corner_seam)
    rough = np.maximum(rough, 0.78 * reg_ticks)
    rough += 0.020 * micro * (1.0 - grout_mask)

    # ---------------- Recessed Corner Bolts (4 symmetric corners) ----------------
    bolt_mul = np.ones((SIZE, SIZE), dtype=np.float64)
    for bx_c, by_c, ang in (
        (bolt_pos, bolt_pos, math.pi * 0.25),
        (1.0 - bolt_pos, bolt_pos, -math.pi * 0.25),
        (bolt_pos, 1.0 - bolt_pos, -math.pi * 0.25),
        (1.0 - bolt_pos, 1.0 - bolt_pos, math.pi * 0.25),
    ):
        add_bolt_recess(height, bolt_mul, rough, u, v, bx_c, by_c, r_outer=0.0155, r_head=0.0088, depth=0.26, slot_angle=ang)

    albedo = np.clip(albedo * bolt_mul, 0.08, 0.98)
    rough = np.clip(rough, 0.34, 0.90)

    # Gentle sub-pixel anti-alias blur on height before Scharr normal extraction
    height_n = periodic_gaussian_blur(height, 0.65)
    normal_rgb = height_to_directx_normal(height_n, strength=13.5)

    save_rgb(os.path.join(OUT_DIR, "T_KW_TacFloor_D.png"), albedo)
    save_u8_rgb(os.path.join(OUT_DIR, "T_KW_TacFloor_N.png"), normal_rgb)
    save_gray(os.path.join(OUT_DIR, "T_KW_TacFloor_R.png"), rough)

    slab_only = (perim_d > 0.045) & (np.abs(sd_inner) > 0.012)
    print(
        f"  [stats] Floor_D slab_mean={albedo[slab_only].mean():.3f} grout_mean={albedo[perim_d < 0.008].mean():.3f} "
        f"| Floor_R slab=[{rough[slab_only].min():.2f}..{rough[slab_only].max():.2f}] (mean={rough[slab_only].mean():.2f}) "
        f"grout={rough[perim_d < 0.008].mean():.2f}"
    )
    verify_seamless("T_KW_TacFloor_D", albedo * 255.0)
    verify_seamless("T_KW_TacFloor_N", normal_rgb)
    verify_seamless("T_KW_TacFloor_R", rough * 255.0)


# ---------------------------------------------------------------------------
# 2. WALLS: T_KW_TacWall_{D,N,R} (360 cm x 360 cm tri-planar monolith panel grid)
# ---------------------------------------------------------------------------

def generate_wall() -> None:
    print("Generating Wall PBR set (T_KW_TacWall_{D,N,R})...")
    rng = np.random.default_rng(20360)
    coords = (np.arange(SIZE, dtype=np.float64) + 0.5) / SIZE
    u, v = np.meshgrid(coords, coords)

    # 2x2 monolithic architectural armor panels per 360x360 cm tile (each panel = 180x180 cm)
    # Local panel coordinates in [0, 1)
    pu = (u * 2.0) % 1.0
    pv = (v * 2.0) % 1.0
    pcx = pu - 0.5
    pcy = pv - 0.5

    # Panel index (0..3) for subtle cast-block tonal & roughness variation
    qi = (u >= 0.5).astype(np.int64)
    qj = (v >= 0.5).astype(np.int64)
    panel_tone = np.array([[+0.014, -0.012], [-0.010, +0.008]], dtype=np.float64)[qj, qi]
    panel_rough_off = np.array([[-0.016, +0.014], [+0.010, -0.008]], dtype=np.float64)[qj, qi]

    # Primary architectural panel reveal seams at pu=0/1 and pv=0/1 (i.e. u=0, 0.5 and v=0, 0.5)
    dx_p = np.minimum(pu, 1.0 - pu)
    dy_p = np.minimum(pv, 1.0 - pv)
    edge_p = np.minimum(dx_p, dy_p)
    corner_p = (dx_p + dy_p) * 0.70710678
    seam_d = np.minimum(edge_p, corner_p - 0.005)

    # Primary reveal joint trough + sharp architectural monolith chamfer
    joint_w = 0.013
    chamfer_w = 0.034
    joint_mask = smoothstep(joint_w - 0.0028, joint_w + 0.0028, seam_d)
    chamfer_ramp = smoothstep(joint_w, chamfer_w, seam_d)
    chamfer_crest = np.exp(-((seam_d - (chamfer_w + 0.0035)) / 0.0065) ** 2)

    # Chamfered armor inset border inside each 180x180 cm panel
    sd_inset = sd_chamfer_box(pcx, pcy, bx=0.384, by=0.384, ch=0.068)
    inset_groove = 1.0 - smoothstep(0.0025, 0.0065, np.abs(sd_inset))
    inset_step = 1.0 - smoothstep(-0.008, 0.008, sd_inset)
    inset_lip = np.exp(-((np.abs(sd_inset) - 0.009) / 0.0045) ** 2)

    # Crisp symmetric edge alignment kerfs anchored cleanly into the inset border (sharp ends, tri-planar symmetric!)
    kerf_h = (
        (1.0 - smoothstep(0.0022, 0.0048, np.abs(pcy)))
        * (1.0 - smoothstep(0.002, 0.005, np.abs(np.abs(pcx) - 0.352) - 0.028))
    )
    kerf_v = (
        (1.0 - smoothstep(0.0022, 0.0048, np.abs(pcx)))
        * (1.0 - smoothstep(0.002, 0.005, np.abs(np.abs(pcy) - 0.352) - 0.028))
    )
    sub_h = np.clip(kerf_h + kerf_v, 0.0, 1.0) * smoothstep(0.006, 0.012, -sd_inset)

    # Compact recessed technical louver vents tucked cleanly near top & bottom of each panel's outer border
    louver_mask = np.zeros((SIZE, SIZE), dtype=np.float64)
    louver_slats = np.zeros((SIZE, SIZE), dtype=np.float64)
    for lx_c, ly_c in ((0.50, 0.076), (0.50, 0.924)):
        # Housing recess box (horizontal strip)
        hx = np.abs(pu - lx_c)
        hy = np.abs(pv - ly_c)
        housing = (1.0 - smoothstep(0.088, 0.098, hx)) * (1.0 - smoothstep(0.016, 0.022, hy))
        # 5 crisp vertical micro-slats inside housing
        slat_phase = np.abs(((pu - (lx_c - 0.08)) / 0.032) % 1.0 - 0.5)
        slats = (1.0 - smoothstep(0.18, 0.28, slat_phase)) * (1.0 - smoothstep(0.076, 0.084, hx)) * (
            1.0 - smoothstep(0.010, 0.014, hy)
        )
        louver_mask = np.maximum(louver_mask, housing)
        louver_slats = np.maximum(louver_slats, slats)

    # Fine cast/brushed ceramic-composite micro-grain
    mottle = periodic_fbm([(4, 4, 0.50), (8, 8, 0.30), (16, 16, 0.20)], rng)
    cast_grain = periodic_fbm([(48, 48, 0.40), (96, 96, 0.35), (192, 192, 0.25)], rng)
    brush_h = periodic_fbm([(12, 96, 0.55), (24, 192, 0.45)], rng)
    brush_v = periodic_fbm([(96, 12, 0.55), (192, 24, 0.45)], rng)
    # Balanced isotropic+cross-brushed grain so it reads identically on XY, XZ, and YZ tri-planar faces!
    fine_grain = 0.50 * cast_grain + 0.25 * brush_h + 0.25 * brush_v
    micro_speck = periodic_perlin(256, 256, rng) * 0.65 + periodic_perlin(512, 512, rng) * 0.35

    # ---------------- Height field ----------------
    height = np.zeros((SIZE, SIZE), dtype=np.float64)
    height += 1.00 * chamfer_ramp
    # Raised inner armor plate face (+0.075 step gives strong crisp bevel normal catch!)
    height += 0.075 * inset_step
    height -= 0.24 * inset_groove
    height -= 0.12 * sub_h
    # Recessed louver pockets + raised slat bars
    height -= 0.28 * louver_mask
    height += 0.14 * louver_slats
    # Fine ceramic-composite micro-relief
    height += (0.016 * mottle + 0.022 * fine_grain + 0.011 * micro_speck) * joint_mask

    # ---------------- Albedo (neutral grayscale, panel face mean ~0.90) ----------------
    panel_albedo = (
        0.902
        + panel_tone
        + 0.018 * mottle
        + 0.014 * fine_grain
        + 0.006 * micro_speck
        + 0.014 * inset_step
    )
    seam_col = 0.33 + 0.025 * fine_grain
    chamfer_shade = 0.76 + 0.24 * chamfer_ramp
    albedo = seam_col * (1.0 - joint_mask) + (panel_albedo * chamfer_shade) * joint_mask
    # Machined edge highlights on panel & inset shoulders
    albedo += 0.036 * chamfer_crest * joint_mask
    albedo += 0.024 * inset_lip * (1.0 - inset_groove) * joint_mask
    # Darken inset seam, secondary kerfs, and recessed louvers
    albedo *= 1.0 - 0.26 * inset_groove
    albedo *= 1.0 - 0.16 * sub_h
    albedo *= 1.0 - 0.44 * louver_mask + 0.22 * louver_slats

    # ---------------- Roughness (0.38..0.54 panel face, 0.72..0.85 seams/recesses) ----------------
    rough = (
        0.448
        + panel_rough_off
        + 0.032 * mottle
        + 0.026 * fine_grain
        + 0.012 * micro_speck
        - 0.032 * chamfer_crest
        - 0.020 * inset_lip
    )
    rough = np.clip(rough, 0.38, 0.54)
    rough = 0.81 * (1.0 - joint_mask) + (
        0.74 * (1.0 - chamfer_ramp) + rough * chamfer_ramp
    ) * joint_mask
    rough = np.maximum(rough, 0.76 * inset_groove)
    rough = np.maximum(rough, 0.72 * sub_h)
    rough = np.maximum(rough, 0.80 * (louver_mask * (1.0 - 0.45 * louver_slats)))

    # ---------------- Recessed Corner Fastener Bolts on each of the 4 panels ----------------
    bolt_mul = np.ones((SIZE, SIZE), dtype=np.float64)
    for qx in (0.0, 0.5):
        for qy in (0.0, 0.5):
            for bx_o, by_o, ang in (
                (0.055, 0.055, math.pi * 0.25),
                (0.445, 0.055, -math.pi * 0.25),
                (0.055, 0.445, -math.pi * 0.25),
                (0.445, 0.445, math.pi * 0.25),
            ):
                add_bolt_recess(
                    height, bolt_mul, rough, u, v, qx + bx_o, qy + by_o,
                    r_outer=0.0115, r_head=0.0065, depth=0.22, slot_angle=ang
                )

    albedo = np.clip(albedo * bolt_mul, 0.12, 0.98)
    rough = np.clip(rough, 0.35, 0.88)

    height_n = periodic_gaussian_blur(height, 0.65)
    normal_rgb = height_to_directx_normal(height_n, strength=13.0)

    save_rgb(os.path.join(OUT_DIR, "T_KW_TacWall_D.png"), albedo)
    save_u8_rgb(os.path.join(OUT_DIR, "T_KW_TacWall_N.png"), normal_rgb)
    save_gray(os.path.join(OUT_DIR, "T_KW_TacWall_R.png"), rough)

    face_only = (seam_d > 0.055) & (np.abs(sd_inset) > 0.020) & (louver_mask < 0.1)
    print(
        f"  [stats] Wall_D  face_mean={albedo[face_only].mean():.3f} seam_mean={albedo[seam_d < 0.010].mean():.3f} "
        f"| Wall_R  face=[{rough[face_only].min():.2f}..{rough[face_only].max():.2f}] (mean={rough[face_only].mean():.2f}) "
        f"seam={rough[seam_d < 0.010].mean():.2f}"
    )
    verify_seamless("T_KW_TacWall_D", albedo * 255.0)
    verify_seamless("T_KW_TacWall_N", normal_rgb)
    verify_seamless("T_KW_TacWall_R", rough * 255.0)


# ---------------------------------------------------------------------------
# 3. PILLAR: T_KW_TacPillar_{D,N,R} (Armored fluted navy + crimson collar wrap)
# ---------------------------------------------------------------------------

def generate_pillar() -> None:
    print("Generating Pillar PBR set (T_KW_TacPillar_{D,N,R})...")
    rng = np.random.default_rng(30520)
    coords = (np.arange(SIZE, dtype=np.float64) + 0.5) / SIZE
    u, v = np.meshgrid(coords, coords)

    # Palette (exact Classic Coliseum armored titanium-navy + crimson trim)
    col_flute_dark = hex_rgb("#0D1726")   # deep recessed shadow flutes & band channels
    col_navy_deep = hex_rgb("#16253A")    # dark collar & base steel
    col_navy_main = hex_rgb("#1E304A")    # main armored titanium-navy rib body
    col_navy_mid = hex_rgb("#2D4363")     # raised hex armor plates & crown highlights
    col_steel_edge = hex_rgb("#3E587A")   # machined steel-blue chamfer borders
    col_steel_hi = hex_rgb("#527096")     # crisp machined chamfer glint
    col_crimson = hex_rgb("#C83B3D")      # Coliseum crimson collar/chevron accents
    col_crimson_dark = hex_rgb("#7C1F22") # crimson collar shadow bevel

    # 4 primary vertical fluted armor ribs per U tile (at U_Tile=2.0 -> 8 bold ribs around 230cm cylinder)
    N_RIBS = 4
    ru = (u * N_RIBS) % 1.0          # [0, 1) within one vertical rib
    rcx = ru - 0.5                   # [-0.5, 0.5] centered on rib
    rib_edge_d = np.minimum(ru, 1.0 - ru)  # distance from shadow flute center (0 at flute seam, 0.5 at rib crown)

    # Vertical coordinate symmetric about v=0.5 so layout is 100% seamless across v=0/1 AND immune to cylinder V-flip!
    # d_end = distance from nearest top/bottom edge in [0, 0.5]
    d_end = np.minimum(v, 1.0 - v)

    # --- Vertical Zone Masks (carefully leaving clean dark channels at BOTH 0.125/0.875 AND 0.212/0.788 for BandHigh & BandLow!) ---
    # Zone A: End lip bevel:                d_end in [0.000, 0.022]
    # Zone B: Crimson Tactical Collar:      d_end in [0.022, 0.092]  (cleanly clear of BandHigh at 0.125!)
    # Zone C: BandHigh Recessed Channel:    d_end in [0.092, 0.155]  (centered on 0.125 -> clean seat for BandHigh!)
    # Zone D: Steel Retention Ring:         d_end in [0.155, 0.188]
    # Zone E: BandLow Recessed Channel:     d_end in [0.188, 0.236]  (centered on 0.212 -> clean seat for BandLow!)
    # Zone F: Heroic Fluted Armored Shaft:  d_end in [0.236, 0.500]  (with central waist clasp at d_end in [0.472, 0.500])

    band_high_ch = smoothstep(0.090, 0.098, d_end) * (1.0 - smoothstep(0.149, 0.157, d_end))
    band_low_ch = smoothstep(0.186, 0.194, d_end) * (1.0 - smoothstep(0.230, 0.238, d_end))
    any_band_ch = np.clip(band_high_ch + band_low_ch, 0.0, 1.0)

    collar_zone = smoothstep(0.020, 0.027, d_end) * (1.0 - smoothstep(0.086, 0.093, d_end))
    ret_ring_zone = smoothstep(0.153, 0.160, d_end) * (1.0 - smoothstep(0.183, 0.190, d_end))
    shaft_zone = smoothstep(0.234, 0.242, d_end)
    waist_belt = smoothstep(0.468, 0.476, d_end)  # covers v in [0.472, 0.528]

    # --- Horizontal Fluting Profile (bold vertical armor ribs + deep shadow flutes) ---
    # Deep flute trough: rib_edge_d < 0.085; bold chamfer ramp: 0.085..0.175; broad crowned armor rib: 0.175..0.5
    flute_open = smoothstep(0.072, 0.095, rib_edge_d)
    rib_ramp = smoothstep(0.085, 0.180, rib_edge_d)
    rib_crest = np.exp(-((rib_edge_d - 0.188) / 0.026) ** 2)
    # Subtle cylindrical facet crown across the rib top
    rib_crown = np.clip(1.0 - (rcx / 0.34) ** 2, 0.0, 1.0) * rib_ramp
    # Delicate center machined fuller groove along the rib spine (broken over hex plates and belts)
    center_fuller = (1.0 - smoothstep(0.018, 0.036, np.abs(rcx))) * shaft_zone * (1.0 - waist_belt)

    # --- Bolted Hexagonal Armor Segments on the Main Shaft ---
    # Placed symmetrically on upper shaft (v=0.354) and lower shaft (v=0.646), one bold hex plate per rib!
    hex_plate = np.zeros((SIZE, SIZE), dtype=np.float64)
    hex_border = np.zeros((SIZE, SIZE), dtype=np.float64)
    hex_groove = np.zeros((SIZE, SIZE), dtype=np.float64)
    for vc in (0.354, 0.646):
        # Aspect-corrected elongated tactical hexagon with unmistakable sloped hex caps
        sd_h = sd_hex_vertical(rcx, (v - vc) * 2.25, rx=0.258, ry=0.215, cap_ratio=0.44)
        p_in = 1.0 - smoothstep(-0.016, 0.012, sd_h)
        p_grv = 1.0 - smoothstep(0.005, 0.020, np.abs(sd_h))
        p_brd = np.exp(-((sd_h + 0.022) / 0.014) ** 2) * p_in
        hex_plate = np.maximum(hex_plate, p_in)
        hex_groove = np.maximum(hex_groove, p_grv)
        hex_border = np.maximum(hex_border, p_brd)

    # Suppress center fuller groove inside the hex armor plates
    center_fuller *= (1.0 - hex_plate)

    # --- Crimson Tactical Collar & Chevron Trim (Zones at top & bottom collars) ---
    # Bold architectural crimson collar chevrons nested cleanly inside each rib face!
    collar_mid = 0.056
    chev_shift = 0.019 * (1.0 - np.clip(np.abs(rcx) / 0.30, 0.0, 1.0))  # peak points inward toward column core
    chev_d = np.abs((d_end - collar_mid) - (chev_shift - 0.0095))
    rib_face_clip = smoothstep(0.155, 0.175, rib_edge_d)
    crimson_chev = (1.0 - smoothstep(0.013, 0.017, chev_d)) * rib_face_clip * collar_zone
    crimson_chev_border = (
        np.exp(-((chev_d - 0.019) / 0.0045) ** 2) * rib_face_clip * collar_zone
    )
    crimson_groove = (
        (1.0 - smoothstep(0.0018, 0.0055, np.abs(chev_d - 0.0175))) * rib_face_clip * collar_zone
    )

    # Subtle crimson tactical clasp inlay on the central waist belt (small crisp accent, restrained & heroic)
    waist_inlay = (
        smoothstep(0.486, 0.491, d_end)
        * (1.0 - smoothstep(0.115, 0.145, np.abs(rcx)))
        * rib_ramp
    )
    waist_seam = (1.0 - smoothstep(0.002, 0.006, np.abs(d_end - 0.471))) * rib_ramp

    # Subtle machined horizontal micro-ribs inside BandHigh & BandLow clean recessed channels
    ch_micro = 0.5 + 0.5 * np.cos(2.0 * math.pi * v * 96.0)

    # --- Brushed Titanium & Composite Micro-Grain (100% periodic) ---
    # Vertical brushed metal streaks + fine isotropic grit
    brush_vert = periodic_fbm([(64, 8, 0.50), (128, 16, 0.35), (256, 32, 0.15)], rng)
    mottle = periodic_fbm([(4, 4, 0.50), (8, 8, 0.30), (16, 16, 0.20)], rng)
    fine_grain = periodic_fbm([(64, 64, 0.45), (128, 128, 0.35), (256, 256, 0.20)], rng)

    # ---------------- Height Field ----------------
    height = np.zeros((SIZE, SIZE), dtype=np.float64)
    # Vertical fluted ribs as base architecture
    rib_h = 0.84 * rib_ramp + 0.10 * rib_crown
    # Modulate rib height by vertical structural zones:
    # - Full height on shaft, retention ring, collar zone, end lip
    # - Deeply recessed inside BandHigh & BandLow seat channels so HP rings sit cleanly inside machined channels!
    zone_h = (
        0.72 * (1.0 - smoothstep(0.018, 0.025, d_end))
        + 0.90 * collar_zone
        + 0.92 * ret_ring_zone
        + 0.96 * shaft_zone
    )
    # Keep ribs continuous through collar/retention/shaft, recessed cleanly inside band channels
    height = rib_h * (1.0 - any_band_ch) * np.clip(zone_h + 0.15, 0.0, 1.0)
    # Clean recessed channel bed (gentle horizontal machining grooves)
    height += (0.14 + 0.025 * ch_micro + 0.12 * rib_ramp) * any_band_ch
    # Raised retention ring collar (wraps cleanly across flutes with chamfered slots)
    height = np.maximum(height, (0.58 + 0.32 * rib_ramp) * ret_ring_zone)
    # Raised central waist armor belt
    height += 0.16 * waist_belt * rib_ramp
    height -= 0.22 * waist_seam
    height -= 0.08 * waist_inlay
    # Raised bolted hexagonal armor plates
    height += 0.18 * hex_plate * rib_ramp
    height -= 0.20 * hex_groove * rib_ramp
    # Center vertical fuller groove along rib spine
    height -= 0.16 * center_fuller
    # Crimson tactical chevrons (crisp raised armor inlays framed by dark bevel groove)
    height += 0.14 * crimson_chev
    height -= 0.16 * crimson_groove
    # Crisp horizontal collar separation bevels
    for vy_seam in (0.022, 0.092, 0.155, 0.188, 0.236):
        h_seam = 1.0 - smoothstep(0.0020, 0.0055, np.abs(d_end - vy_seam))
        height -= 0.24 * h_seam
    # Fine vertical brushed titanium micro-bump
    height += (0.015 * brush_vert + 0.014 * fine_grain) * flute_open * (1.0 - any_band_ch * 0.6)

    # ---------------- Full-Color Albedo (RGB) ----------------
    albedo = np.zeros((SIZE, SIZE, 3), dtype=np.float64)
    # Base fluted titanium-navy gradient from shadow flute -> steel-blue bevel -> navy-mid rib crown
    t_rib = rib_ramp[..., None]
    t_crown = rib_crown[..., None]
    base_rib = col_flute_dark * (1.0 - t_rib) + (
        col_navy_main * (1.0 - 0.55 * t_crown) + col_navy_mid * (0.55 * t_crown)
    ) * t_rib
    # Machined steel-blue chamfer highlights along rib shoulders
    base_rib = base_rib * (1.0 - 0.52 * rib_crest[..., None]) + col_steel_edge * (0.52 * rib_crest[..., None])

    # Apply subtle vertical brushed grain & tonal depth
    grain_mod = 1.0 + 0.065 * brush_vert[..., None] + 0.045 * mottle[..., None] + 0.030 * fine_grain[..., None]
    albedo = base_rib * grain_mod

    # End collar bevel (dark armored steel)
    end_lip = (1.0 - smoothstep(0.018, 0.025, d_end))[..., None]
    albedo = albedo * (1.0 - end_lip * 0.55) + col_navy_deep * (end_lip * 0.55)

    # BandHigh & BandLow clean recessed channels (deep dark titanium-slate so cyan->red HP rings POP!)
    ch_col = col_flute_dark * (0.95 + 0.18 * ch_micro[..., None]) + col_navy_deep * (0.28 * rib_ramp[..., None])
    albedo = albedo * (1.0 - any_band_ch[..., None]) + ch_col * any_band_ch[..., None]

    # Retention collar rings (machined steel-blue band)
    ret_col = (col_navy_mid * 0.55 + col_steel_edge * 0.45) * (0.72 + 0.28 * rib_ramp[..., None]) * grain_mod
    albedo = albedo * (1.0 - ret_ring_zone[..., None]) + ret_col * ret_ring_zone[..., None]

    # Bolted hexagonal armor segments (brighter slate-navy plate + machined steel-blue chamfer border + dark seam)
    hex_col = (col_navy_mid * (1.0 + 0.07 * brush_vert[..., None] + 0.04 * fine_grain[..., None]))
    albedo = albedo * (1.0 - hex_plate[..., None]) + hex_col * hex_plate[..., None]
    albedo = albedo * (1.0 - 0.55 * hex_border[..., None]) + col_steel_hi * (0.55 * hex_border[..., None])
    albedo *= 1.0 - 0.58 * hex_groove[..., None]

    # Central waist belt (steel-blue reinforced titanium band + crisp crimson clasp bar)
    belt_col = (col_navy_mid * 0.50 + col_steel_edge * 0.50) * (0.65 + 0.35 * rib_ramp[..., None]) * grain_mod
    albedo = albedo * (1.0 - waist_belt[..., None]) + belt_col * waist_belt[..., None]
    albedo *= 1.0 - 0.55 * waist_seam[..., None]
    albedo = albedo * (1.0 - waist_inlay[..., None]) + (col_crimson * (0.94 + 0.06 * brush_vert[..., None])) * waist_inlay[..., None]

    # Center fuller groove darkened
    albedo *= 1.0 - 0.50 * center_fuller[..., None]

    # Crimson Tactical Collar & Chevron Trim accents!
    crim_col = (
        col_crimson * (0.92 + 0.08 * rib_crown[..., None] + 0.05 * brush_vert[..., None])
        + col_crimson_dark * 0.05
    )
    # Darken collar background slightly behind crimson chevrons so crimson pops cleanly
    albedo = albedo * (1.0 - 0.35 * collar_zone[..., None]) + col_navy_deep * (0.35 * collar_zone[..., None])
    albedo *= 1.0 - 0.62 * crimson_groove[..., None]
    albedo = albedo * (1.0 - crimson_chev[..., None]) + crim_col * crimson_chev[..., None]
    albedo = albedo * (1.0 - 0.42 * crimson_chev_border[..., None]) + col_steel_hi * (0.42 * crimson_chev_border[..., None])

    # Darken horizontal collar separation seams
    for vy_seam in (0.022, 0.092, 0.155, 0.188, 0.236):
        h_seam = (1.0 - smoothstep(0.0020, 0.0055, np.abs(d_end - vy_seam)))[..., None]
        albedo *= 1.0 - 0.60 * h_seam

    # ---------------- Roughness (0.26..0.44 metallic-satin armor ribs, 0.68..0.82 matte channels) ----------------
    rough = (
        0.355
        + 0.042 * mottle
        + 0.032 * brush_vert
        + 0.022 * fine_grain
        - 0.065 * rib_crest
        - 0.045 * hex_border
        - 0.035 * hex_plate
        - 0.025 * ret_ring_zone
        - 0.025 * waist_belt
    )
    rough = np.clip(rough, 0.26, 0.44)
    # Crimson tactical enamel trim: crisp satin (~0.34..0.39)
    rough = rough * (1.0 - crimson_chev) + np.clip(0.36 + 0.03 * brush_vert, 0.31, 0.42) * crimson_chev
    rough = rough * (1.0 - waist_inlay) + 0.35 * waist_inlay
    # Deep shadow flutes matte (0.72..0.80)
    rough = 0.77 * (1.0 - rib_ramp) + rough * rib_ramp
    # BandHigh & BandLow recessed channels matte (0.70..0.78)
    rough = rough * (1.0 - any_band_ch) + (0.74 + 0.03 * fine_grain) * any_band_ch
    # Recessed seams & fuller groove matte
    rough = np.maximum(rough, 0.76 * hex_groove)
    rough = np.maximum(rough, 0.75 * center_fuller)
    rough = np.maximum(rough, 0.76 * crimson_groove)
    rough = np.maximum(rough, 0.78 * waist_seam)

    # ---------------- Recessed Armor Bolts (on hex plates, retention rings & waist belt) ----------------
    bolt_mul = np.ones((SIZE, SIZE), dtype=np.float64)
    for rib_i in range(N_RIBS):
        u_c = (rib_i + 0.5) / N_RIBS
        # 4 bolts anchoring each hexagonal armor plate (tucked neatly inside steeper hex shoulders)
        for vc in (0.354, 0.646):
            for du_b, dv_b in ((-0.041, -0.042), (0.041, -0.042), (-0.041, 0.042), (0.041, 0.042)):
                add_bolt_recess(
                    height, bolt_mul, rough, u, v, (u_c + du_b) % 1.0, vc + dv_b,
                    r_outer=0.0082, r_head=0.0046, depth=0.22, slot_angle=0.0, aspect_x=1.0
                )
        # 2 bolts on each retention collar ring (top & bottom)
        for vr in (0.171, 0.829):
            for du_b in (-0.055, 0.055):
                add_bolt_recess(
                    height, bolt_mul, rough, u, v, (u_c + du_b) % 1.0, vr,
                    r_outer=0.0080, r_head=0.0045, depth=0.20, slot_angle=math.pi * 0.5, aspect_x=1.0
                )
        # 2 bolts flanking each waist belt clasp
        for du_b in (-0.062, 0.062):
            add_bolt_recess(
                height, bolt_mul, rough, u, v, (u_c + du_b) % 1.0, 0.500,
                r_outer=0.0085, r_head=0.0048, depth=0.22, slot_angle=math.pi * 0.25, aspect_x=1.0
            )

    albedo = np.clip(albedo * bolt_mul[..., None], 0.02, 0.96)
    rough = np.clip(rough, 0.24, 0.84)

    height_n = periodic_gaussian_blur(height, 0.70)
    normal_rgb = height_to_directx_normal(height_n, strength=14.5)

    save_rgb(os.path.join(OUT_DIR, "T_KW_TacPillar_D.png"), albedo)
    save_u8_rgb(os.path.join(OUT_DIR, "T_KW_TacPillar_N.png"), normal_rgb)
    save_gray(os.path.join(OUT_DIR, "T_KW_TacPillar_R.png"), rough)

    ribs_only = (rib_edge_d > 0.22) & (shaft_zone > 0.8) & (hex_groove < 0.1) & (center_fuller < 0.1)
    ch_only = any_band_ch > 0.8
    print(
        f"  [stats] Pillar_D rib_rgb_mean={albedo[ribs_only].mean(axis=0).round(3).tolist()} "
        f"| Pillar_R rib=[{rough[ribs_only].min():.2f}..{rough[ribs_only].max():.2f}] (mean={rough[ribs_only].mean():.2f}) "
        f"channel={rough[ch_only].mean():.2f}"
    )
    verify_seamless("T_KW_TacPillar_D", albedo * 255.0)
    verify_seamless("T_KW_TacPillar_N", normal_rgb)
    verify_seamless("T_KW_TacPillar_R", rough * 255.0)


def main() -> None:
    os.makedirs(OUT_DIR, exist_ok=True)
    print(f"Writing 9 seamless 1024x1024 PBR textures to: {OUT_DIR}")
    generate_floor()
    generate_wall()
    generate_pillar()
    print("DONE gen_tac_textures.py (9 PNGs generated)")


if __name__ == "__main__":
    main()
