
import bpy,glob,os,numpy as np
D='C:/Users/Sam/Documents/ConcreteMaze/Unreal/ConcreteMaze/Saved/SelfTest/'; O=D+'sheets/'; os.makedirs(O,exist_ok=True)
C='jog sprint sprint_front crouch strafe_right diagonal back jump turn fp_idle_down fp_jog_down fp_sprint fp_run35 fp_straight_down fp_sprint_down fp_run70 fp_jog88 fp_back88 fp_crouch_down tp_play'.split()
def ld(f):
    i=bpy.data.images.load(f); a=np.empty(i.size[0]*i.size[1]*4,np.float32); i.pixels.foreach_get(a); a=a.reshape(i.size[1],i.size[0],4); bpy.data.images.remove(i); return a
def sv(a,n):
    o=bpy.data.images.new('o',a.shape[1],a.shape[0]); o.pixels.foreach_set(a.ravel()); o.filepath_raw=O+n; o.file_format='JPEG'; o.save(quality=88)
for w in('male','female'):
    for part,cs,crop in(('a',C[:5],1),('b',C[5:9],1),('c',C[9:],0)):
        rows=[]
        for c in cs:
            fs=[D+'body_%s_%s_%d.png'%(w,c,k) for k in range(4 if crop else 3)]
            if not all(os.path.exists(f) for f in fs): continue
            ims=[ld(f) for f in fs]; ims=[a[100:1340,780:1780][::2,::2] if crop else a[::3,::3] for a in ims]; h=min(a.shape[0] for a in ims); rows.append(np.concatenate([a[:h] for a in ims],1))
        sv(np.concatenate(rows[::-1],0),w+'_'+part+'.jpg')
for m in('male','female'): sv(ld(D+'body_menu_%s.png'%m)[::2,::2],'menu_%s.jpg'%m)
