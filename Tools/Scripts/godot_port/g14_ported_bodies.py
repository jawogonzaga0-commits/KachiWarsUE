"""Writes Source/KachiWars/Moba/Equipment/KWPortedBodies.inl from the Godot export (g10, g11, g12): scale, weapon tip, moving parts and clips of each body.
Plain Python:  python g14_ported_bodies.py"""
import json, os, re
R = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..')); H = R + '/Saved/GodotPort/heroes_ue'
arms, plays = json.load(open(H + '/arms.json')), json.load(open(H + '/plays.json'))
src = open(os.environ.get('KW_GODOT', r'E:\Jawo Game Creation\KachiWar Godo') + '/match/hero_data.gd', encoding='utf8').read(); look = {}
for m in re.finditer(r'&"(\w+)": \{ name = .*?color = Color\("(\w+)"\), height = ([\d.]+),\s*.*?speed = ([\d.]+)', src, re.S): look.setdefault(m[1], dict(color=m[2], height=float(m[3]), speed=float(m[4])))
json.dump(look, open(H + '/look.json', 'w'), indent=1); assert set(arms) <= set(look), set(arms) - set(look)
f = lambda x: '%.5gf' % x if '.' in '%.5g' % x or 'e' in '%.5g' % x else '%d.f' % x
v = lambda a: 'FVector(%s)' % ', '.join('%.4f' % x for x in a); T = lambda s: 'TEXT("%s")' % s
out = ['// Written by Tools/Scripts/godot_port/g14_ported_bodies.py from the Godot project. Do not edit by hand.']
for cid, a in arms.items():
    p = plays['heroes'][cid]; out.append('{'); out.append(f'\tFKWPortedBody& B = Bodies.Add({T(cid)}); B.Id = {T(cid)}; B.Scale = {f(a["scale"])}; B.TipBone = {T(a["tip_bone"])}; B.Tip = {v(a["tip"])}; B.Grip = {v(a["grip"])}; B.bBook = {"true" if any(k["floats"] for k in a["kits"]) else "false"};')
    out.append(f'\tB.Basic = {{ {T(p["basic"])}, {f(p["basic_rate"])}, INDEX_NONE }};')
    out.append('\tB.Skills = { ' + ', '.join('{ %s, %s, %s }' % (T(s[0]), f(s[1]), int(s[2]) if len(s) > 2 else 'INDEX_NONE') for s in p['skills']) + ' };')
    for k in a['kits']:
        g = lambda n, i: f(k[n][i]) if n in k else '0.f'; ax = lambda n: v(k[n]) if n in k else 'FVector::ZeroVector'
        out.append(f'\tB.Kits.Add({{ {T(k["bone"])}, {g("spin", 0)}, {ax("spin_axis")}, {g("swing", 0)}, {g("swing", 1)}, {ax("swing_axis")}, {g("bob", 0)}, {g("bob", 1)}, {ax("bob_axis")}, {1 if k["floats"] == "book" else 2 if k["floats"] == "ring" else 0} }});')
    out.append('}')
open(R + '/Source/KachiWars/Moba/Equipment/KWPortedBodies.inl', 'w', encoding='utf8', newline='\n').write('\n'.join(out) + '\n'); print(len(arms), 'bodies', look['kachi'])
