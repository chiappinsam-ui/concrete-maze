# The starting field: open grass, big rocks and stones, woods along the far (north) side with the mapping hut in a clearing.
RG=random.Random(11); HUT=(36.,132.)                                     # metres, y up; north is the back
def fbm(x,y,s=0):
    v=0; a=.5
    for o in range(4): v+=a*(math.sin(x*.9+s*1.7+o*3.1)*math.cos(y*1.1-s*.9+o*1.3)+math.sin((x+y)*.63+o*2.2+s)*.6); x*=2.03; y*=1.97; a*=.5
    return v
edge=lambda x:118+18*fbm(x/80.,1.3)+8*fbm(x/31.,4.2)-.00019*x*x     # where the trees begin
# ---- the land: hills and a gully in the woods, rolling grass in front of them, level where people spawn, at the gates and round the hut
import numpy as np
LN,LS=688,YH*2/688                                                        # 75 cm squares
_t=np.linspace(-YH,YH,LN+1); LX,LY=np.meshgrid(_t,_t,indexing='ij')
def nfb(x,y,s=0):
    v=0; a=.5
    for o in range(4): v=v+a*(np.sin(x*.9+s*1.7+o*3.1)*np.cos(y*1.1-s*.9+o*1.3)+np.sin((x+y)*.63+o*2.2+s)*.6); x=x*2.03; y=y*1.97; a*=.5
    return v
NR=np.random.default_rng(77); _p=NR.permutation(512); _p=np.concatenate([_p,_p]); _g=NR.uniform(0,TAU,512)
def gn(x,y):                                                              # plain gradient noise, no stripes
    i,j=np.floor(x).astype(int),np.floor(y).astype(int); u,v=x-i,y-j; f=lambda t:t*t*t*(t*(t*6-15)+10);     d=lambda a,b:(lambda h:np.cos(h)*(u-a)+np.sin(h)*(v-b))(_g[_p[(_p[(i+a)&511]+j+b)&511]]); U,V=f(u),f(v); return 1.5*((d(0,0)*(1-U)+d(1,0)*U)*(1-V)+(d(0,1)*(1-U)+d(1,1)*U)*V)
def noise(x,y,L,o=4,g=.5):
    v=0; a=1.; x=x/L; y=y/L
    for k in range(o): v=v+a*gn(x+17.3*k,y-9.1*k); a*=g; x,y=(x*1.6+y*1.2)*1.0,(y*1.6-x*1.2)*1.0
    return v
ss=lambda a,b,v:(lambda t:t*t*(3-2*t))(np.clip((v-a)/(b-a),0,1))
nedge=118+18*nfb(LX/80.,np.full_like(LX,1.3))+8*nfb(LX/31.,np.full_like(LX,4.2))-.00019*LX*LX
WD=ss(-40,45,LY-nedge)
wx,wy=LX+14*noise(LX,LY,70,2),LY+14*noise(LX+300,LY,70,2)                 # bend everything a little
roll=2.6+2.9*noise(wx,wy,74,3)+.60*noise(wx,wy,21,3)
ridge=1-np.sqrt(noise(wx+90,wy-40,74,3,.45)**2+.012); hill=1.2+8.6*np.clip(ridge-.22,0,1)**1.3+2.4*noise(wx,wy,38,3)+.75*noise(wx,wy,12,3)
HT=roll*(1-WD)+hill*WD+.10*noise(LX,LY,5.5,3)*(1+WD)+.035*noise(LX,LY,1.9,2)
bare=np.zeros_like(HT)                                                    # no tracks: bare earth only where it is steep
# level places
RAG=noise(LX+500,LY,34,1)*1.3+.12*noise(LX,LY,9,1)
def flat(d,r0,r1,to=0.,rag=1.): 
    global HT; k=ss(r0,r1,d+rag*RAG*(r1-r0)*.42*ss(r0*.8,r0*1.3,d)); HT=HT*k+to*(1-k)
