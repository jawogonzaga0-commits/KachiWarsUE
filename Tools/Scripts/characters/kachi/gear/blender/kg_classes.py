# Kachi class gear - the 10 class forms, ported from the web build (src/heroModels.js buildKachiClassGearBundle) and upgraded:
# real thickness on every shell, bevelled plates, denser tessellation, rim trims / rivets / insets, and physics cloth chains.
# All numbers are in VRM raw-bone space (see kg_three). Palette roles -> palette texture rows (see Palette).
import math
from kg_three import (Scene, cylinder, cone, torus, sphere, octahedron, icosphere, box, plate, hex_plate, ribbon, curved_panel)

PI = math.pi

HERO = {  # heroModels.js HERO_VISUAL_PRESETS (+ class names used in Unreal; all original)
    "kachi": dict(name="Kachi Blaze", primary="#CF151A", secondary="#0C304A", accent="#00E5FF", metal="#334155", cloth="#142230",
                  weapon="Blazing Strike Gauntlets", armor="Crimson Strike Gauntlets & Athletic Wraps"),
    "ryuji": dict(name="Kachi Kurogane", primary="#E11D48", secondary="#0F172A", accent="#38BDF8", metal="#334155", cloth="#111827",
                  weapon="Plasma Cyber Katana & Hip Scabbard", armor="Samurai Cyber Pauldrons, Visor & Crimson Greaves"),
    "aegis": dict(name="Kachi Aegis", primary="#0C304A", secondary="#F59E0B", accent="#38BDF8", metal="#1E3A54", cloth="#0A1926",
                  weapon="Hexagonal Energy Riot Shield & Gravity Warhammer", armor="Heavy Navy/Gold Plate, Crest Visor & Broad Pauldrons"),
    "seraphina": dict(name="Kachi Seraphina", primary="#FBBF24", secondary="#E5EDF5", accent="#38BDF8", metal="#E2B449", cloth="#DAE4EF",
                      weapon="Floating Crystal Prism Staff", armor="Pearl-Gold Radiant Mantle, Golden Halo & Prism Wings"),
    "vex": dict(name="Kachi Chronos", primary="#8B5CF6", secondary="#1E1B4B", accent="#22D3EE", metal="#4C1D95", cloth="#1B1742",
                weapon="Star-Core Staff & Orbiting Grimoire", armor="Violet Astral Mantle, Arcane Circlet & Rune Bracers"),
    "nova": dict(name="Kachi Nova", primary="#1D8FE1", secondary="#0F172A", accent="#F43F5E", metal="#B8C7D6", cloth="#122031",
                 weapon="Twin-Rail Cyber Sniper Rifle", armor="Electric-Blue Recon Rig, Targeting Monocle & Thruster Pack"),
    "kage": dict(name="Kachi Viper", primary="#9333EA", secondary="#18181B", accent="#EF4444", metal="#27272A", cloth="#121218",
                 weapon="Dual Curved Abyssal Void Daggers", armor="Obsidian Shinobi Pauldrons, Flowing Crimson Scarf & Tactical Mask"),
    "freya": dict(name="Kachi Frost", primary="#06B6D4", secondary="#0C4A6E", accent="#E0F2FE", metal="#94C9DC", cloth="#103B56",
                  weapon="Crystalline Frost Halberd", armor="Glacier Crystal Pauldrons, Frost Tiara & Orbiting Ice Shards"),
    "ignis": dict(name="Kachi Ignis", primary="#F97316", secondary="#27140E", accent="#FACC15", metal="#3A1E16", cloth="#1C0E0A",
                  weapon="Volcanic Magma Greatsword", armor="Molten Horned Flame Pauldrons, Magma Chest Harness & Ember Bracers"),
    "volt": dict(name="Kachi Volt", primary="#00E5FF", secondary="#0C304A", accent="#22C55E", metal="#224766", cloth="#0B2336",
                 weapon="Pulse Drone Cannon & Hovering Micro-Drone", armor="PC Worth Cyan Exo-Harness, HUD Visor & PCB Drone Backpack"),
    "titan": dict(name="Kachi Titan", primary="#10B981", secondary="#1E293B", accent="#F59E0B", metal="#334155", cloth="#0F172A",
                  weapon="Dual Hydraulic Seismic Power-Fists & Wrist Gyros", armor="Juggernaut Piston Exo-Frame, Battle Visor & Twin Reactors"),
    "brutus": dict(name="Kachi Brutus", primary="#881337", secondary="#271019", accent="#FF2E63", metal="#44252E", cloth="#4C0519",
                   weapon="Double-Bladed Plasma Greataxe & Ripper Claw-Vambrace", armor="Horned Gladiator Warlord Plate, Spiked Pauldron & War-Cape"),
}
CLASS_IDS = list(HERO.keys())

EMISSIVE_SCALE = 5.0   # three.js emissiveIntensity -> Unreal emissive multiplier (tuned on screenshots)


def hex2rgb(h):
    h = h.lstrip("#")
    return tuple(int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4))


def clamp(x, a, b):
    return max(a, min(b, x))


class Palette:
    """Up to 32 entries. Each = (base sRGB, metallic, roughness, emissive strength, emissive sRGB, team mix, energy)."""

    def __init__(self):
        self.entries = []
        self.keys = {}

    def _add(self, key, base, metal, rough, emis, ecol, team=0.0):
        if key in self.keys:
            return self.keys[key]
        if len(self.entries) >= 32:
            raise RuntimeError("palette full")
        self.entries.append(dict(base=base, metal=metal, rough=rough, emis=emis, ecol=ecol, team=team))
        self.keys[key] = len(self.entries) - 1
        return self.keys[key]

    def armor(self, hexc, rough=0.44, metal=0.58):
        r, m = clamp(rough, 0.32, 0.65), clamp(metal, 0.45, 0.85)
        return self._add(("a", hexc, r, m), hex2rgb(hexc), m, r, 0.0, (0, 0, 0))

    def cloth(self, hexc, rough=0.64):
        return self._add(("c", hexc, rough), hex2rgb(hexc), 0.12, clamp(rough, 0.5, 0.76), 0.0, (0, 0, 0))

    def emissive(self, hexc, intensity=1.48):
        c = hex2rgb(hexc)
        return self._add(("e", hexc, intensity), tuple(x * 0.82 for x in c), 0.16, 0.38, intensity * EMISSIVE_SCALE, c)

    def crystal(self, hexc, ehex, ei=1.05):
        return self._add(("x", hexc, ehex, ei), hex2rgb(hexc), 0.28, 0.22, ei * EMISSIVE_SCALE * 0.55, hex2rgb(ehex))

    def team(self, intensity=1.4):
        return self._add(("t", intensity), (0.8, 0.1, 0.1), 0.2, 0.4, intensity * EMISSIVE_SCALE, (1, 1, 1), team=1.0)


class Mats:
    """createHeroPaletteMaterials(spec, armorMode=true) as palette roles. Energy (translucent) parts pass energy=True to add()."""

    def __init__(self, spec):
        P = self.P = Palette()
        self.primary = P.armor(spec["primary"], 0.42, 0.56)
        self.secondary = P.armor(spec["secondary"], 0.50, 0.48)
        self.metal = P.armor(spec["metal"], 0.36, 0.74)
        self.cloth = P.cloth(spec["cloth"], 0.64)
        self.darkJoint = P.armor("#18202A", 0.56, 0.48)
        self.trimGold = P.armor("#D99B26", 0.36, 0.78)
        self.trimSilver = P.armor("#BCCBD8", 0.35, 0.72)
        self.pcwNavy = P.armor("#0C304A", 0.44, 0.56)
        self.pcwRed = P.armor("#CF151A", 0.42, 0.48)
        self.glowAccent = P.emissive(spec["accent"], 1.52)
        self.glowPrimary = P.emissive(spec["primary"], 1.42)
        self.glowSoft = P.emissive(spec["accent"], 1.05)
        self.team = P.team(1.3)

    def armor(self, h, r=0.44, m=0.58): return self.P.armor(h, r, m)
    def makeCloth(self, h, r=0.64): return self.P.cloth(h, r)
    def emis(self, h, i=1.48): return self.P.emissive(h, i)
    def crystal(self, h, e, i=1.05): return self.P.crystal(h, e, i)


# ------------------------------------------------------------------------------------------------------------ fitted helpers
def add_bracer(sc, parent, s, main, trim, glow, len_=0.138, rWrist=0.037, rElbow=0.043):
    g = sc.group(parent, (s * 0.102, 0, 0))
    sc.add(g, cylinder(rWrist if s > 0 else rElbow, rElbow if s > 0 else rWrist, len_, 28, True, thickness=0.0045), main, rot=(0, 0, -PI / 2))
    sc.add(g, torus(rWrist + 0.002, 0.006, 10, 40), trim, (s * len_ * 0.48, 0, 0), (0, PI / 2, 0))
    sc.add(g, torus(rElbow + 0.002, 0.006, 10, 40), trim, (s * -len_ * 0.48, 0, 0), (0, PI / 2, 0))
    sc.add(g, torus((rWrist + rElbow) / 2 + 0.003, 0.0035, 8, 40), trim, (0, 0, 0), (0, PI / 2, 0))   # mid band
    sc.add(g, plate(len_ * 0.88, 0.018, 0.048, 0.012, 0.004), trim, (0, rElbow + 0.004, 0))
    sc.add(g, box(len_ * 0.62, 0.008, 0.012, 0.002), glow, (0, rElbow + 0.0135, 0))
    for k in (-1, 1):   # rivets on the dorsal plate
        sc.add(g, sphere(0.0045, 12, 6), sc.m.trimSilver, (k * len_ * 0.36, rElbow + 0.013, k * 0.016))
    return g


def add_greave(sc, parent, s, main, trim, glow, ridge=None):
    g = sc.group(parent)
    sc.add(g, hex_plate(0.036, 0.044, 0.016, 0.005), trim, (0, -0.028, -0.048), (-0.12, 0, 0))
    sc.add(g, hex_plate(0.018, 0.022, 0.01, 0.002), glow, (0, -0.028, -0.0565), (-0.12, 0, 0))
    sc.add(g, cylinder(0.049, 0.042, 0.21, 32, True, PI * 0.55, PI * 0.9, thickness=0.005), main, (0, -0.19, 0.006))
    sc.add(g, plate(0.042, 0.20, 0.016, 0.012, 0.004), ridge if ridge is not None else main, (0, -0.19, -0.048), (0.05, 0, 0))
    sc.add(g, plate(0.012, 0.14, 0.034, 0.008, 0.002), trim, (s * 0.052, -0.19, -0.006), (0, 0, s * -0.1))
    sc.add(g, box(0.008, 0.105, 0.008, 0.0015), glow, (s * 0.0565, -0.19, -0.016))
    for y in (-0.105, -0.285):   # strap bands
        sc.add(g, cylinder(0.050, 0.050, 0.01, 32, True, PI * 0.5, PI * 1.0, thickness=0.003), trim, (0, y, 0.004))
    return g


