# drives GoriBrowser.exe like the game does (shared memory), saves what it draws: python scripts/drive.py out_prefix "go example.com" "wait 3" "shot a" "click 640 300" "type hola" "key 13" "wheel -300"
import ctypes as C,ctypes.wintypes as WT,mmap,os,struct,subprocess,sys,time
from PIL import Image
W,H,HEAD=1280,720,8192; tot=HEAD+3*W*H*4; name='Local\\GoriBrowserTest'; m=mmap.mmap(-1,tot,name)
m[0:12]=struct.pack('<III',0x42524731,W,H); here=os.path.dirname(os.path.abspath(__file__)); exe=os.path.join(here,'..','target','run','GoriBrowser.exe'); data=os.path.abspath(os.path.join(here,'..','debug','data'))
u=lambda o:struct.unpack_from('<I',m,o)[0]; p=subprocess.Popen([exe,'--gb-shm='+name,'--gb-data='+data,'--gb-parent=%d'%os.getpid(),'--mute-audio']); t0=time.time()
while u(24)==0 and time.time()-t0<20 and p.poll() is None: time.sleep(.05)
print('ready',u(24),'after %.1fs'%(time.time()-t0),'exit',p.poll())
def ev(k,a=0,b=0,c=0,d=0): h=u(40); struct.pack_into('<Iiiii',m,64+(h%256)*20,k,a,b,c,d); struct.pack_into('<I',m,40,(h+1)&0xffffffff)
def shot(n): f=u(16); o=HEAD+f*W*H*4; Image.frombuffer('RGBA',(W,H),bytes(m[o:o+W*H*4]),'raw','BGRA',0,1).convert('RGB').save(sys.argv[1]+n+'.jpg',quality=88); print('shot',n,'frame',u(12),'loading',u(28),'title',bytes(m[64+256*20+1024:64+256*20+1280]).split(b'\0')[0].decode('utf8','replace'))
time.sleep(1)
for c in sys.argv[2:]:
    k,_,v=c.partition(' ')
    if k=='wait': time.sleep(float(v))
    elif k=='shot': shot(v)
    elif k=='go': b=v.encode()+b'\0'; o=64+256*20; m[o:o+len(b)]=b; struct.pack_into('<I',m,48,u(48)+1)
    elif k=='click': x,y=map(int,v.split()); ev(1,x,y); time.sleep(.05); ev(2,0,1,1,16); time.sleep(.06); ev(2,0,0,1,0); time.sleep(.2)
    elif k=='type':
        for ch in v: ev(5,0,ord(ch)); time.sleep(.02)
    elif k=='key': n=int(v); ev(4,0,n); (ev(5,0,n) if n in(8,13) else None); ev(4,1,n)
    elif k=='wheel': ev(3,0,int(v))
    elif k=='ev': ev(*map(int,v.split()))
    elif k=='cmd': ev(7,int(v))
    elif k=='fps': a=u(12); time.sleep(3); print('fps %.1f'%((u(12)-a)/3))
ev(9); t0=time.time()
try: p.wait(10); print('closed in %.1fs'%(time.time()-t0),p.returncode)
except Exception: print('did not close'); p.kill()
