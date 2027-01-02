
import subprocess,os,re,json,sys,shutil,time
B='C:/Users/Sam/Documents/ConcreteMaze'; D=B+'/scripts/trace/'; X='C:/Users/Sam/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe'; P=B+'/Unreal/ConcreteMaze/ConcreteMaze.uproject'
cf=json.load(open(D+'bench.json')); out=D+'bench_out.json'; res=json.load(open(out)) if os.path.exists(out) else {}
for n,a in cf:
    shutil.copyfile(B+'/scripts/test_epic.tpl',B+'/scripts/test_epic.ini'); lg=D+'b_'+n+'.log'
    subprocess.run([X,P,'-game','-MazeBig','-ViewsOnly','-nosplash','-GameUserSettingsINI='+B+'/scripts/test_epic.ini','-abslog='+lg]+a)
    s=open(lg,errors='ignore').read(); res[n]={m[0]:[int(m[1]),float(m[2]),float(m[3]),float(m[4])] for m in re.findall(r'BIG shot (\w+) fps (\d+)  game ([\d.]+) render ([\d.]+) gpu ([\d.]+)',s)}
    json.dump(res,open(out,'w'))
open(D+'bench.done','w').write('1')
