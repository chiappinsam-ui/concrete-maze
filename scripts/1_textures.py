
import bpy, numpy as np, time
B='C:/Users/Sam/Documents/ConcreteMaze'
t0=time.time()
def log(*a): print(round(time.time()-t0,1),*a,flush=True)
def spec(n,lo,hi,beta,seed,ax=1,ay=1):
    r=np.random.default_rng(seed)
    F=np.fft.rfft2(r.standard_normal((n,n)))
    fy=(np.fft.fftfreq(n)*n)[:,None]*ay; fx=(np.fft.rfftfreq(n)*n)[None,:]*ax
    k=np.sqrt(fx*fx+fy*fy); k[0,0]=1
    amp=np.where((k>=lo)&(k<=hi),k**-beta,0); amp[0,0]=0
    a=np.fft.irfft2(F*amp,s=(n,n)); a-=a.mean(); a/=a.std()
    return a.astype(np.float32)
def up(a,f):
    if f==1: return a
    for ax in (0,1):
        b=np.roll(a,-1,ax); n=a.shape[ax]
        sh=list(a.shape); sh[ax]=n*f
        o=np.empty(sh,np.float32)
        for i in range(f):
            s=[slice(None)]*2; s[ax]=slice(i,None,f); w=i/f
            o[tuple(s)]=a*(1-w)+b*w
        a=o
    return a
def ss(a,b,x):
    t=np.clip((x-a)/(b-a),0,1); return t*t*(3-2*t)
def save(name,rgb,cs):
    h,w=rgb[0].shape
    im=bpy.data.images.new(name,w,h,alpha=False,float_buffer=False)
    im.colorspace_settings.name=cs
    p=np.ones((h,w,4),np.float32)
    for i in range(3): p[...,i]=np.clip(rgb[i],0,1)
    im.pixels.foreach_set(p.ravel()); del p
    ext='png' if name.endswith('_N') else 'jpg'
    im.filepath_raw=B+'/textures/'+name+'.'+ext
    im.file_format='PNG' if ext=='png' else 'JPEG'
    im.save(quality=94) if ext=='jpg' else im.save()
    bpy.data.images.remove(im); log('saved',name)
def normal(H,size):
    px=size/H.shape[0]
    gx=(np.roll(H,-1,1)-np.roll(H,1,1))/(2*px); gy=(np.roll(H,-1,0)-np.roll(H,1,0))/(2*px)
    l=1/np.sqrt(gx*gx+gy*gy+1)
    return [(-gx*l)*.5+.5,(-gy*l)*.5+.5,l*.5+.5]
def mix(a,b,m): return a*(1-m)+b*m

