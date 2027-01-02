import unreal,statistics
les=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem); les.load_level('/Game/Maze/Maps/Maze'); S={'t':0.,'d':[],'n':0,'go':False}
def tick(dt):
    S['t']+=dt
    if not S['go'] and S['t']>12: S['go']=True; S['t']=0.; les.editor_request_begin_play(); return
    if not S['go']: return
    S['d'].append(dt)
    if S['t']>10*(S['n']+1):
        d=sorted(S['d']); S['n']+=1; unreal.log('PIEFPS %3d s: average %.0f  slowest 1%% %.0f  median %.1f ms'%(S['t'],len(d)/sum(d),1/d[int(len(d)*.99)],statistics.median(d)*1000)); S['d']=[]
    if S['n']==9: S['n']=99; les.editor_request_end_play(); S['t']=-1e9; unreal.unregister_slate_post_tick_callback(H); unreal.SystemLibrary.quit_editor()
H=unreal.register_slate_post_tick_callback(tick)
