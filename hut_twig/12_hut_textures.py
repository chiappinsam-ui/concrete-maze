"""Bark texture set and stone sounds for the hut. Run: python 12_hut_textures.py TEXDIR WAVDIR"""
import numpy as np, sys, os, wave
from PIL import Image
T,A=sys.argv[-2],sys.argv[-1]; os.makedirs(T,exist_ok=True); os.makedirs(A,exist_ok=True); g=np.random.default_rng(5); S=1024
def noise(fx,fy,p=1.0):
    """tileable band noise: fx cycles across, fy along"""
    n=g.normal(size=(S,S)); F=np.fft.fft2(n); y=np.fft.fftfreq(S,1/S)[:,None]; x=np.fft.fftfreq(S,1/S)[None]; r=np.sqrt((x/fx)**2+(y/fy)**2); F*=np.exp(-r**2)*r**p; q=np.fft.ifft2(F).real; return q/q.std()
# fibres run along V
h=.55*noise(26,3)+.35*noise(70,7)+.18*noise(170,24)+.16*noise(260,200); crack=np.clip(np.abs(noise(16,2.2))*2.2,0,1)**.6; h=h*.5+crack*.9
for _ in range(16):		# knots
    cx,cy,r=g.uniform(0,S),g.uniform(0,S),g.uniform(16,38); y,x=np.mgrid[:S,:S]; dx=(x-cx+S/2)%S-S/2; dy=((y-cy+S/2)%S-S/2)*.6; d=np.hypot(dx,dy)/r; h+=.9*np.exp(-(d-1)**2*6)*np.cos(d*7)*(d<2.2)-1.1*np.exp(-d**2*5)
h=(h-h.min())/(np.ptp(h)); gx=(np.roll(h,-1,1)-np.roll(h,1,1))*9; gy=(np.roll(h,-1,0)-np.roll(h,1,0))*9; n=np.stack([-gx,gy,np.ones_like(h)],-1); n/=np.linalg.norm(n,axis=-1,keepdims=True)
d=np.clip(.42+.75*(h-.35)+.05*noise(120,60),.08,1.15); warm=.5+.12*noise(5,4)[...,None]; bc=d[...,None]*(np.array([1.,.94,.86])*(1-warm)+np.array([.86,.90,.90])*warm); lichen=np.clip(noise(7,7)*1.2-1.75,0,1)[...,None]; bc=bc*(1-lichen*.6)+np.array([.62,.68,.52])*lichen*.6
u8=lambda a:(np.clip(a,0,1)*255+.5).astype(np.uint8)
Image.fromarray(u8(bc**(1/2.2)*.92)).save(T+'/T_Bark_BC.png'); Image.fromarray(u8(n*.5+.5)).save(T+'/T_Bark_N.png'); Image.fromarray(np.repeat(u8(.92-.30*h+.05*noise(90,40))[...,None],3,2)).save(T+'/T_Bark_R.png')
# ---- sounds: a small stone set down on clay, picked up, and the lot swept off
SR=48000
def out(n,x):
    x=x/np.abs(x).max()*.85; k=min(240,len(x)); x[-k:]*=np.linspace(1,0,k); w=wave.open(A+'/%s.wav'%n,'wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((x*32767).astype('<i2').tobytes()); w.close()
def lp(x,f): a=np.exp(-2*np.pi*f/SR); y=np.empty_like(x); s=0.
def filt(x,lo,hi): F=np.fft.rfft(x); f=np.fft.rfftfreq(len(x),1/SR); return np.fft.irfft(F/(1+(f/hi)**4)*(f/lo)**2/(1+(f/lo)**2),len(x))
def tap(L,f0,dec,bright,amp=1.):
    n=int(L*SR); t=np.arange(n)/SR; y=np.zeros(n)
    for k in range(9): f=f0*(1+k*g.uniform(.55,.8)); y+=np.sin(2*np.pi*f*t+g.uniform(0,6))*np.exp(-t/(dec/(1+k*.45)))*g.uniform(.4,1)*bright**k
    y+=filt(g.normal(size=n),900,9000)*np.exp(-t/.0035)*1.6; y+=np.sin(2*np.pi*(150+40*np.exp(-t/.01))*t)*np.exp(-t/.022)*1.3; return y*amp
for i in range(4):
    x=tap(.20,g.uniform(1900,2700),.013,.8); j=int(g.uniform(.018,.034)*SR); q=tap(.12,g.uniform(2600,3300),.008,.75,.32); x[j:j+len(q)]+=q; out('SW_Clack_%d'%(i+1),x)
for i in range(2):
    n=int(.17*SR); t=np.arange(n)/SR; x=filt(g.normal(size=n)*(g.random(n)<.25),1200,7000)*np.sin(np.pi*np.clip(t/.10,0,1))**2*.8; q=tap(.08,g.uniform(2800,3500),.006,.7,.5); j=int(.075*SR); x[j:j+len(q)]+=q; out('SW_Clack_Lift_%d'%(i+1),x)
n=int(1.0*SR); t=np.arange(n)/SR; x=filt(g.normal(size=n),500,5000)*np.sin(np.pi*np.clip(t/.75,0,1))**1.5*.35
for _ in range(85): j=int(g.beta(2,2.6)*.82*SR); q=tap(.10,g.uniform(1700,3600),g.uniform(.006,.014),.78,g.uniform(.1,.5)); e=min(n,j+len(q)); x[j:e]+=q[:e-j]
out('SW_Clack_Sweep',x)