def add_pauldron(sc, parent, s, main, trim, glow, scale=1.0, layered=False):
    g = sc.group(parent, (s * 0.042, 0.048, 0.004), (0, 0, s * -0.32))
    if s < 0 and not hasattr(sc, "emblem_mount"):
        sc.emblem_mount = (g, scale)
    sc.add(g, sphere(0.072 * scale, 40, 14, 0, 2 * PI, 0, PI * 0.52, thickness=0.006 * scale), main, (0, -0.014 * scale, 0), None, (1.18, 0.85, 1.06))
    # rolled rim trim around the dome edge
    sc.add(g, torus(0.072 * scale, 0.0045 * scale, 8, 48), trim, (0, -0.014 * scale - 0.0045 * scale, 0), (PI / 2, 0, 0), (1.18, 1.06, 1.0))
    sc.add(g, plate(0.034 * scale, 0.022 * scale, 0.138 * scale, 0.01, 0.004), trim, (0, 0.046 * scale, 0))
    sc.add(g, box(0.012 * scale, 0.01 * scale, 0.105 * scale, 0.002), glow, (0, 0.057 * scale, 0))
    for k in (-1, 1):
        sc.add(g, sphere(0.005 * scale, 12, 6), sc.m.trimSilver, (s * 0.03 * scale, 0.03 * scale, k * 0.05 * scale))
    if layered:
        sc.add(g, plate(0.115 * scale, 0.024 * scale, 0.128 * scale, 0.018, 0.005), trim, (s * 0.036 * scale, -0.026 * scale, 0), (0, 0, s * -0.26))
        sc.add(g, plate(0.10 * scale, 0.02 * scale, 0.118 * scale, 0.016, 0.004), main, (s * 0.05 * scale, -0.05 * scale, 0), (0, 0, s * -0.4))
    return g


def add_harness(sc, uc, ch, main, trim, glow, heavy=False):
    k = 1.16 if heavy else 1.0
    sc.add(uc, plate(0.22 * k, 0.092 * k, 0.022, 0.024, 0.006), main, (0, 0.058, -0.138), (-0.12, 0, 0))
    for s in (-1, 1):
        sc.add(uc, plate(0.082 * k, 0.074 * k, 0.020, 0.016, 0.005), trim, (s * 0.108 * k, 0.058, -0.106), (-0.08, s * -0.58, 0))
        sc.add(uc, plate(0.036 * k, 0.018, 0.195, 0.008, 0.003), trim, (s * 0.072 * k, 0.124, -0.014), (0.08, 0, s * -0.08))
    sc.add(uc, hex_plate(0.036 * k, 0.042 * k, 0.018, 0.004), trim, (0, 0.06, -0.151), (-0.12, 0, 0))
    sc.add(uc, hex_plate(0.021 * k, 0.026 * k, 0.012, 0.002), glow, (0, 0.06, -0.159), (-0.12, 0, 0))
    sc.add(uc, torus(0.036 * k, 0.003, 6, 6), sc.m.trimSilver, (0, 0.06, -0.161), (-0.12, 0, PI / 6))   # hex bezel ring
    sc.add(uc, plate(0.17 * k, 0.11 * k, 0.024, 0.022, 0.006), main, (0, 0.068, 0.095))
    sc.add(uc, plate(0.13 * k, 0.012, 0.008, 0.004, 0.002), glow, (0, 0.025, 0.109))
    if ch is not None:
        sc.add(ch, plate(0.165 * k, 0.052, 0.018, 0.018, 0.005), main, (0, 0.055, -0.126), (0.08, 0, 0))
        sc.add(ch, box(0.08 * k, 0.012, 0.012, 0.002), glow, (0, 0.055, -0.136))


def add_belt(sc, hips, main, trim, glow, tassets=False, tasset_h=0.16, tasset_mat=None):
    sc.add(hips, plate(0.24, 0.036, 0.020, 0.01, 0.004), main, (0, 0.028, -0.118))
    sc.add(hips, plate(0.24, 0.036, 0.020, 0.01, 0.004), main, (0, 0.028, 0.114))
    for s in (-1, 1):
        sc.add(hips, plate(0.022, 0.036, 0.21, 0.008, 0.004), main, (s * 0.158, 0.028, -0.002))
    sc.add(hips, hex_plate(0.038, 0.028, 0.018, 0.004), trim, (0, 0.028, -0.131))
    sc.add(hips, box(0.032, 0.012, 0.01, 0.002), sc.m.team, (0, 0.028, -0.141))   # buckle light shows the team colour
    for x in (-0.08, 0.08):
        sc.add(hips, box(0.012, 0.006, 0.006, 0.001), glow, (x, 0.028, -0.129))
    if tassets:
        for s in (-1, 1):
            sc.add(hips, plate(0.022, tasset_h, 0.125, 0.016, 0.005), tasset_mat if tasset_mat is not None else trim, (s * 0.168, -0.045, 0.0), (0, 0, s * 0.24))
            sc.add(hips, box(0.006, tasset_h * 0.7, 0.008, 0.0015), glow, (s * 0.181, -0.045, -0.055), (0, 0, s * 0.24))


def piece(sc, parent, name, socket, pos=None, rot=None, weapon=False, spin=None, bob=None, swing=None, shadow=True):
    """Separate static mesh (weapon / spinner). spin=(axis_local, deg_per_s), bob=(axis_local, amp_m, hz), swing=(axis_local, deg, hz)"""
    g = sc.group(parent, pos, rot, name=name, target=("piece", name))
    sc.pieces[name] = dict(group=g, socket=socket, weapon=weapon, spin=spin, bob=bob, swing=swing, shadow=shadow)
    return g


def chain(sc, attach, name, socket, pos, n, w0, w1, seg_len, cloth, glow, curve=0.02, tilt=0.12, flare=0.0):
    sc.chains.append(dict(name=name, attach=attach, socket=socket, pos=pos, n=n, w0=w0, w1=w1, seg_len=seg_len, cloth=cloth,
                          glow=glow, curve=curve, tilt=tilt, flare=flare))


