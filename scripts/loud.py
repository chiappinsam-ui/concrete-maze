
import wave,numpy as np
def rd(f):
    w=wave.open(f,'rb'); n,c,sw,r=w.getnframes(),w.getnchannels(),w.getsampwidth(),w.getframerate(); b=w.readframes(n)
    if sw==2: x=np.frombuffer(b,'<i2')/32768.
    elif sw==3: a=np.frombuffer(b,'u1').reshape(-1,3).astype('i4'); x=((a[:,0]|a[:,1]<<8|a[:,2]<<16)<<8>>8)/8388608.
    else: x=np.frombuffer(b,'<i4')/2147483648.
    return x.reshape(-1,c),r
def kw(x,r):
    """K weighting, applied in one go"""
    def bq(f0,G,Q,hi):
        K=np.tan(np.pi*f0/r)
        if hi: Vh=10**(G/20); Vb=Vh**.4996667741545416; a0=1+K/Q+K*K; return [(Vh+Vb*K/Q+K*K)/a0,2*(K*K-Vh)/a0,(Vh-Vb*K/Q+K*K)/a0],[1,2*(K*K-1)/a0,(1-K/Q+K*K)/a0]
        d=1+K/Q+K*K; return [1,-2,1],[1,2*(K*K-1)/d,(1-K/Q+K*K)/d]
    n=len(x)+r//2; F=np.fft.rfft(x,n,axis=0); z=np.exp(-2j*np.pi*np.arange(F.shape[0])/n); H=1
    for b,a in(bq(1681.974450955533,3.999843853973347,.7071752369554196,True),bq(38.13547087602444,0,.5003270373238773,False)): H=H*(b[0]+b[1]*z+b[2]*z*z)/(a[0]+a[1]*z+a[2]*z*z)
    return np.fft.irfft(F*H[:,None],n,axis=0)
def meas(x,r):
    """loudest 400 ms, loudest 100 ms, average of the loud parts, peak"""
    y=kw(x,r); e=(y*y).sum(1); c=np.concatenate([[0],np.cumsum(e)])
    def win(s):
        m=int(s*r); h=max(1,m//8); s_=np.arange(0,max(1,len(e)-m+1),h); return (c[np.minimum(s_+m,len(e))]-c[s_])/m
    db=lambda v:-.691+10*np.log10(max(v,1e-12)); M=win(.4); S=win(.1); g=M[M>1e-7]; g=g[g>g.mean()*.1] if len(g) else np.array([1e-12])
    return [round(db(M.max()),1),round(db(S.max()),1),round(db(g.mean()),1),round(20*np.log10(max(abs(x).max(),1e-6)),1),round(len(x)/r,2),x.shape[1]]
