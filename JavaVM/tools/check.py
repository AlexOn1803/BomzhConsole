# Checks that every external ref of a jar exists in the runtime classes dir (with inheritance).
import sys, os, struct, zipfile
sys.path.insert(0, os.path.dirname(__file__))
def parse(d):
    n=struct.unpack('>H',d[8:10])[0]; i=1; p=10; cp=[None]*n
    while i<n:
        t=d[p]
        if t==1: l=struct.unpack('>H',d[p+1:p+3])[0]; cp[i]=d[p+3:p+3+l].decode('utf8','replace'); p+=3+l
        elif t in(3,4): p+=5
        elif t in(5,6): p+=9; i+=1
        elif t in(7,8,16): cp[i]=('r',struct.unpack('>H',d[p+1:p+3])[0]); p+=3
        elif t in(9,10,11,12,18): cp[i]=(t,)+struct.unpack('>HH',d[p+1:p+5]); p+=5
        elif t==15: p+=4
        i+=1
    p+=2; this=cp[cp[struct.unpack('>H',d[p:p+2])[0]][1]]; p+=2
    s=struct.unpack('>H',d[p:p+2])[0]; sup=cp[cp[s][1]] if s else None; p+=2
    ni=struct.unpack('>H',d[p:p+2])[0]; p+=2; itf=[]
    for _ in range(ni): itf.append(cp[cp[struct.unpack('>H',d[p:p+2])[0]][1]]); p+=2
    mem=set()
    for kind in 'FM':
        c=struct.unpack('>H',d[p:p+2])[0]; p+=2
        for _ in range(c):
            _,ni_,di,ac=struct.unpack('>HHHH',d[p:p+8]); p+=8
            mem.add(('F ' if kind=='F' else '')+cp[ni_]+cp[di])
            for _ in range(ac): l=struct.unpack('>I',d[p+2:p+6])[0]; p+=6+l
    return this,sup,itf,mem
rt={}
for root,_,fs in os.walk(sys.argv[1]):
    for f in fs:
        if f.endswith('.class'):
            t,s,i,m=parse(open(os.path.join(root,f),'rb').read()); rt[t]=(s,i,m)
def has(c,m,seen=None):
    if c not in rt: return False
    s,i,mm=rt[c]
    if m in mm: return True
    return (s and has(s,m)) or any(has(x,m) for x in i) or (c!='java/lang/Object' and has('java/lang/Object',m))
cur=None; miss=0
for line in open(sys.argv[2]):
    if line.startswith('    '):
        m=line.strip()
        if cur in rt and not has(cur,m): print('MISSING',cur,m); miss+=1
    elif '/' in line and ':' not in line:
        cur=line.strip()
        if cur not in rt: print('MISSING CLASS',cur); miss+=1
print('missing:',miss)
