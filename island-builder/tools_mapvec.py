# The painted vector map: recolours GTA's minimap_X_Y.ydd triangles (study/mmd/*.bin from `mapdump`), paints the ground from the
# top-down picture (study/mmd/sat.npy, 4 m a pixel), adds Isla Neon (out_prev/map_class.bin + map_shapes.json) and the open sea.
# Writes study/mmd/tiles.bin (read by `mapbuild`) and the zoomed-out pictures. Usage: tools_mapvec.py preview|build
import numpy as np, cv2, sys, json
import shapely, shapely.geometry as sg
from shapely.ops import unary_union
T=np.dtype([('v',[('p','<f4',3),('c','u1',4)],3),('tx','u1'),('ty','u1'),('sa','u1'),('sb','u1')])
V=np.dtype([('p','<f4',3),('c','u1',4)])
GX0,GY1,GS=-8192.,9216.,4.                      # the ground picture
TX0,TY1,TW,TH=-4500.,8000.,1175.,1388.          # GTA's tile grid: 8 x 9
EX0,EX1,EY0,EY1=-14000.,11000.,-12000.,14000.       # what the outer tiles reach
load=lambda n: np.fromfile(f'study/mmd/{n}.bin',T)
# ---- palette
DEEP=(74,112,142); SEA=[(74,112,142),(82,122,152),(91,133,161),(100,144,170),(110,155,178),(121,166,186),(134,177,194),(149,189,202),(167,201,210),(189,214,216)]
FORE={0x414141:(134,130,124),0x636363:(176,170,156),0x828282:(206,198,178),0x969696:(212,204,184),0xB4B4B4:(238,230,208),0xDCDCDC:(250,243,224),0x3B3B3B:(134,130,124),0xA0A0A0:(222,214,194),0x1D1D1D:(120,118,112)}
def ground():
    s=np.load('study/mmd/sat.npy').astype(np.float32)/255; a=s[...,3].copy(); c=s[...,:3]
    f=load('fore'); road=np.zeros(a.shape,np.uint8); k=f['v']['c'][:,0,0]>=0x60; fill(road,f[k]['v']['p'],1,GX0,GY1,GS)
    J=shapes()
    for n in('road','air'):
        for g in J[n]: polyfill(road,g,1,GX0,GY1,GS)
    road=cv2.dilate(road,np.ones((3,3),np.uint8)); blue=(c[...,2]>c[...,0]+.12)&(c[...,2]>.3)
    w=np.where((a>.9)&(road==0)&~blue,1.,0.).astype(np.float32)
    out=None
    for sig in(3.,9.,40.,160.):                  # sharp where there is picture, wider blurs fill the gaps
        W=cv2.GaussianBlur(w,(0,0),sig); q=cv2.GaussianBlur(c*w[...,None],(0,0),sig)/np.maximum(W,1e-5)[...,None]
        t=np.clip(W/.35,0,1)[...,None] if sig<160 else np.ones(W.shape+(1,),np.float32)
        out=(q*t,t) if out is None else (out[0]+q*t*(1-out[1]),out[1]+t*(1-out[1]))
    g=out[0]
    L=g.mean(-1,keepdims=True); ch=g-L
    low=cv2.GaussianBlur(L[...,0],(0,0),60)[...,None]
    L2=.57+.42*(L-low)+.30*(low-.27); k=(L2/np.maximum(L,.1))**.5; ch=ch*1.05*k
    m=np.abs(ch).max(-1,keepdims=True); ch*=np.tanh(m/.105)*.105/np.maximum(m,1e-4)     # muted, like a printed atlas
    ch[...,0]*=.80; g=L2+ch; g=g*.88+np.array([.70,.72,.60])*.12*(L2/.57)
    return np.clip(g*255,60,235).astype(np.float32)
