
import bpy,os
B='C:/Users/Sam/Documents/ConcreteMaze'; sc=bpy.context.scene; pr=bpy.context.preferences.addons['cycles'].preferences; pr.compute_device_type='OPTIX'; pr.get_devices()
for d in pr.devices: d.use=(d.type=='OPTIX')
os.makedirs(B+'/renders/frames',exist_ok=True)
sc.render.resolution_x=1280; sc.render.resolution_y=720; sc.render.resolution_percentage=100; sc.cycles.samples=48; sc.render.use_persistent_data=True; sc.render.image_settings.file_format='JPEG'; sc.render.image_settings.quality=92
i=0
for n,a,b in(('Doors',24,172),('ShiftWall',56,190),('Platforms',1,140)):
    sc.camera=bpy.data.objects['Cam_'+n]; sc.view_settings.exposure={'Doors':-.85}.get(n,-.1)
    for f in range(a,b,2):
        i+=1; sc.frame_set(f); sc.render.filepath=B+'/renders/frames/f%04d.jpg'%i; bpy.ops.render.render(write_still=True)
    print('## clip',n,i,flush=True)
