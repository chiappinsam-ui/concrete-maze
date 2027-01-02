
import subprocess,os
B=r"C:/Users/Sam/Documents/ConcreteMaze"; L=open(B+'/scripts/push130.log','w')
env=dict(os.environ); env['PATH']=B+r'\tools\gh\bin;'+env['PATH']; env['GIT_TERMINAL_PROMPT']='0'
def r(*a):
    L.write('> '+' '.join(a)+'\n'); L.flush()
    c=subprocess.run(a,cwd=B,env=env,stdout=L,stderr=subprocess.STDOUT,creationflags=0x08000000).returncode
    L.write('exit %d\n'%c); L.flush(); return c
ok=r('git','add','-A')==0 and r('git','commit','-q','-m','TRIALS 1.3.0: hills and woods, crafting and farming, rebalanced sound, mech spider')==0 and r('git','push','origin','main')==0
L.write('PUSH DONE\n' if ok else 'PUSH FAILED\n'); L.close()
