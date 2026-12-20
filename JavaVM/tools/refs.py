# Lists every external class/method/field a jar references (outside the jar itself).
import sys, zipfile, struct
def cp_parse(d):
    n=struct.unpack('>H',d[8:10])[0]; i=1; p=10; cp=[None]*n
    while i<n:
        t=d[p]
        if t==1: l=struct.unpack('>H',d[p+1:p+3])[0]; cp[i]=('u',d[p+3:p+3+l].decode('utf8','replace')); p+=3+l
        elif t in(3,4): cp[i]=('i',); p+=5
        elif t in(5,6): cp[i]=('l',); p+=9; i+=1
        elif t==7: cp[i]=('c',struct.unpack('>H',d[p+1:p+3])[0]); p+=3
        elif t==8: cp[i]=('s',); p+=3
        elif t in(9,10,11,12): a,b=struct.unpack('>HH',d[p+1:p+5]); cp[i]=(t,a,b); p+=5
        elif t==15: p+=4
        elif t==16: p+=3
        elif t==18: p+=5
        else: raise Exception('tag %d'%t)
        i+=1
    return cp
z=zipfile.ZipFile(sys.argv[1]); own=set(n[:-6] for n in z.namelist() if n.endswith('.class'))
refs={}
ver=set()
for n in z.namelist():
    if not n.endswith('.class'): continue
    d=z.read(n); ver.add(struct.unpack('>H',d[6:8])[0]); cp=cp_parse(d)
    U=lambda k: cp[k][1]
    for e in cp:
        if e and e[0] in (9,10,11):
            cls=U(cp[e[1]][1]); nt=cp[e[2]]; name=U(nt[1]); desc=U(nt[2])
            if cls.lstrip('[') not in own and not cls.startswith('['):
                refs.setdefault(cls,set()).add(('F ' if e[0]==9 else '')+name+desc)
        if e and e[0]=='c':
            c=U(e[1])
            if c not in own and not c.startswith('['): refs.setdefault(c,set())
print('class versions:',ver, 'own classes:',len(own))
print(z.read('META-INF/MANIFEST.MF').decode('utf8','replace'))
for c in sorted(refs):
    print(c); [print('   ',m) for m in sorted(refs[c])]
