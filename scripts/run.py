import subprocess
B="C:/Users/Sam/Documents/ConcreteMaze"; X='C:\\Program Files\\Blender Foundation\\Blender 5.1\\blender.exe'; M=B+"/ConcreteMaze.blend"; S=B+"/scripts/"
for c in (["--factory-startup","--python-exit-code","3","--python",S+"2_build.py"],[M,"--python",S+"3_render.py","--","100","256","Doors:88","Corridor:60","Aerial:60","Platforms:60","ShiftWall:125"],["--factory-startup",M,"--python-exit-code","3","--python",S+"4_export.py"],["--factory-startup",M,"--python",S+"5_video.py"]):
    if subprocess.run([X,"--background"]+c,stdout=open(S+"2.log","a"),stderr=subprocess.STDOUT,creationflags=0x08000000).returncode: break
