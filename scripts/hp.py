
import bpy,subprocess,re,os,time,json
B='C:/Users/Sam/Documents/ConcreteMaze'; P=B+'/Unreal/ConcreteMaze'; S=P+'/Source/ConcreteMaze/'
def ed(f,prs):
    s=open(S+f,encoding='utf8',newline='').read()
    for a,b in prs:
        assert s.count(a)>=1,(f,a[:120]); s=s.replace(a,b)
    open(S+f,'w',encoding='utf8',newline='').write(s)
def go(runs='',big=False,extra=()):
    open(B+'/scripts/runs.txt','w').write(runs)
    if big: open(B+'/scripts/big.flag','w').write('1')
    for f in extra: open(B+'/scripts/'+f,'w').write('1')
    try: os.remove(B+'/scripts/cycle.done')
    except OSError: pass
    subprocess.Popen([bpy.app.binary_path,'--background','--factory-startup','--python',B+'/scripts/33_big_cycle.py'],stdout=open(B+'/scripts/cycle.log','w'),stderr=subprocess.STDOUT,creationflags=0x08000000)
def st(log=None,pat=None,n=40):
    l=open(B+'/scripts/build.log',errors='ignore').read(); r={'done':os.path.exists(B+'/scripts/cycle.done'),'build':sorted(set(x[-300:] for x in l.split('\n') if 'error' in x.lower()))[:25],'end':l[-120:]}
    if log and os.path.exists(B+'/scripts/'+log):
        t=open(B+'/scripts/'+log,errors='ignore').read().split('\n'); r['log']=[x[:900] for x in t if re.search(pat,x)][-n:]; r['last']=t[-4:]; r['age']=time.time()-os.path.getmtime(B+'/scripts/'+log)
    return r

def kill(pat):
    p=subprocess.run(['powershell','-NoProfile','-Command',"Get-CimInstance Win32_Process -Filter \"name='UnrealEditor.exe'\" | %{ \"$($_.ProcessId) $($_.CommandLine)\" }"],capture_output=True,text=True,creationflags=0x08000000).stdout
    for l in p.split('\n'):
        if pat in l: subprocess.run(['taskkill','/PID',l.split()[0],'/F'],creationflags=0x08000000)
    return p
