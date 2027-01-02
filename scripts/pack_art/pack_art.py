# Renders the pack screen. blender -b --factory-startup -P pack_art.py -- <board|slot|items|water|beans|oats|bandage|medkit> <percent> <samples>
# The board is 1360 by 680 of the game's own screen units, a hundred to a metre here, seen square on.
import bpy,bmesh,math,os,sys,random
from mathutils import Vector
A=sys.argv[sys.argv.index('--')+1:]; WHAT,PCT,SPP=A[0],int(A[1]),int(A[2])
H=os.path.dirname(os.path.abspath(__file__)); T=os.path.join(os.path.dirname(os.path.dirname(H)),'textures')
S=bpy.context.scene
for o in list(bpy.data.objects): bpy.data.objects.remove(o)
S.render.engine='CYCLES'; S.cycles.samples=SPP; S.cycles.use_denoising=True; S.cycles.use_adaptive_sampling=True
P=bpy.context.preferences.addons['cycles'].preferences
for k in ('OPTIX','CUDA','HIP','ONEAPI'):
    try:
        P.compute_device_type=k; P.get_devices(); d=[x for x in P.devices if x.type==k]
        if d:
            for x in P.devices: x.use=x.type==k
            S.cycles.device='GPU'; print('@@ GPU',k,[x.name for x in d]); break
    except Exception as e: print('@@',k,e)
S.view_settings.view_transform='AgX'
for l in ('AgX - Medium High Contrast','Medium High Contrast'):
    try: S.view_settings.look=l; break
    except Exception: pass
S.render.image_settings.file_format='PNG'; S.render.image_settings.color_depth='8'; S.cycles.max_bounces=8; S.cycles.transparent_max_bounces=16

# ------------------------------------------------ materials
def img(p,col=True):
    i=bpy.data.images.load(p,check_existing=True); i.colorspace_settings.name='sRGB' if col else 'Non-Color'; return i
class M:
    def __init__(s,n):
        s.m=bpy.data.materials.new(n); s.m.use_nodes=True; s.t=s.m.node_tree; s.b=next(x for x in s.t.nodes if x.type=='BSDF_PRINCIPLED')
    def n(s,k,**a):
        x=s.t.nodes.new('ShaderNode'+k)
        for q,v in a.items():
            if q.startswith('i_'): x.inputs[int(q[2:]) if q[2:].isdigit() else q[2:].replace('_',' ')].default_value=v
            else: setattr(x,q,v)
        return x
    def l(s,a,b): s.t.links.new(a,b); return s
    def set(s,**a):
        for q,v in a.items(): s.b.inputs[q.replace('_',' ')].default_value=v
        return s
    def coord(s,k='Object',scale=(1,1,1),loc=(0,0,0),rot=(0,0,0)):
        c=s.n('TexCoord'); m=s.n('Mapping'); m.inputs['Scale'].default_value=scale; m.inputs['Location'].default_value=loc; m.inputs['Rotation'].default_value=rot; s.l(c.outputs[k],m.inputs[0]); return m.outputs[0]
    def tex(s,i,v,box=0.): x=s.n('TexImage',image=i); x.projection='BOX' if box else 'FLAT'; x.projection_blend=box or 0.; s.l(v,x.inputs[0]); return x
    def noise(s,v,sc,det=6,rough=.6): x=s.n('TexNoise'); x.inputs['Scale'].default_value=sc; x.inputs['Detail'].default_value=det; x.inputs['Roughness'].default_value=rough; s.l(v,x.inputs['Vector']); return x.outputs[0]
    def ramp(s,f,a,b,ca=(0,0,0,1),cb=(1,1,1,1)): x=s.n('ValToRGB'); e=x.color_ramp.elements; e[0].position=a; e[1].position=b; e[0].color=ca; e[1].color=cb; s.l(f,x.inputs[0]); return x.outputs[0]
    def mix(s,f,a,b,mode='MIX'):
        x=s.n('MixRGB',blend_type=mode)
        for i,v in enumerate((f,a,b)):
            if hasattr(v,'links') or hasattr(v,'is_linked'): s.l(v,x.inputs[i])
            else: x.inputs[i].default_value=v if i==0 or len(v)==4 else (*v,1)
        return x.outputs[0]
    def bump(s,h,st,dist=.01,prev=None): x=s.n('Bump'); x.inputs['Strength'].default_value=st; x.inputs['Distance'].default_value=dist; s.l(h,x.inputs['Height']); (prev and s.l(prev,x.inputs['Normal'])); return x.outputs[0]
    def edge(s,rad,v,sc=5.,a=.40,b=.62):   # worn where there is a real corner
        w=s.n('Bevel',samples=6); w.inputs[0].default_value=rad; g=s.n('NewGeometry'); d=s.n('VectorMath',operation='DOT_PRODUCT'); s.l(w.outputs[0],d.inputs[0]); s.l(g.outputs['Normal'],d.inputs[1]); return s.mix(1.,s.ramp(d.outputs['Value'],.80,.985,(1,1,1,1),(0,0,0,1)),s.ramp(s.noise(v,sc,8),a,b),'MULTIPLY')
    def out(s,col=None,rough=None,nor=None,metal=None):
        for v,k in ((col,'Base Color'),(rough,'Roughness'),(nor,'Normal'),(metal,'Metallic')):
            if v is not None: s.l(v,s.b.inputs[k])
        return s.m
