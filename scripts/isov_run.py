import subprocess,sys
B=r'C:\Program Files\Blender Foundation\Blender 5.1\blender.exe'
subprocess.run([B,'-b','--factory-startup','-P','C:/Users/Sam/Documents/ConcreteMaze/scripts/iso.py','--'],creationflags=0x08000000)
subprocess.run([B,'-b','--factory-startup','-P','C:/Users/Sam/Documents/ConcreteMaze/scripts/isovoice.py'],creationflags=0x08000000)