# ------------------------------------------------------------------------------------------------------------ class builders
def build(class_id):
    spec = HERO[class_id]
    sc = Scene()
    m = sc.m = Mats(spec)
    sc.pieces, sc.chains = {}, []
    A = sc.get_attach
    sides = ((-1, "left"), (1, "right"))

    if class_id == "kachi":
        glowCyan, glowRed = m.emis("#00E5FF", 1.6), m.emis("#CF151A", 1.55)
        uc = A("upperChest")
        for s, _ in sides:
            sc.add(uc, plate(0.032, 0.016, 0.14, 0.008, 0.003), m.pcwNavy, (s * 0.088, 0.118, -0.01))
            sc.add(uc, box(0.012, 0.008, 0.08, 0.002), glowCyan, (s * 0.088, 0.128, -0.01))
        for s, side in sides:
            add_pauldron(sc, A(side + "UpperArm"), s, m.pcwRed, m.pcwNavy, glowCyan, scale=0.78)
            la = A(side + "LowerArm")
            add_bracer(sc, la, s, m.pcwNavy, m.pcwRed, glowCyan, 0.125, 0.036, 0.041)
            ring = piece(sc, la, "WristRing_" + side[0].upper(), "lowerarm_" + side[0], (s * 0.165, 0, 0), (0, PI / 2, 0), spin=((0, 0, 1), s * 180.0))
            sc.add(ring, torus(0.056, 0.006, 10, 56), glowRed if s > 0 else glowCyan)
            for i in range(3):   # studs make the spin readable
                a = i * 2 * PI / 3
                sc.add(ring, octahedron(0.008), m.trimSilver, (0.056 * math.cos(a), 0.056 * math.sin(a), 0))
            ha = A(side + "Hand")
            gaunt = piece(sc, ha, "StrikeGauntlet_" + side[0].upper(), "weapon_" + side[0], (s * 0.048, 0.004, 0), weapon=True)
            sc.add(gaunt, plate(0.068, 0.026, 0.068, 0.012, 0.004), m.pcwRed, (0, 0.024, 0))
            sc.add(gaunt, plate(0.022, 0.048, 0.072, 0.008, 0.004), m.pcwNavy, (s * 0.042, 0.002, 0))
            sc.add(gaunt, plate(0.05, 0.008, 0.05, 0.006, 0.002), glowCyan, (0, 0.0385, 0))
            for kk in (-1, 0, 1):
                sc.add(gaunt, octahedron(0.0095), glowCyan, (s * 0.056, 0.006, kk * 0.022), None, (1.0, 1.0, 0.8))
            sc.add(gaunt, cylinder(0.045, 0.045, 0.02, 28, True, thickness=0.004), m.pcwNavy, (-s * 0.034, 0.0, 0), (0, 0, PI / 2))
        add_belt(sc, A("hips"), m.pcwNavy, m.pcwRed, glowCyan)
        for s, side in sides:
            add_greave(sc, A(side + "LowerLeg"), s, m.pcwNavy, m.pcwRed, glowCyan)
        sc.weapon_tip = ("StrikeGauntlet_R", (0.056, 0.006, 0.0))

    elif class_id == "ryuji":
        visor, blade = m.emis("#38BDF8", 1.65), m.emis("#E11D48", 1.6)
        hd = A("head")
        sc.add(hd, cylinder(0.114, 0.114, 0.036, 40, True, PI * 0.68, PI * 0.64, thickness=0.004), visor, (0, 0.105, -0.006), energy=True)
        sc.add(hd, cylinder(0.117, 0.117, 0.006, 40, True, PI * 0.66, PI * 0.68, thickness=0.006), m.metal, (0, 0.125, -0.006))
        for s, _ in sides:
            sc.add(hd, plate(0.018, 0.036, 0.072, 0.008, 0.003), m.metal, (s * 0.102, 0.105, -0.042))
            sc.add(hd, box(0.01, 0.012, 0.04, 0.002), m.primary, (s * 0.112, 0.105, -0.042))
        add_harness(sc, A("upperChest"), A("chest"), m.secondary, m.primary, visor)
        sode = sc.group(A("leftUpperArm"), (-0.045, 0.052, 0.0))
        sc.emblem_mount = (sc.group(sode, (0.0, 0.01, 0.0), (0, 0, 0.4)), 1.0)
        for tier in range(3):
            sc.add(sode, plate(0.135 - tier * 0.016, 0.022, 0.145 - tier * 0.012, 0.018, 0.005), m.primary if tier == 1 else m.secondary,
                   (-0.018 - tier * 0.028, 0.024 - tier * 0.032, 0), (0, 0, 0.36 + tier * 0.12))
            sc.add(sode, box(0.11 - tier * 0.016, 0.004, 0.004, 0.001), m.trimGold, (-0.018 - tier * 0.028, 0.012 - tier * 0.032, 0.0735 - tier * 0.006), (0, 0, 0.36 + tier * 0.12))
        sc.add(sode, box(0.11, 0.01, 0.016, 0.002), visor, (-0.018, 0.042, 0), (0, 0, 0.36))
        add_pauldron(sc, A("rightUpperArm"), 1, m.secondary, m.metal, visor, scale=0.85)
        for s, side in sides:
            add_bracer(sc, A(side + "LowerArm"), s, m.secondary, m.primary, visor)
            add_greave(sc, A(side + "LowerLeg"), s, m.secondary, m.primary, visor, ridge=m.primary)
        hp = A("hips")
        add_belt(sc, hp, m.secondary, m.primary, visor, tassets=True, tasset_h=0.13, tasset_mat=m.secondary)
        sc_ = sc.group(hp, (-0.168, -0.01, 0.02), (0.55, 0.2, 0.22))
        sc.add(sc_, plate(0.026, 0.042, 0.82, 0.008, 0.003), m.secondary, (0, 0, 0.22))
        sc.add(sc_, box(0.030, 0.046, 0.045, 0.004), m.primary, (0, 0, -0.17))
        sc.add(sc_, box(0.030, 0.046, 0.048, 0.004), m.trimSilver, (0, 0, 0.61))
        sc.add(sc_, box(0.01, 0.012, 0.66, 0.002), visor, (-0.014, 0, 0.22))
        for z in (-0.05, 0.08):
            sc.add(sc_, box(0.034, 0.05, 0.012, 0.002), m.trimGold, (0, 0, z))
        chain(sc, "hips", "Sash", "pelvis", (0.06, 0.01, 0.115), 3, 0.085, 0.05, 0.13, m.cloth, blade, curve=0.01)
        kat = piece(sc, A("rightHand"), "PlasmaKatana", "weapon_r", (0.055, -0.014, 0.0), (0.08, 0, 0), weapon=True)
        sc.add(kat, cylinder(0.014, 0.016, 0.25, 16), m.secondary, (0, 0, 0.06), (PI / 2, 0, 0))
        for z in (0.0, 0.05, 0.10, 0.15):   # tsuka wrap
            sc.add(kat, torus(0.0155, 0.0028, 6, 24), m.primary, (0, 0, z - 0.02))
        sc.add(kat, cylinder(0.018, 0.018, 0.024, 16), m.primary, (0, 0, 0.19), (PI / 2, 0, 0))
        sc.add(kat, hex_plate(0.042, 0.048, 0.014, 0.003), m.trimSilver, (0, 0, -0.07))
        spine = ribbon([(-0.004, 0), (-0.025, 0), (-0.021, 0.44), (-0.008, 0.86), (0.018, 1.04), (0.006, 0.83), (-0.002, 0.42)], 0.012, 0.002)
        edge = ribbon([(0.012, 0), (-0.005, 0), (-0.003, 0.42), (0.007, 0.83), (0.022, 1.08), (0.025, 0.86), (0.014, 0.44)], 0.006, 0.001)
        edge_mat = m.emis("#38BDF8", 1.72)
        sc.add(kat, spine, m.secondary, (0, 0, -0.078), (-PI / 2, PI / 2, 0))
        sc.add(kat, edge, edge_mat, (0, 0, -0.078), (-PI / 2, PI / 2, 0))
        sc.add(kat, box(0.010, 0.015, 0.50, 0.002), blade, (0, 0.004, -0.35))
        sc.weapon_tip = ("PlasmaKatana", (0.0, -0.022, -1.158))

    elif class_id == "aegis":
        reactor = m.emis("#38BDF8", 1.72)
        hd = A("head")
        sc.add(hd, plate(0.185, 0.042, 0.068, 0.018, 0.006), m.pcwNavy, (0, 0.148, -0.095), (0.14, 0, 0))
        sc.add(hd, plate(0.028, 0.088, 0.145, 0.012, 0.005), m.trimGold, (0, 0.205, -0.032), (-0.14, 0, 0))
        sc.add(hd, plate(0.145, 0.016, 0.02, 0.006, 0.002), reactor, (0, 0.132, -0.12))
        for s, _ in sides:
            sc.add(hd, plate(0.024, 0.092, 0.072, 0.01, 0.004), m.trimGold, (s * 0.106, 0.112, -0.022))
            sc.add(hd, cylinder(0.014, 0.014, 0.01, 20), reactor, (s * 0.119, 0.112, -0.022), (0, 0, PI / 2))
        uc = A("upperChest")
        add_harness(sc, uc, A("chest"), m.pcwNavy, m.trimGold, reactor, heavy=True)
        sc.add(uc, plate(0.24, 0.175, 0.088, 0.028, 0.01), m.pcwNavy, (0, 0.075, 0.135))
        for s, _ in sides:
            sc.add(uc, box(0.048, 0.125, 0.024, 0.006), m.trimGold, (s * 0.075, 0.078, 0.182))
            sc.add(uc, cylinder(0.016, 0.02, 0.05, 20), m.metal, (s * 0.075, 0.0, 0.17))
            sc.add(uc, cylinder(0.014, 0.010, 0.012, 20), reactor, (s * 0.075, -0.03, 0.17))
        for s, side in sides:
            add_pauldron(sc, A(side + "UpperArm"), s, m.pcwNavy, m.trimGold, reactor, scale=1.32, layered=True)
            add_bracer(sc, A(side + "LowerArm"), s, m.pcwNavy, m.trimGold, reactor, len_=0.148)
            add_greave(sc, A(side + "LowerLeg"), s, m.pcwNavy, m.trimGold, reactor)
        add_belt(sc, A("hips"), m.pcwNavy, m.trimGold, reactor, tassets=True, tasset_h=0.17, tasset_mat=m.pcwNavy)
        sh = piece(sc, A("leftLowerArm"), "HexShield", "shield_l", (-0.145, 0.078, 0.078), (-PI * 0.25, -0.25, 0.0), weapon=True)
        sc.add(sh, plate(0.14, 0.075, 0.024, 0.01, 0.003), m.metal, (0, 0, -0.026))
        sc.add(sh, hex_plate(0.30, 0.42, 0.032, 0.014), m.pcwNavy, (0, 0, 0))
        sc.add(sh, hex_plate(0.26, 0.365, 0.038, 0.008), m.trimGold, (0, 0, 0.006))
        sc.add(sh, hex_plate(0.22, 0.315, 0.014, 0.004), m.glowSoft, (0, 0, 0.022), energy=True)
        sc.add(sh, plate(0.048, 0.28, 0.022, 0.01, 0.004), m.pcwRed, (0, 0.01, 0.032), (0, 0, -0.34))
        sc.add(sh, hex_plate(0.054, 0.066, 0.028, 0.005), m.trimGold, (0, 0.01, 0.036))
        sc.add(sh, hex_plate(0.028, 0.035, 0.02, 0.002), reactor, (0, 0.01, 0.048))
        for a in range(6):   # rim studs
            ang = a * PI / 3 + PI / 6
            sc.add(sh, sphere(0.009, 12, 6), m.trimSilver, (0.27 * math.cos(ang), 0.38 * math.sin(ang), 0.024))
        hm = piece(sc, A("rightHand"), "GravityWarhammer", "weapon_r", (0.055, -0.014, 0.0), (0.06, 0, 0), weapon=True)
        sc.add(hm, cylinder(0.02, 0.022, 1.0, 20), m.metal, (0, 0, -0.25), (PI / 2, 0, 0))
        for z in (0.12, 0.17, 0.22):
            sc.add(hm, torus(0.023, 0.003, 6, 24), m.darkJoint, (0, 0, z))
        sc.add(hm, cylinder(0.03, 0.022, 0.075, 20), m.trimGold, (0, 0, 0.24), (PI / 2, 0, 0))
        head = sc.group(hm, (0, 0, -0.75), (0, 0, PI / 2))
        sc.add(head, plate(0.30, 0.175, 0.175, 0.032, 0.01), m.pcwNavy)
        for s in (-1, 1):
            sc.add(head, plate(0.038, 0.20, 0.20, 0.026, 0.008), m.trimGold, (s * 0.155, 0, 0))
            sc.add(head, box(0.014, 0.12, 0.12, 0.003), reactor, (s * 0.178, 0, 0))
        grav = piece(sc, head, "GravityRing", "weapon_r", (0, 0, 0), (0, PI / 2, 0), spin=((0, 1, 0), 110.0), weapon=True)
        sc.add(grav, torus(0.135, 0.011, 10, 64), reactor)
        for i in range(4):
            a = i * PI / 2
            sc.add(grav, octahedron(0.016), m.trimGold, (0.135 * math.cos(a), 0.135 * math.sin(a), 0))
        sc.weapon_tip = ("GravityWarhammer", (0.0, 0.0, -0.84))

    elif class_id == "seraphina":
        pearl, gold = m.armor("#E5EDF5", 0.44, 0.45), m.armor("#EAB308", 0.36, 0.76)
        halo_m = m.emis("#FBBF24", 1.6)
        prismC, prismG = m.emis("#38BDF8", 1.4), m.emis("#FDE047", 1.32)
        hd = A("head")
        sc.add(hd, torus(0.104, 0.008, 10, 56), gold, (0, 0.156, -0.008), (PI * 0.46, 0, 0))
        sc.add(hd, octahedron(0.018), m.glowAccent, (0, 0.165, -0.106), None, (1, 1.3, 1))
        halo = piece(sc, hd, "Halo", "head", (0, 0.285, 0.018), (0.2, 0, 0), spin=((0, 1, 0), 72.0), bob=((0, 1, 0), 0.016, 0.41))
        sc.add(halo, torus(0.138, 0.011, 12, 72), halo_m, rot=(PI / 2, 0, 0))
        sc.add(halo, torus(0.168, 0.005, 8, 72), m.glowAccent, rot=(PI / 2, 0, 0))
        for i in range(6):
            a = i / 6 * 2 * PI
            sc.add(halo, octahedron(0.015), halo_m, (math.cos(a) * 0.152, 0, math.sin(a) * 0.152), None, (1, 1.4, 1))
        uc = A("upperChest")
        add_harness(sc, uc, A("chest"), pearl, gold, m.glowAccent)
        wm = sc.group(uc, (0, 0.088, 0.112))
        sc.add(wm, octahedron(0.04), gold)
        sc.add(wm, torus(0.03, 0.006, 8, 32), gold, rot=(0, 0, 0))
        layers = ((0.62, 0.11, 0.04, 0.42, prismC), (0.50, 0.095, -0.02, 0.12, prismG), (0.38, 0.08, -0.08, -0.22, prismC))
        for s in (-1, 1):
            for i, (ln, h, yo, zt, mat) in enumerate(layers):
                wing = piece(sc, wm, "Wing_%s%d" % ("L" if s < 0 else "R", i), "spine_05", (s * 0.042, yo, 0.014), (0, s * -0.45, s * zt),
                             swing=((0, 1, 0), 9.0, 0.45 + 0.03 * i))
                rib = ribbon([(0, 0), (s * ln * 0.55, h * 0.58), (s * ln, h * 0.18), (s * ln * 0.72, -h * 0.45), (0, -h * 0.35)], 0.007, 0.002)
                sc.add(wing, rib, mat, energy=True)
                sc.add(wing, box(ln * 0.65, 0.009, 0.011, 0.002), gold, (s * ln * 0.34, h * 0.25, 0), (0, 0, s * 0.14))
                sc.add(wing, box(ln * 0.4, 0.006, 0.009, 0.0015), gold, (s * ln * 0.3, -h * 0.12, 0), (0, 0, s * -0.12))
        for s, side in sides:
            add_pauldron(sc, A(side + "UpperArm"), s, pearl, gold, m.glowAccent, scale=0.92)
            add_bracer(sc, A(side + "LowerArm"), s, pearl, gold, m.glowAccent)
            add_greave(sc, A(side + "LowerLeg"), s, pearl, gold, m.glowAccent)
        hp = A("hips")
        add_belt(sc, hp, pearl, gold, m.glowAccent, tassets=True, tasset_h=0.15, tasset_mat=pearl)
        chain(sc, "hips", "Drape", "pelvis", (0, 0.01, 0.118), 3, 0.19, 0.27, 0.16, m.makeCloth("#E4EDF5", 0.62), halo_m, curve=0.045, flare=0.01)
        st = piece(sc, A("rightHand"), "PrismStaff", "weapon_r", (0.055, -0.014, 0.0), (0.06, 0, 0), weapon=True)
        sc.add(st, cylinder(0.014, 0.017, 1.36, 20), pearl, (0, 0, -0.28), (PI / 2, 0, 0))
        for z in (-0.02, 0.04, -0.62):
            sc.add(st, torus(0.017, 0.004, 8, 28), gold, (0, 0, z))
        sc.add(st, cylinder(0.021, 0.021, 0.11, 20), gold, (0, 0, -0.90), (PI / 2, 0, 0))
        sc.add(st, cone(0.022, 0.085, 16), gold, (0, 0, 0.42), (PI / 2, 0, 0))
        sc.add(st, torus(0.092, 0.011, 10, 56, PI * 1.35), gold, (0, 0, -1.04), (0, 0, -PI * 0.18))
        cr = piece(sc, st, "PrismCrystal", "weapon_r", (0, 0, -1.10), None, spin=((0, 0, 1), 115.0), weapon=True)
        sc.add(cr, octahedron(0.065), m.crystal("#E0F2FE", "#38BDF8", 1.4), scale=(0.8, 0.8, 1.45))
        r1 = piece(sc, st, "PrismRing1", "weapon_r", (0, 0, -1.10), (0.6, 0, 0), spin=((1, 0, 0), 103.0), weapon=True)
        sc.add(r1, torus(0.122, 0.007, 8, 64), halo_m)
        r2 = piece(sc, st, "PrismRing2", "weapon_r", (0, 0, -1.10), (0, 0.9, 0), spin=((0, 1, 0), -86.0), weapon=True)
        sc.add(r2, torus(0.15, 0.005, 8, 64), m.glowAccent)
        sc.weapon_tip = ("PrismStaff", (0.0, 0.0, -1.17))

    elif class_id == "vex":
        indigo, violet = m.armor("#1E1B4B", 0.50, 0.48), m.armor("#7C3AED", 0.42, 0.58)
        runeC, runeV = m.emis("#22D3EE", 1.62), m.emis("#A855F7", 1.52)
        hd = A("head")
        sc.add(hd, torus(0.105, 0.01, 10, 56), m.trimGold, (0, 0.158, -0.008), (PI * 0.47, 0, 0))
        for i in (-1, 0, 1):
            h = 0.088 if i == 0 else 0.062
            sc.add(hd, cone(0.013, h, 4), m.trimGold, (i * 0.048, 0.195, -0.095), (-0.14, 0, i * -0.22))
        sc.add(hd, octahedron(0.02), runeC, (0, 0.175, -0.108), None, (1, 1.3, 1))
        uc = A("upperChest")
        add_harness(sc, uc, A("chest"), indigo, violet, runeC)
        col = sc.group(uc, (0, 0.108, 0.085))
        sc.add(col, plate(0.24, 0.14, 0.022, 0.03, 0.005), indigo, (0, 0.055, 0.022), (0.28, 0, 0))
        sc.add(col, plate(0.26, 0.022, 0.026, 0.008, 0.003), m.trimGold, (0, 0.122, 0.042), (0.28, 0, 0))
        sc.add(col, plate(0.2, 0.008, 0.01, 0.003, 0.0015), runeC, (0, 0.09, 0.038), (0.28, 0, 0))
        for s in (-1, 1):
            sc.add(col, plate(0.028, 0.135, 0.11, 0.018, 0.004), violet, (s * 0.125, 0.05, -0.02), (0.12, s * -0.35, s * -0.22))
        for s, side in sides:
            add_pauldron(sc, A(side + "UpperArm"), s, indigo, violet, runeC, scale=1.02)
            la = A(side + "LowerArm")
            add_bracer(sc, la, s, indigo, violet, runeC)
            rr = piece(sc, la, "RuneBracer_" + side[0].upper(), "lowerarm_" + side[0], (s * 0.11, 0, 0), (0, PI / 2, 0), spin=((0, 0, 1), s * 137.0))
            sc.add(rr, torus(0.056, 0.005, 6, 6), runeC if s < 0 else runeV)
            add_greave(sc, A(side + "LowerLeg"), s, indigo, violet, runeC)
        hp = A("hips")
        add_belt(sc, hp, indigo, m.trimGold, runeC)
        coat = m.makeCloth("#1E1B4B", 0.62)
        chain(sc, "hips", "CoatL", "pelvis", (-0.085, 0.01, 0.115), 3, 0.12, 0.16, 0.16, coat, runeC, curve=0.02, flare=0.01)
        chain(sc, "hips", "CoatR", "pelvis", (0.085, 0.01, 0.115), 3, 0.12, 0.16, 0.16, coat, runeC, curve=0.02, flare=0.01)
        gr = piece(sc, A("leftHand"), "AstralGrimoire", "weapon_l", (-0.11, 0.105, -0.045), None, weapon=True,
                   bob=((0, 1, 0), 0.022, 0.45), swing=((0, 1, 0), 14.0, 0.25))
        sc.add(gr, plate(0.135, 0.185, 0.016, 0.01, 0.004), violet, (-0.065, 0, 0.014), (0, 0.42, 0))
        sc.add(gr, plate(0.135, 0.185, 0.016, 0.01, 0.004), violet, (0.065, 0, 0.014), (0, -0.42, 0))
        sc.add(gr, box(0.12, 0.16, 0.007, 0.001), runeC, (-0.056, 0, 0.002), (0, 0.42, 0))
        sc.add(gr, box(0.12, 0.16, 0.007, 0.001), runeC, (0.056, 0, 0.002), (0, -0.42, 0))
        sc.add(gr, cylinder(0.013, 0.013, 0.185, 16), m.trimGold, (0, 0, 0.038))
        for s in (-1, 1):
            sc.add(gr, box(0.02, 0.02, 0.02, 0.003), m.trimGold, (s * 0.12, 0.08, 0.04), (0, -s * 0.42, 0))
        rring = piece(sc, A("leftHand"), "RuneRing", "weapon_l", (-0.11, 0.105, -0.045), None, spin=((0, 0, 1), 97.0), weapon=True)
        sc.add(rring, torus(0.17, 0.007, 8, 72), runeV)
        sc.add(rring, torus(0.205, 0.005, 6, 6), runeC)
        st = piece(sc, A("rightHand"), "StarCoreStaff", "weapon_r", (0.055, -0.014, 0.0), (0.06, 0, 0), weapon=True)
        sc.add(st, cylinder(0.014, 0.018, 1.40, 20), indigo, (0, 0, -0.28), (PI / 2, 0, 0))
        for z in (-0.02, 0.05, -0.6):
            sc.add(st, torus(0.018, 0.004, 8, 28), m.trimGold, (0, 0, z))
        sc.add(st, torus(0.092, 0.013, 10, 56, PI * 1.45), m.trimGold, (0, 0, -1.02), (0, 0, -0.4))
        core = piece(sc, st, "StarCore", "weapon_r", (0, 0, -1.06), None, spin=((0, 1, 0), 109.0), weapon=True)
        sc.add(core, icosphere(0.054, 1), runeC)
        orb = piece(sc, st, "StarOrbit", "weapon_r", (0, 0, -1.06), (PI * 0.35, 0, 0), spin=((0, 0, 1), -126.0), weapon=True)
        sc.add(orb, torus(0.128, 0.006, 8, 64), runeV)
        sc.add(orb, octahedron(0.019), m.trimGold, (0.128, 0, 0))
        sc.add(orb, octahedron(0.015), runeC, (-0.128, 0, 0))
        sc.weapon_tip = ("StarCoreStaff", (0.0, 0.0, -1.12))

    elif class_id == "nova":
        silver, recon, dark = m.armor("#CBD5E1", 0.36, 0.72), m.armor("#1D8FE1", 0.42, 0.56), m.armor("#111C2B", 0.50, 0.52)
        rail, laser = m.emis("#38BDF8", 1.65), m.emis("#F43F5E", 1.65)
        hd = A("head")
        sc.add(hd, torus(0.108, 0.009, 10, 48, PI), silver, (0, 0.135, -0.005))
        for s in (-1, 1):
            sc.add(hd, cylinder(0.024, 0.024, 0.018, 24), recon, (s * 0.105, 0.105, -0.008), (0, 0, PI / 2))
            sc.add(hd, torus(0.02, 0.003, 6, 24), rail, (s * 0.115, 0.105, -0.008), (0, PI / 2, 0))
        mono = sc.group(hd, (0.044, 0.108, -0.114))
        sc.add(mono, hex_plate(0.046, 0.028, 0.006, 0.001), rail, energy=True)
        sc.add(mono, torus(0.024, 0.003, 6, 32), laser, (0, 0, -0.005))
        sc.add(mono, box(0.006, 0.006, 0.06, 0.001), silver, (0.05, 0, 0.03), (0, 0.3, 0))
        uc = A("upperChest")
        add_harness(sc, uc, A("chest"), dark, recon, rail)
        for s in (-1, 1):
            pod = sc.group(uc, (s * 0.118, 0.115, 0.115), (0.30, s * -0.20, s * -0.26))
            sc.add(pod, plate(0.064, 0.118, 0.078, 0.016, 0.005), silver)
            sc.add(pod, cylinder(0.021, 0.026, 0.044, 24), recon, (0, -0.064, 0.014))
            sc.add(pod, cylinder(0.017, 0.011, 0.024, 24), rail, (0, -0.086, 0.016))
            sc.add(pod, box(0.05, 0.006, 0.06, 0.001), rail, (0, 0.03, 0.04))
        for s, side in sides:
            add_pauldron(sc, A(side + "UpperArm"), s, silver, recon, rail, scale=0.90)
            add_bracer(sc, A(side + "LowerArm"), s, dark, silver, rail)
            add_greave(sc, A(side + "LowerLeg"), s, dark, silver, rail, ridge=recon)
        add_belt(sc, A("hips"), dark, silver, laser)
        for s in (-1, 1):   # ammo cells on the belt
            for k in range(3):
                sc.add(A("hips"), cylinder(0.011, 0.011, 0.04, 16), silver, (s * (0.05 + k * 0.03), 0.01, -0.13))
        rf = piece(sc, A("rightHand"), "TwinRailSniper", "weapon_r", (0.055, -0.014, 0.0), None, weapon=True)
        sc.add(rf, plate(0.028, 0.092, 0.034, 0.006, 0.002), dark, (0, -0.008, 0.008), (0.24, 0, 0))
        sc.add(rf, box(0.016, 0.010, 0.055, 0.002), dark, (0, 0.014, -0.032))
        sc.add(rf, plate(0.036, 0.084, 0.26, 0.012, 0.004), dark, (0, 0.048, 0.15))
        sc.add(rf, box(0.040, 0.090, 0.044, 0.006), recon, (0, 0.048, 0.275))
        sc.add(rf, plate(0.052, 0.088, 0.30, 0.014, 0.005), silver, (0, 0.062, -0.11))
        sc.add(rf, box(0.056, 0.020, 0.17, 0.004), recon, (0, 0.098, -0.12))
        sc.add(rf, plate(0.038, 0.026, 0.15, 0.006, 0.002), dark, (0, 0.024, -0.34))
        sc.add(rf, plate(0.022, 0.020, 0.74, 0.005, 0.002), dark, (0, 0.092, -0.60))
        sc.add(rf, plate(0.022, 0.020, 0.74, 0.005, 0.002), dark, (0, 0.036, -0.60))
        coil = m.emis("#38BDF8", 1.72)
        sc.add(rf, box(0.014, 0.022, 0.70, 0.002), coil, (0, 0.064, -0.59))
        for i in range(6):
            sc.add(rf, box(0.032, 0.070, 0.022, 0.004), silver if i % 2 == 0 else recon, (0, 0.064, -(0.33 + i * 0.105)))
        sc.add(rf, box(0.018, 0.026, 0.020, 0.003), silver, (0, 0.116, -0.09))
        sc.add(rf, box(0.018, 0.026, 0.020, 0.003), silver, (0, 0.116, -0.19))
        sc.add(rf, cylinder(0.019, 0.023, 0.23, 24), dark, (0, 0.136, -0.14), (PI / 2, 0, 0))
        sc.add(rf, cylinder(0.017, 0.017, 0.014, 24), laser, (0, 0.136, -0.258), (PI / 2, 0, 0))
        sc.add(rf, torus(0.021, 0.0025, 6, 24), silver, (0, 0.136, -0.03))
        sc.add(rf, box(0.03, 0.012, 0.03, 0.002), laser, (0, 0.064, -0.975))
        sc.weapon_tip = ("TwinRailSniper", (0.0, 0.064, -0.97))

    elif class_id == "kage":
        obs, voidp = m.armor("#18181B", 0.48, 0.52), m.armor("#7E22CE", 0.42, 0.56)
        scarf, cglow, vglow = m.makeCloth("#B91C1C", 0.62), m.emis("#EF4444", 1.68), m.emis("#A855F7", 1.6)
        hd = A("head")
        sc.add(hd, cylinder(0.108, 0.094, 0.056, 40, True, PI * 0.66, PI * 0.68, thickness=0.005), obs, (0, 0.058, -0.008))
        sc.add(hd, hex_plate(0.03, 0.028, 0.016, 0.004), voidp, (0, 0.058, -0.108))
        sc.add(hd, box(0.032, 0.007, 0.008, 0.0015), cglow, (0, 0.058, -0.118))
        for s in (-1, 1):
            sc.add(hd, box(0.004, 0.03, 0.006, 0.001), cglow, (s * 0.06, 0.058, -0.096), (0, s * 0.5, 0))
        sc.add(hd, plate(0.095, 0.022, 0.012, 0.006, 0.002), voidp, (0, 0.158, -0.106))
        sc.add(hd, cylinder(0.112, 0.112, 0.016, 48, True, PI * 0.5, PI * 1.0, thickness=0.004), scarf, (0, 0.158, 0.0))
        uc = A("upperChest")
        add_harness(sc, uc, A("chest"), obs, voidp, cglow)
        sc.add(uc, torus(0.088, 0.026, 14, 56), scarf, (0, 0.132, 0.018), (PI / 2 + 0.16, 0, 0))
        chain(sc, "upperChest", "ScarfA", "spine_05", (-0.048, 0.11, 0.112), 4, 0.068, 0.034, 0.155, scarf, cglow, curve=0.006, tilt=0.18)
        chain(sc, "upperChest", "ScarfB", "spine_05", (0.048, 0.10, 0.116), 4, 0.056, 0.026, 0.142, scarf, cglow, curve=0.006, tilt=0.22)
        for s, side in sides:
            add_pauldron(sc, A(side + "UpperArm"), s, obs, voidp, vglow, scale=0.94)
            add_bracer(sc, A(side + "LowerArm"), s, obs, voidp, cglow)
            add_greave(sc, A(side + "LowerLeg"), s, obs, voidp, cglow)
        hp = A("hips")
        add_belt(sc, hp, obs, voidp, cglow)
        for k in range(4):   # kunai on the belt
            g = sc.group(hp, (0.07 + k * 0.022, -0.02, 0.122), (0.2, 0, 0.15))
            sc.add(g, cone(0.008, 0.07, 4), obs, (0, -0.03, 0), (PI, 0, 0))
            sc.add(g, torus(0.006, 0.0018, 6, 16), cglow, (0, 0.012, 0), (PI / 2, 0, 0))
        for s, side in sides:
            dg = piece(sc, A(side + "Hand"), "VoidDagger_" + side[0].upper(), "weapon_" + side[0], (s * 0.055, -0.014, 0.0), None, weapon=True)
            sc.add(dg, cylinder(0.013, 0.014, 0.16, 16), obs, (0, 0, -0.01), (PI / 2, 0, 0))
            sc.add(dg, torus(0.026, 0.006, 8, 32), vglow, (0, 0, -0.105), (0, PI / 2, 0))
            sc.add(dg, plate(0.022, 0.072, 0.018, 0.006, 0.002), voidp, (0, 0, 0.075))
            bl = ribbon([(0.0, 0.0), (0.036, 0.04), (0.052, 0.24), (0.028, 0.44), (-0.035, 0.56), (-0.005, 0.36), (0.008, 0.16)], 0.01, 0.002)
            ed = ribbon([(0.034, 0.04), (0.056, 0.25), (0.034, 0.45), (-0.042, 0.58), (-0.022, 0.44), (0.038, 0.24)], 0.006, 0.001)
            sc.add(dg, bl, obs, (0, 0, 0.08), (PI / 2, 0, 0))
            sc.add(dg, ed, vglow, (0, 0, 0.08), (PI / 2, 0, 0))
            sc.add(dg, box(0.012, 0.01, 0.28, 0.002), cglow, (0, 0.014, 0.24))
        sc.weapon_tip = ("VoidDagger_R", (-0.035, 0.0, 0.66))

    elif class_id == "freya":
        gnavy, fwhite = m.armor("#0C4A6E", 0.44, 0.56), m.armor("#DCEBF5", 0.42, 0.48)
        ice, icore = m.crystal("#67E8F9", "#06B6D4", 1.15), m.emis("#38BDF8", 1.6)
        hd = A("head")
        tia = sc.group(hd, (0, 0.162, -0.018))
        sc.add(tia, torus(0.102, 0.009, 10, 56), m.trimSilver, rot=(PI * 0.48, 0, 0))
        for x, z, h, r, rz in ((0, -0.095, 0.12, 0.02, 0), (-0.054, -0.078, 0.088, 0.017, 0.26), (0.054, -0.078, 0.088, 0.017, -0.26),
                               (-0.092, -0.032, 0.07, 0.015, 0.42), (0.092, -0.032, 0.07, 0.015, -0.42)):
            sc.add(tia, cone(r, h, 5), ice, (x, h * 0.44, z), (-0.14, 0, rz), smooth_angle=5.0)
        uc = A("upperChest")
        add_harness(sc, uc, A("chest"), gnavy, fwhite, icore)
        orbit = piece(sc, uc, "IceShardOrbit", "spine_05", (0, 0.08, 0.01), None, spin=((0, 1, 0), 66.0), bob=((0, 1, 0), 0.02, 0.41))
        for i in range(4):
            a = i / 4 * 2 * PI
            sc.add(orbit, octahedron(0.044), ice, (math.cos(a) * 0.34, 0.04, math.sin(a) * 0.28), (0, a, 0), (0.62, 1.75, 0.62), smooth_angle=5.0)
        for s, side in sides:
            ua = A(side + "UpperArm")
            add_pauldron(sc, ua, s, fwhite, gnavy, icore, scale=1.0)
            sc.add(ua, cone(0.044, 0.145, 5), ice, (s * 0.052, 0.092, 0), (0, 0, s * -0.58), smooth_angle=5.0)
            sc.add(ua, cone(0.028, 0.09, 5), ice, (s * 0.03, 0.08, 0.04), (0.3, 0, s * -0.3), smooth_angle=5.0)
            add_bracer(sc, A(side + "LowerArm"), s, gnavy, fwhite, icore)
            add_greave(sc, A(side + "LowerLeg"), s, gnavy, fwhite, icore)
        hp = A("hips")
        add_belt(sc, hp, gnavy, fwhite, icore, tassets=True, tasset_h=0.14, tasset_mat=fwhite)
        chain(sc, "hips", "FrostCloak", "pelvis", (0, 0.01, 0.118), 3, 0.20, 0.29, 0.16, m.makeCloth("#0C4A6E", 0.60), icore, curve=0.05, flare=0.012)
        hb = piece(sc, A("rightHand"), "FrostHalberd", "weapon_r", (0.055, -0.014, 0.0), (0.06, 0, 0), weapon=True)
        sc.add(hb, cylinder(0.015, 0.017, 1.50, 20), gnavy, (0, 0, -0.34), (PI / 2, 0, 0))
        for z in (-0.05, 0.03, -0.75):
            sc.add(hb, torus(0.0175, 0.004, 8, 28), m.trimSilver, (0, 0, z))
        sc.add(hb, cone(0.025, 0.10, 12), m.trimSilver, (0, 0, 0.44), (PI / 2, 0, 0))
        sc.add(hb, cone(0.040, 0.25, 5), ice, (0, 0, -1.20), (-PI / 2, 0, 0), smooth_angle=5.0)
        axe = ribbon([(0.01, -0.02), (0.14, -0.08), (0.24, 0.04), (0.21, 0.24), (0.09, 0.32), (0.01, 0.22)], 0.018, 0.005)
        sc.add(hb, axe, ice, (0, 0, -1.02), (-PI / 2, PI / 2, 0), smooth_angle=5.0)
        sc.add(hb, cone(0.025, 0.145, 5), m.trimSilver, (0, 0.082, -0.94))
        sc.add(hb, octahedron(0.035), icore, (0, 0, -0.94))
        sc.weapon_tip = ("FrostHalberd", (0.0, 0.0, -1.325))

    elif class_id == "ignis":
        obs, iron = m.armor("#27140E", 0.52, 0.52), m.armor("#3B1F16", 0.46, 0.64)
        mo, mg = m.emis("#F97316", 1.72), m.emis("#FACC15", 1.76)
        hd = A("head")
        sc.add(hd, plate(0.165, 0.032, 0.045, 0.012, 0.004), obs, (0, 0.155, -0.098), (0.12, 0, 0))
        for s in (-1, 1):
            sc.add(hd, cone(0.022, 0.145, 16), iron, (s * 0.095, 0.195, -0.045), (-0.32, 0, s * -0.58))
            sc.add(hd, cone(0.012, 0.065, 12), mg, (s * 0.132, 0.245, -0.068), (-0.28, 0, s * -0.42))
            sc.add(hd, torus(0.021, 0.004, 6, 24), mo, (s * 0.088, 0.183, -0.042), (PI / 2 - 0.32, 0, s * -0.58))
        sc.add(hd, octahedron(0.022), mo, (0, 0.165, -0.118), None, (1, 1.3, 1))
        uc = A("upperChest")
        add_harness(sc, uc, A("chest"), obs, iron, mo, heavy=True)
        for s in (-1, 1):
            sc.add(uc, box(0.095, 0.014, 0.014, 0.003), mg, (s * 0.068, 0.088, -0.152), (0, 0, s * -0.45))
            sc.add(uc, cylinder(0.024, 0.032, 0.10, 20), obs, (s * 0.072, 0.148, 0.122), (0.28, 0, s * -0.22))
            sc.add(uc, sphere(0.022, 20, 10), mo, (s * 0.082, 0.195, 0.136))
        for s, side in sides:
            ua = A(side + "UpperArm")
            add_pauldron(sc, ua, s, obs, iron, mo, scale=1.24, layered=True)
            sc.add(ua, cone(0.032, 0.195, 18), iron, (s * 0.072, 0.145, 0), (0, 0, s * -0.52))
            sc.add(ua, cone(0.018, 0.105, 14), mg, (s * 0.108, 0.222, 0), (0, 0, s * -0.24))
            add_bracer(sc, A(side + "LowerArm"), s, obs, iron, mo, len_=0.146)
            add_greave(sc, A(side + "LowerLeg"), s, obs, iron, mo)
        add_belt(sc, A("hips"), obs, iron, mg, tassets=True, tasset_h=0.16, tasset_mat=obs)
        sw = piece(sc, A("rightHand"), "MagmaGreatsword", "weapon_r", (0.055, -0.014, 0.0), (0.06, 0, 0), weapon=True)
        sc.add(sw, cylinder(0.019, 0.021, 0.32, 16), obs, (0, 0, 0.08), (PI / 2, 0, 0))
        for z in (0.0, 0.06, 0.12, 0.18):
            sc.add(sw, torus(0.0205, 0.003, 6, 24), iron, (0, 0, z))
        sc.add(sw, octahedron(0.036), mo, (0, 0, 0.255), None, (1, 1, 1.3))
        bl = sc.group(sw, None, (0, 0, PI / 2))
        sc.add(bl, plate(0.24, 0.052, 0.044, 0.014, 0.005), iron, (0, 0, -0.095))
        for s in (-1, 1):
            sc.add(bl, cone(0.024, 0.105, 12), obs, (s * 0.135, 0, -0.14), (-0.75, 0, s * -0.78))
        outer = ribbon([(-0.08, 0), (0.08, 0), (0.092, 0.35), (0.068, 0.52), (0.082, 0.80), (0, 1.12), (-0.082, 0.80), (-0.068, 0.52), (-0.092, 0.35)], 0.02, 0.005)
        corev = ribbon([(-0.026, 0.04), (0.026, 0.04), (0.034, 0.40), (0.022, 0.78), (0, 1.02), (-0.022, 0.78), (-0.034, 0.40)], 0.026, 0.002)
        sc.add(bl, outer, obs, (0, 0, -0.115), (-PI / 2, 0, 0))
        sc.add(bl, corev, mo, (0, 0, -0.115), (-PI / 2, 0, 0))
        sc.add(bl, box(0.022, 0.03, 0.84, 0.003), mg, (0, 0, -0.56))
        sc.weapon_tip = ("MagmaGreatsword", (0.0, 0.0, -1.235))

    elif class_id == "titan":
        slate, steel = m.armor("#1E293B", 0.42, 0.66), m.armor("#334155", 0.36, 0.76)
        jade, gold = m.armor("#065F46", 0.40, 0.58), m.armor("#D97706", 0.34, 0.78)
        emGlow, ambGlow = m.emis("#10B981", 1.78), m.emis("#F59E0B", 1.65)
        hd = A("head")
        # Angular Juggernaut battle-helm with glowing emerald brow visor, low chin respirator & twin crest fins
        sc.add(hd, plate(0.19, 0.044, 0.072, 0.018, 0.006), slate, (0, 0.156, -0.094), (0.12, 0, 0))
        sc.add(hd, plate(0.16, 0.018, 0.024, 0.006, 0.002), emGlow, (0, 0.135, -0.122))
        sc.add(hd, plate(0.105, 0.026, 0.034, 0.010, 0.004), steel, (0, 0.022, -0.098), (-0.22, 0, 0))
        sc.add(hd, box(0.048, 0.007, 0.010, 0.002), ambGlow, (0, 0.022, -0.114))
        for s in (-1, 1):
            sc.add(hd, plate(0.024, 0.098, 0.088, 0.012, 0.004), jade, (s * 0.112, 0.112, -0.024))
            sc.add(hd, plate(0.020, 0.078, 0.138, 0.010, 0.004), gold, (s * 0.048, 0.205, -0.025), (-0.12, 0, s * -0.12))
            sc.add(hd, cylinder(0.015, 0.015, 0.014, 20), emGlow, (s * 0.126, 0.112, -0.024), (0, 0, PI / 2))
        uc = A("upperChest")
        add_harness(sc, uc, A("chest"), slate, gold, emGlow, heavy=True)
        # Twin Back-Mounted Seismic Hydraulic Capacitor Reactors + Spinning Turbine
        bp = sc.group(uc, (0, 0.078, 0.148))
        sc.add(bp, plate(0.27, 0.21, 0.096, 0.028, 0.01), slate)
        for s in (-1, 1):
            sc.add(bp, cylinder(0.036, 0.040, 0.24, 24), steel, (s * 0.095, 0.035, 0.042))
            sc.add(bp, cylinder(0.024, 0.024, 0.17, 20), emGlow, (s * 0.095, 0.035, 0.068))
            sc.add(bp, torus(0.042, 0.007, 8, 32), gold, (s * 0.095, 0.11, 0.042), (PI / 2, 0, 0))
            sc.add(bp, torus(0.042, 0.007, 8, 32), gold, (s * 0.095, -0.04, 0.042), (PI / 2, 0, 0))
            sc.add(bp, cylinder(0.018, 0.024, 0.08, 16), gold, (s * 0.095, 0.185, 0.028), (0.28, 0, s * -0.18))
            sc.add(bp, sphere(0.019, 16, 8), ambGlow, (s * 0.104, 0.228, 0.040))
        turb = piece(sc, bp, "SeismicTurbine", "back", (0, 0.02, 0.064), None, spin=((0, 0, 1), 165.0))
        sc.add(turb, torus(0.056, 0.009, 10, 40), gold)
        sc.add(turb, octahedron(0.028), emGlow)
        for i in range(4):
            a = i * PI / 2
            sc.add(turb, box(0.016, 0.048, 0.012, 0.002), emGlow, (0.042 * math.cos(a), 0.042 * math.sin(a), 0), (0, 0, a))
        # Massive Mechanical Arms: Triple-Layered Piston Pauldrons + Heavy Hydraulic Bracers + Oversized Dual Power-Fists
        for s, side in sides:
            ua = A(side + "UpperArm")
            add_pauldron(sc, ua, s, jade, gold, emGlow, scale=1.38, layered=True)
            # Hydraulic piston shock-struts mounted above each pauldron
            sc.add(ua, cylinder(0.018, 0.020, 0.13, 18), steel, (s * 0.072, 0.125, -0.025), (0.15, 0, s * -0.45))
            sc.add(ua, cylinder(0.012, 0.012, 0.10, 16), ambGlow, (s * 0.092, 0.165, -0.025), (0.15, 0, s * -0.45))
            la = A(side + "LowerArm")
            add_bracer(sc, la, s, slate, gold, emGlow, len_=0.168, rWrist=0.048, rElbow=0.056)
            # External dual hydraulic actuator rods hugging the armored forearm
            for zoff in (-0.048, 0.048):
                sc.add(la, cylinder(0.012, 0.012, 0.165, 16), gold, (s * 0.105, 0.018, zoff), (0, 0, PI / 2))
                sc.add(la, cylinder(0.008, 0.008, 0.105, 12), emGlow, (s * 0.155, 0.018, zoff), (0, 0, PI / 2))
            # Spinning Kinetic Wrist Gyro-Ring
            gy = piece(sc, la, "PistonGyro_" + side[0].upper(), "lowerarm_" + side[0], (s * 0.175, 0, 0), (0, PI / 2, 0),
                       spin=((0, 0, 1), s * 220.0))
            sc.add(gy, torus(0.076, 0.009, 10, 48), emGlow if s > 0 else ambGlow)
            for k in range(4):
                ang = k * PI / 2
                sc.add(gy, box(0.018, 0.018, 0.022, 0.003), gold, (0.078 * math.cos(ang), 0.078 * math.sin(ang), 0))
            # Oversized Hydraulic Seismic Power-Fist (Dual-Armed Melee Weapon!)
            ha = A(side + "Hand")
            pf = piece(sc, ha, "PistonGauntlet_" + side[0].upper(), "weapon_" + side[0], (s * 0.062, 0.002, 0), weapon=True)
            # Heavy armored fist chassis block + outer slam shield
            sc.add(pf, plate(0.155, 0.125, 0.145, 0.026, 0.008), slate, (s * 0.055, 0.012, 0))
            sc.add(pf, plate(0.135, 0.032, 0.135, 0.018, 0.006), jade, (s * 0.052, 0.080, 0))
            sc.add(pf, plate(0.042, 0.138, 0.158, 0.018, 0.006), gold, (s * 0.138, 0.010, 0))
            # Glowing emerald seismic core on top of gauntlet + forearm cuff ring
            sc.add(pf, hex_plate(0.068, 0.058, 0.022, 0.005), emGlow, (s * 0.048, 0.098, 0), (PI / 2, 0, 0))
            sc.add(pf, cylinder(0.066, 0.072, 0.045, 28, True, thickness=0.008), steel, (-s * 0.042, 0.005, 0), (0, 0, PI / 2))
            # 4 Heavy Spiked Hydraulic Impact Knuckle Rams on the striking face
            for kz in (-0.048, -0.016, 0.016, 0.048):
                sc.add(pf, cylinder(0.015, 0.011, 0.052, 14), gold, (s * 0.172, 0.014, kz), (0, 0, s * -PI / 2))
                sc.add(pf, octahedron(0.016), emGlow, (s * 0.200, 0.014, kz), None, (1.3, 1.0, 0.9))
            # Twin side piston cylinders powering each fist
            for pz in (-0.076, 0.076):
                sc.add(pf, cylinder(0.018, 0.018, 0.13, 16), steel, (s * 0.038, 0.028, pz), (0, 0, PI / 2))
                sc.add(pf, cylinder(0.011, 0.011, 0.085, 14), ambGlow, (s * 0.105, 0.028, pz), (0, 0, PI / 2))
            add_greave(sc, A(side + "LowerLeg"), s, slate, gold, emGlow, ridge=jade)
        add_belt(sc, A("hips"), slate, gold, emGlow, tassets=True, tasset_h=0.18, tasset_mat=jade)
        sc.weapon_tip = ("PistonGauntlet_R", (0.21, 0.014, 0.0))

    elif class_id == "brutus":
        iron, burg = m.armor("#271019", 0.46, 0.64), m.armor("#881337", 0.42, 0.56)
        brass, darkSt = m.armor("#D97706", 0.34, 0.80), m.armor("#18181B", 0.50, 0.58)
        crimGlow, goldGlow = m.emis("#FF2E63", 1.82), m.emis("#F59E0B", 1.68)
        hd = A("head")
        # Fierce Horned Gladiator Executioner Helm + Sweeping Bull Horns + Crimson Slit Visor
        sc.add(hd, plate(0.185, 0.044, 0.070, 0.016, 0.005), iron, (0, 0.150, -0.095), (0.14, 0, 0))
        sc.add(hd, plate(0.148, 0.016, 0.022, 0.006, 0.002), crimGlow, (0, 0.125, -0.122))
        sc.add(hd, plate(0.026, 0.095, 0.158, 0.012, 0.005), burg, (0, 0.210, -0.028), (-0.16, 0, 0))
        sc.add(hd, box(0.010, 0.020, 0.132, 0.002), crimGlow, (0, 0.258, -0.028), (-0.16, 0, 0))
        for s in (-1, 1):
            sc.add(hd, plate(0.026, 0.088, 0.072, 0.010, 0.004), brass, (s * 0.108, 0.092, -0.032))
            # Sweeping seamless double-segmented gladiator war-horns
            sc.add(hd, cone(0.026, 0.135, 16), darkSt, (s * 0.098, 0.184, -0.038), (-0.22, 0, s * -0.72))
            sc.add(hd, torus(0.024, 0.005, 8, 24), crimGlow, (s * 0.088, 0.172, -0.035), (PI / 2 - 0.22, 0, s * -0.72))
            sc.add(hd, torus(0.018, 0.0045, 8, 24), brass, (s * 0.136, 0.215, -0.052), (PI / 2 - 0.30, 0, s * -0.45))
            sc.add(hd, cone(0.017, 0.115, 14), brass, (s * 0.150, 0.258, -0.068), (-0.34, 0, s * -0.18))
        uc = A("upperChest")
        add_harness(sc, uc, A("chest"), iron, brass, crimGlow, heavy=True)
        # Glowing crimson X-slash berserker chest core vents
        for s in (-1, 1):
            sc.add(uc, box(0.115, 0.014, 0.014, 0.003), crimGlow, (s * 0.055, 0.072, -0.154), (0, 0, s * -0.52))
            sc.add(uc, box(0.052, 0.13, 0.026, 0.006), brass, (s * 0.076, 0.078, 0.145))
        # Flowing Tattered Gladiator War-Cape (cloth chain)
        chain(sc, "upperChest", "WarCape", "spine_05", (0, 0.095, 0.125), 4, 0.24, 0.34, 0.175,
              m.makeCloth("#6B0F26", 0.64), crimGlow, curve=0.045, tilt=0.14, flare=0.018)
        # Asymmetrical Gladiator Arms: Colossal Spiked Left Pauldron + Agile Right Berserker Pauldron
        ua_l = A("leftUpperArm")
        add_pauldron(sc, ua_l, -1, burg, brass, crimGlow, scale=1.42, layered=True)
        for sp_y, sp_z, rz in ((0.145, 0.0, 0.56), (0.125, -0.058, 0.72), (0.125, 0.058, 0.72)):
            sc.add(ua_l, cone(0.026, 0.165, 14), darkSt, (-0.088, sp_y, sp_z), (0, 0, rz))
            sc.add(ua_l, cone(0.012, 0.068, 10), crimGlow, (-0.128, sp_y + 0.055, sp_z), (0, 0, rz))
        ua_r = A("rightUpperArm")
        add_pauldron(sc, ua_r, 1, iron, brass, goldGlow, scale=1.18, layered=True)
        sc.add(ua_r, cone(0.024, 0.135, 14), brass, (0.076, 0.130, 0), (0, 0, -0.58))
        for s, side in sides:
            add_bracer(sc, A(side + "LowerArm"), s, iron, brass, crimGlow, len_=0.155, rWrist=0.042, rElbow=0.048)
            add_greave(sc, A(side + "LowerLeg"), s, iron, brass, crimGlow, ridge=burg)
        add_belt(sc, A("hips"), iron, brass, crimGlow, tassets=True, tasset_h=0.175, tasset_mat=burg)
        # Left Arm Melee Weapon: Spiked Gladiator Ripper Claw-Vambrace
        claw = piece(sc, A("leftHand"), "RipperClaw_L", "weapon_l", (-0.055, -0.008, 0.0), None, weapon=True)
        sc.add(claw, plate(0.115, 0.048, 0.125, 0.018, 0.005), iron, (-0.025, 0.038, 0))
        sc.add(claw, plate(0.095, 0.024, 0.105, 0.012, 0.004), brass, (-0.025, 0.064, 0))
        sc.add(claw, hex_plate(0.036, 0.042, 0.018, 0.004), crimGlow, (-0.025, 0.078, 0), (PI / 2, 0, 0))
        for cz in (-0.042, 0.0, 0.042):
            c_blade = ribbon([(0.0, 0.0), (0.028, 0.04), (0.032, 0.22), (0.008, 0.36), (-0.012, 0.24), (-0.004, 0.06)], 0.010, 0.002)
            sc.add(claw, c_blade, darkSt, (-0.078, 0.036, cz), (0, 0, PI / 2))
            sc.add(claw, box(0.28, 0.008, 0.008, 0.0015), crimGlow, (-0.21, 0.044, cz))
        # Right Arm Melee Weapon: Colossal Double-Bladed Plasma Executioner Greataxe + Spinning Saw-Core Rotor
        axe = piece(sc, A("rightHand"), "ExecutionerGreataxe", "weapon_r", (0.055, -0.014, 0.0), (0.06, 0, 0), weapon=True)
        # Thick 1.48m forged war-haft + brass grip rings + spiked pommel
        sc.add(axe, cylinder(0.021, 0.024, 1.48, 20), darkSt, (0, 0, -0.38), (PI / 2, 0, 0))
        for z in (0.14, 0.05, -0.04, -0.68, -0.96):
            sc.add(axe, torus(0.025, 0.005, 8, 24), brass, (0, 0, z))
        sc.add(axe, cone(0.034, 0.11, 12), brass, (0, 0, 0.40), (PI / 2, 0, 0))
        sc.add(axe, cone(0.038, 0.22, 10), crimGlow, (0, 0, -1.22), (-PI / 2, 0, 0))
        # Heavy Axe Head oriented vertically in the swing plane (matches Ignis/Freya cleave alignment!)
        ahead = sc.group(axe, (0, 0, -0.88), (0, 0, PI / 2))
        sc.add(ahead, plate(0.11, 0.092, 0.24, 0.020, 0.006), iron, (0, 0, 0))
        sc.add(ahead, plate(0.088, 0.104, 0.18, 0.014, 0.005), brass, (0, 0, 0))
        # Symmetrical Twin Sweeping Crescent Executioner Blades (both sides of haft!)
        blade_shape = [(0.04, -0.10), (0.18, -0.22), (0.29, -0.14), (0.33, 0.02), (0.28, 0.18), (0.16, 0.26), (0.04, 0.12)]
        edge_shape  = [(0.17, -0.22), (0.30, -0.15), (0.355, 0.02), (0.30, 0.19), (0.15, 0.27), (0.14, 0.21), (0.26, 0.14), (0.295, 0.02), (0.255, -0.11), (0.15, -0.17)]
        for s in (-1, 1):
            b_pts = [(s * x, y) for x, y in blade_shape]
            e_pts = [(s * x, y) for x, y in edge_shape]
            sc.add(ahead, ribbon(b_pts, 0.024, 0.005), iron, (0, 0, 0), (-PI / 2, 0, 0))
            sc.add(ahead, ribbon(e_pts, 0.012, 0.002), crimGlow, (0, 0, 0), (-PI / 2, 0, 0))
            sc.add(ahead, box(0.16, 0.032, 0.022, 0.004), goldGlow, (s * 0.145, 0, 0))
        # Spinning Plasma Saw-Core Rotor embedded in the center of the Executioner Axe Head!
        rotor = piece(sc, ahead, "AxeCoreRotor", "weapon_r", (0, 0, 0), (PI / 2, 0, 0), spin=((0, 0, 1), 240.0), weapon=True)
        sc.add(rotor, torus(0.085, 0.012, 10, 48), crimGlow)
        sc.add(rotor, octahedron(0.038), goldGlow)
        for i in range(6):
            ang = i * PI / 3
            sc.add(rotor, cone(0.016, 0.045, 6), brass, (0.095 * math.cos(ang), 0.095 * math.sin(ang), 0), (0, 0, ang - PI / 2))
        sc.weapon_tip = ("ExecutionerGreataxe", (0.0, 0.0, -1.28))

    else:  # volt
        tnavy, tsteel = m.armor("#0C304A", 0.42, 0.58), m.armor("#1E4E70", 0.38, 0.68)
        cyan, pcb = m.emis("#00E5FF", 1.62), m.emis("#22C55E", 1.52)
        hd = A("head")
        sc.add(hd, cylinder(0.116, 0.116, 0.048, 40, True, PI * 0.64, PI * 0.72, thickness=0.004), cyan, (0, 0.108, -0.006), energy=True)
        sc.add(hd, torus(0.108, 0.008, 10, 48, PI), tsteel, (0, 0.14, -0.005))
        sc.add(hd, box(0.02, 0.068, 0.044, 0.004), tsteel, (-0.106, 0.116, -0.012))
        sc.add(hd, box(0.024, 0.015, 0.015, 0.002), pcb, (-0.11, 0.132, -0.024))
        sc.add(hd, cylinder(0.003, 0.003, 0.09, 8), m.trimSilver, (-0.112, 0.19, -0.012), (0, 0, 0.12))
        uc = A("upperChest")
        add_harness(sc, uc, A("chest"), tnavy, tsteel, cyan)
        sc.add(uc, box(0.10, 0.012, 0.012, 0.002), pcb, (0, 0.092, -0.152))
        bp = sc.group(uc, (0, 0.068, 0.125))
        sc.add(bp, plate(0.22, 0.20, 0.088, 0.022, 0.007), tnavy)
        for i in (-1, 0, 1):
            sc.add(bp, box(0.013, 0.14, 0.013, 0.002), cyan if i == 0 else pcb, (i * 0.052, 0, 0.048))
        for i in range(4):   # PCB traces
            sc.add(bp, box(0.035, 0.005, 0.004, 0.001), pcb, (0.026 + (i % 2) * 0.05 - 0.05, -0.06 + i * 0.035, 0.046))
        for s in (-1, 1):
            sc.add(bp, cylinder(0.006, 0.008, 0.20, 10), m.trimSilver, (s * 0.085, 0.17, 0.01), (0.12, 0, s * -0.08))
            sc.add(bp, sphere(0.013, 16, 8), cyan if s == 1 else pcb, (s * 0.094, 0.27, 0.022))
        dr = piece(sc, uc, "MicroDrone", "drone", (0.32, 0.34, 0.02), None, bob=((0, 1, 0), 0.04, 0.52), swing=((0, 1, 0), 18.0, 0.18))
        sc.add(dr, icosphere(0.065, 1), tnavy, smooth_angle=60.0)
        sc.add(dr, cylinder(0.030, 0.034, 0.024, 24), cyan, (0, 0, -0.058), (PI / 2, 0, 0))
        gy = piece(sc, uc, "DroneGyro", "drone", (0.32, 0.34, 0.02), None, spin=((0, 1, 0), 183.0), bob=((0, 1, 0), 0.04, 0.52))
        sc.add(gy, torus(0.10, 0.009, 10, 56), cyan, rot=(PI / 2, 0, 0))
        for s in (-1, 1):
            sc.add(gy, plate(0.052, 0.015, 0.038, 0.005, 0.002), tsteel, (s * 0.12, 0, 0))
            sc.add(gy, box(0.015, 0.011, 0.022, 0.002), pcb, (s * 0.148, 0, 0))
        for s, side in sides:
            add_pauldron(sc, A(side + "UpperArm"), s, tnavy, tsteel, cyan, scale=1.0)
            add_bracer(sc, A(side + "LowerArm"), s, tnavy, tsteel, pcb)
            add_greave(sc, A(side + "LowerLeg"), s, tnavy, tsteel, cyan)
        add_belt(sc, A("hips"), tnavy, tsteel, pcb)
        cn = piece(sc, A("rightHand"), "PulseDroneCannon", "weapon_r", (0.055, -0.014, 0.0), None, weapon=True)
        sc.add(cn, plate(0.028, 0.090, 0.036, 0.006, 0.002), tnavy, (0, -0.006, 0.008), (0.20, 0, 0))
        sc.add(cn, plate(0.036, 0.028, 0.11, 0.006, 0.002), tsteel, (0, 0.024, -0.24))
        sc.add(cn, plate(0.084, 0.110, 0.34, 0.02, 0.006), tnavy, (0, 0.068, -0.13))
        sc.add(cn, plate(0.090, 0.042, 0.21, 0.012, 0.004), tsteel, (0, 0.114, -0.10))
        sc.add(cn, cylinder(0.030, 0.026, 0.33, 28), cyan, (0, 0.068, -0.40), (PI / 2, 0, 0))
        sc.add(cn, box(0.026, 0.022, 0.13, 0.003), pcb, (0, 0.138, -0.14))
        for s in (-1, 1):
            sc.add(cn, box(0.004, 0.05, 0.2, 0.001), pcb, (s * 0.043, 0.068, -0.13))
        for i in range(3):
            rg = piece(sc, cn, "CannonRing%d" % i, "weapon_r", (0, 0.068, -(0.31 + i * 0.09)), None,
                       spin=((0, 0, 1), (130.0 + 35 * i) * (1 if i % 2 == 0 else -1)), weapon=True)
            sc.add(rg, torus(0.050 - i * 0.005, 0.008, 10, 48), pcb if i == 1 else m.trimSilver)
            for k in range(3):
                a = k * 2 * PI / 3
                sc.add(rg, box(0.01, 0.01, 0.012, 0.002), cyan, ((0.05 - i * 0.005) * math.cos(a), (0.05 - i * 0.005) * math.sin(a), 0))
        sc.weapon_tip = ("PulseDroneCannon", (0.0, 0.068, -0.565))

    add_emblem(sc, class_id)
    return sc


