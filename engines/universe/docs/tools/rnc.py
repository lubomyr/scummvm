import sys,os,glob,struct
def crc(d):
    c=0
    for b in d:
        c^=b
        for _ in range(8): c=(c>>1)^0xA001 if c&1 else c>>1
    return c
def unpack(d):
    ul,pl=struct.unpack('>II',d[4:12]); uc,pc=struct.unpack('>HH',d[12:16])
    s=d[18:18+pl]; assert crc(s)==pc,'packed crc'
    p=0;buf=0;n=0;out=bytearray()
    def bits(k):
        nonlocal p,buf,n
        v=0
        for i in range(k):
            if n==0:
                buf=(s[p] if p<len(s) else 0)|((s[p+1] if p+1<len(s) else 0)<<8); p+=2; n=16
            v|=(buf&1)<<i; buf>>=1; n-=1
        return v
    def table():
        c=bits(5); L=[bits(4) for _ in range(c)]; t={}; code=0
        for l in range(1,17):
            for i,x in enumerate(L):
                if x==l:
                    t[(l,code)]=i; code+=1
            code<<=1
        return t
    def sym(t):
        c=0
        for l in range(1,17):
            c=(c<<1)|bits(1)
            if (l,c) in t:
                i=t[(l,c)]
                return i if i<2 else (1<<(i-1))|bits(i-1)
        raise ValueError('huff')
    bits(2)
    while len(out)<ul:
        lit,dist,ln=table(),table(),table()
        for k in range(bits(16),0,-1):
            r=sym(lit); out+=s[p:p+r]; p+=r
            if k>1:
                o=sym(dist)+1; m=sym(ln)+2
                for _ in range(m): out.append(out[-o])
    assert crc(out)==uc,'unpacked crc'
    return bytes(out),18+pl
src,dst=sys.argv[1:3]
for f in sorted(glob.glob(src+'/*')):
    d=open(f,'rb').read(); b=os.path.basename(f); p=0; i=0; sizes=[]
    if d[:3]!=b'RNC': continue
    try:
        while True:
            q=d.find(b'RNC\x01',p)
            if q<0: break
            o,l=unpack(d[q:]); open(f'{dst}/{b}'+(f'.{i}' if i else ''),'wb').write(o); sizes.append((q,len(o))); p=q+l; i+=1
        print(b,sizes[:8],'chunks',i,'tail',len(d)-p)
    except Exception as e: print(b,'ERR',repr(e),sizes[:4])
