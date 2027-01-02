# Kept for reference: made in a cloud workspace, so its paths need changing before it runs here. MazeCarry.cpp is what the game uses.
import sys,json
from h2 import *
from scipy.optimize import minimize,differential_evolution
TILT=dict(male=-15.03,female=-19.82); RR=(.9,1.5,2.3,3.5,5.0,9.0)
def run(w):
    H=Hand(w); g=H.g; nz=g['nz']; L=H.local(H.V)*100; ax=g['rot'](H.Pa,math.radians(TILT[w]))@H.Th; across=nz(np.cross(ax,H.Pa)); across*=np.sign(across@H.Out)
    idx=[[np.where(H.W[:,3+k*3+i]>.6)[0][::2] for i in range(3)] for k in range(4)]; prox=[np.where(H.W[:,3+k*3:6+k*3].sum(1)>.5)[0][::3] for k in range(4)]; palm=H.V[H.grp==0]
    ob=g['ob']; A=np.empty(len(ob.data.vertices)*3); ob.data.vertices.foreach_get('co',A); A=A.reshape(-1,3)*[1,-1,1]; near=A[(np.linalg.norm(A-H.h,axis=1)<.10)]; nl=H.local(near)*100; kn0=H.local(H.J[3])[0]*100; thr=H.local(H.J[0])[1]*100+.4; thl=H.local(H.J[9])[1]*100-.6; near=near[(nl[:,0]<kn0+.6)&(nl[:,0]>kn0-3.6)&(nl[:,1]<thr)&(nl[:,1]>thl)]
    TD=nz(H.J[13]-H.J[12]); TA=nz(np.cross(TD,H.Out*.2-H.Th*.75+H.Pa*.75)); pad=nz(np.cross(TA,TD)); z5=[0]*5
    def rad(P,c): d=P-c; return np.linalg.norm(d-np.outer(d@ax,ax),axis=1)*100
    out=[]; prev=None
    kn=H.local(H.J[3])[0]*100
    for r in RR:
        cand=[]
        for o in [kn+x for x in((.2,.9) if r<2 else (.4,1.2) if r<4 else (.6,1.6) if r<6 else(-1.0,.5))]:
            lo,hi=-2.,14.   # push the bar into the palm until the skin just gives
            for _ in range(22):
                p=(lo+hi)/2; d=rad(near,H.h+(H.Out*o+H.Pa*p)/100); 
                if np.sort(d)[:12].mean()<r-.12: lo=p
                else: hi=p
            c=H.h+(H.Out*o+H.Pa*p)/100; F=[]; E=0
            for k in range(4):
                w0={3.5:(28,36,22),5.0:(22,28,16),9.0:(14,18,10)}.get(r,(0,0,0))
                def sc(b):
                    R,X=joints(H,dict(F=[list(b) if j==k else [0,0,0] for j in range(4)],S=[[0,0,0]]*4,T=z5,M=[0]*3))
                    def pos(i): q=H.V[i]*(1-H.W[i][:,3+k*3:6+k*3].sum(1))[:,None]; return sum((H.W[i][:,3+j:4+j]*((H.V[i]-H.J[j])@R[j].T+X[j]) for j in range(k*3,k*3+3)),q)
                    d=rad(pos(prox[k]),c); pen=np.clip(r-d,0,None); m=[rad(pos(i),c).min()-r for i in idx[k]]
                    return 30*pen.mean()+6*max(0,pen.max()-.15)**2+1.2*max(0,m[1])**2+2.*max(0,m[2])**2+.3*max(0,m[0])**2+.0004*(b[2]-.6*b[1])**2+.002*sum(max(0,-x)**2 for x in b)+.002*max(0,b[0]-88)**2+.002*max(0,b[1]-108)**2+.003*max(0,b[2]-72)**2+(.0012*sum((b[i]-max(w0[i]-10,0))**2 for i in range(3)) if r>3 else 0)
                xs=[[50,70,40],[30,50,30],[15,25,15],[65,85,45]] if r<3 else [[22,28,18],[12,16,10],[32,34,20]]; b=min((minimize(sc,x0,method='Nelder-Mead',options=dict(maxiter=260,xatol=.3,fatol=1e-4)) for x0 in xs),key=lambda q:q.fun); F.append([round(float(x),1) for x in b.x]); E+=b.fun
            cand.append((E,o,p,c,F))
        E,o,p,c,F=min(cand,key=lambda q:q[0]); prev=F
        V,_,_=skin(H,dict(F=F,S=[[0,0,0]]*4,T=z5,M=[0]*3)); tree=H.bvh(V,(1,2,3,4)); tv=np.where((H.W[:,15]+H.W[:,16])>.9)[0][::3]; di=np.where(H.W[:,16]>.8)[0]; n=H.V[di]-H.J[13]; n=n-np.outer(n@TD,TD); pv=di[(n@pad)>np.percentile(n@pad,65)]
        def sc(z,full=False):
            R,X=joints(H,dict(F=F,S=[[0,0,0]]*4,T=list(z),M=[0]*3))
            def pos(i): q=H.V[i]*(1-H.W[i][:,15]-H.W[i][:,16])[:,None]; return sum((H.W[i][:,3+j:4+j]*((H.V[i]-H.J[j])@R[j].T+X[j]) for j in(12,13)),q)
            T_=pos(tv); d=rad(T_,c); pen=np.clip(r-d,0,None); s=sdv(tree,T_[::2]); fp=np.clip(-s,0,None); P=pos(pv); dp=rad(P,c); m=P.mean(0); ra=m-c; al=(ra@ax)*100; ra=nz(ra-ax*(ra@ax)); pd=R[13]@pad; td=R[13]@TD
            e=8*pen.mean()+5*max(0,pen.max()-.2)**2+1.5*(max(0,np.sort(dp)[:len(dp)//2].mean()-r))**2+10*fp.mean()+4*max(0,fp.max()-.15)**2+.8*(1+pd@ra)**2+1.0*(td@ax)**2*(1 if r<4 else .4)+.10*max(0,al-3.2)**2+.10*max(0,.2-al)**2+.0006*(max(0,z[2]-60)**2+max(0,abs(z[3])-25)**2+max(0,abs(z[4])-15)**2)+.0006*max(0,z[0]-50)**2+(.0 if r>4 else .3*(1+(-ra@H.Pa)))*.4
            return (round(float(e),3),'pen',round(float(pen.max()),2),round(float(fp.max()),2),'pad gap',round(float(np.sort(dp)[:len(dp)//2].mean()-r),2),'along',round(float(al),1)) if full else float(e)
        b=differential_evolution(sc,[(0,80),(-180,180),(0,75),(-45,45),(-25,25)],seed=2,popsize=12,maxiter=70,polish=False); T=[round(float(x),1) for x in b.x]
        print(w,r,'fingers',round(E,2),'o',round(o,2),'p',round(p,2),F,'thumb',T,sc(b.x,True),flush=True); out.append(dict(r=r,o=round(o,2),p=round(p,2),F=F,T=T))
    return out
if __name__=='__main__':
    w=sys.argv[1]; W=w; json.dump(run(w),open(f'/home/claude/w/grips_{W}.json','w'))