# ------------------------------------------------------------------------------------------------------------ class emblem
# getRoleBadgeIcon() shapes (24x24 SVG box) as raised glowing insignia on the back harness plate (seen from the MOBA camera).
EMBLEM = {
    "ryuji": [[(12, 3), (14.5, 14), (18, 15), (14.5, 16.5), (14, 21), (10, 21), (9.5, 16.5), (6, 15), (9.5, 14)]],
    "aegis": [[(12, 3), (20, 6.5), (19, 14.5), (12, 21), (5, 14.5), (4, 6.5)]],
    "seraphina": [[(10, 4), (14, 4), (14, 10), (20, 10), (20, 14), (14, 14), (14, 20), (10, 20), (10, 14), (4, 14), (4, 10), (10, 10)]],
    "vex": [[(12, 2), (14.8, 9.2), (22, 12), (14.8, 14.8), (12, 22), (9.2, 14.8), (2, 12), (9.2, 9.2)]],
    "kage": [[(5, 19), (17, 4), (19, 7), (10, 19)], [(19, 19), (7, 4), (5, 7), (14, 19)]],
    "freya": [[(12, 2), (17, 12), (12, 22), (7, 12)], [(2, 12), (12, 8.6), (22, 12), (12, 15.4)]],
    "ignis": [[(12, 2), (15.5, 6.5), (18, 10.5), (18.3, 15), (16.5, 18.6), (12, 21), (7.5, 18.6), (5.7, 15), (6.3, 11), (9, 6), (10.4, 8.6), (11.6, 6.2)]],
    "kachi": [[(6, 10), (7, 7), (10, 6), (15, 6), (18, 7), (19, 10), (19, 14), (17.5, 18), (12, 20), (6.5, 18), (6, 14)]],
    "titan": [[(5, 9), (7, 4), (17, 4), (19, 9), (19, 15), (15, 20), (9, 20), (5, 15)]],
    "brutus": [[(11, 2), (13, 2), (13, 22), (11, 22)], [(13, 5), (21, 3), (22, 11), (13, 13)], [(11, 5), (3, 3), (2, 11), (11, 13)]],
}


