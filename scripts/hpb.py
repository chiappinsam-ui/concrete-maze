
import hp,json,subprocess,bpy,os
D=hp.B+'/scripts/trace/'
def bench(cf):
    json.dump(cf,open(D+'bench.json','w'))
    if os.path.exists(D+'bench.done'): os.remove(D+'bench.done')
    subprocess.Popen([bpy.app.binary_path,'--background','--factory-startup','--python',hp.B+'/scripts/bench.py'],stdout=open(D+'bench.log','w'),stderr=subprocess.STDOUT,creationflags=0x08000000)
def res(names=None):
    r=json.load(open(D+'bench_out.json')) if os.path.exists(D+'bench_out.json') else {}; n=names or list(r); K=[]
    for k in n: K+=[q for q in r.get(k,{}) if q not in K]
    return {'done':os.path.exists(D+'bench.done'),'t':['spot            '+' | '.join(x[:14].ljust(14) for x in n)]+[q.ljust(16)+' | '.join(('%3d r%4.1f g%4.1f'%(r[k][q][0],r[k][q][2],r[k][q][3]) if q in r.get(k,{}) else '').ljust(14) for k in n) for q in K]}
