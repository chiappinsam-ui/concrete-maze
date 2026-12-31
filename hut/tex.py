import numpy as np
from PIL import Image,ImageDraw,ImageFont,ImageFilter
rng=np.random.default_rng(7); N=2048
def fb(sx,sy,oct=5,seed=0,p=.5):
    r=np.random.default_rng(seed); out=np.zeros((N,N)); a=1;t=0
    fy=np.fft.fftfreq(N)[:,None]*N; fx=np.fft.fftfreq(N)[None]*N
    w=r.standard_normal((N,N)); F=np.fft.fft2(w)
    k=np.sqrt((fx/sx)**2+(fy/sy)**2); amp=1/(1+k**1.9); amp[0,0]=0; o=np.real(np.fft.ifft2(F*amp)); return (o-o.mean())/o.std()
n01=lambda a:np.clip((a+2.2)/4.4,0,1)
# grain runs along x
warp=fb(2,3,seed=1); y=np.arange(N)[:,None]/N; 
rings=np.sin(2*np.pi*(14*y)+warp*2.3+fb(3,18,seed=2)*.8); fine=fb(3,420,seed=3); mid=fb(3,90,seed=4); big=fb(3,5,seed=5)
cr=fb(5,130,seed=6); crack=np.clip((cr-1.75)*1.8,0,1)
h=.5+.10*rings+.10*mid+.09*fine-.55*crack
# knots
yy,xx=np.mgrid[0:N,0:N]
for _ in range(7):
    cx,cy=rng.integers(0,N,2); r=rng.uniform(16,34); dx=(xx-cx+N/2)%N-N/2; dy=(yy-cy+N/2)%N-N/2; d=np.sqrt((dx/1.7)**2+dy**2)/r; k=np.exp(-d**2); h=h*(1-k)+k*(.30+.12*np.sin(d*16))
g=n01(rings*.7+mid*.8+fine*.7+big*.5)
A=np.array([.115,.098,.080]); B=np.array([.36,.335,.30]); C=A+(B-A)*g[...,None]; brown=np.array([.23,.155,.095]); m=n01(fb(3,4,seed=8)*1.1)[...,None]*.55; C=C*(1-m)+C.mean(-1,keepdims=True)*brown/brown.mean()*m
C*=np.clip(h*1.3+.32,.25,1.25)[...,None]; C*=(1-.75*crack)[...,None]
srgb=lambda c:np.where(c<=.0031308,c*12.92,1.055*np.clip(c,1e-9,None)**(1/2.4)-.055)
Image.fromarray((np.clip(srgb(C),0,1)*255).astype('u1')).save('T_Wood_BC.png')
R=np.clip(.80-.10*(g-.5)+.12*crack,0,1); Image.fromarray((np.repeat(R[...,None],3,2)*255).astype('u1')).save('T_Wood_R.png')
def nrm(h,s):
    gx=(np.roll(h,-1,1)-np.roll(h,1,1))*s; gy=(np.roll(h,-1,0)-np.roll(h,1,0))*s; v=np.dstack([-gx,gy,np.ones_like(h)]); v/=np.linalg.norm(v,axis=2,keepdims=True); return Image.fromarray(((v*.5+.5)*255).astype('u1'))
nrm(h,7).save('T_Wood_N.png')
# ---- the slate map board: 31 x 31 cells of 6.4 cm on 210 cm
S=4096; px=S/210; cell=6.4*px; o=(S-31*cell)/2; r=np.random.default_rng(3)
im=Image.new('L',(S,S),0); d=ImageDraw.Draw(im)
for i in range(32): 
    p=o+i*cell; d.line([(o,p),(S-o,p)],fill=92,width=5); d.line([(p,o),(p,S-o)],fill=92,width=5)
f=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',88)
gl=Image.new('L',(S,S),0); q=ImageDraw.Draw(gl); a,b=o+14*cell,o+17*cell; q.rectangle([a,a,b,b],fill=255)
globals_=(o,cell)
wear=np.array(Image.fromarray((n01(fb(60,60,seed=11))*255).astype('u1')).resize((S,S)))/255.; sm=np.array(Image.fromarray((n01(fb(8,8,seed=12))*255).astype('u1')).resize((S,S)))/255.; gr=np.array(Image.fromarray((n01(fb(700,700,seed=13))*255).astype('u1')).resize((S,S)))/255.
# image x -> right as the reader stands, image y -> down towards the reader
for t,x,y in(('W',.5*S,o*.5),('N',S-o*.5,.5*S),('E',.5*S,S-o*.5),('S',o*.5,.5*S)): d.text((x,y),t,fill=235,font=f,anchor='mm')
L=np.array(im)/255.*(.55+.6*wear); G=np.array(gl)/255.
base=np.array([.085,.092,.096])[None,None]*(.70+.45*sm+.35*(gr-.5))[...,None]
col=base*(1-L[...,None])+np.array([.62,.60,.54])*L[...,None]; col=col*(1-.42*G[...,None])+np.array([.10,.17,.055])*(.42*G)[...,None]*(.7+.6*wear[...,None])
Image.fromarray((np.clip(srgb(col),0,1)*255).astype('u1')).resize((2048,2048),Image.LANCZOS).save('T_MapBoard_BC.png')
Rr=np.clip(.52+.25*(gr-.5)+.35*L,0,1); Image.fromarray((np.repeat(Rr[...,None],3,2)*255).astype('u1')).resize((2048,2048)).save('T_MapBoard_R.png')
hh=np.array(Image.fromarray(((.5+.12*gr-.35*np.array(im)/255.)*255).clip(0,255).astype('u1')).resize((2048,2048),Image.LANCZOS))/255.; nrm(hh,4).save('T_MapBoard_N.png')
o2=Image.new('RGB',(1536,768)); o2.paste(Image.open('T_Wood_BC.png').resize((768,768)),(0,0)); o2.paste(Image.open('T_MapBoard_BC.png').resize((768,768)),(768,0)); o2.save('tex.jpg')
