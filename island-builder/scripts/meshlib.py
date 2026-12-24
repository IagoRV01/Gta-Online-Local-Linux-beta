# meshlib.py: every model of the preview as triangles (ours from out_prev/scene.bin, the game's props from pd_* and debug/pm*.bin), for the Python checkers
import json,os,struct,numpy as np
R=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
class Meshes:
    def __init__(s,out='out_prev'):
        s.sj=json.load(open(f'{R}/{out}/scene.json')); s.sb=np.memmap(f'{R}/{out}/scene.bin',np.uint8,'r'); s.packs=[]; s.c={}; s.pm={}
        for p in ('pd_props','pd_extra','pd_mhc','pd_hawick'):
            if os.path.exists(f'{R}/{p}/meshes.json'): s.packs.append((json.load(open(f'{R}/{p}/meshes.json'))['models'],np.memmap(f'{R}/{p}/meshes.bin',np.uint8,'r')))
        for f in ('pm.bin','pm2.bin','pm3.bin'):
            if os.path.exists(f'{R}/debug/{f}'):
                b=open(f'{R}/debug/{f}','rb').read(); o=0
                while o<len(b): l=b[o]; o+=1; n=b[o:o+l].decode(); o+=l; c=struct.unpack_from('<i',b,o)[0]; o+=4; s.pm[n]=np.frombuffer(b,'<f4',c*9,o).reshape(-1,3,3); o+=c*36
    def __call__(s,n):   # triangles (k,3,3) in the model's frame, None when unknown
        if n in s.c: return s.c[n]
        o=[]
        if n in s.sj['models']:
            for p in s.sj['models'][n]['parts']:
                v=np.frombuffer(s.sb[p['v']:p['v']+p['nv']*72],'<f4').reshape(-1,18)[:,:3]; o.append(v[np.frombuffer(s.sb[p['i']:p['i']+p['ni']*4],'<u4')].reshape(-1,3,3))
        else:
            for m,b in s.packs:
                if n in m:
                    for p in m[n]['parts']:
                        ix=np.frombuffer(b[p['i']:p['i']+p['ni']*4],'<u4'); v=np.frombuffer(b[p['v']:p['v']+(int(ix.max())+1)*32],'<f4').reshape(-1,8)[:,:3]; o.append(v[ix].reshape(-1,3,3))
                    break
            else:
                if n in s.pm: o.append(s.pm[n])
                elif n.startswith('isnrk_') and n[6:] in s.pm: o.append(s.pm[n[6:]])
        s.c[n]=np.concatenate(o).astype(np.float64) if o else None; return s.c[n]