paint_at=(0,0)
def concrete(name,scale,loc,paint=None,dark=1.):
    m=M(name); v=m.coord(scale=(scale,)*3,loc=loc,rot=(0,0,math.pi/2)); c=m.tex(img(T+'/T_ConcreteA_BC.jpg'),v,.2); r=m.tex(img(T+'/T_ConcreteA_R.jpg',False),v,.2)
    sp=m.n('SeparateColor'); m.l(c.outputs[0],sp.inputs[0]); mo=m.n('Math',operation='SUBTRACT'); m.l(sp.outputs[1],mo.inputs[0]); m.l(sp.outputs[2],mo.inputs[1]); green=m.ramp(mo.outputs[0],.004,.016); lum=m.ramp(c.outputs[0],0,1); keep=m.ramp(m.noise(m.coord(),.55,3),.56,.68); wash=m.mix(1.,green,m.mix(1.,(1,1,1),m.mix(.85,(0,0,0),keep),'SUBTRACT'),'MULTIPLY'); c0=m.mix(wash,c.outputs[0],m.mix(.6,(.30,.29,.265),lum))
    fine=m.coord(scale=(1,1,1)); g=m.noise(fine,9.,10,.7); pore=m.n('TexVoronoi'); pore.inputs['Scale'].default_value=7.; m.l(fine,pore.inputs['Vector']); pits=m.ramp(pore.outputs[0],.05,.13); k=m.noise(fine,1.3,4); some=m.ramp(k,.50,.60); pits=m.mix(some,(1,1,1),pits)
    ao=m.n('AmbientOcclusion'); ao.inputs['Distance'].default_value=.5; dirt=m.ramp(ao.outputs[1],.35,.95,(.30,.27,.23,1))
    col=m.mix(1.,c0,dirt,'MULTIPLY'); col=m.mix(.55,col,m.ramp(g,.3,.75,(.55,.54,.52,1)),'MULTIPLY'); col=m.mix(1.,col,(dark,dark,dark),'MULTIPLY'); col=m.mix(1.,col,m.mix(.75,(1,1,1),pits),'MULTIPLY')
    chip=m.edge(.035,fine,5.,.35,.60); col=m.mix(chip,col,(.42*dark,.41*dark,.38*dark))
    if paint:
        pv=m.coord(scale=(1/13.6,1/6.8,1),loc=(.5,.5,0)); pt=m.tex(img(paint,False),pv); pt.extension='CLIP'; col=m.mix(pt.outputs[0],col,(.80,.105,.010))
    n=m.bump(c.outputs[0],.55,.05); n=m.bump(g,.35,.03,n); n=m.bump(pits,.8,.03,n); return m.set(Specular_IOR_Level=.25).out(col,m.ramp(r.outputs[0],0,1,(.55,)*3+(1,),(.95,)*3+(1,)),n)
def steel(name,scale=.16,loc=(0,0,0),dark=1.,rust=.5,paint=None):
    m=M(name); v=m.coord(scale=(scale,)*3,loc=loc); c=m.tex(img(T+'/T_Steel_BC.jpg'),v,.2); r=m.tex(img(T+'/T_Steel_R.jpg',False),v,.2); f=m.coord(); g=m.noise(f,7.5,12,.78); s=m.noise(m.coord(scale=(1,14,1)),2.,5)
    ao=m.n('AmbientOcclusion'); ao.inputs['Distance'].default_value=.25; ed=m.ramp(ao.outputs[1],.45,.95,(.22,.15,.10,1)); col=m.mix(1.,c.outputs[0],ed,'MULTIPLY'); col=m.mix(1.,col,(dark,dark,dark),'MULTIPLY')
    rr=m.ramp(g,.62-rust*.2,.72-rust*.2); col=m.mix(rr,col,m.mix(m.noise(f,14.,6),(.055,.020,.008),(.20,.070,.022))); col=m.mix(m.edge(.030,f,6.,.36,.58),col,(.30,.28,.25))
    if paint: pt=m.tex(img(paint,False),m.coord(scale=(1/13.6,1/6.8,1),loc=(.5+paint_at[0]/13.6,.5+paint_at[1]/6.8,0))); pt.extension='CLIP'; col=m.mix(pt.outputs[0],col,(.70,.68,.62)); rr=m.mix(pt.outputs[0],rr,(1,1,1))
    n=m.bump(g,.45,.025); n=m.bump(s,.12,.01,n); return m.set(Metallic=.55).out(col,m.mix(rr,m.ramp(r.outputs[0],0,1,(.35,)*3+(1,),(.8,)*3+(1,)),(.92,)*3),n)
