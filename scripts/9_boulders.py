
import bpy,json,numpy as np
o={}
for k in range(3):
    m=bpy.data.meshes['SM_Boulder_%d'%k]; v=np.empty(len(m.vertices)*3,np.float32); m.vertices.foreach_get('co',v); v=v.reshape(-1,3); o['SM_Boulder_%d'%k]=[[(v[i*642:(i+1)*642].min(0)*.88).tolist() if False else np.percentile(v[i*642:(i+1)*642],6,axis=0).tolist(),np.percentile(v[i*642:(i+1)*642],94,axis=0).tolist()] for i in(0,1)]
json.dump(o,open('C:/Users/Sam/Documents/ConcreteMaze/export/ue/boulders.json','w'))