def wall(tag,sd):
    S=8192; L=24.; f=4; n=S//f
    ax=(np.arange(S,dtype=np.float32)+.5)*L/S
    X=ax[None,:]; Z=ax[:,None]
    rng=np.random.default_rng(sd)
    fine=np.tile(spec(2048,30,900,.6,sd+1),(4,4)); grit=np.tile(spec(2048,150,1000,0,sd+2),(4,4))
    low=up(spec(n,1,24,1.2,sd+3),f); mid=up(spec(n,10,500,1.5,sd+4),f)
    log(tag,'noise')
    XX=X+mid*.0035; ZZ=Z+low*.0015+mid*.003
    dx=np.abs((XX+1)%2-1); dz=np.abs((ZZ+1.5)%3-1.5); d=np.minimum(dx,dz); del XX,ZZ
    ix=np.floor(ax/2).astype(int); iz=np.floor(ax/3).astype(int)
    P=lambda a:a[iz][:,ix].astype(np.float32)
    poff=P(rng.uniform(-.004,.004,(8,12))); ptone=P(rng.normal(0,.022,(8,12)))
    pboard=P((rng.random((8,12))<.3)*1.)
    H=poff-.013*np.exp(-(d/.009)**2)
    # tie holes
    px=np.abs(X%2-1)-.5; pz=np.abs(Z%3-1.5)-.75; rr=np.sqrt(px*px+pz*pz)
    hole=1-ss(.022,.03,rr); cone=(1-ss(.04,.055,rr))*(1-hole)
    H-=.03*hole+.003*cone
    # board marks
    grain=np.tile(spec(2048,6,700,.7,sd+5,ax=.06,ay=1),(4,4))
    bd=np.abs((Z%.1875)/.1875-.5)*.1875
    H+=pboard*(grain*.0009+.003*np.exp(-((.09375-bd)/.005)**2))
    # spalls
    n1=spec(n,8,400,1.45,sd+6); sp=ss(1.95,2.15,up(n1,f)+.75*np.exp(-d/.07)+.15*fine)
    H-=sp*(.016+.005*mid+.005*fine)
    # cracks
    n2=up(spec(n,3,500,1.65,sd+7),f); cm=ss(.5,1.1,up(spec(n,2,20,1,sd+8),f))
    cr=(1-ss(.004,.016,np.abs(n2)))*cm; del n2,cm
    H-=.007*cr
    bug=ss(3.0,3.4,np.tile(spec(2048,60,420,.2,sd+9),(4,4)))
    H-=.004*bug
    H+=fine*.0006+grit*.0003+mid*.0012
    log(tag,'height')
    # colour
    t=.555+.03*low+.022*mid+.012*fine+.012*grit+ptone+pboard*grain*.012
    t*=1-.35*np.exp(-(d/.012)**2); t*=1-.75*hole; t+=.03*cone; t*=1-.6*cr; t*=1-.45*bug
    t=mix(t,.50+.05*fine+.05*mid+.03*grit,sp*.85)
    s1=up(spec(n,8,700,.8,sd+10,ax=1,ay=22),f); s2=up(spec(n,5,300,.9,sd+11,ax=1,ay=16),f)
    top=24-Z; ch=6-(Z%6)
    env=np.clip(np.exp(-top/7)+.65*np.exp(-ch/1.8)+.12,0,1.1)
    dk=ss(-.2,2.2,s1+.35*low)*env
    wh=ss(1.2,2.6,s2)*np.clip(.9*np.exp(-ch/1.5)+.15,0,1)
    t*=1-.62*dk; t=mix(t,.72,wh*.4)
    damp=np.exp(-Z/1.3)*ss(-1.5,1,mid+low); t*=1-.35*damp
    R=t*1.015; G=t*1.0; Bc=t*.955
    # rust weeps
    for _ in range(46):
        cx=rng.integers(0,12)*2+rng.choice([.5,1.5]); cz=rng.integers(1,8)*3+rng.choice([.75,2.25]); ln=rng.uniform(.4,2.2)
        a,b=int((cx-.12)/L*S),int((cx+.12)/L*S); c0,c1=max(0,int((cz-ln)/L*S)),int(cz/L*S)
        zz=ax[c0:c1,None]; xx=ax[None,a:b]
        m=np.exp(-((xx-cx+.01*np.sin(zz*7))/.028)**2)*np.clip((zz-(cz-ln))/ln,0,1)**1.3*(.55+.18*s1[c0:c1,a:b]); m=np.clip(m,0,.75)
        for A,v in ((R,.36),(G,.21),(Bc,.11)): A[c0:c1,a:b]=mix(A[c0:c1,a:b],v,m)
    mn=up(spec(n,6,900,1.05,sd+12),f)
    mo=ss(.4,2.1,mn+2.3*np.exp(-Z/1.4)-.35+1.2*np.exp(-top/1.3)+.6*np.exp(-d/.05)+.45*np.exp(-ch/.35)-.9*ss(3,9,Z)*ss(1.5,3.5,top)*0.6+.2*fine)
    mo*=.88; g=1+.22*fine+.16*grit
    R=mix(R,.235*g,mo); G=mix(G,.238*g,mo); Bc=mix(Bc,.15*g,mo)
    H+=mo*(.004+.0022*fine+.001*grit)
    save('T_Concrete%s_BC'%tag,[R,G,Bc],'sRGB'); del R,G,Bc
    ro=.86+.03*fine-.2*dk-.18*damp+.08*mo+.06*sp; save('T_Concrete%s_R'%tag,[ro]*3,'Non-Color'); del ro
    save('T_Concrete%s_N'%tag,normal(H,L),'Non-Color')
    geo=-.05*ss(1.7,2.5,n1)+.010*low[::f,::f]; np.save(B+'/textures/geo%s.npy'%tag,geo[::2,::2].astype(np.float32))

