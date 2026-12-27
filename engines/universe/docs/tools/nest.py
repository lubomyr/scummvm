import sys,glob,os,struct
sys.argv=[sys.argv[0],'/nonexistent','/x']+sys.argv[1:]
exec(open(os.path.dirname(os.path.abspath(__file__))+'/rnc.py').read())
for f in sorted(glob.glob('out/PART*.DAT'))+['out/INTRO.DAT','out/KING.DAT','out/BOOK.DAT']:
    d=open(f,'rb').read(); p=0; r=[]
    while (q:=d.find(b'RNC\x01',p))>=0:
        try: o,l=unpack(d[q:])
        except Exception as e: p=q+4; r.append('ERR'); continue
        open('parts/%s_%06x'%(os.path.basename(f),q),'wb').write(o)
        code=o.count(b'\x4e\x75'); jsr=o.count(b'\x4e\xb9')+o.count(b'\x4e\xad')+o.count(b'\x4e\xae'); 
        r.append((hex(q),q-p,len(o),'rts%d'%code,'jsr%d'%jsr)); p=q+l
    print(os.path.basename(f),len(r),'tail',len(d)-p); print('  ',r[:9])
