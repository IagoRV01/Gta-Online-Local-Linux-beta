# mkcam.py <out.sh> <prefix> <wait> <shots.json>[:a-b] ... : pv.py shots as camera pictures in the game (isl.sh)
import json,sys
o,p,w=sys.argv[1:4]; c=[]
for a in sys.argv[4:]:
    f,_,r=a.partition(':'); d=json.load(open(f)); i,j=(map(int,r.split('-')) if r else (0,len(d)))
    for s in d[i:j]: c.append('"camat %s %s %.0f" %s @%s%d'%(' '.join('%.2f'%v for v in s['eye']),' '.join('%.2f'%v for v in s['at']),s.get('fov',60),w,p,len(c)))
open(o,'w',newline='\n').write('mkdir -p ~/isl/shots; timeout 58 ~/isl/isl.sh '+' '.join(c)+' | tail -3\n')
print(len(c),'shots')
