
import subprocess,sys
B=r'C:\Users\Sam\Documents\ConcreteMaze'; I=B+r'\installer'; L=open(B+r'\scripts\twobuild.log','w'); src=open(B+r'\scripts\package.py').read(); P=B+r'\Unreal\ConcreteMaze\Config\DefaultGame.ini'
for v,o in (('1.0.9','output_test'),('1.1.0','output')):
    s=open(P).read().replace('ProjectVersion=1.0.9','ProjectVersion='+v); open(P,'w').write(s)
    
    if v!='1.0.9': exec(src,{})
    t=open(B+r'\scripts\package.log',errors='replace').read()
    c=subprocess.run([I+r'\inno\ISCC.exe','/DAppVer='+v,'/O'+o,'ConcreteMaze.iss'],cwd=I,capture_output=True,creationflags=0x08000000).returncode if 'PACKAGE EXIT 0' in t else -1
    print(v,'package','PACKAGE EXIT 0' in t,'iscc',c,file=L,flush=True)
print('END',file=L,flush=True)