def plate(name):   # clean dark steel, somewhere to read
    m=M(name); f=m.coord(); br=m.noise(m.coord(scale=(.6,26,1)),3.,8,.7); g=m.noise(f,1.7,8); ao=m.n('AmbientOcclusion'); ao.inputs['Distance'].default_value=.35; near=m.ramp(ao.outputs[1],.55,.97,(1,1,1,1),(0,0,0,1)); rust=m.mix(1.,near,m.ramp(m.noise(f,7.,10,.75),.40,.62),'MULTIPLY')
    col=m.mix(.5,(.050,.049,.047),m.ramp(br,.25,.75,(.026,.026,.026,1),(.075,.073,.070,1))); col=m.mix(m.ramp(g,.35,.75),col,m.mix(.5,col,(.030,.029,.028))); col=m.mix(rust,col,(.105,.036,.012)); col=m.mix(m.edge(.025,f,6.,.36,.58),col,(.26,.24,.21))
    scr=m.ramp(m.noise(m.coord(scale=(.5,30,1),rot=(0,0,.5)),4.,6,.8),.70,.74); col=m.mix(m.mix(1.,scr,(.35,.35,.35),'MULTIPLY'),col,(.2,.19,.18)); return m.set(Metallic=.35).out(col,m.ramp(br,.2,.8,(.42,)*3+(1,),(.62,)*3+(1,)),m.bump(br,.10,.01))
# ------------------------------------------------ shapes
def add(name,me,mat,smooth=False):
    o=bpy.data.objects.new(name,me); S.collection.objects.link(o); me.materials.append(mat)
    if smooth:
        for p in me.polygons: p.use_smooth=True
    return o
def box(c,s,mat,bev=0.,seg=3,name='b'):
    b=bmesh.new(); bmesh.ops.create_cube(b,size=1.); bmesh.ops.scale(b,vec=s,verts=b.verts); me=bpy.data.meshes.new(name); b.to_mesh(me); b.free(); o=add(name,me,mat); o.location=c
    if bev: x=o.modifiers.new('b','BEVEL'); x.width=bev; x.segments=seg; x.limit_method='ANGLE'; x.harden_normals=True
    return o
def cyl(c,r,h,mat,n=48,bev=0.,rot=(0,0,0)):
    b=bmesh.new(); bmesh.ops.create_cone(b,cap_ends=True,segments=n,radius1=r,radius2=r,depth=h); me=bpy.data.meshes.new('c'); b.to_mesh(me); b.free(); o=add('c',me,mat); o.location=c; o.rotation_euler=rot
    if bev: x=o.modifiers.new('b','BEVEL'); x.width=bev; x.segments=3; x.limit_method='ANGLE'
    for p in me.polygons: p.use_smooth=len(p.vertices)==4
    return o
def cut(o,parts,bev):
    b=bmesh.new()
    for c,s,rd in parts:
        q=bmesh.ops.create_cone(b,cap_ends=True,segments=40,radius1=s[0]/2,radius2=s[0]/2,depth=s[2])['verts'] if rd else bmesh.ops.create_cube(b,size=1.)['verts']
        if not rd: bmesh.ops.scale(b,vec=s,verts=q)
        bmesh.ops.translate(b,vec=c,verts=q)
    bmesh.ops.recalc_face_normals(b,faces=b.faces); me=bpy.data.meshes.new('cut'); b.to_mesh(me); b.free(); k=bpy.data.objects.new('cut',me); S.collection.objects.link(k); k.hide_render=True; k.hide_viewport=False; k.display_type='WIRE'
    x=o.modifiers.new('cut','BOOLEAN'); x.object=k; x.operation='DIFFERENCE'; x.solver='EXACT'; y=o.modifiers.new('b','BEVEL'); y.width=bev; y.segments=3; y.limit_method='ANGLE'; y.angle_limit=.6; y.harden_normals=False
