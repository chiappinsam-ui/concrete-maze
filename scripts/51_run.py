import subprocess
B=r'C:\Program Files\Blender Foundation\Blender 5.1\blender.exe'; R='C:/Users/Sam/Documents/ConcreteMaze'
subprocess.run([B,'-b',R+'/export/farm/farm.blend','-P',R+'/scripts/51_gamma.py'],creationflags=0x08000000)
subprocess.run([B,'-b',R+'/export/farm/farm.blend','-P',R+'/scripts/pack_art/survival_icons.py','--',R+'/export/farm/icons','96'],stdout=open(R+'/export/farm/icons.log','w'),stderr=subprocess.STDOUT,creationflags=0x08000000)
