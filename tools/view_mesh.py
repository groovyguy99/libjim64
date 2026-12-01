# Software-rasterise a libjim64 mesh dump (front + side view) to PNG for checking.
import sys, numpy as np
from PIL import Image
def load(p):
    rows=[l.split() for l in open(p) if not l.startswith('#')]
    return np.array(rows,dtype=np.float32)
def raster(v, atlas, axis, size=400):
    P=v[:,0:3].copy(); P-=P.mean(0)
    if axis=='side': P=P[:,[2,1,0]]*np.array([1,1,-1])
    xs,ys,zs=P[:,0],P[:,1],P[:,2]
    s=size*0.9/max(np.ptp(xs),np.ptp(ys),1e-3)
    sx=xs*s+size/2; sy=size/2-ys*s
    img=np.full((size,size,3),40,np.uint8); zb=np.full((size,size),-1e9)
    for t in range(0,len(v),3):
        x=sx[t:t+3]; y=sy[t:t+3]; z=zs[t:t+3]
        x0,x1=int(max(0,x.min())),int(min(size-1,x.max())+1); y0,y1=int(max(0,y.min())),int(min(size-1,y.max())+1)
        d=(x[1]-x[0])*(y[2]-y[0])-(x[2]-x[0])*(y[1]-y[0])
        if abs(d)<1e-6: continue
        X,Y=np.meshgrid(np.arange(x0,x1)+0.5,np.arange(y0,y1)+0.5)
        w1=((X-x[0])*(y[2]-y[0])-(x[2]-x[0])*(Y-y[0]))/d; w2=((x[1]-x[0])*(Y-y[0])-(X-x[0])*(y[1]-y[0]))/d; w0=1-w1-w2
        m=(w0>=0)&(w1>=0)&(w2>=0)
        if not m.any(): continue
        Z=w0*z[0]+w1*z[1]+w2*z[2]
        uv=v[t:t+3,3:5]; c=v[t:t+3,5:8]
        U=(w0*uv[0,0]+w1*uv[1,0]+w2*uv[2,0])*1024; V=(w0*uv[0,1]+w1*uv[1,1]+w2*uv[2,1])*1024
        tex=atlas[np.clip(V.astype(int),0,1023),np.clip(U.astype(int),0,1023)]
        C=(w0[...,None]*c[0]+w1[...,None]*c[1]+w2[...,None]*c[2])
        e1=v[t+1,0:3]-v[t,0:3]; e2=v[t+2,0:3]-v[t,0:3]; n=np.cross(e1,e2); n/=np.linalg.norm(n)+1e-9
        L=np.array([0.4,0.7,0.6]); L/=np.linalg.norm(L); sh=0.5+0.5*abs(n.dot(L))
        col=np.clip(tex[...,:3]*C*sh,0,255).astype(np.uint8)
        sub=zb[y0:y1,x0:x1]; ok=m&(Z>sub)
        sub[ok]=Z[ok]; img[y0:y1,x0:x1][ok]=col[ok]
    return img
atlas=np.frombuffer(open(sys.argv[2],'rb').read(),np.uint8).reshape(1024,1024,4).astype(np.float32)
v=load(sys.argv[1])
Image.fromarray(np.hstack([raster(v,atlas,'front'),raster(v,atlas,'side')])).save(sys.argv[3])
