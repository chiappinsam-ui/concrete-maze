"""Publish an update. Close Unreal first, then:  blender --background --factory-startup --python release.py -- 1.1.1 "What changed"
With --upload-only it sends the installer that is already built. Players see UPDATE in the menu once this finishes."""
import subprocess,sys,re,os,hashlib,json
a=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else sys.argv[1:]
only='--upload-only' in a; a=[x for x in a if x!='--upload-only']; ver,notes=a[0],a[1]
B=r'C:\Users\Sam\Documents\ConcreteMaze'; I=B+r'\installer'; F=0x08000000; REPO='chiappinsam-ui/concrete-maze'; GH=B+r'\tools\gh\bin\gh.exe'; S=I+r'\output\ConcreteMaze-Setup.exe'
log=open(B+r'\scripts\release.log','w')
def say(*x): print(*x,file=log,flush=True)
def run(c,**k):
    r=subprocess.run(c,stdout=log,stderr=subprocess.STDOUT,creationflags=F,**k).returncode
    if r: say('RELEASE FAILED',r); sys.exit(1)
if not re.fullmatch(r'\d+\.\d+\.\d+',ver): say('RELEASE FAILED version must look like 1.2.3'); sys.exit(1)
p=B+r'\Unreal\ConcreteMaze\Config\DefaultGame.ini'; s=open(p).read()
if only:
    if 'ProjectVersion='+ver not in s: say('RELEASE FAILED the built version is not',ver); sys.exit(1)
else:
    open(p,'w').write(re.sub(r'ProjectVersion=\S+','ProjectVersion='+ver,s))
    run([sys.executable if 'python' in os.path.basename(sys.executable).lower() else sys.executable,B+r'\scripts\package.py'] if 'python' in os.path.basename(sys.executable).lower() else [sys.argv[0],'--background','--factory-startup','--python',B+r'\scripts\package.py'])
    if 'PACKAGE EXIT 0' not in open(B+r'\scripts\package.log',errors='replace').read(): say('RELEASE FAILED packaging, see package.log'); sys.exit(1)
    run([I+r'\inno\ISCC.exe','/DAppVer='+ver,'ConcreteMaze.iss'],cwd=I)
# A draft first, so nobody is offered an update that is still uploading.
run([GH,'release','create','v'+ver,'--repo',REPO,'--title','Concrete Maze '+ver,'--notes',notes,'--draft'])
run([GH,'release','upload','v'+ver,S,'--repo',REPO,'--clobber'])
run([GH,'release','edit','v'+ver,'--repo',REPO,'--draft=false','--latest'])
q=json.loads(subprocess.run([GH,'api','repos/'+REPO+'/releases/latest'],capture_output=True,text=True,creationflags=F).stdout)
h=hashlib.sha256()
with open(S,'rb') as f:
    for b in iter(lambda:f.read(1<<22),b''): h.update(b)
ok=q['tag_name']=='v'+ver and any(x['name']=='ConcreteMaze-Setup.exe' and x.get('digest')=='sha256:'+h.hexdigest() for x in q['assets'])
say('RELEASE DONE' if ok else 'RELEASE FAILED the uploaded file does not match',q['html_url'])
