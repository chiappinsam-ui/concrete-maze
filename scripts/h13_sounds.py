# How SW_It_*.wav were cut from the CC0 packs in audio/item_src. Unpack those into src/ next to this, each in a folder named after the archive, to run it again.
"""The sounds of things: cut, layered and levelled from CC0 recordings in audio/item_src. Each layer is file, dB, pitch, start s, low cut, high cut, longest."""
import os,subprocess,sys,wave,json,functools,numpy as np
from scipy.signal import butter,sosfilt,resample_poly
SR=48000; S='src/'; OUT='out/'
P=dict(r='_local/100-CC0-wood-metal-SFX/%s.ogg',b='_local/75-CC0-breaking-falling-hit-sfx/bfh1_%s.ogg',e='_local/80-cc0-creature-sfx/%s.ogg',k='50-rpg-sound-effects/OGG/%s.ogg',a='fantasy-accessory-sfx-library/sfx/%s.wav',v='100-cc0-sfx-2/sfx100v2_%s.ogg',o='100-cc0-sfx/%s.ogg',w='40-cc0-water-splash-slime-sfx/%s.ogg',l='20-rustles-dry-leaves/rustle/rustle%s.flac',q='liquid-bottle-drink-set/qubodup-bottle-and-drink-sounds/%s.flac',c='7-eating-crunches/crunch.%s.ogg',i='5-break-crunch-impacts/impcrunch/impactcrunch%s.mp3.flac',h='battle-sound-effects/battle_sound_effects/%s.wav',t='tree-chop-fall-thud.ogg')
ALL={}
for d,_,f in os.walk(S):
    for x in f: ALL.setdefault(x.lower(),os.path.join(d,x))
@functools.lru_cache(None)
def load(k,n):
    p=S+P[k]%n if k in P and '%s' in P[k] else None
    if k=='t': p=ALL['tree-chop-fall-thud.ogg']
    if k=='x' or p is None or not os.path.exists(p): p=ALL[(n if '.' in n else os.path.basename(p)).lower()]
    a=np.frombuffer(subprocess.run(['ffmpeg','-v','error','-i',p,'-ac','1','-ar',str(SR),'-f','f32le','-'],capture_output=True,check=True).stdout,np.float32).astype(float)
    a=sosfilt(butter(3,70,'hp',fs=SR,output='sos'),a); e=np.sqrt(np.convolve(a*a,np.ones(240)/240,'same')); on=np.where(e>e.max()*.035)[0]; a=a[max(0,on[0]-120):on[-1]+600]; return a/np.abs(a).max()
