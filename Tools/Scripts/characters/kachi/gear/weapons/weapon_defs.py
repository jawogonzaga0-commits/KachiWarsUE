# Which hero holds which weapon (user-supplied models, 2026-12-16). Edit here, then re-run w10 (Blender) and w20 (Unreal).
SRC = "C:/Users/My PC/Documents/Kachi Wars/weapons"
OUT = "C:/Users/My PC/Documents/Kachi Wars/UnrealRig/Kachi/Gear/weapons"
PIVOT = {"weapon_r": [-57.451, -2.3384, 129.7153], "weapon_l": [57.451, -2.3384, 129.7153], "shield_l": [46.583, -10.4044, 139.1926],
         "lowerarm_r": [-51.8, -2.3, 131.2], "lowerarm_l": [51.8, -2.3, 131.2]}        # worn on the forearm, pivot at the wrist
# kind: shaft | rifle | shield | sleeve (arm goes inside, blades past the fist) | karambit (ring at the index finger, blade out of the little-finger side, hook towards the knuckles).  length: longest side in cm.  measure: height (0-1) where the handle centre is measured.
# book: floats over the open palm; like: keeps the idle motion of that old gear piece; cut_x: drops a stray scrap beyond this x (m).
# thin: squeezes the thickness; shift: moves the result (cm; x is towards the fingers).
# grip: handle point in the model's own metres; for measured weapons only the third number counts (0-1 along the shaft).
WEAPONS = {
    "Battleaxe": dict(file="Fantasy_Battleaxe", kind="shaft", length=160, tris=9000, measure=.3, grip=(0, 0, .30), sides=(-1,), socket="weapon_r", flip=True),
    "RoundShield": dict(file="Round_Iron_Shield", kind="shield", length=62, tris=6000, grip=(0, 0, 0), sides=(1,), socket="shield_l"),
    "WarHammer": dict(file="www", kind="shaft", length=118, measure=.36, grip=(0, 0, .36), sides=(-1,), socket="weapon_r"),          # from www.blend through w05
    "KiteShield": dict(file="Medieval_Kite_Shield", kind="shield", length=84, tris=4000, grip=(0, 0, .1), sides=(1,), socket="shield_l"),
    "TreasureBlade": dict(file="Dynamic_Treasure_Blade", kind="shaft", length=150, measure=.05, grip=(0, 0, .15), sides=(-1,), socket="weapon_r"),
    "NinjaBlade": dict(file="Ninja_Blade", kind="shaft", length=128, measure=.13, grip=(0, 0, .13), sides=(-1,), socket="weapon_r"),
    "ZhuQueWand": dict(file="Dynamic_Supreme_ZhuQue_Wand", kind="shaft", length=155, measure=.3, grip=(0, 0, .30), sides=(-1,), socket="weapon_r"),
    "MagicStaff": dict(file="Meshy_AI_Magic_Staff_20261216_image-to-3d-texture", kind="shaft", length=150, tris=6000, measure=.35, grip=(0, 0, .35), sides=(-1,), socket="weapon_r"),
    "EnergyRifle": dict(file="Meshy_AI_Sci_Fi_Energy_Rifle_20261216_image-to-3d-texture", kind="rifle", length=110, tris=14000, grip=(.386, 0, -.17), sides=(-1,), socket="weapon_r"),
    "CelestialClaw": dict(file="Yongkyuk_Celestial_Claws", kind="sleeve", length=48, grip=(0, 0, .40), sides=(1, -1), socket="lowerarm"),
    "Grimoire": dict(file="Meshy_AI_Ancient_Grimoire_Book_20261216_image-to-3d-texture", kind="book", length=40, tris=9000, grip=(-.09, 0, -.15), sides=(1,), socket="weapon_l", pivot=[63.1, 2.3, 142.0], like="AstralGrimoire", cut_x=.75),
    "Karambit": dict(file="Meshy_AI_Curved_Karambit_Knife_20261216_image-to-3d-texture", kind="karambit", length=29, thin=.6, shift=(0, 0, -.9), tris=5000, grip=(.20, 0, .63), sides=(1, -1), socket="weapon"),
}
# hero -> new weapon name, gear pieces that go away, weapons that come in (first one gives the weapon tip used by effects)
HEROES = {
    "brutus": ("Fantasy Battleaxe & Round Iron Shield", ["RipperClaw_L", "ExecutionerGreataxe", "AxeCoreRotor"], ["Battleaxe", "RoundShield"]),
    "aegis": ("Spiked War Hammer & Medieval Kite Shield", ["HexShield", "GravityWarhammer", "GravityRing"], ["WarHammer", "KiteShield"]),
    "ignis": ("Dynamic Treasure Blade", ["MagmaGreatsword"], ["TreasureBlade"]),
    "ryuji": ("Ninja Blade", ["PlasmaKatana"], ["NinjaBlade"]),
    "vex": ("Supreme ZhuQue Wand & Ancient Grimoire", ["StarCoreStaff", "StarCore", "StarOrbit", "AstralGrimoire"], ["ZhuQueWand", "Grimoire"]),
    "seraphina": ("Crimson Sun Magic Staff", ["PrismStaff", "PrismCrystal", "PrismRing1", "PrismRing2"], ["MagicStaff"]),
    "nova": ("Sci-Fi Energy Rifle", ["TwinRailSniper"], ["EnergyRifle"]),
    "kage": ("Twin Curved Karambits", ["VoidDagger_L", "VoidDagger_R"], ["Karambit"]),
    "kachi": ("Yongkyuk Celestial Claw Gauntlets", ["WristRing_L", "WristRing_R", "StrikeGauntlet_L", "StrikeGauntlet_R"], ["CelestialClaw"]),
}
KEEP_TIP = set()        # heroes whose old weapon still gives the tip