def add_emblem(sc, class_id):
    """raised glowing class insignia on the outer slope of the left pauldron (reads from the MOBA camera and from the side)"""
    from mathutils import Matrix, Vector
    mount, k = getattr(sc, "emblem_mount", (None, 1.0))
    if mount is None:
        return
    n = Vector((-1.0, 0.8, 0.0)).normalized()          # outward + up, pauldron local
    up = (Vector((0, 1, 0)) - n * n.y).normalized()
    x = up.cross(n)
    g = sc.group(mount, None, name="Emblem")
    g.local = Matrix.Translation((-0.066 * k, 0.03 * k, 0.0)) @ Matrix((x, up, n)).transposed().to_4x4()
    u = 0.0028 * k
    sc.add(g, hex_plate(0.04 * k, 0.042 * k, 0.005, 0.0015), sc.m.darkJoint, (0, 0, -0.002))
    if class_id in ("nova", "volt"):
        sc.add(g, torus(0.018 * k, 0.0032 * k, 8, 40), sc.m.glowAccent, (0, 0, 0.002))
        if class_id == "nova":
            for a in range(4):
                sc.add(g, box(0.0035 * k, 0.012 * k, 0.004, 0.0008), sc.m.glowAccent, (0.025 * k * math.cos(a * PI / 2), 0.025 * k * math.sin(a * PI / 2), 0.002), (0, 0, a * PI / 2 + PI / 2))
        else:
            sc.add(g, sphere(0.009 * k, 16, 8), sc.m.glowAccent, (0, 0, 0.002))
        return
    for poly in EMBLEM.get(class_id, EMBLEM["kachi"]):
        pts = [((x_ - 12) * u, (12 - y_) * u) for x_, y_ in poly]
        sc.add(g, ribbon(pts, 0.004, 0.0008), sc.m.glowAccent, (0, 0, 0.002))

