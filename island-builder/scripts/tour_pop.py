"""tour_pop.py [hour]: quick shots on a walk round both blocks, looking at the buildings: does anything vanish on the way? (list for scripts/bc250_tour.sh)"""
import sys, os, math; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import numpy as np, zone; sys.stdout.reconfigure(newline='\n')
h = sys.argv[1] if len(sys.argv) > 1 else '13'
P = {'mhc': [(-45,-160,26),(0,-152,24),(50,-140,25),(95,-128,27),(100,-60,29),(100,0,31),(98,62,32),(30,66,32),(-45,66,33),(-48,0,34),(-48,-80,34),(150,-100,30)],
     'hg': [(-72,-90,45),(-72,-30,43),(-72,40,46),(-68,86,50),(0,90,49),(72,84,47),(76,20,43),(74,-40,42),(60,-90,42),(0,-104,39),(-40,-100,42),(-130,-40,50)]}
for s, l in P.items():
    c = {'mhc': (28, -40, 45), 'hg': (0, 0, 52)}[s]
    for i, (u, v, z) in enumerate(l):
        e, t = zone.xy(np.array([[u, v], c[:2]], float), s); d = t - e; print(f'p_{s}_{i:02d}', *e.round(2), z, round(math.degrees(math.atan2(c[2] - z, math.hypot(*d))), 1), round(math.degrees(math.atan2(-d[0], d[1])) % 360, 1), 75, h, 7 if i == 0 else 1.2)
