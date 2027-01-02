import json
m=json.load(open('/mnt/user-data/uploads/ConcreteMaze/survival_pack/manifest.json'))
# name: (label, kind, verb, about1, about2, (health,food,water), stack, extra)
F,H,T,L,P,B,R,W,C='Food','Heal','Tool','Light','Place','Bow','Throw','Vessel','Keep'
D={
'Axe':('AXE',T,'Swing','Fells trees and splits logs.','He will feel it too.',0,1,dict(chop=3,hit=3,grip=40)),
'Hatchet':('HATCHET',T,'Swing','Chops wood, one hand at a time.','Quick on the swing.',0,1,dict(chop=2,hit=2,grip=12)),
'Knife':('KNIFE',T,'Stab','Cuts plants and rope.','A last resort.',0,1,dict(cut=2,hit=2,grip=6,stab=1)),
'KnifeSheath':('SHEATH',C,'Hold','Keep it in your pack and','knives and machetes hit harder.',0,1,{}),
'Machete':('MACHETE',T,'Swing','Clears bushes and small trees.','Good reach for its size.',0,1,dict(chop=1,cut=3,hit=3,grip=7)),
'Hammer':('HAMMER',T,'Swing','Knocks crates and barrels','apart for their planks.',0,1,dict(smash=3,hit=2,grip=7)),
'Mallet':('MALLET',T,'Swing','Heavy and blunt. Breaks crates,','and knocks sense into people.',0,1,dict(smash=2,hit=2,grip=8)),
'Pickaxe':('PICKAXE',T,'Swing','Breaks big rocks into small ones.','',0,1,dict(mine=3,smash=1,hit=3,grip=48)),
'Hoe':('HOE',T,'Till','Turns the ground into a soil row','you can plant things in.',0,1,dict(dig=2,hit=1,grip=58,yaw=-90)),
'Shovel':('SHOVEL',T,'Dig','Digs up whole trees and plants,','or turns over a soil row.',0,1,dict(dig=3,hit=2,grip=55,flip=1,yaw=90)),
'Rake':('RAKE',T,'Swing','Clears plants out of the way.','Watch where you step.',0,1,dict(cut=1,dig=1,hit=1,grip=70,flip=1)),
'Pitchfork':('PITCHFORK',T,'Stab','Keeps things at a distance.','',0,1,dict(hit=3,cut=1,grip=62,stab=1)),
'Sickle':('SICKLE',T,'Reap','Harvest with this and you','get twice as much.',0,1,dict(cut=3,hit=2,grip=6)),
'HandSaw':('SAW',T,'Saw','Turns logs into planks.','',0,1,dict(saw=3,chop=1,hit=1,saw_grip=1)),
'Spear':('SPEAR',T,'Stab','The longest reach there is.','Keep him on the other end of it.',0,1,dict(hit=4,grip=85,stab=1)),
'BowAndArrow':('BOW',B,'Shoot','Stops him from across a corridor.','Two seconds between arrows.',0,1,dict(grip=68)),
'Whetstone':('WHETSTONE',C,'Sharpen','Your next 25 swings','cut twice as deep.',0,2,{}),
'Nails':('NAILS',P,'Scatter','Scatter them behind you.','He does not look where he walks.',0,5,{}),
'BandageFolded':('DRESSING',H,'Use','Clean and dry.','For something deep.',(35,0,0),3,{}),
'MedicineBottle':('MEDICINE',H,'Take','Tastes terrible. Works.','',(45,0,0),3,{}),
'Syringe':('SYRINGE',H,'Inject','Works at once,','whatever is in it.',(60,0,0),2,{}),
'Splint':('SPLINT',H,'Use','Sticks and cloth, tied tight.','For after a long fall.',(30,0,0),3,{}),
'Stretcher':('STRETCHER',P,'Place','Lie down on it for a moment','and you will feel better.',0,1,{}),
'MortarAndPestle':('MORTAR',P,'Place','Put it down, bring mushrooms or','flowers, and make medicine.',0,1,{}),
'LogLong':('LONG LOG',P,'Place','Saw it into planks,','or chop it shorter.',0,2,{}),
'LogShort':('LOG',P,'Place','Split it for firewood.','',0,3,{}),
'LogBirch':('BIRCH LOG',P,'Place','Burns well, saws cleanly.','',0,2,{}),
'FirewoodSplit':('FIREWOOD',P,'Place','Three of these and a rock','make a campfire.',0,6,{}),
'FirewoodPile':('WOOD PILE',P,'Place','Somebody was here for a while.','Take a few.',0,1,{}),
'Plank':('PLANK',P,'Place','Straight and strong.','Four make a crate.',0,6,{}),
'PlankWeathered':('OLD PLANK',P,'Place','Grey, but still sound.','Four make a fence.',0,6,{}),
'PlankStack':('PLANK STACK',P,'Place','Take planks from it','until it runs out.',0,1,{}),
'Stick':('STICK',P,'Place','With a rock, it makes a hatchet.','With two bits of grass, a torch.',0,8,{}),
'StickBundle':('STICK BUNDLE',P,'Place','Eight sticks, tied together.','',0,3,{}),
'TreeStump':('TREE STUMP',P,'Place','A seat, or more firewood.','',0,1,{}),
'PostSharpened':('STAKE',P,'Set','Stand it in his way.','It only works once.',0,4,{}),
'TreeBroadleaf_A':('TREE',P,'Plant','Roots and all.','You are stronger than you look.',0,1,{}),
'TreeBroadleaf_B':('TALL TREE',P,'Plant','Eight metres of it.','',0,1,{}),
'TreePine':('PINE',P,'Plant','Smells of somewhere else.','',0,1,{}),
'TreeDead':('DEAD TREE',P,'Plant','Dry right through.','Easy to chop.',0,1,{}),
'Sapling':('SAPLING',P,'Plant','Plant it, give it four minutes,','and it is a tree.',0,3,{}),
'AppleTree':('APPLE TREE',P,'Plant','Three apples at a time.','They grow back.',0,1,{}),
'OrangeTree':('ORANGE TREE',P,'Plant','Food and drink in one tree.','They grow back.',0,1,{}),
'PearTree':('PEAR TREE',P,'Plant','Three pears at a time.','They grow back.',0,1,{}),
'BananaTree':('BANANA TREE',P,'Plant','Bananas grow back','if you wait.',0,1,{}),
'GrapeVineTrellis':('GRAPE VINE',P,'Place','Grapes for everybody.','They grow back.',0,1,{}),
'BerryBush':('BERRY BUSH',P,'Plant','Eat them straight off the bush.','',0,2,{}),
'StrawberryPlant':('STRAWBERRIES',P,'Plant','A few at a time.','They grow back.',0,4,{}),
'Fruit_Apple':('APPLE',F,'Eat','Crisp. Somehow.','',(0,14,8),6,{}),
'Fruit_Orange':('ORANGE',F,'Eat','As good as a drink.','',(0,10,18),6,{}),
'Fruit_Pear':('PEAR',F,'Eat','Soft and sweet.','',(0,13,12),6,{}),
'Fruit_BananaHand':('BANANAS',F,'Eat','Filling, and easy to carry.','',(0,26,0),4,{}),
'Fruit_GrapeBunch':('GRAPES',F,'Eat','Mostly water, which helps.','',(0,11,16),5,{}),
'CornStalk':('CORN STALK',P,'Plant','Two cobs when it is ready.','',0,3,{}),
'Veg_CornCob':('CORN',F,'Eat','Better from a fire.','',(0,16,0),5,{}),
'TomatoPlant':('TOMATO PLANT',P,'Plant','Three tomatoes at a time.','',0,3,{}),
'Veg_Tomato':('TOMATO',F,'Eat','Eat it like an apple.','',(0,10,13),6,{}),
'CarrotPlant':('CARROT PLANT',P,'Plant','One pull and it is yours.','',0,4,{}),
'Veg_Carrot':('CARROT',F,'Eat','Loud to eat.','',(0,14,0),6,{}),
'CabbagePlant':('CABBAGE PLANT',P,'Plant','One good cabbage.','',0,4,{}),
'Veg_Cabbage':('CABBAGE',F,'Eat','Better from a fire.','',(0,18,5),3,{}),
'LettucePlant':('LETTUCE',F,'Eat','Not much of a meal.','',(0,10,10),4,{}),
'PotatoPlant':('POTATO PLANT',P,'Plant','Pull it up for three potatoes.','',0,4,{}),
'Veg_Potato':('POTATO',F,'Eat','Much better from a fire.','',(0,14,0),6,{}),
'PumpkinPlant':('PUMPKIN VINE',P,'Plant','One pumpkin at a time.','',0,2,{}),
'Veg_Pumpkin':('PUMPKIN',F,'Eat','A whole meal,','if you can carry it.',(0,34,6),1,{}),
'BeanPoles':('BEAN POLES',P,'Plant','Pick and eat.','They grow back.',0,1,{}),
'OnionPlant':('ONION',F,'Eat','You have eaten worse.','',(0,12,0),6,{}),
'ChilliPlant':('CHILLI PLANT',P,'Plant','Food, at a price.','Have some water ready.',0,3,{}),
'WheatPatch':('WHEAT',P,'Plant','Enough for a sack of grain.','',0,3,{}),
'Fern':('FERN',P,'Plant','Softens a corner.','',0,4,{}),
'Bush':('BUSH',P,'Plant','Thick enough to crouch behind.','',0,2,{}),
'GrassTuft':('GRASS',P,'Plant','Twist two round a stick','to make a torch.',0,8,{}),
'Wildflowers':('WILDFLOWERS',P,'Plant','Grind them for medicine.','',0,6,{}),
'MushroomCluster':('MUSHROOMS',F,'Eat','The safe kind.','Or grind them for medicine.',(0,12,5),6,{}),
'HangingVine':('VINE',P,'Hang','Hangs on a wall.','',0,4,{}),
'Crate':('CRATE',P,'Place','Search it, or break it up','for planks.',0,1,{}),
'Barrel':('BARREL',P,'Place','Search it, or break it up','for planks.',0,1,{}),
'Bucket':('BUCKET',W,'Drink','Holds five drinks.','Fill it at a pump or trough.',(0,0,25),1,dict(left=5,grip=33,hang=1)),
'Basket':('BASKET',P,'Place','Somebody may have left','something in it.',0,1,{}),
'RopeCoil':('ROPE',C,'Hold','Saves you from one fall, just by','being there. Two sticks make it a bow.',0,3,{}),
'Lantern':('LANTERN',L,'Switch','Lights everything around you.','Put it down and it stays lit.',0,1,dict(grip=26,hang=1)),
'Torch':('TORCH',L,'Switch','A warm light, held up high.','Leaves your flashlight free.',0,1,dict(grip=22)),
'Waterskin':('WATERSKIN',W,'Drink','Holds three drinks.','Fill it at a pump or trough.',(0,0,35),1,dict(left=3,grip=10)),
'Hammock':('HAMMOCK',P,'Hang','Lie down in it for a moment','and you will feel better.',0,1,{}),
'Table':('TABLE',P,'Place','Good for keeping things','off the wet floor.',0,1,{}),
'Bench':('BENCH',P,'Place','Sit for a moment','and get your breath back.',0,1,{}),
'Stool':('STOOL',P,'Place','Sit for a moment','and get your breath back.',0,2,{}),
'FencePanel':('FENCE',P,'Place','Nobody walks through it.','He climbs straight over.',0,4,{}),
'Gate':('GATE',P,'Place','Opens and shuts.','',0,2,{}),
'Campfire':('CAMPFIRE',P,'Build','Light, and somewhere to cook.','Cooked food goes much further.',0,1,{}),
'CookingPot':('COOKING POT',P,'Place','With this in your pack,','food from a fire is worth more.',0,1,{}),
'BowlAndSpoon':('BOWL',P,'Place','With this in your pack,','every meal goes a bit further.',0,1,{}),
'GrainSack':('GRAIN',F,'Eat','Chewy. Very filling.','',(0,40,0),1,{}),
'Backpack':('RUCKSACK',P,'Place','Not yours.','See what they left behind.',0,1,{}),
'Ladder':('LADDER',P,'Place','Climb it to jump','higher than you should.',0,1,{}),
'PlanterBed':('PLANTER',P,'Place','Hold a fruit or vegetable','and plant it here.',0,1,{}),
'SoilRow':('SOIL ROW',P,'Place','Hold a fruit or vegetable','and plant it here.',0,2,{}),
'Wheelbarrow':('WHEELBARROW',P,'Place','Search it, or fill the corner.','',0,1,{}),
'WaterTrough':('TROUGH',P,'Place','Drink from it,','or fill what you are carrying.',0,1,{}),
'WaterPump':('WATER PUMP',P,'Place','As much water as you like,','wherever you put it.',0,1,{}),
'Scarecrow':('SCARECROW',P,'Place','Company, of a kind.','',0,1,{}),
'GraveMarker':('GRAVE MARKER',P,'Place','For someone who did not','find the way out.',0,2,{}),
'Rock_Large':('BOULDER',P,'Place','Break it up with a pickaxe.','',0,1,{}),
'Rock_Small':('ROCK',R,'Throw','Throw it at him. It buys you','a few seconds.',0,8,{}),
}
order=[k for k in m if k not in('BandageRoll','MedKit')]; assert set(order)==set(D),(set(order)^set(D))
en=lambda k:k.replace('Fruit_','').replace('Veg_','')
base=[('None',None),('Water',('WATER',F,'Drink','Half a litre, still sealed.','Sprinting makes you need it sooner.',(0,0,45),3,dict(own='water',size=(.1,.1,.21)))),('Beans',('BEANS',F,'Eat','Cold, straight from the tin.','A proper meal, and a little to drink.',(0,50,8),3,dict(own='beans',size=(.087,.087,.113)))),('Oats',('OAT BAR',F,'Eat','Dry, but it keeps you going.','Takes the edge off.',(0,20,0),5,dict(own='oats',size=(.06,.025,.155)))),
 ('Bandage',('BANDAGE',H,'Use','Enough for one bad fall.','',(25,0,0),4,dict(key='BandageRoll'))),('Medkit',('MEDKIT',H,'Use','Everything you need to patch','yourself up properly.',(75,0,0),1,dict(key='MedKit')))]
