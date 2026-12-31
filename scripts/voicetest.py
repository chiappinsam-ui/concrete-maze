# Two copies of the game talking to each other with a made-up voice, silent on the speakers.  python voicetest.py <seconds>
import subprocess,sys,time
B='C:/Users/Sam/Documents/ConcreteMaze';X='C:/Users/Sam/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe';U=B+'/Unreal/ConcreteMaze/ConcreteMaze.uproject'
ps=[]
for k,(n,role,w,a) in enumerate([('VoiceA','host',0,['-NetWant=2','-NetRuns=1','-NetDelay=1.6']),('VoiceB','join',12,['-NetFemale','-NetLag=60','-NetDelay=7','-VoiceRec=20,90'])]):
    time.sleep(w); ini=B+'/scripts/net_%s.ini'%n
    open(ini,'w').write('[/Script/ConcreteMaze.MazeSettings]\nbFirstRunDone=True\nPlayerName=%s\nVolMaster=0.03\nVolEffects=0.0\nVolAmbience=0.0\nRenderScale=50.0\nResolutionSizeX=960\nResolutionSizeY=540\nLastUserConfirmedResolutionSizeX=960\nLastUserConfirmedResolutionSizeY=540\nFullscreenMode=2\nLastConfirmedFullscreenMode=2\nVersion=5\nFrameRateLimit=60.0\n[ScalabilityGroups]\nsg.ViewDistanceQuality=1\nsg.AntiAliasingQuality=1\nsg.ShadowQuality=1\nsg.GlobalIlluminationQuality=1\nsg.ReflectionQuality=1\nsg.PostProcessQuality=1\nsg.TextureQuality=1\nsg.EffectsQuality=1\nsg.FoliageQuality=1\nsg.ShadingQuality=1\n'%n)
    ps.append(subprocess.Popen([X,U,'-game','-MazeNet='+role,'-NetName='+n,'-VoiceTone']+sys.argv[2:]+['-windowed','-ResX=960','-ResY=540','-WinX=%d'%(40+980*k),'-WinY=60','-nosplash','-unattended','-GameUserSettingsINI='+ini,'-abslog=%s/scripts/net_%s.log'%(B,n)]+a))
t=time.time(); lim=float(sys.argv[1]) if len(sys.argv)>1 else 300
while time.time()-t<lim and any(p.poll() is None for p in ps): time.sleep(1)
for p in ps:
    if p.poll() is None: p.kill()
open(B+'/scripts/voice_done.txt','w').write('done %.0f'%(time.time()-t))
