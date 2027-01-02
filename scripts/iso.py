# builds and tests a private copy of the source so nobody else's running game is in the way.  blender -b -P iso.py -- Flag+Sub Flag2 ...
import subprocess,os,shutil,sys,time,_winapi
B='C:/Users/Sam/Documents/ConcreteMaze/'; R=B+'Unreal/ConcreteMaze/'; T='C:/Users/Sam/AppData/Local/Temp/maze_iso/'; E='C:/Users/Sam/Epic Games/UE_5.9/Engine/'; F0=0x08000000; A=sys.argv[sys.argv.index('--')+1:]; L=open(B+'scripts/iso.log','w',buffering=1)
def say(*a): L.write(time.strftime('%H:%M:%S ')+' '.join(map(str,a))+'\n')
os.makedirs(T+'Source/ConcreteMaze',exist_ok=True); shutil.copytree(R+'Config',T+'Config',dirs_exist_ok=True); shutil.copyfile(R+'ConcreteMaze.uproject',T+'ConcreteMaze.uproject')
for f in os.listdir(R+'Source'):
    if f.endswith('.cs'): shutil.copy2(R+'Source/'+f,T+'Source/'+f)
for f in os.listdir(R+'Source/ConcreteMaze'):
    a,b=R+'Source/ConcreteMaze/'+f,T+'Source/ConcreteMaze/'+f
    if not os.path.exists(b) or open(a,'rb').read()!=open(b,'rb').read(): shutil.copyfile(a,b)
if not os.path.exists(T+'Content'): _winapi.CreateJunction((R+'Content').replace('/',chr(92)),(T+'Content').replace('/',chr(92)))
o=subprocess.run([(E+'Build/BatchFiles/Build.bat').replace('/',chr(92)),'ConcreteMazeEditor','Win64','DebugGame','-Project='+T+'ConcreteMaze.uproject','-WaitMutex','-NoHotReload'],capture_output=True,text=True,errors='ignore',creationflags=F0|0x4000); s=o.stdout+o.stderr; open(B+'scripts/iso_build.log','w',errors='ignore').write(s); ok='Result: Succeeded' in s; say('build',ok)
if ok:
    for m in A:
        ini=T+'gus.ini'; shutil.copyfile(B+'scripts/test_epic.tpl',ini); t=open(ini).read().replace('=2560','=1280').replace('=1440','=720'); 
        if '+Sound' in m:
            import re
            for k,x in(('VolMaster','0.8'),('VolEffects','1.0'),('VolAmbience','0.8'),('VolVoice','1.0')): t=re.sub(k+r'=[\d.]+',k+'='+x,t) if k+'=' in t else t.replace('[/Script/ConcreteMaze.MazeSettings]','[/Script/ConcreteMaze.MazeSettings]\n'+k+'='+x)   # VolMaster=0.8
        open(ini,'w').write(t); n=m.replace('+','_').replace('=','_').replace(',','_'); snd=[] if '+Sound' in m else ['-nosound']
        try: r=subprocess.run([E+'Binaries/Win64/UnrealEditor-Win64-DebugGame.exe',T+'ConcreteMaze.uproject','-game',*['-'+q for q in m.split('+')],'-nosplash','-RenderOffscreen','-ResX=1280','-ResY=720','-ForceRes','-ExecCmds=t.MaxFPS 30','-GameUserSettingsINI='+ini,'-abslog='+B+'scripts/iso_'+n+'.log',*snd],timeout=1200,creationflags=0x4000).returncode
        except subprocess.TimeoutExpired: r='timeout'
        say(m,r)
say('ALL DONE')
