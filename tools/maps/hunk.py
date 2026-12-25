"""Memory that ref_gl needs for a .bsp: our client has 32768 KB (Hunk_Begin 0x2000000 in gl_model.c), the r1q2 of others 16384, and dies over that. hunk.py <map.bsp>..."""
import struct,sys
import numpy as np
r=lambda n:(n+31)&~31
def hunk(p):
    d=open(p,'rb').read(); L=[struct.unpack_from('<ii',d,8+8*i) for i in range(19)]; n=lambda i,s:L[i][1]//s
    T={'light':r(L[7][1]),'vis':r(L[3][1]),'verts':r(n(2,12)*12),'edges':r((n(11,4)+1)*8),'surfedges':r(L[12][1]*1),'texinfo':r(n(5,76)*48),'planes':r(n(1,20)*2*20),'faces':r(n(6,20)*96),'nodes':r(n(4,28)*52),'leafs':r(n(8,28)*52),'marks':r(L[9][1]*2),'models':r(n(13,48)*64)}
    P=warp=np_=0
    V=np.frombuffer(d[L[2][0]:L[2][0]+L[2][1]],'<f4').reshape(-1,3); E=np.frombuffer(d[L[11][0]:L[11][0]+L[11][1]],'<u2').reshape(-1,2); S=np.frombuffer(d[L[12][0]:L[12][0]+L[12][1]],'<i4')
    for i in range(n(6,20)):
        _,_,fe,ne,ti=struct.unpack_from('<HhiHh',d,L[6][0]+20*i); fl=struct.unpack_from('<i',d,L[5][0]+76*ti+32)[0]
        if fl&8:
            Q=np.array([V[E[abs(s)][0 if s>=0 else 1]] for s in S[fe:fe+ne]]); lo,hi=Q.min(0),Q.max(0)
            k=[int(np.floor(hi[a]/64)-np.floor(lo[a]/64))+1 for a in range(3)]; a,b=sorted(k)[1:]; warp+=a*b*r(128+2*28+28)
        elif not fl&4: P+=r(128+(ne-4)*28)
    T['polys']=P; T['water']=warp; return T
for p in sys.argv[1:]:
    T=hunk(p); print(p.replace('\\','/').split('/')[-1],'%d KB of 32768 (16384 in other r1q2):'%(sum(T.values())/1024),' '.join('%s %d'%(k,v/1024) for k,v in sorted(T.items(),key=lambda x:-x[1])))