flat(np.hypot(LX-HUT[0],LY-HUT[1]),10.5,40)
bump=.07+.05*noise(LX,LY,4,2); flat(np.hypot(LX-2.3,LY+2.5),14,62,np.maximum(bump,.02))
for gx,gy,a,b in((0,YH,16,58),(YH,0,16,58),(-YH,0,16,58),(0,-YH,38,86)): flat(np.hypot(LX-gx,LY-gy),a,b)
wall=YH-np.maximum(np.abs(LX),np.abs(LY)); HT=HT*(.35+.65*ss(3,16,wall))
HT=np.where(HT<.30,.30*np.exp((HT-.30)/.30),HT); HT=HT*ss(-.02,.02,HT)                          # never under the floor
for gx,gy,a,b in((0,YH,15,40),(YH,0,15,40),(-YH,0,15,40),(0,-YH,36,64),(HUT[0],HUT[1],10.,30.)): flat(np.hypot(LX-gx,LY-gy),a,b,0.,.35)
NX=-np.gradient(HT,LS,axis=0); NY=-np.gradient(HT,LS,axis=1); steep=np.hypot(NX,NY); bare=np.clip(np.maximum(bare,ss(.42,.75,steep)*.8),0,1)
def land(x,y,G_=None):
    """height (or anything else on the grid) at a spot"""
    G_=HT if G_ is None else G_; u=min(max((x+YH)/LS,0),LN-1e-6); v=min(max((y+YH)/LS,0),LN-1e-6); i,j=int(u),int(v); a,b=u-i,v-j
    return float((G_[i,j]*(1-a)+G_[i+1,j]*a)*(1-b)+(G_[i,j+1]*(1-a)+G_[i+1,j+1]*a)*b)
def lean(x,y,r=.8):
    """which way is up, over about r metres"""
    a=(land(x-r,y)-land(x+r,y))/(2*r); b=(land(x,y-r)-land(x,y+r))/(2*r); return a,b
def free(x,y,r):
    if max(abs(x),abs(y))>YH-6.5-r: return False
    if math.dist((x,y),HUT)<10.5+r: return False
    if min(abs(x),abs(y))<9+r*.6 and max(abs(x),abs(y))>YH-40: return False      # keep the gates clear
    return math.hypot(x,y)>14+r
