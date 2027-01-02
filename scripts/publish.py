"""Packages a version, checks that it starts, puts the whole project on GitHub and then publishes the installer. Stops at the first thing that goes wrong.
blender --background --factory-startup --python publish.py -- 1.3.3      (notes are in scripts/release_notes.txt)"""
import subprocess,sys,re,os,time
V=sys.argv[sys.argv.index('--')+1]; B=r'C:\Users\Sam\Documents\ConcreteMaze'; I=B+r'\installer'; F=0x08000000; REPO='chiappinsam-ui/concrete-maze'; GH=B+r'\tools\gh\bin\gh.exe'
L=open(B+r'\scripts\publish.log','w',buffering=1); E=dict(os.environ,GIT_TERMINAL_PROMPT='0'); E['PATH']=r'C:\Program Files\Git\cmd;C:\Program Files\Git\bin;'+E['PATH']
def say(*x): s=time.strftime('%H:%M:%S ')+' '.join(str(y) for y in x); print(s,flush=True); L.write(s+'\n')
def stop(*x): say('PUBLISH FAILED',*x); sys.exit(1)
def run(*c,cwd=B): r=subprocess.run(c,capture_output=True,text=True,errors='replace',creationflags=F,cwd=cwd,env=E); return r.returncode,(r.stdout+r.stderr).strip()
def must(what,*c,**k):
    r,o=run(*c,**k)
    if r: stop(what,r,o[-1500:])
    return o
if 'UnrealEditor' in run('tasklist')[1]: stop('Unreal is open')
must('fetch','git','fetch','origin')
if must('compare','git','rev-list','--count','HEAD..origin/main')!='0': stop('GitHub has changes that are not here')
if not run(GH,'release','view','v'+V,'--repo',REPO)[0]: stop('there is already a',V)
p=B+r'\Unreal\ConcreteMaze\Config\DefaultGame.ini'; s=open(p,newline='').read(); open(p,'w',newline='').write(re.sub(r'ProjectVersion=[^\r\n]+','ProjectVersion='+V,s))
say('packaging',V); exec(open(B+r'\scripts\package.py').read(),{})
if 'PACKAGE EXIT 0' not in open(B+r'\scripts\package.log',errors='replace').read(): stop('packaging, see package.log')
X=I+r'\build\Windows\ConcreteMaze\Binaries\Win64\ConcreteMaze-Win64-Shipping.exe'
if time.time()-os.path.getmtime(X)>3600: stop('the packaged game is an old one')
say('starting the packaged game'); q=subprocess.Popen([X,'-RenderOffscreen','-nosound','-ResX=1280','-ResY=720','-ForceRes'],creationflags=0x4000); t=time.time()
while time.time()-t<60 and q.poll() is None: time.sleep(1)
if q.poll() is not None: stop('the packaged game closed by itself after %d s, code %s'%(time.time()-t,q.returncode))
q.kill(); q.wait(); say('it runs'); must('installer',I+r'\inno\ISCC.exe','/Qp','/DAppVer='+V,'ConcreteMaze.iss',cwd=I); S=I+r'\output\ConcreteMaze-Setup.exe'
if time.time()-os.path.getmtime(S)>1800: stop('the installer is an old one')
say('installer',round(os.path.getsize(S)/1e6),'MB'); must('add','git','add','-A'); big=[f for f in must('list','git','diff','--cached','--name-only','-z').split('\0') if f and os.path.isfile(os.path.join(B,f)) and os.path.getsize(os.path.join(B,f))>95e6 and not f.lower().endswith(('.uasset','.umap','.blend'))]
if big: stop('too big for GitHub',big)
say('files',must('count','git','diff','--cached','--shortstat')); must('commit','git','commit','-F',B+r'\scripts\commit_message.txt'); say('pushing'); must('push','git','push','origin','main'); say('pushed',must('head','git','rev-parse','HEAD'))
say('publishing'); r=subprocess.run([sys.argv[0],'--background','--factory-startup','--python',B+r'\scripts\release.py','--',V,open(B+r'\scripts\release_notes.txt',encoding='utf-8').read(),'--upload-only'],creationflags=F,capture_output=True,env=E).returncode
o=open(B+r'\scripts\release.log',errors='replace').read(); say(o.strip()[-600:]); say('PUBLISH DONE' if 'RELEASE DONE' in o else 'PUBLISH FAILED the release, see release.log')
