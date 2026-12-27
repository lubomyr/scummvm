import struct,re,glob,collections,sys,subprocess
c=open('code_l.bin','rb').read()
T={}
o=8
while c[o:o+2]==b'\x4e\xf9': T[o-8]=struct.unpack('>I',c[o+2:o+6])[0]; o+=6
C=collections.Counter(); SC=collections.defaultdict(set)
for f in glob.glob('scn/*.s'):
    for l in open(f):
        m=re.search(r'j(?:sr|mp) %fp@\((\d+)\)',l)
        if m: C[int(m[1])]+=1; SC[int(m[1])].add(f)
lines=[(int(l.split(':')[0],16),l.rstrip('\n').split('\t')[-1]) for l in open('codel.s') if re.match(r'[0-9a-f]+:\t',l) and l.count('\t')>=2]
idx={a:i for i,(a,_) in enumerate(lines)}
def body(a,mx=60):
    out=[];far=a
    if a not in idx: return ['?? not aligned']
    for i in range(idx[a],min(idx[a]+mx,len(lines))):
        x,s=lines[i]; out.append('  %x: %s'%(x,s))
        m=re.match(r'(b|db)\w+ (?:%d\d,)?0x([0-9a-f]+)$',s)
        if m and not s.startswith(('bsr','bra')) : far=max(far,int(m[2],16))
        if re.match(r'(rts|bra|jmp)',s) and x>=far: break
    return out
if __name__=='__main__':
    ks=sorted(T,key=lambda k:-C[k])
    if sys.argv[1]=='t': print(len(T),'exported',sum(1 for k in T if C[k]),'used by scenes'); print(' '.join('%x>%x:%d/%d'%(k,T[k],C[k],len(SC[k])) for k in ks))
    else:
        lo,hi=int(sys.argv[1]),int(sys.argv[2])
        for k in ks[lo:hi]: print('### api %x -> %x calls %d scenes %d'%(k,T[k],C[k],len(SC[k]))); print('\n'.join(body(T[k],int(sys.argv[3]))))
