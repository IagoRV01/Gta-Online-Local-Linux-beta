# props whose underside is not on the surface below them: python scripts/prop_base.py out_prev debug/pm3.bin [all]
import sys,json,collections
import numpy as np
sys.path.insert(0,'debug')
from seatmesh import load
r=load(sys.argv[2]);s=json.load(open(sys.argv[1]+'/scene.json'))
T=np.fromfile(sys.argv[1]+'/colls.bin',dtype=np.float32).reshape(-1,3,3).astype(np.float64)
mn=T.min(1);mx=T.max(1);C=8.0
grid=collections.defaultdict(list)
a=np.floor(mn[:,:2]/C).astype(int);b=np.floor(mx[:,:2]/C).astype(int)
for i in np.where((b-a).max(1)<12)[0]:
    for x in range(a[i,0],b[i,0]+1):
        for y in range(a[i,1],b[i,1]+1): grid[x,y].append(i)
def floor(x,y,z):   # the highest upward surface at (x, y) not above z
    I=grid.get((int(np.floor(x/C)),int(np.floor(y/C))));
    if not I: return None
    t=T[I];A,B,D=t[:,0],t[:,1],t[:,2];d=(B[:,0]-A[:,0])*(D[:,1]-A[:,1])-(D[:,0]-A[:,0])*(B[:,1]-A[:,1])
    ok=abs(d)>1e-9;d=np.where(ok,d,1);u=((x-A[:,0])*(D[:,1]-A[:,1])-(D[:,0]-A[:,0])*(y-A[:,1]))/d;v=((B[:,0]-A[:,0])*(y-A[:,1])-(x-A[:,0])*(B[:,1]-A[:,1]))/d
    h=A[:,2]+u*(B[:,2]-A[:,2])+v*(D[:,2]-A[:,2]);h=h[ok&(u>=-1e-6)&(v>=-1e-6)&(u+v<=1+1e-6)&(h<=z)]
    return h.max() if len(h) else None
bad=collections.defaultdict(list)
for e in s['ents']:
    if e[0] not in r or any(k in e[0] for k in ('tree','bush','grass','rock','palm','artwall','flower','plant')): continue
    base=r[e[0]].reshape(-1,3)[:,2].min();f=floor(e[1]+.013,e[2]+.007,e[3]+.35)
    g=None if f is None else e[3]+base-f
    if g is None or abs(g)>.09 or 'all' in sys.argv: bad[e[0]].append((g,e))
for n,l in sorted(bad.items()):
    G=np.array([g if g is not None else np.nan for g,_ in l]);print('%-34s n %3d  gap %.2f..%.2f med %.2f  at %s'%(n,len(l),np.nanmin(G),np.nanmax(G),np.nanmedian(G),[round(float(v),1) for v in l[0][1][1:4]]))
