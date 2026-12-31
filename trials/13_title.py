"""Paints the menu title for the south doors. python 13_title.py FONT OUT.png [LEFT RIGHT]   White paint on black, 2048 x 1792: left half one door, right half the other."""
import numpy as np, sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter
FONT,OUT=sys.argv[1:3]; L,R=(sys.argv[3:5] if len(sys.argv)>4 else ('TRI','ALS')); W,H=2048,1792; g=np.random.default_rng(11)
def word(t,x0,x1,y0,y1):
    f=ImageFont.truetype(FONT,900); b=f.getbbox(t); m=Image.new('L',(b[2]-b[0],b[3]-b[1])); ImageDraw.Draw(m).text((-b[0],-b[1]),t,font=f,fill=255); print(t,m.size); im.paste(m.resize((x1-x0,y1-y0),Image.LANCZOS),(x0,y0))
im=Image.new('L',(W,H)); word(L,143,966,790,1735); word(R,1138,1916,790,1735); base=np.asarray(im,float)/255
def noise(s):
    n=g.normal(size=(H,W)); y=np.fft.fftfreq(H)[:,None]*H; x=np.fft.fftfreq(W)[None]*W; q=np.fft.ifft2(np.fft.fft2(n)*np.exp(-(x**2+y**2)/(s*s))).real; return q/q.std()
patch=noise(16); grain=noise(150); fine=noise(420)
wear=np.clip((patch*.95+grain*.85-2.05)*3,0,1); specks=(grain*.4+fine>2.35)
edge=np.asarray(im.filter(ImageFilter.GaussianBlur(3)),float)/255; a=np.clip((edge+fine*.05-.5)*6+.5,0,1)		# slightly ragged edge
a=a*(1-wear)*(1-specks*.95)
halo=np.asarray(im.filter(ImageFilter.GaussianBlur(14)),float)/255; a=np.maximum(a,(halo*(1-base)>g.random((H,W))*2.2+.03)*.55)		# overspray
ys,xs=np.where((base[:-1]>.5)&(base[1:]<.5))
for k in g.choice(len(xs),34,replace=False):		# runs
    x,y,n,w=xs[k],ys[k],int(g.uniform(25,120)),g.uniform(1.2,3)
    for j in range(n):
        if y+j<H: a[y+j,max(0,int(x-w)):int(x+w)+1]=np.maximum(a[y+j,max(0,int(x-w)):int(x+w)+1],.75*(1-j/n)**.5)
Image.fromarray((np.clip(a,0,1)*255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(.7)).save(OUT)
