"""Shared constants/helpers for the arena scripts (Kachi Wars UE).

Axis mapping (Contracts §3): Unreal X = three.x*100, Unreal Y = three.z*100, Unreal Z = three.y*100.
three.js rotation.y = theta  ->  Unreal yaw = -degrees(theta).
"""
import math
import os
import unreal

ROOT = '/Game/KachiWars'
ENV = ROOT + '/Environment'
TEX = ENV + '/Textures'
MODELS = ENV + '/Models'
MAT = ENV + '/Materials'
MI = ENV + '/Materials/Instances'
MESH = ENV + '/Meshes'
MAP = ROOT + '/Maps/L_Arena'

WEB_ASSETS = r'C:\Users\My PC\Documents\Simso Project\PCWorthMobaArena\public\assets'
HERE = os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else \
    r'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\arena'

eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

# ---- palette (spec §2 COLORS) ----
COLORS = {
    'navy': '#0C304A', 'deepNavy': '#08131D', 'red': '#CF151A', 'deepRed': '#AC171B', 'slate': '#17222B',
    'steelTrim': '#3B5163', 'steelLight': '#5C768A', 'steelBlue': '#22618A', 'accentBlue': '#1D8FE1',
    'cyan': '#00E5FF', 'emerald': '#00FF9D', 'gold': '#FFC83D', 'violet': '#A855F7', 'lavaOrange': '#FF5A1F',
    'white': '#FFFFFF', 'redAccent': '#FF5A5F', 'obsidian': '#0D111A', 'relicTrim': '#2D1E42',
    'deck': '#D8EAF6', 'dais': '#E6F2FA', 'nightDeck': '#8EA8C6',
}


def srgb_to_lin(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def lin(hexstr, a=1.0, mul=1.0):
    """'#RRGGBB' (sRGB) -> unreal.LinearColor (linear)."""
    h = hexstr.lstrip('#')
    r, g, b = (int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4))
    return unreal.LinearColor(srgb_to_lin(r) * mul, srgb_to_lin(g) * mul, srgb_to_lin(b) * mul, a)


def col(name, a=1.0, mul=1.0):
    return lin(COLORS[name], a, mul)


def P(x, z, y=0.0):
    """three.js (x, y, z) metres -> Unreal location (cm). NOTE argument order: x, z (ground plane), then height y."""
    return unreal.Vector(x * 100.0, z * 100.0, y * 100.0)


def yaw_from_three(rot_y):
    return -math.degrees(rot_y)


def ensure_dir(path):
    if not eal.does_directory_exist(path):
        eal.make_directory(path)


def delete_if_exists(path):
    if eal.does_asset_exist(path):
        eal.delete_asset(path)


def log(*a):
    print('KWARENA', *a)
