"""tour_blocks.py [hour] [prefix]: camera list of both city blocks for scripts/bc250_tour.sh (name x y z pitch heading fov hour wait), all round near the edges and from afar."""
import sys, os, math; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import numpy as np, zone
h = sys.argv[1] if len(sys.argv) > 1 else '13'; pre = sys.argv[2] if len(sys.argv) > 2 else ''
sys.stdout.reconfigure(newline='\n'); L = {'mhc': [('S1', 20,-147,25, 10,-125,23), ('S2', 60,-135,26, 45,-122,23), ('terr', -48,-160,38, 10,-120,25), ('NE', 95,55,31, 60,35,29), ('NW', -45,60,33, 0,46,30), ('SE', 95,-125,28, 50,-105,26), ('E', 97,-20,31, 84,-60,28), ('W', -40,55,33, -10,-60,30), ('gap', 90,-55,30, 20,-55,30), ('top', 30,-200,150, 30,-40,40), ('far', -300,250,120, 20,-30,60)],
     'hg': [('W', -70,-24,41, -45,-5,40), ('N', -30,92,51, 5,55,45), ('NE', 74,84,47, 40,50,43), ('E', 70,-10,42, 30,-20,42), ('SE', 70,-66,45, 35,-45,42), ('S', 0,-98,38, 5,-70,39), ('SW', -72,-90,45, -40,-65,39), ('mid', -50,15,44, 30,0,45), ('top', 0,-170,130, 0,0,45), ('far', -250,-250,110, 0,0,55)]}
for s in L:
    for n, u, v, z, a, b, c in L[s]:
        e, t = zone.xy(np.array([[u, v], [a, b]], float), s); d = t - e; print(f'{pre}{s}_{n}', *e.round(2), z, round(math.degrees(math.atan2(c - z, math.hypot(*d))), 1), round(math.degrees(math.atan2(-d[0], d[1])) % 360, 1), 60, h, 9 if n in ('S1', 'W') else 5)