def fill(img,p,col,x0,y1,s):
    q=np.round(np.stack([(p[...,0]-x0)/s,(y1-p[...,1])/s],-1)*16).astype(np.int32)
    for i in range(len(q)): cv2.fillConvexPoly(img,q[i],col if np.isscalar(col) else [int(v) for v in col[i]],cv2.LINE_8,4)
def polyfill(img,g,col,x0,y1,s):
    r=[np.round(np.stack([(np.array(k.coords)[:,0]-x0)/s,(y1-np.array(k.coords)[:,1])/s],-1)*16).astype(np.int32) for k in [g.exterior,*g.interiors]]
    cv2.fillPoly(img,r,col,cv2.LINE_8,4)
_J=None
def shapes():
    global _J
    if _J is None:
        j=json.load(open('out_prev/map_shapes.json')); _J={k:[sg.Polygon(r[0],r[1:]).buffer(0) for r in v] for k,v in j.items()}
        _J={k:[p for g in v for p in (g.geoms if hasattr(g,'geoms') else [g]) if not p.is_empty] for k,v in _J.items()}
    return _J
def island():
    d=open('out_prev/map_class.bin','rb').read(); n,x0,y0,gs=np.frombuffer(d,'<i4',1)[0],*np.frombuffer(d,'<f4',3,4); a=np.frombuffer(d,'<f4',-1,16).reshape(n,n,2)
    U=6; h=cv2.resize(a[...,0],None,fx=U,fy=U,interpolation=cv2.INTER_CUBIC); cs,_=cv2.findContours((h>.3).astype(np.uint8),cv2.RETR_EXTERNAL,cv2.CHAIN_APPROX_NONE)
    P=[sg.Polygon(np.stack([x0+(c[:,0,0]+.5)/U*gs-gs/2,y0+(c[:,0,1]+.5)/U*gs-gs/2],-1)).buffer(3).buffer(-3).simplify(.9) for c in cs if len(c)>60]
    land=unary_union(P); J=shapes(); parts=[]
    rings=[(300,1),(245,2),(200,3),(160,4),(124,5),(92,6),(64,7),(40,8),(20,9)]; sea=[]; prev=land.buffer(300,8).simplify(2)
    for k,(r,s) in enumerate(rings):
        inner=land.buffer(rings[k+1][0],8).simplify(1.5) if k+1<len(rings) else land.buffer(-2)
        sea.append((land.buffer(r,8).simplify(1.5).difference(inner),SEA[s],-12.))
    road=unary_union(J['road']).buffer(.5); air=unary_union(J['air']); run=unary_union(J['runway']); walk=unary_union(J['walk']); pave=unary_union(J['pave'])
    big=road.union(air).union(walk); bl=[b.buffer(-1) for b in J['built'] if 60<b.area<6000 and b.intersection(big).area<.4*b.area]
    fore=[(pave.difference(road),(176,172,160),6.),(walk,(196,190,174),6.5),(unary_union(bl).difference(road),FORE[0x414141],7.),(air,FORE[0x828282],8.),(road,FORE[0xB4B4B4],12.),(run,FORE[0xDCDCDC],12.5)]
    return land,sea,[(g.simplify(.35).intersection(land.buffer(60)),c,z) for g,c,z in fore]
def tri(g):   # constrained triangulation of a polygon with holes
    out=[]
    for p in (g.geoms if hasattr(g,'geoms') else [g]):
        if p.geom_type!='Polygon' or p.area<.5: continue
        out+= [np.array(t.exterior.coords)[:3] for t in shapely.constrained_delaunay_triangles(p).geoms]
    return np.array(out).reshape(-1,3,2)
