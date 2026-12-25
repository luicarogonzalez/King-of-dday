"""python look_md2.py out.png model.md2 [model...]: each one from two sides, textured. Files from the client folder or its paks"""
import os,struct,glob,sys,io,math
import numpy as np
from PIL import Image
R=r'D:\2022\dday-client\dday'; IDX={}
for p in sorted(glob.glob(R+r'\*.pak')):
    f=open(p,'rb'); h=f.read(12); o,l=struct.unpack('<ii',h[4:]); f.seek(o); D=f.read(l)
    for i in range(0,l,64):
        n=D[i:i+56].split(b'\0')[0].decode('latin-1').lower(); a,z=struct.unpack_from('<ii',D,i+56); IDX[n]=(p,a,z)
def load(n):
    n=n.replace('\\','/').lower()
    q=os.path.join(R,n)
    if n in IDX: p,a,z=IDX[n]; f=open(p,'rb'); f.seek(a); return f.read(z)
    if os.path.exists(q): return open(q,'rb').read()
def image(n):
    b=os.path.splitext(n)[0]
    for e in ('.tga','.png','.jpg','.pcx'):
        d=load(b+e)
        if d:
            try: return Image.open(io.BytesIO(d)).convert('RGB'),b+e
            except Exception as x: pass
def md2(n):
    b=load(n); h=struct.unpack_from('<17i',b); sw,sh=h[2],h[3]; st=np.array([struct.unpack_from('<hh',b,h[12]+4*i) for i in range(h[7])],float)/[sw,sh]
    T=[struct.unpack_from('<6H',b,h[13]+12*i) for i in range(h[8])]; o=h[14]; s=np.array(struct.unpack_from('<3f',b,o)); t=np.array(struct.unpack_from('<3f',b,o+12)); V=np.frombuffer(b,np.uint8,h[6]*4,o+40).reshape(-1,4)[:,:3]*s+t
    sk=[b[h[11]+64*i:h[11]+64*i+64].split(b'\0')[0].decode('latin-1') for i in range(h[5])]
    return V,st,np.array(T),sk
def render(V,st,T,tex,yaw,W=300,H=230,pitch=18):
    a,p=math.radians(yaw),math.radians(pitch); c=(V.min(0)+V.max(0))/2; P=V-c; x=P[:,0]*math.cos(a)-P[:,1]*math.sin(a); y=P[:,0]*math.sin(a)+P[:,1]*math.cos(a); z=P[:,2]
    sx=x; sy=z*math.cos(p)+y*math.sin(p)*1; d=y*math.cos(p)-z*math.sin(p); k=min(W/(np.ptp(sx)+1),H/(np.ptp(sy)+1))*.92; X=W/2+(sx-(sx.min()+sx.max())/2)*k; Y=H/2-(sy-(sy.min()+sy.max())/2)*k
    img=np.full((H,W,3),(120,130,140),np.uint8); zb=np.full((H,W),1e9); tw,th=tex.size; tx=np.asarray(tex)
    for t in T:
        i,j=t[:3],t[3:]; ax,ay=X[i],Y[i]; ar=(ax[1]-ax[0])*(ay[2]-ay[0])-(ax[2]-ax[0])*(ay[1]-ay[0])
        if ar<1e-6: continue        # the back of it, as the game
        n=np.cross(V[i[1]]-V[i[0]],V[i[2]]-V[i[0]]); n=n/(np.linalg.norm(n)+1e-9); L=.55+.45*abs(n@np.array([.4,.3,.86]))
        x0,x1=int(max(0,ax.min())),int(min(W-1,ax.max()+1)); y0,y1=int(max(0,ay.min())),int(min(H-1,ay.max()+1))
        if x1<x0 or y1<y0: continue
        gx,gy=np.meshgrid(np.arange(x0,x1+1),np.arange(y0,y1+1)); w1=((gx-ax[0])*(ay[2]-ay[0])-(ax[2]-ax[0])*(gy-ay[0]))/ar; w2=((ax[1]-ax[0])*(gy-ay[0])-(gx-ax[0])*(ay[1]-ay[0]))/ar; w0=1-w1-w2; m=(w0>=-.001)&(w1>=-.001)&(w2>=-.001); dd=w0*d[i[0]]+w1*d[i[1]]+w2*d[i[2]]; m&=dd<zb[y0:y1+1,x0:x1+1]
        u=w0*st[j[0],0]+w1*st[j[1],0]+w2*st[j[2],0]; v=w0*st[j[0],1]+w1*st[j[1],1]+w2*st[j[2],1]; col=tx[np.clip((v*th).astype(int),0,th-1),np.clip((u*tw).astype(int),0,tw-1)]*L
        img[y0:y1+1,x0:x1+1][m]=np.clip(col[m],0,255); zb[y0:y1+1,x0:x1+1][m]=dd[m]
    return Image.fromarray(img)
if __name__=='__main__':
    from PIL import ImageDraw
    N=sys.argv[2:]; C=4; out=Image.new('RGB',(C*300,((len(N)+1)//2)*250))
    for k,n in enumerate(N):
        V,st,T,sk=md2(n); im=None
        for s in sk+[n[:-4]+'.pcx',os.path.dirname(n)+'/skin.pcx']:
            im=image(s)
            if im: break
        tex=im[0] if im else Image.new('RGB',(8,8),(200,60,200))
        for q,yaw in enumerate((35,215)): out.paste(render(V,st,T,tex,yaw),((k%2*2+q)*300,k//2*250+18))
        ImageDraw.Draw(out).text((k%2*600+4,k//2*250+3),'%s  %s  skin %s'%(n.replace('models/',''),[int(x) for x in np.ptp(V,axis=0)],im and im[1]),fill=(255,255,255))
    out.save(sys.argv[1])
