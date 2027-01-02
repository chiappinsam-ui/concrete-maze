
import subprocess,sys
b=sys.argv[0]; F=0x08000000; S=r"C:\Users\Sam\Documents\ConcreteMaze\scripts"+"\\"
subprocess.run([b,'-b','--factory-startup','-P',S+'iso.py','--'],creationflags=F)
subprocess.run([b,'-b','--factory-startup','-P',S+'leakab.py','--','none'],creationflags=F)
