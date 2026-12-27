"""Universe (Amiga floppy) background decoder: 6-plane EHB image + per-line palette ("SPAC")."""
import struct,sys,zlib
def png(fn,w,h,rgb,scale=1):
    if scale>1:
        o=bytearray()
        for y in range(h):
            row=b''.join(rgb[3*(y*w+x):3*(y*w+x)+3]*scale for x in range(w)); o+=row*scale
        rgb=bytes(o); w*=scale; h*=scale
    raw=b''.join(b'\0'+rgb[y*w*3:(y+1)*w*3] for y in range(h))
    c=lambda t,b:struct.pack('>I',len(b))+t+b+struct.pack('>I',zlib.crc32(t+b))
    open(fn,'wb').write(b'\x89PNG\r\n\x1a\n'+c(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+c(b'IDAT',zlib.compress(raw))+c(b'IEND',b''))
def palettes(d,o):
    """16 fixed colours (regs 16-31), then per line a mask (bit 15 = reg 1) and the changed colours."""
    w=lambda p:int.from_bytes(d[p:p+2],'big')
    regs=[0]*16+[w(o+2*i) for i in range(16)]; p=o+32; out=[]
    for y in range(200):
        m=w(p); p+=2
        for i in range(15):
            if m&(0x8000>>i): regs[1+i]=w(p); p+=2
        rgb=[tuple(((c>>s)&15)*17 for s in(8,4,0)) for c in regs]
        out.append(rgb+[tuple(((c>>s)&15)//2*17 for s in(8,4,0)) for c in regs])
    return out,p
def planar(d,o,n=6,w=320,h=200):
    bpl=w//8; px=bytearray(w*h)
    for y in range(h):
        for x in range(w):
            v=0
            for k in range(n): v|=((d[o+k*bpl*h+y*bpl+(x>>3)]>>(7-(x&7)))&1)<<k
            px[y*w+x]=v
    return px
def tiles(px,d,mapo,tileo):
    px=bytearray(px); W,H=struct.unpack('>HH',d[mapo:mapo+4])
    for ty in range(H):
        for tx in range(W):
            t=d[mapo+8+ty*W+tx]
            if not t: continue
            for y in range(16):
                for x in range(16):
                    v=0
                    for k in range(6): v|=((d[tileo+t*192+k*32+y*2+(x>>3)]>>(7-(x&7)))&1)<<k
                    if v: px[(ty*16+y)*320+tx*16+x]=v
    return px
def colour(px,pal): return b''.join(bytes(pal[i//320][v]) for i,v in enumerate(px))