def grid_split(t,s):   # triangles (n,3,2) cut on an s-metre grid -> triangles
    out=[]
    def cut(poly,ax,v):
        a=[];b=[]
        for i in range(len(poly)):
            p,q=poly[i],poly[(i+1)%len(poly)]; dp,dq=p[ax]-v,q[ax]-v
            if dp<=0:a.append(p)
            if dp>=0:b.append(p)
            if dp*dq<0: r=p+(q-p)*(dp/(dp-dq)); a.append(r);b.append(r)
        return a,b
    for q in t:
        todo=[list(q)]
        for ax in(0,1):
            nxt=[]
            for poly in todo:
                k=np.array(poly)[:,ax]; g=np.arange(np.floor(k.min()/s)+1,np.ceil(k.max()/s))*s; r=poly
                for v in g:
                    if len(r)<3: break
                    a,r=cut(r,ax,v)
                    if len(a)>=3: nxt.append(a)
                if len(r)>=3: nxt.append(r)
            todo=nxt
        for p in todo:
            for i in range(1,len(p)-1): out.append((p[0],p[i],p[i+1]))
    o=np.array(out); ar=np.abs((o[:,1,0]-o[:,0,0])*(o[:,2,1]-o[:,0,1])-(o[:,2,0]-o[:,0,0])*(o[:,1,1]-o[:,0,1])); return o[ar>.02]
def sample(G,p):
    x=((p[...,0]-GX0)/GS-.5).astype(np.float32); y=((GY1-p[...,1])/GS-.5).astype(np.float32); sh=x.shape
    r=[cv2.remap(G,x.reshape(-1,1)[i:i+30000],y.reshape(-1,1)[i:i+30000],cv2.INTER_LINEAR,borderMode=cv2.BORDER_REPLICATE).reshape(-1,3) for i in range(0,x.size,30000)]
    return np.concatenate(r).reshape(sh+(3,))
def mk(t,z,c):
    v=np.zeros((len(t),3),V); v['p'][...,:2]=t; v['p'][...,2]=z; v['c'][...,3]=255; v['c'][...,:3]=np.round(c) if np.ndim(c)==3 else np.array(c); return v
def wind(v):   # GTA's tiles are single sided: same winding everywhere
    p=v['p']; a=(p[:,1,0]-p[:,0,0])*(p[:,2,1]-p[:,0,1])-(p[:,2,0]-p[:,0,0])*(p[:,1,1]-p[:,0,1]); return a
def rect(cx,cy): 
    x0=EX0 if cx==0 else TX0+cx*TW; x1=EX1 if cx==7 else TX0+(cx+1)*TW; y1=EY1 if cy==0 else TY1-cy*TH; y0=EY0 if cy==8 else TY1-(cy+1)*TH; return x0,y0,x1,y1