def spin(pts,mat,n=128,uvrange=None,name='s'):
    # pts: (radius, height). u runs right round, v from bottom to top of uvrange
    vs=[];fs=[];uv=[]
    for r,z in pts:
        for i in range(n+1): a=2*math.pi*i/n; vs.append((r*math.sin(a),-r*math.cos(a),z))
    z0,z1=uvrange or (pts[0][1],pts[-1][1]); W=n+1
    for j in range(len(pts)-1):
        for i in range(n): fs.append((j*W+i,j*W+i+1,(j+1)*W+i+1,(j+1)*W+i)); uv+=[((i+k)/n+.5,(pts[q][1]-z0)/(z1-z0)) for q,k in ((j,0),(j,1),(j+1,1),(j+1,0))]
    me=bpy.data.meshes.new(name); me.from_pydata(vs,[],fs); l=me.uv_layers.new()
    for i,q in enumerate(uv): l.data[i].uv=q
    me.update(); return add(name,me,mat,True)
def area(loc,to,size,power,col=(1,1,1),shape='SQUARE',size_y=None):
    l=bpy.data.lights.new('l','AREA'); l.energy=power; l.size=size; l.color=col
    if size_y: l.shape='RECTANGLE'; l.size_y=size_y
    o=bpy.data.objects.new('l',l); S.collection.objects.link(o); o.location=loc; o.rotation_euler=(Vector(to)-Vector(loc)).to_track_quat('-Z','Y').to_euler(); return o
def world(c,s):
    w=bpy.data.worlds.new('w'); S.world=w; w.use_nodes=True; b=w.node_tree.nodes['Background']; b.inputs[0].default_value=(*c,1); b.inputs[1].default_value=s
def shoot(path,w,h,cam,ortho=None,lens=85,look=None):
    c=bpy.data.cameras.new('c'); o=bpy.data.objects.new('c',c); S.collection.objects.link(o); o.location=cam
    if ortho: c.type='ORTHO'; c.ortho_scale=ortho
    else: c.lens=lens; o.rotation_euler=(Vector(look)-Vector(cam)).to_track_quat('-Z','Y').to_euler()
    S.camera=o; S.render.resolution_x=w; S.render.resolution_y=h; S.render.resolution_percentage=PCT; S.render.filepath=os.path.join(H,path); bpy.ops.render.render(write_still=True); print('@@ DONE',path)
# ------------------------------------------------ the board
def U(x,y,z=0.): return ((x-680.)/100.,(340.-y)/100.,z)
def rect(x,y,w,h,d,z=0.): c=U(x+w/2,y+h/2); return ((c[0],c[1],z-d/2+.5),(w/100.,h/100.,d+1.),False)
def bolt(x,y,z,mat,r=.075):
    c=U(x,y); cyl((c[0],c[1],z+.012),r*1.55,.024,mat,40,.008); o=cyl((c[0],c[1],z+.05),r,.07,mat,6,.012,(0,0,random.random()*3)); return o
