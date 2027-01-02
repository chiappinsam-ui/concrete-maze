"""Imports survival_pack/glb into /Game/SurvivalPack. Only ever writes to that folder.
Meant to be run in a scratch project (needs the GeometryScripting plugin), then the finished folder is copied over:
  UnrealEditor-Cmd.exe Scratch.uproject -ExecutePythonScript=import_unreal.py -RenderOffscreen -unattended
"""
import unreal, json, os, glob, traceback
H = os.environ.get('SP_DIR') or os.path.dirname(os.path.abspath(__file__)); H = H.replace('\\', '/')
G = '/Game/SurvivalPack'; TMP = '/Game/SPTmp'
L = lambda *a: unreal.log('SPACK ' + ' '.join(str(x) for x in a))
eal = unreal.EditorAssetLibrary; mel = unreal.MaterialEditingLibrary; tools = unreal.AssetToolsHelpers.get_asset_tools()
MP = unreal.MaterialProperty; ST = unreal.MaterialSamplerType; V = unreal.Vector
report = dict(ok=[], problems=[])
def bad(*a): report['problems'].append(' '.join(str(x) for x in a)); L('PROBLEM', *a)

def task(f, dst, opt=None):
    t = unreal.AssetImportTask(); t.filename = f; t.destination_path = dst; t.automated = True; t.replace_existing = True; t.save = False
    try: t.set_editor_property('async_', False)
    except Exception: pass
    if opt: t.options = opt
    return t

def textures():
    tools.import_asset_tasks([task(f.replace('\\', '/'), G + '/Textures') for f in sorted(glob.glob(H + '/textures/T_SP_*.jpg'))])
    T = {}
    for p in eal.list_assets(G + '/Textures', False):
        n = p.split('.')[-1]; t = unreal.load_asset(p); T[n] = t
        if n.endswith('_N'):
            t.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_NORMALMAP); t.set_editor_property('srgb', False); t.set_editor_property('flip_green_channel', True)
        elif n.endswith('_ORM'):
            t.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_MASKS); t.set_editor_property('srgb', False)
        else: t.set_editor_property('srgb', True)
    L('textures', len(T)); return T