def ground():
    S=4096; L=12.; ax=(np.arange(S,dtype=np.float32)+.5)*L/S; X=ax[None,:]; Z=ax[:,None]
    low=up(spec(1024,1,8,1,71),4); mid=up(spec(2048,6,700,1.3,72),2); fine=np.tile(spec(2048,20,900,.5,73),(2,2)); grit=np.tile(spec(2048,120,1000,0,74),(2,2))
    d=np.minimum(np.abs((X+mid*.008+1.5)%3-1.5),np.abs((Z+mid*.008+1.5)%3-1.5))
    n2=up(spec(2048,2,500,1.5,75),2); cr=(1-ss(.004,.025,np.abs(n2)))
    sl=np.random.default_rng(5).normal(0,.03,(4,4)); i=(ax/3).astype(int)%4; tn=sl[i][:,i].astype(np.float32)
    H=-.02*np.exp(-(d/.02)**2)-.012*cr+tn*.2+.001*fine+.002*mid
    t=.43+tn+.03*mid+.03*fine+.02*grit; t*=1-.5*np.exp(-(d/.02)**2); t*=1-.55*cr
    R,G,Bc=t*1.02,t,t*.94
    # pebbles by layered blobs
    peb=np.zeros((S,S),np.float32); pc=np.zeros((S,S),np.float32); r=np.random.default_rng(8)
    for _ in range(26000):
        rad=int(np.clip(r.lognormal(1.55,.5),2,22)); cx,cy=r.integers(0,S,2); q=np.arange(-rad,rad+1)
        a=r.uniform(0,3.14); e=r.uniform(.6,1); u=q[None]*np.cos(a)+q[:,None]*np.sin(a); v=(-q[None]*np.sin(a)+q[:,None]*np.cos(a))/e
        h=np.sqrt(np.clip(1-(u*u+v*v)/(rad*rad),0,1))*rad*L/S*.7
        yy=(cy+q)%S; xx=(cx+q)%S; ixx=np.ix_(yy,xx); m=h>peb[ixx]
        A=peb[ixx]; A[m]=h[m]; peb[ixx]=A; C=pc[ixx]; C[m]=r.uniform(.24,.55); pc[ixx]=C
    log('pebbles')
    di=ss(-.25,.55,low*.55+mid*.5+.9*np.exp(-d/.15)-.25+.1*fine)
    s=.27+.03*mid+.035*fine+.03*grit
    R,G,Bc=mix(R,s*1.13,di),mix(G,s*.98,di),mix(Bc,s*.76,di)
    H=mix(H,.012+.004*mid+.0025*fine+.001*grit,di)
    pm=(peb>.0015)*ss(.25,.7,di+.12*mid); H+=peb*pm
    R,G,Bc=mix(R,pc*1.03,pm),mix(G,pc,pm),mix(Bc,pc*.93,pm)
    mo=ss(.6,2.3,up(spec(2048,4,900,1.0,79),2)+.6*np.exp(-d/.1)+.15*fine)*.85; g=1+.25*fine+.15*grit
    R,G,Bc=mix(R,.235*g,mo),mix(G,.24*g,mo),mix(Bc,.145*g,mo); H+=mo*(.005+.003*fine)
    wl=up(spec(1024,2,40,1.6,80),4); wet=ss(.55,1.1,wl+.1*mid); pud=ss(1.05,1.2,wl+.05*mid)
    k=1-.45*wet; R,G,Bc=R*k,G*k,Bc*k; H=mix(H,-.004,pud)
    ro=mix(.92,.45,wet); ro=mix(ro,.04,pud)
    save('T_Ground_BC',[R,G,Bc],'sRGB'); save('T_Ground_R',[ro]*3,'Non-Color'); save('T_Ground_N',normal(H,L),'Non-Color')
    np.save(B+'/textures/geoG.npy',(.03*low+.012*mid-.02*wet)[::16,::16].astype(np.float32))

def steel():
    S=2048; mid=spec(S,4,500,1.2,91); fine=spec(S,40,1000,.4,92); st=spec(S,8,700,.8,93,ax=1,ay=18)
    ru=ss(-1.1,1.4,mid+.35*st+.25*fine); dk=ss(.8,2,mid+.3*fine)
    b=.25+.02*fine+.015*st
    R=mix(b,.31+.06*fine,ru); G=mix(b*1.01,.205+.04*fine,ru); Bc=mix(b*1.03,.145+.03*fine,ru)
    k=1-.45*dk; save('T_Steel_BC',[R*k,G*k,Bc*k],'sRGB'); save('T_Steel_R',[mix(.42+.05*fine,.88,ru)]*3,'Non-Color')
    save('T_Steel_M',[1-ru]*3,'Non-Color'); save('T_Steel_N',normal(ru*(.0025+.0012*fine)+.0002*fine,4.),'Non-Color')
steel(); ground(); wall('A',100); wall('B',300); log('DONE')
