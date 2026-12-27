import sys,os,re,glob,collections,struct
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from names import *; from api import C,SC,T
os.makedirs('named',exist_ok=True); tot=sum(C.values()); hit=conf=0; v=vh=0
for f in glob.glob('scn/*.s'):
    L=[l.rstrip('\n').split(': ',1) for l in open(f)]; adr={a for a,_ in L}; tgt=set()
    def hx(m):
        n=int(m[1]); return '#$%x'%n if 0x78000<=n<0x83000 else m[0]
    out=[]
    for a,s in L:
        m=re.match(r'moveal %a5@\(1370\),%fp',s)
        if m: continue
        m=re.match(r'j(sr|mp) %fp@\((\d+)\)',s)
        if m:
            k=int(m[2]); hit+=k in API; conf+=k in API and API[k][2]=='K'
            s=('CALL ' if m[1]=='sr' else 'JUMP ')+(API[k][0] if k in API else 'api_%x'%k)
        def sub(m):
            global v,vh
            v+=1; n=int(m[1]); vh+=n in VAR; return '['+VAR[n]+']' if n in VAR else '[var_%d]'%n
        s=re.sub(r'%a5@\((\d+)\)',sub,s); s=re.sub(r'#(\d{6})\b',hx,s)
        for t in re.findall(r'(?:0x|\$)(7[89a-f][0-9a-f]{3}|8[0-2][0-9a-f]{3})\b',s): tgt.add('0'+t)
        out.append((a,s))
    with open('named/'+os.path.basename(f),'w') as o:
        for a,s in out: o.write(('\nL_%s:\n'%a[1:] if a in tgt else '')+'  %s  %s\n'%(a,s))
print('calls',tot,'named',hit,'confident',conf,'vars',v,'named',vh,'unnamed used api',[hex(k) for k in T if C[k] and k not in API])
c=open('code_l.bin','rb').read(); rows=[]; o=0xf37c
sc={}
for f in open('scenes.txt').read().split(): sc[os.path.basename(f)]=1
for i in range(1,120):
    p,q=struct.unpack('>HI',c[o:o+6]); o+=6
    rows.append((i,p,q))
print([(i,p,hex(q)) for i,p,q in rows[:75]])
with open('deliver/engine_api.md','w') as o:
    o.write('# Universe (Amiga): функції рушія, які викликають сцени\n\nВиклик: `jsr zsuv(a6)`, таблиця переходів на початку `CODE.PRG`.\nK = прочитано в коді, P = припущення.\n\n| Зсув | Адреса | Назва | Викликів / сцен | Що робить | |\n|---|---|---|---|---|---|\n'.replace('zsuv','зсув'))
    for k in sorted(API,key=lambda k:-C[k]): o.write('| `$%x` | `$%x` | `%s` | %d / %d | %s | %s |\n'%(k,T[k],API[k][0],C[k],len(SC[k]),API[k][1],API[k][2]))
    o.write('\n## Структура об\'єкта (62 байти)\n\nГерой - перший об\'єкт, за ним ще 31.\n\n'+''.join('- `+%d` %s\n'%x for x in OBJ.items())+'- `+26`, `+34`, `+42` власні дані підпрограми об\'єкта\n- `+50` позиція в списку об\'єктів сцени\n\n## Змінні рушія (зсув від a5)\n\n'+''.join('- `%d` %s\n'%x for x in sorted(VAR.items())))
