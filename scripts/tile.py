
import bpy,sys,glob,re,os,numpy as np
W=sys.argv[sys.argv.index('--')+1]; g={}
for f in glob.glob(W+'/*_[0-9]*.jpg'):
    m=re.match(r'(.*)_(\d+)\.jpg$',os.path.basename(f)); g.setdefault(m[1],[]).append((int(m[2]),f))
for k,v in g.items():
    ims=[]
    for _,f in sorted(v):
        i=bpy.data.images.load(f); a=np.empty(i.size[0]*i.size[1]*4,np.float32); i.pixels.foreach_get(a); ims.append(a.reshape(i.size[1],i.size[0],4)); bpy.data.images.remove(i)
    a=np.concatenate(ims,1); o=bpy.data.images.new('o',a.shape[1],a.shape[0]); o.pixels.foreach_set(a.ravel()); o.filepath_raw=W+'/T_'+k+'.jpg'; o.file_format='JPEG'; o.save(quality=85); bpy.data.images.remove(o)