def layer(s):
    k,n=s[0].split(':'); o=dict(db=0,p=1,at=0,lo=0,hi=0,d=9,fr=0,rev=0); o.update(s[1] if len(s)>1 else {}); a=load(k,n)[int(o['fr']*SR):]
    if o['p']!=1: m=np.arange(0,len(a)-1,o['p']); a=np.interp(m,np.arange(len(a)),a)
    if o['lo']: a=sosfilt(butter(2,o['lo'],'hp',fs=SR,output='sos'),a)
    if o['hi']: a=sosfilt(butter(2,o['hi'],'lp',fs=SR,output='sos'),a)
    a=a[:int(o['d']*SR)].copy(); n=min(len(a)//3,int(.06*SR)); a[-n:]*=np.linspace(1,0,n)**2; a[:48]*=np.linspace(0,1,48)
    if o['rev']: a=a[::-1]
    return np.concatenate([np.zeros(int(o['at']*SR)),a/(np.abs(a).max()+1e-9)*10**(o['db']/20)])
def L(n,**o): return (n,o)
def saw(seed,f):	# nobody had recorded a hand saw: two strokes of noise, torn by the teeth
    r=np.random.default_rng(seed); t=np.arange(int(.6*SR))/SR; z=r.standard_normal(len(t)); y=np.zeros(len(t))
    for a0,d,g,pf in ((.02,.24,1,1.),(.30,.24,.8,.86)):
        u=(t-a0)/d; env=np.where((u>0)&(u<1),np.sin(np.pi*np.clip(u,0,1))**.7,0); ph=np.cumsum(f*pf*(.6+.8*np.clip(u,0,1)*(1-np.clip(u,0,1))*2))/SR; tooth=.25+.75*(ph%1<.35); y+=g*env*tooth*z
    b=sosfilt(butter(2,[900*f/95,5200],'bp',fs=SR,output='sos'),y)+.5*sosfilt(butter(2,[260,520],'bp',fs=SR,output='sos'),y); return b/np.abs(b).max()
G={}
def g(n,db,*v): G[n]=(db,v)
cl=lambda n,db=-9:L('k:'+n,db=db)
# ---- picking up, by what it is made of
g('Pick_Wood',-23,[L('a:wood-bowl-put-wood-03',p=1.15),cl('cloth2')],[L('a:wood-bowl-put-wood-04',p=1.2),cl('cloth4')],[L('a:wood-bowl-put-wood-08',p=1.1),cl('cloth3')],[L('r:wood_misc_05',hi=5000),cl('cloth2',-6)])
g('Pick_Heavy',-20,[L('r:wood_misc_06',p=.85),L('x:cloth-heavy.wav',db=-4)],[L('r:wood_misc_07',p=.9),L('x:cloth-heavy.wav',db=-4,p=.9)],[L('r:wood_misc_08',p=.8),L('k:creak3',db=-9),cl('cloth3',-5)])
g('Pick_Metal',-23,[L('r:tools_02',hi=9000),cl('cloth2',-5)],[L('r:tools_07',hi=9000),cl('cloth4',-5)],[L('r:tools_12',hi=9000),cl('cloth3',-5)],[L('r:tools_08',hi=9000),cl('cloth1',-7)])
g('Pick_Tin',-23,[L('o:pot_01'),cl('cloth2')],[L('k:metalPot2',d=.3,p=1.2),cl('cloth4')],[L('o:pot_02',p=1.15),cl('cloth3')])
g('Pick_Stone',-22,[L('v:stones_01')],[L('b:rock_falling_05',p=.9),cl('cloth2')],[L('b:rock_falling_07',p=.9),cl('cloth4')])
g('Pick_Glass',-24,[L('x:bottle.wav'),cl('cloth2')],[L('a:vials-glass-rattle-04',hi=8000),cl('cloth4',-6)],[L('a:vials-glass-rattle-05',hi=8000),cl('cloth3',-6)])
g('Pick_Plastic',-24,[L('q:bottle-shake-05'),cl('cloth2')],[L('q:bottle-shake-06'),cl('cloth4')],[L('q:bottle-shake-08'),cl('cloth3')])
g('Pick_Wrap',-25,[L('x:Plastic_05.wav',hi=9000)],[L('x:Plastic_07.wav',hi=9000)],[L('x:Plastic_11.wav',hi=9000)])
g('Pick_Cloth',-23,[L('k:cloth1')],[L('k:cloth2')],[L('k:cloth3')],[L('k:cloth4')])
g('Pick_Leaf',-24,*[[L('l:'+n,hi=11000,d=.55)] for n in('09','10','15','17','19')])
g('Pick_Food',-24,[L('k:handleSmallLeather')],[L('k:handleSmallLeather2',hi=6000)],[L('k:cloth2',p=1.2),L('k:bookPlace1',db=-6,hi=2000)])
g('Pick_Pills',-25,[L('a:bottle-pills-shake-02')],[L('a:bottle-pills-shake-03')],[L('a:bottle-pills-shake-07')])
g('Pick_Nails',-25,[L('x:metal-small1.wav',p=.85),L('x:coin3.wav',db=-6,p=.8)],[L('x:metal-small3.wav',p=.85),cl('cloth2')],[L('x:beads.wav',p=.8),L('x:metal-small2.wav',db=-3,at=.05)])
# ---- putting down and dropping
g('Drop_Wood',-19,[L('r:wood_falling_02')],[L('r:wood_falling_04',fr=.09)],[L('b:wood_falling_02')],[L('r:wood_falling_01')])
g('Drop_Heavy',-15,[L('r:wood_slam_04',p=.85),L('b:wood_hit_02',p=.9)],[L('o:slam_02',p=.9),L('r:wood_falling_04',db=-5,at=.02)],[L('b:hit_07',hi=1500),L('r:wood_close_02',p=.8),L('r:wood_misc_07',db=-8,at=.08)])
g('Drop_Metal',-19,[L('b:metal_falling_03'),L('r:wood_hit_05',db=-3)],[L('b:metal_falling_04'),L('r:wood_hit_07',db=-3)],[L('b:metal_falling_05'),L('r:wood_hit_05',db=-4)],[L('r:metal_falling_02',d=.6),L('r:wood_hit_08',db=-4)])
g('Drop_Tin',-20,[L('k:metalPot1',d=.6)],[L('k:metalPot3',d=.5)],[L('o:pot_02'),L('k:metalPot2',db=-7)])
g('Drop_Stone',-17,[L('b:rock_falling_02')],[L('b:rock_falling_08')],[L('x:qubodupImpactStone.flac'),L('v:stones_02',db=-6)],[L('b:rock_falling_01',p=1.05,fr=.17)])
g('Drop_Glass',-21,[L('a:vial-glass-small-drop-01')],[L('a:vial-glass-small-drop-02')],[L('a:vial-glass-small-drop-03')])
g('Drop_Plastic',-21,[L('q:bottle-shake-12',p=1.1),L('k:bookPlace1',db=-4)],[L('q:bottle-shake-07'),L('k:bookPlace2',db=-3)],[L('q:bottle-shake-09'),L('k:bookPlace3',db=-3)])
g('Drop_Cloth',-20,[L('k:dropLeather',fr=.08)],[L('x:cloth-heavy.wav'),L('k:footstep05',db=-5,at=.05)],[L('k:cloth3'),L('k:bookClose',db=-3,at=.06,hi=2500)])
g('Drop_Leaf',-21,[L('x:leaves01.ogg')],[L('x:leaves02.ogg')],[L('l:16',hi=10000),L('k:footstep05',db=-3)],[L('l:18',hi=10000),L('k:footstep09',db=-3)])
g('Drop_Food',-21,[L('k:footstep05'),L('k:handleSmallLeather',db=-8)],[L('k:footstep09'),L('k:cloth2',db=-10)],[L('k:bookPlace1',hi=1800),L('k:footstep04',db=-5)])
g('Drop_Nails',-21,[L('x:coin2.wav',p=.85,d=.7,fr=.12)],[L('b:metal_falling_05',p=1.2),L('x:coin3.wav',db=-3,at=.06,p=.9)],[L('x:Money_04.wav',p=.9),L('x:metal-small2.wav',db=-4,at=.1)])
# ---- swinging, throwing, drawing
g('Swing_Light',-22,[L('h:swish_2',p=.95)],[L('h:swish_4')],[L('x:swish-9.wav'),L('h:swish_4',db=-6,p=1.15)],[L('x:swish-1.wav'),L('h:swish_2',db=-5,p=1.1)],[L('h:swish_4',p=.86)])
g('Swing_Heavy',-19,[L('h:swish_3',p=.8)],[L('h:swish_2',p=.62)],[L('h:swish_4',p=.6)],[L('h:swish_3',p=.7),L('x:swish-3.wav',db=-4,p=.7)])
g('Draw_Blade',-25,[L('k:drawKnife1',hi=9000)],[L('k:drawKnife2',hi=9000)],[L('k:drawKnife3')])
g('Bow_Draw',-26,[L('k:creak1',p=1.15,d=.4),L('k:clothBelt',db=-9,hi=5000,d=.4)],[L('k:creak2',p=1.3,d=.42),L('k:clothBelt2',db=-9,hi=5000,d=.4)])
g('Bow_Shoot',-17,[L('h:Bow')],[L('h:Bow',p=.92)],[L('h:Bow',p=1.07)])
g('Arrow_Hit',-17,[L('r:wood_hit_05'),L('r:wood_cracking_02',db=-6)],[L('b:wood_hit_01',p=1.1),L('r:wood_cracking_04',db=-6)],[L('r:wood_hit_07',p=1.15),L('r:wood_hit_01',db=-5)])
# ---- hitting
g('Hit_Wood',-14,[L('k:chop'),L('r:wood_hammer_01',db=-2)],[L('r:wood_hit_03'),L('b:wood_breaking_04',db=-6),L('b:wood_hit_03',db=-3)],[L('r:wood_hit_04'),L('r:wood_hammer_02',db=-2)],[L('b:wood_hit_03'),L('r:wood_cracking_02',db=-5),L('k:chop',db=-2)],[L('k:chop',p=.85),L('b:wood_hit_02',db=-2),L('r:wood_hit_06',db=-8)])
g('Knock_Wood',-14,[L('r:wood_hammer_01'),L('r:wood_cracking_04',db=-9)],[L('r:wood_slam_04')],[L('r:wood_hit_07'),L('r:wood_slam_01',db=-4)],[L('r:wood_hit_08'),L('r:wood_misc_08',db=-7)])
g('Hit_Stone',-15,[L('b:rock_hit_01',p=.9),L('r:hammer_02',db=-5),L('x:qubodupImpactStone.flac',db=-2)],[L('b:rock_falling_04'),L('r:hammer_04',db=-5)],[L('b:rock_falling_07',p=.95),L('r:hammer_01',db=-7),L('x:qubodupImpactStone.flac',db=-3,p=.9)],[L('v:hit_03',p=.85),L('b:rock_falling_02',db=-2),L('r:hammer_03',db=-8)])
g('Hit_Dirt',-17,[L('x:gravel.ogg',d=.3),L('o:hit_04',db=-3,hi=1400)],[L('x:mud02.ogg'),L('k:footstep04',db=-2)],[L('b:rock_falling_08',hi=2600),L('k:footstep09',db=-2)],[L('x:gravel.ogg',fr=.3,d=.28),L('o:hit_04',db=-2,p=.9,hi=1200)])
g('Hit_Leaf',-20,[L('k:knifeSlice',hi=8000),L('l:10',db=-2,hi=10000)],[L('k:knifeSlice2',hi=8000),L('l:17',db=-2,hi=10000)],[L('l:16',hi=10000),L('x:leaves02.ogg',db=-2)],[L('l:18',hi=10000),L('x:leaves01.ogg',db=-2)])
g('Hit_Flesh',-14,[L('x:qubodupImpactMeat01.flac',hi=6000),L('b:hit_02',db=-2,hi=900)],[L('x:qubodupImpactMeat02.flac'),L('b:hit_07',db=-3,hi=900)],[L('x:qubodupImpactMeat02.flac',p=.85),L('b:hit_02',db=-3,p=1.1,hi=1000)])
g('Break_Wood',-14,[L('r:wood_breaking_01'),L('r:wood_falling_05',db=-4,at=.1)],[L('r:wood_breaking_02'),L('r:wood_slam_02',db=-3),L('b:wood_falling_01',db=-5,at=.12)],[L('b:breaking_01',hi=7000),L('r:wood_falling_02',db=-4,at=.15)],[L('i:04'),L('r:wood_falling_06',db=-4,at=.12)])
g('Break_Stone',-14,[L('b:rock_breaking_01'),L('b:rock_falling_03',db=-5,at=.08)],[L('b:rock_breaking_02')],[L('b:rock_breaking_03'),L('b:rock_falling_01',db=-3)])
g('Tree_Fall',-14,[L('t:0')],[L('t:0',p=.88)])
# ---- using
g('Eat_Crunch',-21,*[[L('c:%d'%n,d=.55)] for n in(1,2,3,5,6,7)])
g('Eat_Soft',-23,[L('e:eat_01',hi=6000)],[L('e:eat_02')],[L('e:eat_04',hi=5500)],[L('e:eat_01',p=.88,hi=5000)])
g('Drink',-20,[L('q:swallow-01')],[L('q:swallow-03')],[L('q:swallow-04')],[L('q:swallow-05')],[L('q:swallow-02')])
g('Bottle_Open',-23,[L('q:bottle-open-01')],[L('q:bottle-open-02')],[L('q:bottle-open-05')])
g('Uncork',-23,[L('a:vial-glass-round-uncork-01')],[L('a:vial-glass-round-uncork-03')])
g('Bandage',-23,[L('k:clothBelt',hi=8000),L('k:cloth1',db=-4,at=.35)],[L('k:clothBelt2',hi=8000),L('k:cloth4',db=-4,at=.3)],[L('k:cloth1'),L('k:clothBelt2',db=-4,at=.3,hi=8000)])
g('Syringe',-25,[L('o:switch_01'),L('x:Nasal_Spray.wav',db=-8,at=.12,hi=7000,p=.9)],[L('o:switch_02'),L('x:Nasal_Spray.wav',db=-8,at=.1,hi=7000)])
g('Pills',-23,[L('a:bottle-pills-shake-08')],[L('a:bottle-pills-shake-09',d=.6)])
g('Medkit',-22,[L('k:metalLatch'),L('a:vials-glass-rattle-02',db=-4,at=.15,hi=8000),L('k:cloth1',db=-3,at=.3)],[L('k:metalLatch',p=.9),L('a:vials-glass-rattle-03',db=-4,at=.2,hi=8000),L('k:cloth4',db=-2,at=.1)])
g('Hone',-23,[L('x:sword-unsheathe.wav',hi=9000),L('x:sword-unsheathe2.wav',db=-2,at=.33,hi=9000,p=1.1)],[L('x:sword-unsheathe4.wav',hi=9000),L('x:sword-unsheathe5.wav',db=-2,at=.33,hi=9000,p=1.1)])
g('Fire_On',-21,[L('v:air_02',p=.6,hi=1700,d=.7),L('k:metalLatch',db=-7)],[L('v:air_02',p=.7,hi=1900,d=.6),L('o:switch_02',db=-6)])
g('Fire_Off',-24,[L('v:air_01',lo=1500,d=.6)],[L('v:air_01',fr=.8,lo=1500,d=.55)])
g('Cook',-23,[L('v:air_01',lo=2500,d=.9),L('w:bubble_03',db=-7,at=.1)])
g('Water',-19,[L('w:splash_04')],[L('w:splash_11')],[L('w:splash_02'),L('w:bubble_03',db=-5,at=.2)])
g('Gate_Open',-21,[L('k:doorOpen_1')],[L('k:doorOpen_2')]); g('Gate_Shut',-18,[L('k:doorClose_3')],[L('k:doorClose_4')])
g('Search',-21,[L('o:wooded_box_open'),L('k:cloth1',db=-4,at=.2),L('a:wood-bowl-put-wood-02',db=-5,at=.45)],[L('k:creak2',db=-3,d=.4),L('k:clothBelt',db=-4,at=.25,hi=7000),L('r:wood_misc_03',db=-6,at=.5)])
g('Plant',-21,[L('x:mud02.ogg'),L('l:10',db=-5,at=.15,hi=9000)],[L('x:gravel.ogg',d=.3),L('l:15',db=-4,at=.18,hi=9000)])
g('Craft',-20,[L('r:wood_hammer_02'),L('k:clothBelt',db=-4,at=.18,hi=7000),L('r:wood_hit_07',db=-1,at=.62)],[L('r:wood_hit_08'),L('k:clothBelt2',db=-4,at=.15,hi=7000),L('r:wood_hammer_02',db=-1,at=.6)])
g('Grind',-21,[L('b:rock_falling_04',p=.9),L('b:rock_falling_06',db=-3,at=.22),L('b:rock_falling_04',db=-1,at=.42,p=.85),L('b:rock_falling_05',db=-4,at=.6)])
g('Pack_Open',-23,[L('k:clothBelt2',hi=8000),L('k:handleSmallLeather',db=-3)],[L('k:clothBelt',hi=8000),L('k:handleSmallLeather2',db=-6,hi=6000)])
g('Pack_Close',-23,[L('k:dropLeather'),L('k:beltHandle1',db=-8,at=.1,hi=8000)],[L('k:dropLeather',p=1.1),L('k:beltHandle2',db=-8,at=.08,hi=8000)])
g('Hurt',-15,[L('x:qubodupImpactMeat02.flac',p=.8),L('b:hit_07',hi=700)],[L('x:qubodupImpactMeat02.flac',p=.9),L('b:hit_02',hi=800,p=.9)])
G['Saw']=(-20,[('saw',1,92),('saw',2,101),('saw',3,86)])
if __name__=='__main__':
    n=0; rep=[]
    for f in os.listdir(OUT): os.remove(OUT+f)
    for k,(db,vs) in G.items():
        for j,v in enumerate(vs,1):
            if k=='Saw': a=saw(v[1],v[2])
            else:
                x=[layer(s) for s in v]; a=np.zeros(max(map(len,x)))
                for y in x: a[:len(y)]+=y
            e=np.sqrt(np.convolve(a*a,np.ones(2400)/2400,'same')).max(); a=a/e*10**((db+4)/20); a*=min(1,1.5/np.abs(a).max()); pk=np.abs(a).max()
            if pk>.9: a=np.where(np.abs(a)>.6,np.sign(a)*(.6+.35*np.tanh((np.abs(a)-.6)/.35)),a)
            a=np.concatenate([a,np.zeros(480)]); w=wave.open(OUT+f'SW_It_{k}_{j}.wav','wb'); w.setparams((1,2,SR,0,'NONE','')); w.writeframes((np.clip(a,-1,1)*32767).astype('<i2').tobytes()); w.close(); n+=1; rep.append((k,j,round(len(a)/SR,2),round(pk,2)))
    json.dump({k:len(v[1]) for k,v in G.items()},open('counts.json','w')); print(n,'sounds',len(G),'groups',sum(os.path.getsize(OUT+f) for f in os.listdir(OUT))//1024,'KB'); print('long',[r for r in rep if r[2]>1.2]); print('hot',[r for r in rep if r[3]>2])
