# Build, then run what is asked for:  import, hut, jan, voice, perf, body ...   python go.py build import hut
import subprocess,sys,os,time,ctypes
B='C:/Users/Sam/Documents/ConcreteMaze';X='C:/Users/Sam/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor';U=B+'/Unreal/ConcreteMaze/ConcreteMaze.uproject';NW=dict(creationflags=0x08000000)
def note(s): open(B+'/scripts/go.txt','a').write(s+'\n')
open(B+'/scripts/go.txt','w').close()
def run(a,lim):
    p=subprocess.Popen(a,**NW); t=time.time()
    while p.poll() is None and time.time()-t<lim: time.sleep(.5)
    late=p.poll() is None
    if late: p.kill()
    return '%s in %.0f s'%('TIMED OUT' if late else 'code %s'%p.poll(),time.time()-t)
import shutil
INI=B+'/scripts/test_settings.ini'; shutil.copy(B+'/Unreal/ConcreteMaze/Saved/Config/WindowsEditor/GameUserSettings.ini',INI)
G=[X+'.exe',U,'-game','-windowed','-ResX=1600','-ResY=900','-WinX=60','-WinY=60','-nosplash','-nosound','-unattended','-GameUserSettingsINI='+INI]
for k in sys.argv[1:]:
    note('start '+k)
    if k=='build':
        run(['cmd','/c',(B+'/scripts/build_editor.bat').replace('/','\\')],600)
        if 'Result: Succeeded' not in open(B+'/scripts/build.log',errors='replace').read(): note('BUILD FAILED'); break
        r='ok'
    elif k=='import': r=run([X+'-Cmd.exe',U,'-ExecutePythonScript='+B+'/scripts/11_hut.py','-unattended','-nosplash','-abslog='+B+'/scripts/ue_hut.log'],900)
    elif k.startswith('launch'):
        # start the game over and over with no window and see whether it always comes up
        n=int(k[6:]); bad=0
        for i in range(n):
            L=B+'/scripts/run_launch.log'; p=subprocess.Popen([X+'.exe',U,'-game','-MazeBody','-RenderOffscreen','-ExecCmds=t.MaxFPS 10','-ResX=960','-ResY=540','-nosplash','-nosound','-unattended','-GameUserSettingsINI='+INI,'-abslog='+L],creationflags=0x08000040); ctypes.windll.kernel32.SetProcessAffinityMask(int(p._handle),0xF000); t0=time.time(); up=0
            while p.poll() is None and time.time()-t0<150:
                time.sleep(1)
                try: s=open(L,errors='replace').read()
                except Exception: s=''
                if 'MazeSans-Medium' in s and not up: up=time.time()
                if up and time.time()-up>6: break
            s=open(L,errors='replace').read(); c='Fatal error' in s or 'crashed' in s; bad+=c
            if c: open(B+'/scripts/run_launch_crash%d.log'%i,'w').write(s)
            if p.poll() is None: p.kill()
            note('launch %d %s'%(i,'CRASHED' if c else 'ok' if up else 'never came up')); time.sleep(1)
        r='%d of %d crashed'%(bad,n)
    elif k=='voice': r=run([sys.executable if 'python' in sys.executable.lower() else 'python',B+'/scripts/voicetest.py','200'],330)
    elif k=='voicekey': r=run([sys.executable,B+'/scripts/voicetest.py','75','-VoiceKey'],150)
    elif k=='map': r=run([sys.executable,B+'/scripts/voicetest.py','70','-NetMap'],150)
    elif k=='VoiceTest': r=run([a for a in G if a!='-nosound']+['-MazeVoiceTest','-abslog='+B+'/scripts/run_MazeVoiceTest.log'],120)
    elif k=='Perf': r=run([X+'.exe',U,'-game','-nosplash','-GameUserSettingsINI='+INI,'-MazePerf','-abslog='+B+'/scripts/run_MazePerf.log'],200)
    else: r=run(G+['-Maze'+k,'-abslog='+B+'/scripts/run_Maze%s.log'%k],420)
    note('%s %s'%(k,r))
note('ALL DONE')
