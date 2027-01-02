
import subprocess,time,sys,os,glob
B=r"C:\Users\Sam\Documents\ConcreteMaze"; T=os.environ['LOCALAPPDATA']+r'\Temp\maze_iso'
L=open(B+r'\scripts\llm.log','w',buffering=1)
def mem(p): return subprocess.run(['powershell','-NoProfile','-Command','$p=Get-Process -Id %d -ea 0; "$([int]($p.PrivateMemorySize64/1MB))"'%p],capture_output=True,text=True,creationflags=0x08000000).stdout.strip()
up=glob.glob(T+r'\*.uproject')[0]
for extra in sys.argv[sys.argv.index('--')+1:]:
  L.write('== '+extra+'\n')
  q=subprocess.Popen([r'C:\Users\Sam\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Win64-DebugGame.exe',up,'-game','-RenderOffscreen','-nosound','-ResX=1280','-ResY=720','-ForceRes',*[x for x in extra.split('+') if x!='none'],'-ABSLOG='+B+r'\scripts\llm_game.log'],creationflags=0x4000)
  t=time.time()
  while time.time()-t<200: time.sleep(20); L.write('%3d %s\n'%(time.time()-t,mem(q.pid)))
  q.kill(); time.sleep(3)
L.write('END\n')
