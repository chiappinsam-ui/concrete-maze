# two private copies talking to each other at normal volumes, recorded at the listener
import subprocess,time,os
B='C:/Users/Sam/Documents/ConcreteMaze'; T='C:/Users/Sam/AppData/Local/Temp/maze_iso/'; X='C:/Users/Sam/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Win64-DebugGame.exe'; U=T+'ConcreteMaze.uproject'
w=T+'Saved/SelfTest/voice_rec.wav'
if os.path.exists(w): os.remove(w)
ps=[]
for k,(n,role,wt,a) in enumerate([('VoiceA','host',0,['-NetWant=2','-NetRuns=1','-NetDelay=1.6']),('VoiceB','join',12,['-NetFemale','-NetLag=60','-NetDelay=7','-VoiceRec=20,120'])]):
    time.sleep(wt); ini=B+'/scripts/net_%s.ini'%n
    open(ini,'w').write('[/Script/ConcreteMaze.MazeSettings]\nbFirstRunDone=True\nTuned=2\nPlayerName=%s\nVolMaster=0.8\nVolEffects=1.0\nVolAmbience=0.8\nVolVoice=1.0\nRenderScale=50.0\nResolutionSizeX=960\nResolutionSizeY=540\nLastUserConfirmedResolutionSizeX=960\nLastUserConfirmedResolutionSizeY=540\nFullscreenMode=2\nLastConfirmedFullscreenMode=2\nVersion=5\nFrameRateLimit=30.0\n[ScalabilityGroups]\nsg.ViewDistanceQuality=1\nsg.AntiAliasingQuality=1\nsg.ShadowQuality=1\nsg.GlobalIlluminationQuality=1\nsg.ReflectionQuality=1\nsg.PostProcessQuality=1\nsg.TextureQuality=1\nsg.EffectsQuality=1\nsg.FoliageQuality=1\nsg.ShadingQuality=1\n'%n)
    ps.append(subprocess.Popen([X,U,'-game','-MazeNet='+role,'-NetName='+n,'-VoiceTone','-VoiceKey','-VoiceSay='+B+'/scripts/voice_test/say24.pcm','-ResX=960','-ResY=540','-RenderOffscreen','-nosplash','-unattended','-GameUserSettingsINI='+ini,'-abslog=%s/scripts/iso_%s.log'%(B,n)]+a,creationflags=0x4000))
t=time.time()
while time.time()-t<330 and ps[1].poll() is None and not(os.path.exists(w) and time.time()-os.path.getmtime(w)>6): time.sleep(1)
for p in ps:
    if p.poll() is None: p.kill()
open(B+'/scripts/isovoice.done','w').write('%.0f'%(time.time()-t))
