# After tools_mapvec.py: tiles.bin for `mapbuild` and the zoomed-out pictures (3 columns x 3 rows from x -8640) as DXT1 DDS in study/mmd/dds
import numpy as np, struct, os, sys, cv2, time
from concurrent.futures import ThreadPoolExecutor
import tools_mapvec as M
def bc1(img):   # img HxWx3 uint8 -> DXT1 blocks (range fit on the principal axis)
    h,w=img.shape[:2]; b=img.reshape(h//4,4,w//4,4,3).transpose(0,2,1,3,4).reshape(-1,16,3).astype(np.float32)
    m=b.mean(1,keepdims=True); d=b-m; cov=np.einsum('nij,nik->njk',d,d); ax=np.ones((len(b),3),np.float32)
    for _ in range(4): ax=np.einsum('njk,nk->nj',cov,ax); ax/=np.maximum(np.linalg.norm(ax,axis=1,keepdims=True),1e-6)
    t=np.einsum('nij,nj->ni',d,ax); lo=t.min(1,keepdims=True); hi=t.max(1,keepdims=True); ins=(hi-lo)/32; e0=np.clip(m[:,0]+ax*(hi-ins),0,255); e1=np.clip(m[:,0]+ax*(lo+ins),0,255)
    q=lambda e: (np.round(e[:,0]*31/255).astype(np.uint16)<<11)|(np.round(e[:,1]*63/255).astype(np.uint16)<<5)|np.round(e[:,2]*31/255).astype(np.uint16)
    c0,c1=q(e0),q(e1); sw=c0<c1; c0,c1=np.where(sw,c1,c0),np.where(sw,c0,c1)
    dq=lambda c: np.stack([(c>>11)*255/31,((c>>5)&63)*255/63,(c&31)*255/31],-1).astype(np.float32)
    p0,p1=dq(c0),dq(c1); pal=np.stack([p0,p1,(2*p0+p1)/3,(p0+2*p1)/3],1); ix=((b[:,:,None]-pal[:,None])**2).sum(-1).argmin(-1).astype(np.uint32); ix[c0==c1]=0
    bits=(ix<<(2*np.arange(16,dtype=np.uint32))).sum(1,dtype=np.uint32); o=np.zeros(len(b),np.dtype([('a','<u2'),('b','<u2'),('i','<u4')])); o['a'],o['b'],o['i']=c0,c1,bits; return o.tobytes()
def dds(path,img,mips=True):
    lv=[img]
    while mips and min(lv[-1].shape[:2])>8: lv.append(cv2.resize(lv[-1],None,fx=.5,fy=.5,interpolation=cv2.INTER_AREA))
    h,w=img.shape[:2]; H=struct.pack('<4sIIIIIII',b'DDS ',124,0x1|0x2|0x4|0x1000|0x80000|(0x20000 if len(lv)>1 else 0),h,w,w*h//2,0,len(lv))+b'\0'*44+struct.pack('<II4sIIIII',32,4,b'DXT1',0,0,0,0,0)+struct.pack('<IIIII',0x1000|(0x400008 if len(lv)>1 else 0),0,0,0,0)
    open(path,'wb').write(H+b''.join(bc1(i) for i in lv))
if __name__=='__main__':
    t0=time.time(); tiles=np.load('study/mmd/tiles.npy',allow_pickle=True)[0]
    with open('study/mmd/tiles.bin','wb') as f:
        for (cx,cy),d in sorted(tiles.items()):
            f.write(struct.pack('<BBBB',cx,cy,len(d),0))
            for l in d:
                n=f'supertile_{l}_{cx}_{cy}' if l[0]!='f' else f'supertile_fore_{cx}_{cy}_tile_{l[5:]}'; v=d[l].reshape(-1); u,inv=np.unique(v.view('V16'),return_inverse=True)
                assert len(u)<65535,(n,len(u)); f.write(struct.pack('<B',len(n))+n.encode()+struct.pack('<II',len(u),len(inv))+u.tobytes()+inv.astype('<u2').tobytes())
    print('tiles.bin %.1f s'%(time.time()-t0)); os.makedirs('study/mmd/dds',exist_ok=True)
    def one(rc):
        r,c=rc; k=(c-1)%3   # file columns: 0 and 1 are GTA's, 2 is ours, but the grid now starts one column west: file c = grid c
        img=M.paint(tiles,-8640+4500*c,8400-4500*r,2048,2048,4500/2048); 
        for s in('minimap_sea','minimap'): dds(f'study/mmd/dds/{s}_{r}_{c}.dds',img)
        return cv2.resize(img,(340,340),interpolation=cv2.INTER_AREA)
    with ThreadPoolExecutor(6) as ex: p=list(ex.map(one,[(r,c) for r in range(3) for c in range(3)]))
    a=np.vstack([np.hstack(p[r*3:r*3+3]) for r in range(3)]); cv2.imwrite('study/mmd/p_bit.jpg',a[...,::-1]); dds('study/mmd/dds/minimap_lod_128.dds',cv2.resize(a,(256,256),interpolation=cv2.INTER_AREA),False); print('%.1f s'%(time.time()-t0))