def materials(T):
    M = {}
    def E(m, c, x, y, **k):
        e = mel.create_material_expression(m, c, x, y)
        for a, v in k.items(): e.set_editor_property(a, v)
        return e
    def link(a, o, b, i):
        if not mel.connect_material_expressions(a, o, b, i): bad('link', a.get_name(), b.get_name(), i)
    def out(a, o, p):
        if not mel.connect_material_property(a, o, p): bad('output', a.get_name(), p)
    for n in ('Bark', 'Wood', 'Metal', 'Cloth', 'Leather', 'Leaf', 'Skin', 'Earth', 'Smooth', 'Glass', 'Flame'):
        p = G + '/Materials/M_SP_' + n
        if eal.does_asset_exist(p): m = unreal.load_asset(p); mel.delete_all_material_expressions(m)
        else: m = tools.create_asset('M_SP_' + n, G + '/Materials', unreal.Material, unreal.MaterialFactoryNew())
        m.set_editor_property('used_with_instanced_static_meshes', True)
        if n != 'Glass': m.set_editor_property('used_with_nanite', True)
        raw = E(m, unreal.MaterialExpressionVertexColor, -1200, -200)
        vc = E(m, unreal.MaterialExpressionPower, -900, -200, const_exponent=2.2); link(raw, '', vc, 'Base')   # stored sRGB, wanted linear
        if n in ('Leaf', 'Cloth', 'Skin', 'Flame', 'Glass'): m.set_editor_property('two_sided', True)
        if n == 'Flame':
            m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
            k = E(m, unreal.MaterialExpressionScalarParameter, -900, 50, parameter_name='Glow', default_value=14.0); x = E(m, unreal.MaterialExpressionMultiply, -500, 0); link(vc, '', x, 'A'); link(k, '', x, 'B'); out(x, '', MP.MP_EMISSIVE_COLOR)
        elif n == 'Glass':
            m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT); m.set_editor_property('translucency_lighting_mode', unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
            out(vc, '', MP.MP_BASE_COLOR); out(E(m, unreal.MaterialExpressionConstant, -500, 150, r=.08), '', MP.MP_ROUGHNESS); out(E(m, unreal.MaterialExpressionConstant, -500, 250, r=.16), '', MP.MP_OPACITY)
        else:
            s = lambda k, t, y: E(m, unreal.MaterialExpressionTextureSample, -900, y, texture=T['T_SP_%s_%s' % (n, k)], sampler_type=t)
            bc = s('BC', ST.SAMPLERTYPE_COLOR, 0); nm = s('N', ST.SAMPLERTYPE_NORMAL, 260); orm = s('ORM', ST.SAMPLERTYPE_MASKS, 520)
            x = E(m, unreal.MaterialExpressionMultiply, -500, 0); link(bc, 'RGB', x, 'A'); link(vc, '', x, 'B'); out(x, '', MP.MP_BASE_COLOR)
            out(nm, 'RGB', MP.MP_NORMAL); out(orm, 'R', MP.MP_AMBIENT_OCCLUSION); out(orm, 'G', MP.MP_ROUGHNESS); out(orm, 'B', MP.MP_METALLIC)
            if n == 'Leaf':
                m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
                k = E(m, unreal.MaterialExpressionScalarParameter, -700, 780, parameter_name='LightThrough', default_value=.6); y = E(m, unreal.MaterialExpressionMultiply, -400, 700); link(x, '', y, 'A'); link(k, '', y, 'B'); out(y, '', MP.MP_SUBSURFACE_COLOR); out(E(m, unreal.MaterialExpressionConstant, -400, 850, r=.25), '', MP.MP_SPECULAR)
        mel.recompile_material(m); M[m.get_name()] = m
    L('materials', len(M)); return M

# collision, in centimetres. Boxes: (centre x, y, z, size x, y, z)
SOFT = {'BerryBush', 'StrawberryPlant', 'CornStalk', 'TomatoPlant', 'CarrotPlant', 'CabbagePlant', 'LettucePlant', 'PotatoPlant', 'PumpkinPlant', 'OnionPlant', 'ChilliPlant', 'WheatPatch', 'Sapling', 'Fern', 'Bush', 'GrassTuft', 'Wildflowers', 'MushroomCluster', 'HangingVine'}
SOFTPART = ('_Flame', '_Water', '_Glass', '_String')
BOX = {'TreeBroadleaf_A': [(0, 0, 90, 38, 38, 190)], 'TreeBroadleaf_B': [(0, 0, 120, 46, 46, 250)], 'TreePine': [(0, 0, 200, 32, 32, 410)], 'TreeDead': [(0, 0, 80, 38, 38, 170)],
       'AppleTree': [(0, 0, 45, 21, 21, 95)], 'OrangeTree': [(0, 0, 40, 21, 21, 85)], 'PearTree': [(0, 0, 50, 21, 21, 105)], 'BananaTree': [(3, 0, 120, 27, 27, 250)],
       'GrapeVineTrellis': [(-110, 0, 92, 9, 9, 185), (110, 0, 92, 9, 9, 185), (0, 0, 130, 212, 14, 95)], 'BeanPoles': [(0, 0, 45, 72, 72, 90), (0, 0, 135, 32, 32, 90)],
       'Campfire': [(0, 0, 8, 100, 100, 16), (0, 0, 18, 56, 56, 26)], 'SoilRow': [(0, 0, 4, 200, 46, 9)], 'PlanterBed': [(0, 0, 14.5, 190, 94, 29)], 'Crate': [(0, 0, 23, 73, 54, 46)],
       'FencePanel': [(-100, 0, 45, 11, 11, 140), (100, 0, 45, 11, 11, 140), (0, 5.5, 66, 200, 8, 74)]}
HULLS = {'Table': 8, 'Ladder': 6, 'Gate': 8, 'Wheelbarrow': 10, 'WaterTrough': 6, 'Hammock': 6, 'BowAndArrow': 4, 'FirewoodPile': 4, 'Scarecrow': 5, 'Bench': 6, 'Stool': 5, 'MedKit': 5, 'Pickaxe': 6, 'Sickle': 6, 'TreeStump': 6}
ONE = {'Whetstone', 'BandageRoll', 'BandageFolded', 'MedicineBottle', 'LogLong', 'LogShort', 'LogBirch', 'Plank', 'PlankWeathered', 'PlankStack', 'FirewoodSplit', 'StickBundle', 'Barrel', 'Bucket', 'Basket', 'GrainSack', 'RopeCoil', 'CookingPot', 'Rock_Large', 'Rock_Small', 'PostSharpened', 'Nails', 'Splint', 'Lantern', 'KnifeSheath'}

def boxes(mesh, bs):
    d = unreal.DynamicMesh(); P = unreal.GeometryScript_Primitives
    for cx, cy, cz, sx, sy, sz in bs:
        P.append_box(d, unreal.GeometryScriptPrimitiveOptions(), unreal.Transform(V(cx, cy, cz)), sx, sy, sz, 0, 0, 0, unreal.GeometryScriptPrimitiveOriginMode.CENTER)
    o = unreal.GeometryScriptCollisionFromMeshOptions(); o.set_editor_property('emit_transaction', False); o.set_editor_property('method', unreal.GeometryScriptCollisionGenerationMethod.ALIGNED_BOXES)
    for a in ('auto_detect_boxes', 'auto_detect_spheres', 'auto_detect_capsules'):
        o.set_editor_property(a, a == 'auto_detect_boxes')
    unreal.GeometryScript_Collision.set_static_mesh_collision_from_mesh(d, mesh, o)

def meshes(M):
    info = json.load(open(H + '/manifest.json')); sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    files = sorted(f.replace('\\', '/') for f in glob.glob(H + '/glb/**/*.glb', recursive=True)); L('files', len(files))
    pipe = unreal.InterchangeGenericAssetsPipeline()
    mp = pipe.get_editor_property('material_pipeline'); mp.set_editor_property('import_materials', False); mp.get_editor_property('texture_pipeline').set_editor_property('import_textures', False)
    q = pipe.get_editor_property('mesh_pipeline')
    for a, v in (('collision', False), ('build_nanite', False), ('import_skeletal_meshes', False)):
        try: q.set_editor_property(a, v)
        except Exception as e: L('option', a, str(e)[:80])
    ov = unreal.InterchangePipelineStackOverride(); ov.add_pipeline(pipe)
    for f in files:
        n = os.path.basename(f)[:-4]; part = '/parts/' in f; cat = f.split('/glb/')[1].split('/')[0]; tmp = TMP + '/' + n
        tools.import_asset_tasks([task(f, tmp, ov)])
        s = [a for a in (unreal.load_asset(p.split('.')[0]) for p in eal.list_assets(tmp, True)) if isinstance(a, unreal.StaticMesh)]
        if len(s) != 1: bad(n, 'gave', len(s), 'meshes'); continue
        dst = G + '/' + cat + ('/Parts/' if part else '/') + n
        if not eal.rename_asset(s[0].get_path_name().split('.')[0], dst): bad('could not name', n); continue
        s = unreal.load_asset(dst); short = n[3:]
        for i, sm in enumerate(s.get_editor_property('static_materials')):
            w = str(sm.get_editor_property('material_slot_name'))
            if w in M: s.set_material(i, M[w])
            else: bad(n, 'slot', i, w)
        owner = short if not part else next((k for k in sorted(info, key=len, reverse=True) if short.startswith(k + '_')), None)
        if not part:
            b = s.get_bounding_box(); z = info[short]['size_m']; e = max(abs(b.max.x - b.min.x - z[0] * 100), abs(b.max.y - b.min.y - z[1] * 100), abs(b.max.z - b.min.z - z[2] * 100))
            if e > 1: bad(n, 'size off by %.1f cm' % e)
            if abs(s.get_num_triangles(0) - info[short]['tris']) > info[short]['tris'] * .03 + 8: L('tris', n, s.get_num_triangles(0), info[short]['tris'])
        slots = [str(x.get_editor_property('material_slot_name')) for x in s.get_editor_property('static_materials')]
        ns = s.get_editor_property('nanite_settings'); ns.set_editor_property('enabled', 'M_SP_Glass' not in slots)
        if 'M_SP_Leaf' in slots:
            try: ns.set_editor_property('shape_preservation', unreal.NaniteShapePreservation.PRESERVE_AREA)
            except Exception: pass
        sub.set_nanite_settings(s, ns, True); sub.remove_collisions(s); want = True
        if (not part and short in SOFT) or (part and short.endswith(SOFTPART)): want = False
        elif not part and short in BOX: boxes(s, BOX[short])
        else: sub.set_convex_decomposition_collisions(s, HULLS.get(short, 1 if (short in ONE or short.startswith(('Fruit_', 'Veg_'))) else 4), 16, 100000)
        c = sub.get_simple_collision_count(s) + sub.get_convex_collision_count(s)
        if want != (c > 0): bad(n, 'collision', c, 'wanted', want)
        eal.save_asset(dst, False); report['ok'].append((n, s.get_num_triangles(0), c))
    if eal.does_directory_exist(TMP): eal.delete_directory(TMP)

try:
    if eal.does_directory_exist(G) and eal.list_assets(G, True): raise RuntimeError(G + ' already exists, not overwriting')
    M = materials(textures()); meshes(M); eal.save_directory(G, False, True)
    for p in eal.list_assets(G, True):
        a = unreal.load_asset(p)
        if a is None or a.get_class().get_name() == 'ObjectRedirector': bad('redirector', p)
    report['assets'] = len(eal.list_assets(G, True)); report['done'] = True
except Exception: report['done'] = False; report['error'] = traceback.format_exc(); L('FAILED', report['error'])
json.dump(report, open(os.environ.get('SP_REPORT', H + '/import_report.json'), 'w'), indent=1); L('END', len(report['ok']), len(report['problems']))
unreal.SystemLibrary.quit_editor()
