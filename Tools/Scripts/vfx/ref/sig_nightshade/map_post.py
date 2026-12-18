"""After build_ref: arena floor, sun, pawn off pad 5, pad 9 in another hue (recolour check)."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fxmat import map_post
map_post("sig_nightshade", alt_color=(0.95, 0.25, 0.02), alt_pads=(9,))
