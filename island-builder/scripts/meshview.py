# meshview.py <out.jpg> <model>... : each model from its own -y side and from its left (-x side, +y to the left): plain shaded, for models without a preview mesh
import sys; sys.path.insert(0,'scripts')
from meshlib import *
from PIL import Image,ImageDraw
M=Meshes(); W=300; ns=sys.argv[2:]; im=Image.new('RGB',(W*4,(W+14)*((len(ns)*2+3)//4)),'white')
for i,n in enumerate(ns):
    t=M(n)
    if t is None: print('no mesh',n); continue
    q=t.reshape(-1,3); c=(q.min(0)+q.max(0))/2; r=(q.max(0)-q.min(0)).max()/2*1.25
    for v in range(2):
        k=.35; a=np.array([[1,0,0],[0,1,0],[0,0,1]],float) if v==0 else np.array([[0,-1,0],[1,0,0],[0,0,1]],float); p=(t-c)@a.T    # view along +y
        d=p[...,1]*np.cos(k)-p[...,2]*np.sin(k); u=p[...,0]; w=p[...,2]*np.cos(k)+p[...,1]*np.sin(k); nn=np.cross(p[:,1]-p[:,0],p[:,2]-p[:,0]); nn/=np.linalg.norm(nn,axis=1)[:,None]+1e-12
        s=np.clip(.35+.65*np.abs(nn@np.array([.4,-.6,.7])),0,1); I=Image.new('RGB',(W,W),(235,238,245)); D=ImageDraw.Draw(I)
        for j in np.argsort(-d.mean(1)): g=int(230*s[j]); D.polygon([(W/2+u[j,m]/r*W/2,W/2-w[j,m]/r*W/2) for m in range(3)],fill=(g,g,g))
        D.text((3,3),'from -y (x right)' if v==0 else 'from -x (+y left)',fill='red'); x=(i*2+v)%4*W; y=(i*2+v)//4*(W+14); im.paste(I,(x,y)); ImageDraw.Draw(im).text((x+2,y+W+1),n,fill='black')
im.save(sys.argv[1],quality=88)