def board():
    random.seed(3); con=concrete('slab',.050,(.1,.33,0),H+'/paint_mask.png',.80); st=steel('frame',.13,(.2,.1,0),.95,.42); pl=plate('plate')
    global paint_at; k=U(305,566.5); paint_at=(k[0],k[1]); pr=steel('rail',.10,(.3,.6,0),.55,.12,H+'/paint_mask.png'); bt=steel('bolt',.5,(.1,.7,0),1.1,.35)
    slab=box((0,0,-.75),(13.4,6.6,1.5),con); q=[rect(60+126*i,116+126*j,112,112,.62) for i in range(4) for j in range(3)]
    q+=[rect(620,60,300,340,1.05)]; q+=[rect(956+89.5*k,y,79.5,h,.16) for y,h in ((98,18),(202,14),(306,14)) for k in range(4)]
    q+=[((U(x,y)[0],U(x,y)[1],0.),(.09,.09,1.),True) for x,y in ((300,72),(536,72),(780,45),)]; q+=[rect(44,494,524,146,.05)]; cut(slab,q,.022)
    rail=box(U(305,566.5,-.02),(5.16,1.42,.16),pr); cut(rail,[rect(60+126*i,506,112,112,.9) for i in range(4)],.014)
    # wells behind the rail
    w=concrete('well',.075,(.6,.1,0),None,.50)
    gau=box(U(1130,222,.0),(3.72,3.40,.10),pl,0); cut(gau,[rect(956+89.5*k,y,79.5,h,.9) for y,h in ((98,18),(202,14),(306,14)) for k in range(4)],.012)
    for x,y in ((957,65),(1303,65),(957,379),(1303,379)): bolt(x,y,.05,bt,.05)
    lab=box(U(962,530,-.0),(6.84,2.16,.10),pl,.02)
    for x,y in ((634,436),(1290,436),(634,624),(1290,624)): bolt(x,y,.05,bt,.055)
    for x in (52.5,179,305,431,557.5): bolt(x,629 if x in (52.5,557.5) else 629,.06,bt,.035)
    # frame: angle iron all the way round, a girder down the middle
    for c,s in ((U(680,13),(13.6,.26,.62)),(U(680,667),(13.6,.26,.62)),(U(13,340),(.26,6.8,.62)),(U(1347,340),(.26,6.8,.62))): box((c[0],c[1],.05),s,st,.03)
    for c,s in ((U(680,30),(13.0,.10,.20)),(U(680,650),(13.0,.10,.20)),(U(30,340),(.10,6.3,.20)),(U(1330,340),(.10,6.3,.20))): box((c[0],c[1],.03),s,st,.015)
    g=U(585,340); box((g[0],g[1],.05),(.24,6.3,.10),st,.015); box((g[0]-.1,g[1],.13),(.045,6.3,.20),st,.012); box((g[0]+.1,g[1],.13),(.045,6.3,.20),st,.012)
    for x in range(70,1340,122): bolt(x,13,.36,bt,.06); bolt(x,667,.36,bt,.06)
    for y in range(70,640,125): bolt(13,y,.36,bt,.06); bolt(1347,y,.36,bt,.06); bolt(585,y,.10,bt,.045)
    # gusset plates in the corners
    for sx,sy in ((0,0),(1,0),(0,1),(1,1)): c=U(27 if not sx else 1333,27 if not sy else 653); box((c[0],c[1],.40),(.46,.46,.05),st,.03); [bolt((27 if not sx else 1333)+dx,(27 if not sy else 653)+dy,.425,bt,.04) for dx,dy in ((-12,-12),(12,-12),(-12,12),(12,12))]
    # light: a work lamp up and to the left, a little sky, and a warm strip in the top of the big niche
    world((.60,.66,.74),.36); area((-5.,7.,10.),(.5,-.6,0),3.4,2500,(1,.91,.78)); area((9,3,8),(1,0,0),6,330,(.66,.78,1)); h=U(770,74,-.45); area(h,(h[0],h[1]-2.6,-1.0),2.4,30,(1,.76,.50),size_y=.25)
    shoot('T_PackBoard.png',4096,2048,(0,0,20),ortho=13.6)
def slot():
    con=concrete('slab',.05,(.42,.2,0),None,.80); s=box((0,0,-.75),(1.6,1.6,1.5),con); cut(s,[((0,0,.5-.45),(1.32,1.32,1.9),False)],.035); world((.60,.66,.74),.7); area((-2.4,3.4,6),(0,0,0),1.6,520,(1,.90,.76)); shoot('T_PackSlot.png',512,512,(0,0,20),ortho=1.6)
# ------------------------------------------------ the things in it
def stage():
    m=M('catch').set(Roughness=.9,Base_Color=(.3,.3,.3,1)).m
    for c,s in (((0,1.15,1.),(12,.1,12)),((0,0,-.05),(12,8,.1))): o=box(c,s,m); o.is_shadow_catcher=True
    S.render.film_transparent=True; S.cycles.film_transparent_glass=True; S.cycles.film_transparent_roughness=.3; world((.60,.68,.78),.42)
    area((-3.2,-3.6,5.2),(0,0,.9),1.5,420,(1,.92,.80)); area((3.6,-1.2,2.6),(0,0,.9),1.2,150,(.70,.83,1.)); area((.4,-5.,1.6),(0,0,.9),3.,60); area((-2.6,.7,2.2),(0,0,1.),.8,90,(1,.85,.65))
