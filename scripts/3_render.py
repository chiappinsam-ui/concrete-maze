
import bpy,sys,time
B='C:/Users/Sam/Documents/ConcreteMaze'; a=sys.argv[sys.argv.index('--')+1:]
sc=bpy.context.scene; pr=bpy.context.preferences.addons['cycles'].preferences; pr.compute_device_type='OPTIX'; pr.get_devices()
for d in pr.devices: d.use=(d.type=='OPTIX')
sc.render.resolution_percentage=int(a[0]); sc.cycles.samples=int(a[1]); sc.render.image_settings.file_format='JPEG'; sc.render.image_settings.quality=93
for q in a[2:]:
    n,f=q.split(':'); sc.frame_set(int(f)); sc.camera=bpy.data.objects['Cam_'+n]; sc.view_settings.exposure={'Doors':-.85,'Aerial':-1.0}.get(n,-.1); [setattr(q.inputs['Density'],'default_value',.0007 if n=='Aerial' else .0026) for q in bpy.data.materials['M_Haze'].node_tree.nodes if q.type=='VOLUME_SCATTER']; sc.render.filepath=B+'/renders/%s_%s.jpg'%(n,f); t=time.time(); bpy.ops.render.render(write_still=True); print('## rendered',q,round(time.time()-t,1),flush=True)
