
import os,re,json,math
B='C:/Users/Sam/Documents/ConcreteMaze'
def check(names):
    r={}; T={}
    for n in names:
        p=B+'/scripts/net_%s.log'%n
        if not os.path.exists(p): continue
        L=open(p,errors='replace').read().splitlines(); r[n]=[l[17:300] for l in L if 'NETTEST' in l or 'say:' in l or 'network failure' in l or 'travel failure' in l or 'everyone is out' in l or 'Fatal' in l or 'BOT' in l or 'Ensure' in l or 'LogOutputDevice: Error' in l or 'ScriptCallstack' in l or 'moved wrongly' in l][:40]
        d={}
        for l in L:
            m=re.search(r'NETPOS (\w+) t=([\d.]+) run=(\d) walls=([\d.]+) moving=(\d+)(.*)',l)
            if m: d[round(float(m[2])*2)/2]=(float(m[2]),int(m[3]),float(m[4]),int(m[5]),{q.split(':')[0]:list(map(float,q.split(':')[1:])) for q in m[6].split()})
        T[n]=d
    h=names[0]
    for n in names[1:]:
        if n not in T: continue
        k=[t for t in T[h] if t in T[n] and T[h][t][1] and T[n][t][1]]; wall=[abs(T[h][t][2]-T[n][t][2]) for t in k]; pos=[]
        for t in k:
            a,b=T[h][t],T[n][t]
            for q in a[4]:
                if q in b[4]: dt=abs(a[0]-b[0]); pos.append((math.dist(a[4][q][:2],b[4][q][:2]),q,t,a[4][q][3]))
        body=[(q,t) for t in k for q in T[h][t][4] if q in T[n][t][4] and T[h][t][4][q][4]!=T[n][t][4][q][4]]
        pos.sort(); r[h+' vs '+n]=dict(samples=len(k),wall_max=max(wall,default=None),pos_median=pos[len(pos)//2][0] if pos else None,pos_95=pos[int(len(pos)*.95)][0] if pos else None,worst=pos[-3:],wrong_body=len(body))
    return r