GR={}
def spaced(x,y,r,tag):
    g=GR.setdefault(tag,{}); i,j=int(x//8),int(y//8)
    for a in(-1,0,1):
        for b in(-1,0,1):
            for p in g.get((i+a,j+b),()):
                if math.dist(p[:2],(x,y))<r+p[2]: return False
    g.setdefault((i,j),[]).append((x,y,r)); return True
def node_ok(x,y,r): gx,gy=round(x/12)*12,round(y/12)*12; return math.dist((x,y),(gx,gy))>r+.75
TREES=[('SM_Oak_0',3),('SM_Oak_1',3),('SM_Oak_2',2),('SM_Beech_0',4),('SM_Beech_1',4),('SM_Pine_0',3),('SM_Pine_1',3),('SM_DeadTree',.5)]; TW=[n for n,w in TREES for _ in range(int(w*2))]
nt=0
for _ in range(32000):
    x,y=RG.uniform(-YH,YH),RG.uniform(66,YH); d=y-edge(x)
    if d<-45 or (d<0 and RG.random()>.045*math.exp(d/20)): continue
    dens=min(1,.35+d/60) if d>0 else 1
    rr=2.5+1.5*(1-dens)+RG.random()*.9
    if abs(x-HUT[0])<7 and y<HUT[1]: continue                            # the hut can be seen from the grass
    if not free(x,y,1.2) or not node_ok(x,y,.8) or not spaced(x,y,rr,'t'): continue
    s=RG.uniform(.78,1.22); put(RG.choice(TW),x,y,-.06,RG.uniform(0,360),(s,s,s*RG.uniform(.92,1.1))); nt+=1
def wood(x,y): return y-edge(x)
for _ in range(3): pass
for m,n,r,lo in(('SM_Fern_0',1250,.8,-4),('SM_Fern_1',1250,.8,-4),('SM_Bush_0',300,1.2,-12),('SM_Bush_1',300,1.2,-12),('SM_Sapling_0',125,.8,-16),('SM_Sapling_1',125,.8,-16),('SM_Log_0',35,2.6,4),('SM_Log_1',35,2.6,4),('SM_Litter_0',750,1.2,0),('SM_Litter_1',750,1.2,0)):
    k=0
    for _ in range(n*12):
        if k>=n: break
        x,y=RG.uniform(-YH,YH),RG.uniform(70,YH)
        if wood(x,y)<lo or not free(x,y,r*.6) or ('Log' in m and not node_ok(x,y,2.4)) or ('Litter' not in m and not spaced(x,y,r*.7,'u')): continue
        s=RG.uniform(.75,1.3); put(m,x,y,0,RG.uniform(0,360),(s,s,s)); k+=1
# rocks: big ones stand in loose families, with broken stone round their feet
rk=[]; fam=[(RG.uniform(-228,228),RG.uniform(-228,228)) for _ in range(36)]
for cx,cy in fam:
    for q in range(RG.choice((1,1,2,3,4))):
        x,y=cx+RG.gauss(0,7)*(q>0),cy+RG.gauss(0,7)*(q>0); s=RG.uniform(.8,1.7) if q==0 else RG.uniform(.35,.9)
        if min(abs(x),abs(y))<4+2.6*s and wood(x,y)<0: continue
        if not free(x,y,3*s) or not node_ok(x,y,2.4*s) or not spaced(x,y,2.2*s,'t'): continue
        put('SM_Rock_%d'%RG.randrange(5),x,y,-.25*s,RG.uniform(0,360),(s,s,s)); rk.append((x,y,s))
for x,y,s in rk:
    for q in range(RG.randrange(2,5)):
        a=RG.uniform(0,TAU); d=RG.uniform(1.6,3.6)*s+.8; X,Y=x+d*math.cos(a),y+d*math.sin(a); put('SM_Stones_%d'%RG.randrange(4),X,Y,0,RG.uniform(0,360),(1,1,1))
for _ in range(320):
    x,y=RG.uniform(-249,249),RG.uniform(-249,249)
    if math.dist((x,y),HUT)>8: s=RG.uniform(.7,1.35); put('SM_Stones_%d'%RG.randrange(4),x,y,0,RG.uniform(0,360),(s,s,s))
# grass, three metres at a time, each piece lying along the slope
for i in range(172):
    for j in range(172):
        x,y=-YH+1.5+i*3.,-YH+1.5+j*3.; d=wood(x,y); g=RG.randrange(6); yw=90*RG.randrange(4); b=land(x,y,bare)
        if math.dist((x,y),HUT)<5.3 or max(abs(x),abs(y))>YH-3.5 or RG.random()<b*.9: continue
        if d<RG.uniform(-6,16): put('SM_Tuft_%d'%g,x,y,0,yw,(1,1,RG.uniform(.85,1.2)))
        elif d<45 or RG.random()<.62: put('SM_WoodTuft_%d'%(g%3),x,y,0,yw,(1,1,RG.uniform(.8,1.3)))
# 3. set it all down on the ground
steepest=0
for m,l in S.items():
    if not m.startswith(('SM_Oak','SM_Beech','SM_Pine','SM_Dead','SM_Sapling','SM_Fern','SM_Bush','SM_Log','SM_Litter','SM_Rock','SM_Stones','SM_Tuft','SM_WoodTuft')): continue
    tree=m.startswith(('SM_Oak','SM_Beech','SM_Pine','SM_Dead')); tuft='Tuft' in m; k=0 if tree else .5 if m.startswith(('SM_Sapling','SM_Bush')) else .6 if 'Rock' in m else 1.; r=1.5 if tuft else 2.2 if 'Rock' in m or 'Log' in m else .9 if not tree else .7
    for t in l:
        if max(abs(t[0]),abs(t[1]))>YH: continue
        a,b=lean(t[0],t[1],r); q=math.hypot(a,b); steepest=max(steepest,q); z=land(t[0],t[1]); 
        if tuft: z=(land(t[0]-1,t[1]-1)+land(t[0]+1,t[1]-1)+land(t[0]-1,t[1]+1)+land(t[0]+1,t[1]+1))/4-.02
        elif tree: z-=q*.45
        elif 'Rock' in m: z-=q*1.1*t[6]
        else: z-=q*.1
        t[2]=round(t[2]+z,3); t+=[round(a*k,4),round(b*k,4)]
for a_ in range(4):
    for b_ in range(4): put('SM_Land_%d'%(a_*4+b_),-YH+(a_+.5)*129,-YH+(b_+.5)*129)
LAND=dict(n=LN+1,step=LS)
HT.astype('f4').tofile('land.f32'); np.stack([HT,bare]).astype('f4').tofile('land_mesh.f32'); out_['land']=LAND; out_['start_z']=round(land(2.3,-2.5),3)
print('land: highest %.1f m, lowest %.2f, steepest under things %.0f deg, grid max %.0f deg, over 40 deg: %.3f%%'%(HT.max(),HT.min(),math.degrees(math.atan(steepest)),math.degrees(math.atan(steep.max())),(steep>math.tan(math.radians(40))).mean()*100))
out_['field']=dict(hut=HUT,rocks=len(rk),trees=nt); print('field',out_['field'])
