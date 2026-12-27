import sys,os,re,struct,subprocess,collections
sys.argv=[sys.argv[0],'/nonexistent','/x']
exec(open('tools/rnc.py').read())
B=0x78000
def dis(fn,off,n):
    t=subprocess.run(['m68k-linux-gnu-objdump','-b','binary','-m','m68k:68000','-D','--adjust-vma=0x78000',f'--start-address={B+off}',f'--stop-address={B+min(off+n,os.path.getsize(fn))}',fn],capture_output=True,text=True).stdout
    R=[]
    for l in t.splitlines():
        m=re.match(r'\s*([0-9a-f]+):\t([0-9a-f ]+?)\s*(?:\t(.*))?$',l)
        if not m: continue
        a=int(m[1],16)-B; k=len(m[2].replace(' ',''))//2
        if m[3] is None: R[-1][1]+=k
        else: R.append([a,k,m[3].strip()])
    return R
TERM=re.compile(r'^(rts|rte|bra|jmp)'); BR=re.compile(r'^(b[a-z]{2}[swl]?|db[a-z]+|jsr|jmp)\b.*?0x([0-9a-f]+)')
def walk(fn,off,lim):
    """linear block from off to its terminator; None if it does not look like code"""
    o=off; out=[]
    while o<lim:
        for a,k,s in dis(fn,o,240):
            if a+k>min(o+232,lim) and not TERM.match(s): break
            if '.short' in s or 'illegal' in s or re.match(r'(orib #-?\d+,%d0$|cmp2|chk2|cas|moves|movep|f[a-z]+ |trapv|cp|p[a-z]*mmu)',s): return None
            out.append((a,k,s))
            if TERM.match(s): return out
        n=out[-1][0]+out[-1][1] if out else o
        if n<=o: return None
        o=n
        if len(out)>900: return None
    return None
tot=collections.Counter(); API=collections.Counter(); rows=[]; ins_total=0; texts={}
for fn in open('scenes.txt').read().split():
    d=open(fn,'rb').read(); L=lambda o:struct.unpack('>I',d[o:o+4])[0]
    t=L(0x50)-B if L(0x50) else 0; tl=0; tu=0; lang=[]
    if t and d[t:t+4]==b'RNC\x01':
        u,tl=unpack(d[t:]); tu=len(u); g=L(0x6a)-B if L(0x6a) else 0
        lang=[L(g+4+4*i) for i in range(4)] if g>0 else []; texts[fn]=(u,lang)
    lim=t if tl else len(d)
    strong=set(); cand=set()
    for o in (0x6e,0x72):
        if L(o): strong.add(L(o)-B)
    for o in range(0x76,lim-3,2):
        v=L(o)-B
        if 0x76<=v<lim and v%2==0: cand.add(v)
    code={}; seen=set(); st=sorted(strong|cand); n=0
    while st:
        o=st.pop()
        if o in seen or o in code: continue
        seen.add(o); w=walk(fn,o,lim)
        if not w: continue
        if o not in strong and len(w)<2 and w[0][2]!='rts': continue
        for a,k,s in w:
            if a in code: break
            code[a]=(k,s); m=BR.match(s)
            if m:
                v=int(m[2],16)-B
                if 0<=v<lim: strong.add(v); st.append(v)
    cov=bytearray(len(d))
    for a,(k,s) in code.items(): cov[a:a+k]=b'\1'*k
    cb=sum(cov); W=lambda o:d[o:o+2]
    left=sum(1 for o in range(0,lim,2) if W(o)==b'\x4e\x75' and not cov[o])
    for a,(k,s) in code.items():
        m=re.match(r'jsr %fp@\(([0-9a-f]+)\)',s)
        if m: API[int(m[1])]+=1
    rows.append((os.path.basename(fn),len(d),cb,len(code),tl,tu,lim-0x76-cb,left))
    tot.update(size=len(d),code=cb,ins=len(code),text=tl,textu=tu,tables=lim-0x76-cb,left=left,rts=sum(s=='rts' for k,s in code.values()))
    open('scn/'+os.path.basename(fn)+'.s','w').write('\n'.join('%06x: %s'%(a+B,code[a][1]) for a in sorted(code)))
for r in rows: print('%-18s size %6d code %6d (%5d ins) text %6d->%6d tables %6d uncovered-rts %d'%r)
print(dict(tot)); print('API',len(API),API.most_common(30))
ok=sum(sum(l)==len(u) for u,l in texts.values()); print('texts',len(texts),'language sizes add up',ok)
u,l=texts['parts/PART1.DAT_0270cc']; p=0
for z in l: print(z,len(u[p:p+z]),u[p:p+z][-200:].decode('latin1').replace('\0','|')[:200]); p+=z
import re as _r
