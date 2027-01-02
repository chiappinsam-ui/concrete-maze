
import re,hp
def prof(log,mn=.45,names=('ring_lane2','field_woods_in','wide_yard')):
    s=open(hp.B+'/scripts/'+log,encoding='utf-8-sig',errors='ignore').read(); out={}
    for nm in names:
        a=s.find('BIG PROFILE '+nm); b=s.find('BIG shot '+nm,a); b=s.find('BIG PROFILE',b) if s.find('BIG PROFILE',b)>0 else len(s); pipe=''; L=[]
        for l in s[a:b].split('\n'):
            if 'pipeline 0' in l: pipe=l.split('Display: ')[1][:10]; continue
            c=re.split('[┃│]',l)
            if len(c)>14:
                try: ex=float(c[6].replace('ms','')); inc=float(c[12].replace('ms',''))
                except ValueError: continue
                if inc>=mn: L.append('%s %5.2f %5.2f %s'%(pipe[:1],inc,ex,c[13].rstrip()[14:95]))
        out[nm]=L[5:60]
    return out
