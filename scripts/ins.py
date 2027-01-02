
import subprocess,os
E='C:/Users/Sam/Epic Games/UE_5.9/Engine/Binaries/Win64/'
def export(D,f='a',a=60,b=110):
    open(D+'x.rsp','w').write('\n'.join('TimingInsights.ExportTimerStatistics "%s%s_%s.csv" -threads="%s" -startTime=%s -endTime=%s'%(D,f,n,t,a,b) for n,t in(('rt','RenderThread 0'),('rhi','RHIThread'),('gt','GameThread'),('gpu','GPU0')))+'\nTimingInsights.ExportThreads "%sthreads.csv"\n'%D)
    return subprocess.Popen([E+'UnrealInsights.exe','-OpenTraceFile='+D+f+'.utrace','-AutoQuit','-NoUI','-ExecOnAnalysisCompleteCmd=@='+D+'x.rsp','-abslog='+D+'ins.log'])
