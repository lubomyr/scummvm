"""Universe "SP" sprite decoder. Command words: low nibble = opcode, rest = argument."""
import struct
class Frame:
    def __init__(s,w,h,px,yo): s.w,s.h,s.px,s.yo=w,h,px,yo   # px: colour index or -1 (transparent)
    def mirror(s): return Frame(s.w,s.h,[s.px[y*s.w+s.w-1-x] for y in range(s.h) for x in range(s.w)],s.yo)
def decode(d):
    assert d[:2]==b'SP'; n=struct.unpack('>H',d[2:4])[0]; c=list(struct.unpack('>%dH'%(n//2),d[4:4+n])); p=4+n
    F=[]; w=h=mask=on=yo=hw=0; i=0
    while i<len(c):
        op,a=c[i]&15,c[i]>>4; i+=1
        if op==0: h=a
        elif op==1: w=a
        elif op==7: mask=a
        elif op==8: on=a          # planes forced to 1
        elif op==9: yo=a
        elif op==4: hw=a          # hardware sprite mode, a = sprites per frame
        elif op in(2,6):
            for _ in range(max(a,1)):
                if hw:
                    px=[-1]*(16*hw*h)
                    for s in range(hw):
                        for y in range(h):
                            A,B=struct.unpack('>HH',d[p:p+4]); p+=4
                            for x in range(16):
                                v=(A>>(15-x)&1)|(B>>(15-x)&1)<<1
                                if v: px[y*16*hw+s*16+x]=16+v
                    F.append(Frame(16*hw,h,px,yo)); continue
                pl=[k for k in range(8) if mask>>k&1]; sz=w*h; px=[]
                for y in range(h):
                    for x in range(w*8):
                        v=0
                        for j,k in enumerate(pl): v|=(d[p+j*sz+y*w+(x>>3)]>>(7-(x&7))&1)<<k
                        px.append(v|on if v else -1)
                p+=sz*len(pl); F.append(Frame(w*8,h,px,yo))
        elif op==11: first=c[i]; i+=1; F+= [f.mirror() for f in F[first:a+1]]
        elif op==3: break
    return F,p
