"""Object animation scripts: word frame delay, word byte length, then frames (>=0) or commands (<0)."""
import struct,sys
OPS={4:('delete',''),8:('goto','l'),12:('wait','w'),16:('waitRandom mask,base','ww'),20:('op20','wl'),24:('setVar.l','wl'),28:('setVar.w','ww'),32:('setVar.b','ww'),36:('setObj.l','wl'),40:('setObj.w','ww'),44:('setObj.b','ww'),48:('call','l'),
52:('addObj.l','wl'),56:('addObj.w','ww'),60:('addObj.b','ww'),64:('addVar.l','wl'),68:('addVar.w','ww'),72:('addVar.b','ww'),76:('spawn x,y,def','wwl'),80:('spawnRel x,y,def','wwl'),84:('pathX','l'),88:('pathY','l'),92:('heroPathX','l'),96:('heroPathY','l'),100:('stop',''),
112:('poke.l','ll'),116:('poke.w','lw'),120:('poke.b','lw'),124:('setXY','ww'),128:('setCounter','ww'),132:('loop','ww'),136:('addXY','ww'),140:('heroSetXY','ww'),144:('heroAddXY','ww'),148:('heroSetXDepth','ww'),152:('heroSetXYDepth','www'),156:('heroSetDepth','w'),160:('heroAddDepth','w'),164:('speech x,y,text','www')}
def dis(d,a,B=0x78000):
    o=a-B; dl,n=struct.unpack('>hh',d[o:o+4]); e=o+4+n; p=o+4; out=[]
    while p<e:
        w=struct.unpack('>h',d[p:p+2])[0]; p+=2
        if w>=0: out.append('f%d'%w); continue
        nm,ar=OPS.get(-w,('??%d'%w,'')); v=[]
        for c in ar:
            if c=='l': v.append('$%x'%struct.unpack('>I',d[p:p+4])[0]); p+=4
            else: v.append(str(struct.unpack('>h',d[p:p+2])[0])); p+=2
        out.append('<%s %s>'%(nm,','.join(v)))
    return 'delay %d: '%dl+' '.join(out)
