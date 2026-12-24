# pool_cams.py <out.sh>: per pool of the island one picture over the coping, one from low outside (its flank and the ground there), for the running game (isl.sh)
import re,sys,math
t=open('out_apt/island_data.h').read(); t=t[t.index('ISLAND_POOLS[][7]'):]; t=t[:t.index(';')]
P=[tuple(float(v.strip(' f')) for v in m.split(',')) for m in re.findall(r'\{([-\d.f, ]+)\}',t)]; out=[]
for i,(x,y,hw,hd,h,z,d) in enumerate(P):
    a=math.radians(h); c,s=math.cos(a),math.sin(a); W=lambda u,v:(x+u*c-v*s,y+u*s+v*c)
    e=W(hw+3.5,-hd-3.5); f=W(-hw*.6,hd*.6); g=W(hw+4.5,hd*.2); k=W(hw,0)
    out.append((i,e,z+2.4,f,z-1)); out.append((i,g,z+.5,k,z-.6))
q=[]
for n,(i,e,ez,f,fz) in enumerate(out):
    pre='tpx %.1f %.1f %.1f 0\\n'%(e[0],e[1],ez+30) if n%2==0 else ''
    q.append('"%scamat %.2f %.2f %.2f %.2f %.2f %.2f 65" %s @pool%d%s'%(pre,e[0],e[1],ez,f[0],f[1],fz,'4' if n%2==0 else '0.6',i,'ab'[n%2]))
half=sys.argv[2] if len(sys.argv)>2 else None
if half=='1': q=q[:len(q)//2//2*2]
if half=='2': q=q[len(q)//2//2*2:]
open(sys.argv[1],'w',newline='\n').write('mkdir -p ~/isl/shots; timeout 58 bash ~/isl/isl.sh "freeze 1\\ntime 12" 1 '+' '.join(q)+' | tail -3\n'); print(len(q),'shots')