def lift(o,parent=[None]): return o
def water():
    pet=M('pet').set(Base_Color=(.86,.95,.97,1),Roughness=.06,IOR=1.30,Transmission_Weight=.88,Alpha=1.); v=pet.coord(); pet.l(pet.bump(pet.noise(v,2.2,3),.12,.05),pet.b.inputs['Normal'])
    liq=M('liq').set(Base_Color=(.50,.78,.86,1),Roughness=.02,IOR=1.33,Transmission_Weight=.72).m
    lab=M('lab'); t=lab.tex(img(H+'/label_water.png'),lab.coord('UV')); g=lab.noise(lab.coord(),7.,8); lab=lab.set(Roughness=.42,Coat_Weight=.25,Coat_Roughness=.25).out(t.outputs[0],None,lab.bump(g,.08,.02))
    cap=M('cap').set(Base_Color=(.030,.13,.19,1),Roughness=.38,Subsurface_Weight=.05).m
    p=[(.0,.03),(.20,.015),(.34,.0),(.405,.03),(.42,.09)]
    for i in range(3): z=.13+i*.09; p+=[(.42,z),(.398,z+.03),(.398,z+.05),(.42,z+.08)]
    p+=[(.415,.42),(.415,1.10),(.425,1.13),(.425,1.20),(.40,1.27),(.34,1.38),(.25,1.50),(.17,1.58),(.145,1.62),(.145,1.70)]
    b=spin(p,pet.m); s=b.modifiers.new('s','SUBSURF'); s.levels=s.render_levels=2; q=[(max(0,r-.02),z+.015) for r,z in p if z<1.45]+[(0.,1.45)]; spin(q,liq)
    spin([(.424,.45),(.426,.46),(.426,1.07),(.424,1.08)],lab,192,(.45,1.08)); spin([(.17,1.60),(.17,1.635),(.155,1.64)],cap); spin([(.168,1.655),(.172,1.66),(.172,1.80),(.160,1.822),(.0,1.825)],cap)
    for i in range(36): a=i*math.pi/18; box((.172*math.cos(a),.172*math.sin(a),1.733),(.012,.012,.125),cap,.004,1).rotation_euler=(0,0,a)
    return (0,-.02,.92)
def beans():
    tin=M('tin').set(Metallic=1.,Base_Color=(.62,.60,.56,1)); f=tin.coord(); r=tin.ramp(tin.noise(f,3.,10,.7),.55,.70); g=tin.ramp(tin.noise(tin.coord(scale=(1,1,.05)),30.,3),.2,.8,(.18,)*3+(1,),(.36,)*3+(1,)); tin=tin.out(tin.mix(tin.mix(1.,r,(.45,.45,.45),'MULTIPLY'),(.62,.60,.56),(.20,.085,.03)),tin.mix(r,g,(.7,.7,.7)))
    lab=M('lab'); t=lab.tex(img(H+'/label_beans.png'),lab.coord('UV')); g=lab.noise(lab.coord(),5.,8); lab=lab.set(Roughness=.55,Coat_Weight=.15,Coat_Roughness=.35).out(t.outputs[0],None,lab.bump(g,.16,.025))
    R=.56; p=[(0,.05),(R-.05,.05),(R-.04,.0),(R+.012,.0),(R+.02,.02),(R+.012,.045),(R-.012,.055),(R-.012,1.44),(R+.012,1.455),(R+.02,1.48),(R+.012,1.50),(R-.035,1.50),(R-.045,1.44),(R-.10,1.435),(R-.12,1.445),(R-.16,1.435),(R-.18,1.445),(0,1.445)]; o=spin(p,tin,160)
    q=[(R-.006,.085)]
    for i in range(13): z=.10+i*.1; q+=[(R-.004,z),(R+.006,z+.022),(R+.006,z+.045),(R-.004,z+.068)]
    q+=[(R-.006,1.41)]; l=spin(q,lab,192,(.085,1.41)); l.rotation_euler=(0,0,-.16)
    # ring pull
    b=bpy.ops.mesh.primitive_torus_add(location=(.10,-.17,1.475),major_radius=.115,minor_radius=.016,rotation=(.10,0,0)); o=bpy.context.object; o.scale=(1,1.25,1); o.data.materials.append(tin); [setattr(x,'use_smooth',True) for x in o.data.polygons]; box((.10,-.02,1.468),(.12,.16,.022),tin,.01); cyl((.10,.03,1.48),.03,.03,tin,24,.006)
    return (0,-.02,.76)
