
import subprocess,sys,time,os,json
B='C:/Users/Sam/Documents/ConcreteMaze';X='C:/Users/Sam/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe';U=B+'/Unreal/ConcreteMaze/ConcreteMaze.uproject'
CASES=json.load(open(B+'/scripts/netcase.json'))
def one(case):
  ps=[]
  for k,c in enumerate(case['players']):
      time.sleep(c.get('wait',0)); ini=B+'/scripts/net_%s.ini'%c['name']
      open(ini,'w').write('[/Script/ConcreteMaze.MazeSettings]\nbFirstRunDone=True\nTuned=2\nPlayerName=%s\nRenderScale=50.0\nResolutionSizeX=960\nResolutionSizeY=540\nLastUserConfirmedResolutionSizeX=960\nLastUserConfirmedResolutionSizeY=540\nFullscreenMode=2\nLastConfirmedFullscreenMode=2\nVersion=5\nFrameRateLimit=30.0\n[ScalabilityGroups]\nsg.ResolutionQuality=50\nsg.ViewDistanceQuality=1\nsg.AntiAliasingQuality=1\nsg.ShadowQuality=1\nsg.GlobalIlluminationQuality=1\nsg.ReflectionQuality=1\nsg.PostProcessQuality=1\nsg.TextureQuality=1\nsg.EffectsQuality=1\nsg.FoliageQuality=1\nsg.ShadingQuality=1\n'%c['name'])
      a=[X,U,'-game','-MazeNet='+c['role'],'-NetName='+c['name'],'-windowed','-ResX=960','-ResY=540','-WinX=%d'%(40+980*(k%2)),'-WinY=%d'%(60+580*(k//2)),'-nosound','-RenderOffscreen','-nosplash','-unattended','-GameUserSettingsINI='+ini,'-abslog=%s/scripts/net_%s.log'%(B,c['name'])]+c.get('args',[])
      if c.get('headless'): a+=['-nullrhi']
      ps.append(subprocess.Popen(a))
  open(B+'/scripts/net_pids.json','w').write(json.dumps([p.pid for p in ps]))
  t=time.time()
  while time.time()-t<case.get('limit',420) and any(p.poll() is None for p in ps): time.sleep(1)
  left=[p.pid for p in ps if p.poll() is None]
  for p in ps:
      if p.poll() is None: p.kill()
  open(B+'/scripts/net_done.json','w').write(json.dumps(dict(case=case['id'],left=left,codes=[p.poll() for p in ps],secs=time.time()-t)))
for c in CASES: one(c); time.sleep(3)
open(B+'/scripts/net_all.json','w').write('ok')