rows=base+[(en(k),D[k]+(k,)) for k in order]; names=[r[0] for r in rows]; assert len(set(names))==len(names)
q=lambda s:'TEXT("%s")'%s.replace('"','\\"')
out=[]
for n,d in rows:
    if d is None: out.append('	{},'); continue
    lab,kind,verb,a1,a2,g,st,x=d[:8]; key=d[8] if len(d)>8 else x.get('key'); g=g or (0,0,0)
    if key: cat=m[key]['category']; mesh='/Game/SurvivalPack/%s/SM_%s.SM_%s'%(cat,key,key); size=m[key]['size_m']; icon=key
    else: mesh='/Game/Maze/Pack/SM_Pack_%s.SM_Pack_%s'%(x['own'],x['own']); size=x['size']; icon=x['own']; cat='Own'
    long=max(size)*100; grip=x.get('grip',0); kv=[]
    for f in('chop','saw','mine','cut','dig','smash','hit','stab','flip','hang','left'):
        if x.get(f): kv.append('.%s = %s'%({'flip':'bFlip','hang':'bHang','stab':'bStab'}.get(f,f.capitalize()),'true' if f in('flip','hang','stab') else x[f]))
    if x.get('yaw'): kv.append('.Yaw = %d.f'%x['yaw'])
    s='	{ .Name = %s, .Icon = %s, .Mesh = %s, .Kind = EMazeKind::%s, .Verb = %s, .About = { %s, %s }, .Gives = { %g, %g, %g }, .Stack = %d, .Size = FVector3f(%.1ff, %.1ff, %.1ff)'%(q(lab),q(icon),q(mesh),kind,q(verb),q(a1),q(a2),*g,st,*[k*100 for k in size])
    if grip: s+=', .Grip = %d.f'%grip
    out.append(s+(', '+', '.join(kv) if kv else '')+' },	// '+n)
