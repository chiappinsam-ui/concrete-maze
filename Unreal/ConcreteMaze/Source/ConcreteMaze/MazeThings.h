#pragma once
#include "CoreMinimal.h"
#include "MazeThings.generated.h"

/** Everything that can be carried, held, put down or found. What each one looks like and does is in the table in MazeThings.cpp. */
UENUM()
enum class EMazeItem : uint8
{
	None, Water, Beans, Oats, Bandage, Medkit, Axe, Hatchet,
	Knife, KnifeSheath, Machete, Hammer, Mallet, Pickaxe, Hoe, Shovel,
	Rake, Pitchfork, Sickle, HandSaw, Spear, BowAndArrow, Whetstone, Nails,
	BandageFolded, MedicineBottle, Syringe, Splint, Stretcher, MortarAndPestle, LogLong, LogShort,
	LogBirch, FirewoodSplit, FirewoodPile, Plank, PlankWeathered, PlankStack, Stick, StickBundle,
	TreeStump, PostSharpened, TreeBroadleaf_A, TreeBroadleaf_B, TreePine, TreeDead, Sapling, AppleTree,
	OrangeTree, PearTree, BananaTree, GrapeVineTrellis, BerryBush, StrawberryPlant, Apple, Orange,
	Pear, BananaHand, GrapeBunch, CornStalk, CornCob, TomatoPlant, Tomato, CarrotPlant,
	Carrot, CabbagePlant, Cabbage, LettucePlant, PotatoPlant, Potato, PumpkinPlant, Pumpkin,
	BeanPoles, OnionPlant, ChilliPlant, WheatPatch, Fern, Bush, GrassTuft, Wildflowers,
	MushroomCluster, HangingVine, Crate, Barrel, Bucket, Basket, RopeCoil, Lantern,
	Torch, Waterskin, Hammock, Table, Bench, Stool, FencePanel, Gate,
	Campfire, CookingPot, BowlAndSpoon, GrainSack, Backpack, Ladder, PlanterBed, SoilRow,
	Wheelbarrow, WaterTrough, WaterPump, Scarecrow, GraveMarker, Rock_Large, Rock_Small,
	SeedsWheat, SeedsCarrot, SeedsCabbage, SeedsTomato, SeedsPumpkin, SeedsCorn, Wheat, Bread, Stew,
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
