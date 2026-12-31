
import bpy,os,numpy as np
D='C:/Users/Sam/Documents/ConcreteMaze/Unreal/ConcreteMaze/Saved/SelfTest/'; N='0600 1200 1730 1815 0000 0000_torch 0000_torch_run 0000_torch_down 0000_third 0000_side 1200_side 1200_torch 0000_yard 1815_yard'.split(); R=[]; row=[]
for n in N:
    f=D+'sky_'+n+'.png'
    if not os.path.exists(f): continue
    i=bpy.data.images.load(f); a=np.empty(i.size[0]*i.size[1]*4,np.float32); i.pixels.foreach_get(a); row.append(a.reshape(i.size[1],i.size[0],4)[::3,::3])
    if len(row)==3: R.append(np.concatenate(row,1)); row=[]
if row: 
    while len(row)<3: row.append(np.ones_like(row[0]))
    R.append(np.concatenate(row,1))
a=np.concatenate(R[::-1],0); o=bpy.data.images.new('o',a.shape[1],a.shape[0]); o.pixels.foreach_set(a.ravel()); o.filepath_raw=D+'sheets/sky.jpg'; o.file_format='JPEG'; o.save(quality=88)