open('MazeThings.h','w').write('''#pragma once
#include "CoreMinimal.h"
#include "MazeThings.generated.h"

/** Everything that can be carried, held, put down or found. What each one looks like and does is in the table in MazeThings.cpp. */
UENUM()
enum class EMazeItem : uint8
{
'''+'\n'.join('	'+', '.join(names[i:i+8])+',' for i in range(0,len(names),8))+'''
	Count
};

USTRUCT()
struct FMazeStack
{
	GENERATED_BODY()
	UPROPERTY() EMazeItem Item = EMazeItem::None;
	UPROPERTY() uint8 Many = 0;
	/** Drinks left, for things that hold water. */
	UPROPERTY() uint8 Left = 0;
};

/** What happens when it is used in the hand. */
enum class EMazeKind : uint8 { None, Food, Heal, Tool, Light, Place, Bow, Throw, Vessel, Keep };

struct FMazeThing
{
	const TCHAR* Name = TEXT(""); const TCHAR* Icon = TEXT(""); const TCHAR* Mesh = TEXT(""); EMazeKind Kind = EMazeKind::None; const TCHAR* Verb = TEXT(""); const TCHAR* About[2] = { TEXT(""), TEXT("") };
	float Gives[3] = {};	// health, food, water
	int32 Stack = 0; FVector3f Size = FVector3f::ZeroVector;	// cm
	float Grip = 0.f;	// how far up the handle the fist goes, cm
	int32 Chop = 0, Saw = 0, Mine = 0, Cut = 0, Dig = 0, Smash = 0, Hit = 0; bool bStab = false, bFlip = false, bHang = false; int32 Left = 0; float Yaw = 0.f;	// Yaw turns the working side forward, Flip is for heads modelled at the bottom
	float Long() const { return FMath::Max3(Size.X, Size.Y, Size.Z); }
	bool Edible() const { return Kind == EMazeKind::Food; }
};
CONCRETEMAZE_API const FMazeThing& MazeThing(EMazeItem I);
class UStaticMesh; CONCRETEMAZE_API UStaticMesh* MazeMesh(EMazeItem I); CONCRETEMAZE_API UStaticMesh* MazePart(const TCHAR* CatAndName);
''')
open('MazeThings.cpp','w').write('''#include "MazeThings.h"
#include "Engine/StaticMesh.h"
// Made by scripts/pack_art/gen_things.py, but fine to edit by hand. Same order as EMazeItem.
static const FMazeThing Things[] = {
'''+'\n'.join(out)+'''
};
static_assert(UE_ARRAY_COUNT(Things) == int32(EMazeItem::Count), "one row for each item");
const FMazeThing& MazeThing(EMazeItem I) { return Things[FMath::Clamp(int32(I), 0, int32(EMazeItem::Count) - 1)]; }
UStaticMesh* MazeMesh(EMazeItem I) { return I == EMazeItem::None ? nullptr : LoadObject<UStaticMesh>(nullptr, MazeThing(I).Mesh); }
UStaticMesh* MazePart(const TCHAR* P) { FString Cat, N; FString(P).Split(TEXT("/"), &Cat, &N); return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/SurvivalPack/%s/Parts/SM_%s.SM_%s"), *Cat, *N, *N)); }
''')
print(len(names)); print(' '.join(names))
