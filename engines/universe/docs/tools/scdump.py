import sys,struct
fn=sys.argv[1]; sys.argv=['x','/nonexistent','/x']; exec(open('tools/rnc.py').read())
d=open(fn,'rb').read(); B=0x78000
L=lambda o:struct.unpack('>I',d[o:o+4])[0]; W=lambda o:struct.unpack('>h',d[o:o+2])[0]; H=lambda o,n:[W(o+2*i) for i in range(n)]
P=lambda o:(L(o)-B) if L(o) else None
u,_=unpack(d[P(0x50):]); lg=P(0x6a); E=u[:L(lg)]
def txt(n):
    o=struct.unpack('>I',E[4*n:4*n+4])[0]; return E[o:E.index(b'\0',o)]
N=struct.unpack('>I',E[:4])[0]//4
print('screen',W(0x20),'size',H(0x26,2),'flags %x'%(W(0x2e)&0xffff),'persp',H(0x44,4),'desc %x'%(W(0x54)&0xffff))
print('OBJECT LIST'); o=P(0x18); ids=[]
while W(o)!=-1: print(' ',W(o),'xy',W(o+2),W(o+4),'fn %x'%L(o+6)); ids.append(W(o)); o+=10
print('OBJECT DEFS'); T=P(0x1c)
for i in range(max(ids)+1):
    q=L(T+4*i)-B; print(' ',i,'@%x'%(q+B),'flags %04x %08x'%(W(q)&0xffff,L(q+2)),'frame',W(q+6),'dx,dy',W(q+8),W(q+10),'w60 %x'%W(q+12),'update %x data %x ? %x ? %x ? %x'%tuple(L(q+14+4*k) for k in range(5)))
print('EXIT fns',['%x'%L(P(0x3c)+4*i) for i in range(4)]) if P(0x3c) is not None else 0
print('EXIT ZONES'); o=P(0x40)
while o and W(o)>=0: print(' ',H(o,5)); o+=10
print('HOTSPOTS'); o=P(0x4c)
while o and W(o)>=0: print(' ',H(o,11)); o+=22
print('ACTIONS'); o=P(0x56); i=0
while o and i<14 and o+42<=len(d): print(' ',i,H(o,7),'fn %x'%L(o+14),H(o+18,12)); o+=42; i+=1
print('ENTRANCES'); o=P(0x5a)
for i in range(4): print(' ',i,H(o,4),'fn %x'%L(o+8)); o+=12
for n,k in (('BEHIND',0x5e),('DIALOG',0x62),('TRIG',0x66)): print(n,d[P(k):P(k)+64].hex(' ',2) if P(k) is not None else None)
print('TEXTS',N)
for n in range(N): print(n,txt(n)[:160])
