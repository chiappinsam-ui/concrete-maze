
import subprocess,sys
B=r'C:\Users\Sam\Documents\ConcreteMaze'; I=B+r'\installer'; L=open(B+r'\scripts\build131.log','w',buffering=1)
exec(open(B+r'\scripts\package.py').read(),{})
ok='PACKAGE EXIT 0' in open(B+r'\scripts\package.log',errors='replace').read(); print('package',ok,file=L)
if ok: print('iscc',subprocess.run([I+r'\inno\ISCC.exe','/DAppVer=1.3.1','ConcreteMaze.iss'],cwd=I,capture_output=True,creationflags=0x08000000).returncode,file=L)
print('END',file=L)
