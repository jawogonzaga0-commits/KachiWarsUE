# The 15 new heroes: id -> source model (Kachi_<file>.glb). Contract: Docs/Handoff/new_heroes_spec.md
SRC = "C:/Users/My PC/Documents/RanOnline_Ref/Episode 11/Kachi_15_Rigged_Characters/Kachi_GLB_Characters"
WORK = "C:/Users/My PC/Documents/Kachi Wars/UnrealRig/Kachi"
OUT = WORK + "/Classes"
HEROES = {
    "azure": "Swordsman_Azure_Knight", "reaper": "Assassin_Crimson_Reaper", "vanguard": "Brawler_Titan_Mech", "havoc": "Gunner_POW_Heavy_Cannon",
    "shogun": "Swordsman_Dragon_Samurai", "sylvan": "Archer_Emerald_Ranger", "glacia": "Archer_Frost_Hunter", "nightshade": "Assassin_Nightshade",
    "tigra": "Brawler_Tiger_Claw", "maverick": "Gunner_DEX_Dual_Pistols", "pulsar": "Gunner_INT_Plasma_Rifle", "stella": "Magician_Arcane_Star",
    "ember": "Magician_Ember_Flame", "jade": "Shaman_Jade_Spirit", "raven": "Shaman_Raven_Spirit",
}

# ---- weapons (n30 Blender, n20 Unreal). Source space: T-pose metres, hero faces -Y, right hand at -X, shafts along Y with the blade at -Y.
WOUT = WORK + "/Gear/weapons"
# kind: shaft = blade / head forward (out of the thumb side); pistol = barrel along the fingers, like a real grip; rifle = muzzle forward, top up (same as EnergyRifle,
#       made for the ABP_Kachi_Gun poses); bow = left hand, string on the arm side; worn = glove around the hand bone, modelled over the (absent) bare hand.
# roll_x (worn): turn the glove about the forearm (deg) when the source palm faces the wrong way in the game's poses (MechFist: palms showed outward, thumbs down).
# grip: point in the middle of the fist (source metres).  length: longest side in cm.  roll: turn about the shaft (deg).  slim: (from y, to y, diameter cm) thinner handle.
# two_hand: off hand this many cm behind the main hand (towards the pommel).  glow: emissive of cyan texels.
WEAPONS = {
    "AzureSword": dict(hero="azure", title="Azure Knight Sword", kind="shaft", grip=(-.677, .0, 1.455), length=132, slim=(-.10, .085, 3.9), glow=1.5),
    "CrimsonScythe": dict(hero="reaper", title="Crimson Scythe", kind="shaft", grip=(-.677, -.05, 1.455), length=166, roll=180, two_hand=28),
    "MechFist": dict(hero="vanguard", title="Titan Mech Fists", kind="worn", tris=4000, roll_x=180),
    "HeavyCannon": dict(hero="havoc", title="Heavy Cannon", kind="rifle", grip=(-.650, .085, 1.482), length=112),
    "DragonOdachi": dict(hero="shogun", title="Dragon Odachi", kind="shaft", grip=(-.678, -.02, 1.457), length=150, roll=270, slim=(-.07, .235, 3.8), two_hand=16),
    "EmeraldBow": dict(hero="sylvan", title="Emerald Longbow", kind="bow", grip=(.500, -.06, 1.455), length=172, slim=(-.17, .10, 4.4), depth=.75),
    "FrostBow": dict(hero="glacia", title="Frost Bow", kind="bow", grip=(.428, -.022, 1.442), length=168, slim=(-.10, .06, 4.2), depth=.75, glow=1.5),
    "NightBlade": dict(hero="nightshade", title="Twin Night Blades", kind="shaft", grip=(-.677, .025, 1.455), length=72, tris=3200),
    "TigerClaw": dict(hero="tigra", title="Tiger Claws", kind="worn", tris=4000),
    "Revolver": dict(hero="maverick", title="Twin Revolvers", kind="pistol", grip=(-.656, .065, 1.462), length=39, tris=3200),
    "PlasmaRifle": dict(hero="pulsar", title="Plasma Rifle", kind="rifle", grip=(-.665, .09, 1.465), length=106, glow=2.5),
    "StarWand": dict(hero="stella", title="Star Wand", kind="shaft", grip=(-.677, .12, 1.455), length=106, glow=1.5),
    "EmberStaff": dict(hero="ember", title="Ember Staff", kind="shaft", grip=(-.678, .10, 1.456), length=132, slim=(-.02, .24, 3.8)),
    "JadeStaff": dict(hero="jade", title="Jade Orb Staff", kind="shaft", grip=(-.677, .02, 1.455), length=145, slim=(-.10, .14, 3.8)),
    "RavenSpear": dict(hero="raven", title="Raven Spear", kind="shaft", grip=(-.677, .0, 1.455), length=178, two_hand=34),
}
COLOR = dict(reaper="B91C1C", vanguard="F1F5F9", havoc="84A332", azure="2563EB", shogun="DC2626", sylvan="22C55E", glacia="7DD3FC", nightshade="7C3AED", tigra="F97316", maverick="D4A017",
             pulsar="22D3EE", stella="3B82F6", ember="FB923C", jade="10B981", raven="A78BFA")
NAME = {k: "Kachi " + k.capitalize() for k in HEROES}
