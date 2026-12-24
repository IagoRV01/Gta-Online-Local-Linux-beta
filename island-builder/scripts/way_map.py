# draws the pavements, roads, crossings and the walk graph of a build: python scripts/way_map.py out_prev out.png [x0 y0 x1 y1]
import json,sys
from PIL import Image,ImageDraw
d,o=sys.argv[1:3];b=[float(v) for v in sys.argv[3:7]] or [-620,-560,680,460]
S=min(1800/(b[2]-b[0]),1800/(b[3]-b[1]))
im=Image.new('RGB',(int((b[2]-b[0])*S),int((b[3]-b[1])*S)),(70,110,70));g=ImageDraw.Draw(im)
WX,WY=-4650.,-1250.
P=lambda p:((p[0]-WX-b[0])*S,(b[3]-p[1]+WY)*S)
Q=lambda p:((p[0]-b[0])*S,(b[3]-p[1])*S)
m=json.load(open(d+'/map_shapes.json'))
if '--keys' in sys.argv: print({k:(type(v).__name__,len(v)) for k,v in m.items()}); 
C={'pave':(150,140,110),'road':(60,60,66),'walk':(225,220,205),'built':None}
for k in ('road','pave','walk'):
    for poly in m[k]:
        r=poly if isinstance(poly[0][0][0],(int,float)) else poly[0]
        rings=poly if isinstance(poly[0][0],(list,tuple)) and isinstance(poly[0][0][0],(int,float)) else [poly]
        g.polygon([P(p) for p in rings[0]],fill=C[k])
        for h in rings[1:]: g.polygon([P(p) for p in h],fill=(70,110,70))
for poly in m['road']:
    g.line([P(p) for p in poly[0]],fill=(30,30,34),width=1)
try:
    for l in open('debug/walk_isla.txt'):
        a=[float(v) for v in l.split()[:4]];g.line([Q(a[:2]),Q(a[2:])],fill=(230,40,40),width=2)
except OSError: pass
im.save(o);print(im.size)