def oats():
    foil=M('foil'); t=foil.tex(img(H+'/label_oats.png'),foil.coord('UV')); g=foil.noise(foil.coord(scale=(1,1,1)),2.6,5,.55); w=foil.noise(foil.coord(scale=(5,1,1)),2.2,4)
    foil=foil.set(Metallic=.35,Coat_Weight=.55,Coat_Roughness=.14).out(t.outputs[0],foil.ramp(g,.3,.7,(.22,)*3+(1,),(.42,)*3+(1,)),foil.bump(w,.30,.05,foil.bump(g,.5,.09)))
    W,L=.80,2.05; nx,ny=140,70; vs=[];fs=[];uv=[]
    random.seed(5)
    for side in (1,-1):
        for j in range(ny+1):
            for i in range(nx+1):
                u,v=i/nx,j/ny; x=(u-.5)*L; y=(v-.5)*W; e=min(u,1-u)*L; puff=min(1,max(0,(e-.13)/.20)); puff=math.sin(puff*math.pi/2); cr=max(0.,1-(2*v-1)**6)**.5; z=.155*puff*cr*side
                wr=.012*math.sin(y*46+math.sin(x*3)*.6)*math.exp(-max(0,e-.13)*7)*(1 if e>.13 else .35)*side; ridge=(.007*math.sin(e*150) if e<.13 else 0); x2=x+(.018*(abs((v*22)%1-.5)*2-.5)*(1 if u>.5 else -1) if e<.004 else 0); pin=1-.05*math.exp(-((e-.13)/.05)**2)
                vs.append((x2,y*pin,z+wr*cr+ridge)); 
        o0=0 if side==1 else (nx+1)*(ny+1)
        for j in range(ny):
            for i in range(nx): a=o0+j*(nx+1)+i; f=(a,a+1,a+nx+2,a+nx+1); fs.append(f if side==1 else f[::-1]); c=[(i/nx,j/ny),((i+1)/nx,j/ny),((i+1)/nx,(j+1)/ny),(i/nx,(j+1)/ny)]; uv+=c if side==1 else c[::-1]
    me=bpy.data.meshes.new('oat'); me.from_pydata(vs,[],fs); l=me.uv_layers.new(); [setattr(l.data[i],'uv',q) for i,q in enumerate(uv)]; o=add('oat',me,foil,True); d=o.modifiers.new('w','WELD'); d.merge_threshold=.0004; s=o.modifiers.new('s','SUBSURF'); s.levels=s.render_levels=1
    o.rotation_euler=(math.radians(74),math.radians(-24),0); o.location=(0,.28,.80); return (0,0,.78)
def bandage():
    gz=M('gauze'); v=gz.coord('UV',(1,1,1)); wv=[]
    for d in ('X','Y'): x=gz.n('TexWave',bands_direction=d); x.inputs['Scale'].default_value=9. if d=='Y' else 15.; x.inputs['Distortion'].default_value=.6; x.inputs['Detail Scale'].default_value=2.; gz.l(v,x.inputs['Vector']); wv.append(x.outputs[0])
    h=gz.mix(.5,wv[0],wv[1],'MULTIPLY'); n=gz.noise(gz.coord(),2.4,7); col=gz.mix(gz.ramp(n,.52,.75),(.70,.62,.47),(.46,.37,.24)); col=gz.mix(.8,col,gz.ramp(h,.0,.5,(.40,.36,.30,1)),'MULTIPLY'); gz=gz.set(Roughness=.95,Sheen_Weight=.4,Subsurface_Weight=.08).out(col,None,gz.bump(n,.25,.05,gz.bump(h,1.,.03)))
    # wound up, with the loose end hanging down
    D=.98; pts=[]; turns=11; r0,r1=.10,.56
    for i in range(turns*48+1): a=2*math.pi*i/48; r=r0+(r1-r0)*i/(turns*48); r+=.006*math.sin(a*3+i*.01); pts.append((r*math.cos(-a),r*math.sin(-a)))
    x,z=pts[-1]; k=len(pts); tail=[(x+.02*i,z-.0-.056*i-.0012*i*i*.3) for i in range(1,8)]; low=tail[-1]; tail+=[(low[0]+.055*i,-.545-.004*math.sin(i)) for i in range(1,13)]; pts+=tail
    vs=[];fs=[];uv=[]; s=0.; ss=[0.]
    for i in range(1,len(pts)): s+=math.dist(pts[i],pts[i-1]); ss.append(s)
    m=10
    for i,(x,z) in enumerate(pts):
        for j in range(m+1): vs.append((x,(j/m-.5)*D+.010*math.sin(i*.21),z))
    for i in range(len(pts)-1):
        for j in range(m): a=i*(m+1)+j; fs.append((a,a+1,a+m+2,a+m+1)); uv+=[(ss[i],j/m),(ss[i],(j+1)/m),(ss[i+1],(j+1)/m),(ss[i+1],j/m)]
    me=bpy.data.meshes.new('ban'); me.from_pydata(vs,[],fs); l=me.uv_layers.new(); [setattr(l.data[i],'uv',q) for i,q in enumerate(uv)]; o=add('ban',me,gz,True); t=o.modifiers.new('t','SOLIDIFY'); t.thickness=.026; o.rotation_euler=(0,0,math.radians(-34)); o.location=(-.14,0,.565)
    # two little clips
    c=M('clip').set(Metallic=1.,Base_Color=(.75,.73,.70,1),Roughness=.28).m
    return (.22,0,.55)
