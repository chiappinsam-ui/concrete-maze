
import subprocess,time,sys
B=r"C:\Users\Sam\Documents\ConcreteMaze"; X=B+r'\installer\build\Windows\ConcreteMaze\Binaries\Win64\ConcreteMaze-Win64-Shipping.exe'
L=open(B+r'\scripts\leak.log','w',buffering=1)
def mem(p):
    return subprocess.run(['powershell','-NoProfile','-Command','$p=Get-Process -Id %d -ea 0; "$([int]($p.WorkingSet64/1MB)) $([int]($p.PrivateMemorySize64/1MB)) cpu$([int]$p.CPU)"'%p],capture_output=True,text=True,creationflags=0x08000000).stdout.strip()
q=subprocess.Popen([X,'-RenderOffscreen','-nosound','-ResX=1280','-ResY=720','-ForceRes'],creationflags=0x4000)
t=time.time()
while time.time()-t<150: time.sleep(15); L.write('menu %3d %s\n'%(time.time()-t,mem(q.pid)))
q.kill(); L.write('END\n')