def compose(CELL=24.):
    G=ground(); sea,back,fore=load('sea'),load('back'),load('fore'); tiles={}
    def put(k,l,v): tiles.setdefault(k,{}).setdefault(l,[]).append(v)
    sg_=1 if np.median(np.sign(wind(back['v'])))>0 else -1
    def orient(v): w=np.sign(wind(v))!=sg_; v=v.copy(); v[w]=v[w][:,::-1]; return v
    sh=np.array(SEA,np.float32); lum=np.array([0x3D,0x44,0x4D,0x57,0x64,0x71,0x7E,0x8C,0x97,0xA2,0xAC,0xBA,0xC2,0xD7]); 
    def seacol(c): t=np.interp(c[...,0],lum,np.linspace(.6,9,len(lum))); i=np.clip(t.astype(int),0,8); f=(t-i)[...,None]; return sh[i]*(1-f)+sh[i+1]*f
    v=sea['v'].copy(); lc=v['c'].copy(); v['c'][...,:3]=np.round(seacol(lc)); 
    for k in np.unique(sea['tx'].astype(int)*16+sea['ty']): put((k//16,k%16),'sea',v[(sea['tx']*16+sea['ty'])==k])
    v=fore['v'].copy(); c0=(v['c'][...,0].astype(int)); keys=np.array(sorted(k&255 for k in FORE)); vals=np.array([FORE[k*0x10101] for k in keys],np.float32)
    v['c'][...,:3]=np.round(np.stack([np.interp(c0,keys,vals[:,i]) for i in range(3)],-1))
    code=fore['tx'].astype(int)*1000+fore['ty'].astype(int)*100+fore['sa'].astype(int)*10+fore['sb']
    for k in np.unique(code): put((k//1000,k//100%10),'fore_%d_%d'%(k//10%10,k%10),v[code==k])
    for k in np.unique(back['tx'].astype(int)*16+back['ty']):
        b=back[(back['tx']*16+back['ty'])==k]['v']; t=grid_split(b['p'][...,:2].astype(np.float64),CELL); put((k//16,k%16),'back',orient(mk(t,0.,sample(G,t))))
    land,isea,ifore=island()
    for cy in range(9):
        for cx in range(8):
            x0,y0,x1,y1=rect(cx,cy); b=sg.box(x0,y0,x1,y1); put((cx,cy),'sea',orient(mk(np.array([[(x0,y0),(x1,y0),(x1,y1)],[(x0,y0),(x1,y1),(x0,y1)]]),-13.,DEEP)))
            if not b.intersects(land.buffer(310)): continue
            for g,c,z in isea:
                t=tri(g.intersection(b)); 
                if len(t): put((cx,cy),'sea',orient(mk(t,z,c)))
            t=tri(land.intersection(b)); 
            if len(t): t=grid_split(t,CELL); put((cx,cy),'back',orient(mk(t,0.,sample(G,t))))
            for sa in range(3):
                for sb in range(3):          # nine pieces, shown one by one as the view needs them
                    sx0=x0 if sa==0 else TX0+cx*TW+sa*TW/3; sx1=x1 if sa==2 else TX0+cx*TW+(sa+1)*TW/3; sy1=y1 if sb==0 else TY1-cy*TH-sb*TH/3; sy0=y0 if sb==2 else TY1-cy*TH-(sb+1)*TH/3
                    q=sg.box(sx0,sy0,sx1,sy1)
                    for g,c,z in ifore:
                        t=tri(g.intersection(q))
                        if len(t): put((cx,cy),'fore_%d_%d'%(sa,sb),orient(mk(t,z,c)))
    return G,{k:{l:np.concatenate(v) for l,v in d.items()} for k,d in tiles.items()}
def paint(tiles,x0,y1,w,h,s,ss=2):   # the same picture as an image; the ground smooth
    img=np.zeros((h*ss,w*ss,3),np.uint8); img[:]=DEEP; x1,y0=x0+w*s,y1-h*s; m=s/ss
    for l in('sea','back','fore'):
        v=np.concatenate([q for d in tiles.values() for n,q in d.items() if n.startswith(l)]); p=v['p']; k=(p[...,0].max(1)>x0)&(p[...,0].min(1)<x1)&(p[...,1].max(1)>y0)&(p[...,1].min(1)<y1); v=v[k]; v=v[np.argsort(v['p'][...,2].mean(1),kind='stable')]
        fill(img,v['p'],v['c'][...,:3].mean(1),x0,y1,m)
    return cv2.resize(img,(w,h),interpolation=cv2.INTER_AREA)
if __name__=='__main__':
    import time; t0=time.time(); G,tiles=compose(); print('composed %.1f s'%(time.time()-t0))
    n={l:sum(len(q) for d in tiles.values() for m,q in d.items() if m.startswith(l)) for l in('sea','back','fore')}; print(n,'max back',max(len(d['back']) for d in tiles.values() if 'back' in d))
    np.save('study/mmd/tiles.npy',np.array([tiles],object),allow_pickle=True)
    J=lambda n,i: cv2.imwrite('study/mmd/'+n,i[...,::-1])
    J('p_all.jpg',paint(tiles,-8000,9000,880,940,16)); J('p_city.jpg',paint(tiles,-1700,100,1000,700,2)); J('p_isla.jpg',paint(tiles,-5600,-300,1000,900,2)); J('p_hill.jpg',paint(tiles,-1500,2600,1000,700,4)); print('%.1f s'%(time.time()-t0))