def medkit():
    rd=M('case'); f=rd.coord(); sc=rd.ramp(rd.noise(rd.coord(scale=(1,1,9),rot=(0,.5,0)),5.,9,.75),.70,.74); ed=rd.edge(.045,f,4.5,.44,.56); ms=rd.tex(img(H+'/mask_medkit.png',False),rd.coord('UV'))
    ms.extension='CLIP'; base=rd.mix(rd.ramp(rd.noise(f,1.6,8),.35,.75),(.46,.050,.018),(.30,.030,.012)); col=rd.mix(ms.outputs[0],base,(.80,.77,.69)); wear=rd.mix(1.,ed,rd.mix(.5,(0,0,0),sc),'ADD'); col=rd.mix(wear,col,(.33,.30,.27)); case=rd.set(Coat_Weight=.2,Coat_Roughness=.3).out(col,rd.ramp(rd.noise(f,6.,8),.3,.7,(.30,)*3+(1,),(.52,)*3+(1,)),rd.bump(rd.noise(f,60.,3),.05,.01))
    st=M('chr').set(Metallic=1.,Base_Color=(.55,.54,.52,1),Roughness=.32).m; bk=M('blk').set(Base_Color=(.018,.018,.018,1),Roughness=.55).m
    W,Hh,D=1.86,1.30,.62
    for y,d in ((-.165,.32),(.165,.31)):
        o=box((0,y,Hh/2+.03),(W,d,Hh),case,.10,8); o.data.uv_layers.new(); u=o.data.uv_layers.active
        for p in o.data.polygons:
            for li in p.loop_indices: c=o.data.vertices[o.data.loops[li].vertex_index].co; u.data[li].uv=(c.x/1.75+.5,c.z/1.31+.5) if p.normal.y<-.5 else (9,9)
    box((0,0,Hh/2+.03),(W-.05,.05,Hh-.05),bk,.04)
    b=box((0,-.33,Hh/2+.03),(W-.24,.02,Hh-.24),case,.009,2); b.data.uv_layers.new(); u=b.data.uv_layers.active
    for p in b.data.polygons:
        for li in p.loop_indices: c=b.data.vertices[b.data.loops[li].vertex_index].co; u.data[li].uv=(c.x/1.75+.5,c.z/1.31+.5) if p.normal.y<-.5 else (9,9)
    for x in (-.60,.60): box((x,-.02,Hh+.045),(.20,.30,.035),st,.012); box((x,-.20,Hh-.02),(.17,.05,.13),st,.015)
    for x in (-.30,.30): box((x,0,Hh+.075),(.09,.16,.12),bk,.02); 
    box((0,0,Hh+.155),(.70,.13,.085),bk,.04,6)
    for x in (-.80,.80):
        for z in (.10,1.25): cyl((x,-.335,z),.035,.03,st,24,.008,(math.pi/2,0,0))
    for x in (-.7,.7): box((x,0,.018),(.22,.45,.036),bk,.01)
    for o in list(S.objects):
        if o.type=='MESH' and not o.is_shadow_catcher:
            c,s=math.cos(-.30),math.sin(-.30); x,y,z=o.location; o.location=(x*c-y*s,x*s+y*c,z); r=o.rotation_euler; o.rotation_mode='XYZ'; o.rotation_euler=(r[0],r[1],-.30) if r[0]==0 else (r[0],0,-.30)
    return (0,0,.72)
THINGS=dict(water=(water,1.),beans=(beans,.88),oats=(oats,1.05),bandage=(bandage,1.02),medkit=(medkit,1.10))
if WHAT=='board': board()
elif WHAT=='slot': slot()
else:
    f,z=THINGS[WHAT]; stage(); L=f(); bpy.context.view_layer.update(); dg=bpy.context.evaluated_depsgraph_get(); mine=[o for o in S.objects if o.type=='MESH' and not o.is_shadow_catcher]
    low=min((o.evaluated_get(dg).matrix_world@Vector(c)).z for o in mine for c in o.evaluated_get(dg).bound_box) if WHAT!='oats' else min((o.evaluated_get(dg).matrix_world@q.co).z for o in mine for q in o.evaluated_get(dg).to_mesh().vertices)
    for o in mine: o.location.z-=low-.004
    if WHAT in('oats','bandage'): L=(L[0],L[1],L[2]-low)
    k=11.2*z; e=math.radians(11); shoot('T_Pack_%s.png'%WHAT,1024,1024,(L[0],L[1]-k*math.cos(e),L[2]+k*math.sin(e)),lens=172,look=L)
