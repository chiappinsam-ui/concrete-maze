#include "MazeNoise.h"
#include "MazeAmbience.h"
#include "MazeCarry.h"
#include "MazeNet.h"
#include "Engine/World.h"
using I = EMazeItem; using EMN = EMazeNoise;

// How many there are of each. The recordings and the way they are mixed are in audio/item_src, made by scripts/h13_sounds.py.
struct FMazeTakes { const TCHAR* Group; int32 Many; int32 Last; };
static FMazeTakes Takes[] = {
	{ TEXT("Pick_Wood"), 4, 0 }, { TEXT("Pick_Heavy"), 3, 0 }, { TEXT("Pick_Metal"), 4, 0 }, { TEXT("Pick_Tin"), 3, 0 }, { TEXT("Pick_Stone"), 3, 0 }, { TEXT("Pick_Glass"), 3, 0 },
	{ TEXT("Pick_Plastic"), 3, 0 }, { TEXT("Pick_Wrap"), 3, 0 }, { TEXT("Pick_Cloth"), 4, 0 }, { TEXT("Pick_Leaf"), 5, 0 }, { TEXT("Pick_Food"), 3, 0 }, { TEXT("Pick_Pills"), 3, 0 },
	{ TEXT("Pick_Nails"), 3, 0 }, { TEXT("Drop_Wood"), 4, 0 }, { TEXT("Drop_Heavy"), 3, 0 }, { TEXT("Drop_Metal"), 4, 0 }, { TEXT("Drop_Tin"), 3, 0 }, { TEXT("Drop_Stone"), 4, 0 },
	{ TEXT("Drop_Glass"), 3, 0 }, { TEXT("Drop_Plastic"), 3, 0 }, { TEXT("Drop_Cloth"), 3, 0 }, { TEXT("Drop_Leaf"), 4, 0 }, { TEXT("Drop_Food"), 3, 0 }, { TEXT("Drop_Nails"), 3, 0 },
	{ TEXT("Swing_Light"), 5, 0 }, { TEXT("Swing_Heavy"), 4, 0 }, { TEXT("Draw_Blade"), 3, 0 }, { TEXT("Bow_Draw"), 2, 0 }, { TEXT("Bow_Shoot"), 3, 0 }, { TEXT("Arrow_Hit"), 3, 0 },
	{ TEXT("Hit_Wood"), 5, 0 }, { TEXT("Knock_Wood"), 4, 0 }, { TEXT("Hit_Stone"), 4, 0 }, { TEXT("Hit_Dirt"), 4, 0 }, { TEXT("Hit_Leaf"), 4, 0 }, { TEXT("Hit_Flesh"), 3, 0 },
	{ TEXT("Break_Wood"), 4, 0 }, { TEXT("Break_Stone"), 3, 0 }, { TEXT("Tree_Fall"), 2, 0 }, { TEXT("Eat_Crunch"), 6, 0 }, { TEXT("Eat_Soft"), 4, 0 }, { TEXT("Drink"), 5, 0 },
	{ TEXT("Bottle_Open"), 3, 0 }, { TEXT("Uncork"), 2, 0 }, { TEXT("Bandage"), 3, 0 }, { TEXT("Syringe"), 2, 0 }, { TEXT("Pills"), 2, 0 }, { TEXT("Medkit"), 2, 0 },
	{ TEXT("Hone"), 2, 0 }, { TEXT("Fire_On"), 2, 0 }, { TEXT("Fire_Off"), 2, 0 }, { TEXT("Cook"), 1, 0 }, { TEXT("Water"), 3, 0 }, { TEXT("Gate_Open"), 2, 0 },
	{ TEXT("Gate_Shut"), 2, 0 }, { TEXT("Search"), 2, 0 }, { TEXT("Plant"), 2, 0 }, { TEXT("Craft"), 2, 0 }, { TEXT("Grind"), 1, 0 }, { TEXT("Pack_Open"), 2, 0 },
	{ TEXT("Pack_Close"), 2, 0 }, { TEXT("Hurt"), 2, 0 }, { TEXT("Saw"), 3, 0 },
};
static AMazeGameState* NoiseMaze(const UObject* W) { const UWorld* World = W ? W->GetWorld() : nullptr; return World ? World->GetGameState<AMazeGameState>() : nullptr; }
void MazePlay(const UObject* World, const TCHAR* Group, const FVector* At, float Vol, float Pitch)
{
	AMazeGameState* G = NoiseMaze(World); if (!G || Vol <= 0.f) { return; }
	for (FMazeTakes& T : Takes)
	{
		if (FCString::Strcmp(T.Group, Group)) { continue; } T.Last = T.Many < 2 ? 0 : (T.Last + FMath::RandRange(1, T.Many - 1)) % T.Many;
		const FString Name = FString::Printf(TEXT("SW_It_%s_%d"), Group, T.Last + 1); Pitch *= FMath::FRandRange(.95f, 1.06f); Vol *= FMath::FRandRange(.9f, 1.f); if (At) { G->PlayAt(*Name, *At, Vol, Pitch, 0); } else { G->Play2D(*Name, Vol, Pitch); } return;
	}
}
int32 MazeNoiseMissing(const UObject* World, FString& Names)
{
	AMazeGameState* G = NoiseMaze(World); int32 Bad = 0; if (!G) { return 999; } for (const FMazeTakes& T : Takes) { for (int32 K = 1; K <= T.Many; ++K) { const FString Nm = FString::Printf(TEXT("SW_It_%s_%d"), T.Group, K); if (!G->Snd(*Nm)) { ++Bad; Names += Nm + TEXT(" "); } } } return Bad;
}
const TCHAR* MazeStuff(I X)
{
	switch (X)
	{
	case I::Axe: case I::Hatchet: case I::Knife: case I::Machete: case I::Hammer: case I::Pickaxe: case I::Hoe: case I::Shovel: case I::Rake: case I::Pitchfork: case I::Sickle: case I::HandSaw: case I::Lantern: case I::WaterPump: return TEXT("Metal");
	case I::Beans: case I::CookingPot: return TEXT("Tin"); case I::Nails: return TEXT("Nails"); case I::MedicineBottle: return TEXT("Pills"); case I::Oats: return TEXT("Wrap"); case I::Water: case I::Medkit: return TEXT("Plastic"); case I::Syringe: return TEXT("Glass");
	case I::Whetstone: case I::MortarAndPestle: case I::Rock_Large: case I::Rock_Small: case I::Campfire: return TEXT("Stone");
	case I::KnifeSheath: case I::Bandage: case I::BandageFolded: case I::Stretcher: case I::RopeCoil: case I::Waterskin: case I::Hammock: case I::GrainSack: case I::Backpack: case I::Scarecrow: return TEXT("Cloth");
	case I::LogLong: case I::LogShort: case I::LogBirch: case I::FirewoodPile: case I::PlankStack: case I::TreeStump: case I::Crate: case I::Barrel: case I::Table: case I::Bench: case I::Gate: case I::FencePanel: case I::PlanterBed: case I::SoilRow: case I::Wheelbarrow: case I::WaterTrough: return TEXT("Heavy");
	case I::Apple: case I::Orange: case I::Pear: case I::BananaHand: case I::GrapeBunch: case I::CornCob: case I::Tomato: case I::Carrot: case I::Cabbage: case I::Potato: case I::Pumpkin: case I::MushroomCluster: return TEXT("Food");
	case I::TreeBroadleaf_A: case I::TreeBroadleaf_B: case I::TreePine: case I::TreeDead: case I::Sapling: case I::AppleTree: case I::OrangeTree: case I::PearTree: case I::BananaTree: case I::GrapeVineTrellis: case I::BerryBush: case I::StrawberryPlant: case I::CornStalk: case I::TomatoPlant: case I::CarrotPlant: case I::CabbagePlant: case I::LettucePlant: case I::PotatoPlant: case I::PumpkinPlant: case I::BeanPoles: case I::OnionPlant: case I::ChilliPlant: case I::WheatPatch: case I::Fern: case I::Bush: case I::GrassTuft: case I::Wildflowers: case I::HangingVine: return TEXT("Leaf");
	case I::SeedsWheat: case I::SeedsCarrot: case I::SeedsCabbage: case I::SeedsTomato: case I::SeedsPumpkin: case I::SeedsCorn: return TEXT("Wrap"); case I::Wheat: return TEXT("Leaf"); case I::Bread: return TEXT("Food");
	default: return TEXT("Wood");
	}
}
static bool NoiseIs(const TCHAR* A, const TCHAR* B) { return !FCString::Strcmp(A, B); }
static bool NoiseTree(I X) { return NoiseIs(MazeStuff(X), TEXT("Leaf")) && MazeThing(X).Size.Z > 180.f; }
void MazePickNoise(const UObject* W, I X, const FVector* At, float Vol) { if (X != I::None) { MazePlay(W, *(FString(TEXT("Pick_")) + MazeStuff(X)), At, Vol); } }
static void DropNoise(const UObject* W, I X, const FVector& At, float Vol) { const TCHAR* S = MazeStuff(X); MazePlay(W, *(FString(TEXT("Drop_")) + (NoiseIs(S, TEXT("Wrap")) || NoiseIs(S, TEXT("Pills")) ? TEXT("Plastic") : S)), &At, Vol); }
void MazeEatNoise(const UObject* W, I X, const FVector* At, float Vol)
{
	switch (X) { case I::Water: case I::Waterskin: case I::Bucket: MazePlay(W, TEXT("Drink"), At, Vol); return; case I::Apple: case I::Pear: case I::CornCob: case I::Carrot: case I::Cabbage: case I::LettucePlant: case I::Potato: case I::Pumpkin: case I::OnionPlant: case I::Oats: case I::GrainSack: case I::BeanPoles: case I::ChilliPlant: MazePlay(W, TEXT("Eat_Crunch"), At, Vol, X == I::GrainSack || X == I::Oats ? 1.1f : 1.f); return; default: MazePlay(W, TEXT("Eat_Soft"), At, Vol); }
}
void MazeNoise(const UObject* W, const FVector& At, EMN What, I Of)
{
	AMazeGameState* G = NoiseMaze(W); if (!G) { return; } const TCHAR* S = MazeStuff(Of); int32 Puffs = 0; float Big = 28.f; auto P = [&](const TCHAR* Group, float Vol = 1.f, float Pitch = 1.f) { MazePlay(W, Group, &At, Vol, Pitch); };
	switch (What)
	{
	case EMN::Pick: MazePickNoise(W, Of, &At, 1.f); if (NoiseTree(Of)) { P(TEXT("Hit_Dirt"), .8f); } break;
	case EMN::Drop: if (NoiseTree(Of)) { P(TEXT("Plant")); P(TEXT("Drop_Heavy"), .8f); } else { DropNoise(W, Of, At, 1.f); if (NoiseIs(S, TEXT("Leaf"))) { P(TEXT("Plant"), .6f); } } Puffs = NoiseIs(S, TEXT("Heavy")) || NoiseIs(S, TEXT("Stone")) || NoiseTree(Of) ? 2 : 0; break;
	case EMN::Land: if (Of == I::Rock_Small) { P(TEXT("Hit_Stone"), .8f); } DropNoise(W, Of, At, 1.f); Puffs = 2; break;
	case EMN::Arrow: P(TEXT("Arrow_Hit")); Puffs = 2; break;
	case EMN::Body: P(TEXT("Hit_Flesh")); break;
	case EMN::Chop: P(TEXT("Hit_Wood")); if (NoiseTree(Of) && Of != I::TreeDead) { P(TEXT("Pick_Leaf"), .6f); } Puffs = 2; break;
	case EMN::Knock: P(TEXT("Knock_Wood")); Puffs = 2; break;
	case EMN::Mine: P(TEXT("Hit_Stone")); Puffs = 2; break;
	case EMN::Dig: P(TEXT("Hit_Dirt")); Puffs = 2; break;
	case EMN::Leaves: P(TEXT("Hit_Leaf")); Puffs = 2; break;
	// Struck with something that does nothing to it.
	case EMN::Hit: if (NoiseIs(S, TEXT("Leaf"))) { P(TEXT("Hit_Leaf")); } else if (NoiseIs(S, TEXT("Stone"))) { P(TEXT("Hit_Stone")); } else if (NoiseIs(S, TEXT("Wood")) || NoiseIs(S, TEXT("Heavy"))) { P(TEXT("Knock_Wood"), .8f); } else { DropNoise(W, Of, At, 1.f); } break;
	case EMN::Break: if (NoiseTree(Of)) { P(TEXT("Tree_Fall")); P(TEXT("Break_Wood"), .8f); } else if (NoiseIs(S, TEXT("Leaf"))) { P(TEXT("Hit_Leaf")); P(TEXT("Drop_Leaf")); } else if (NoiseIs(S, TEXT("Stone"))) { P(TEXT("Break_Stone")); } else if (NoiseIs(S, TEXT("Cloth"))) { P(TEXT("Bandage")); P(TEXT("Drop_Cloth")); } else { P(TEXT("Break_Wood")); } Puffs = 8; Big = 60.f; break;
	case EMN::Harvest: P(TEXT("Pick_Leaf")); P(Of == I::PotatoPlant || Of == I::CarrotPlant ? TEXT("Hit_Dirt") : TEXT("Pick_Food"), .8f); break;
	case EMN::Eat: P(TEXT("Pick_Leaf"), .7f); MazeEatNoise(W, Of, &At, 1.f); break;
	case EMN::FireOn: P(TEXT("Fire_On")); break; case EMN::FireOff: P(TEXT("Fire_Off")); break; case EMN::Cook: P(TEXT("Cook")); P(TEXT("Eat_Soft"), .8f); break;
	case EMN::Water: P(TEXT("Water")); P(TEXT("Drink"), .8f); break;
	case EMN::GateOpen: P(TEXT("Gate_Open")); break; case EMN::GateShut: P(TEXT("Gate_Shut")); break; case EMN::Search: P(TEXT("Search")); break;
	case EMN::Plant: P(TEXT("Plant")); Puffs = 2; break; case EMN::Grind: P(TEXT("Grind")); break; case EMN::Rest: P(TEXT("Drop_Cloth"), .8f); if (!NoiseIs(S, TEXT("Cloth"))) { P(TEXT("Pick_Heavy"), .6f); } break; case EMN::Climb: P(TEXT("Knock_Wood"), .6f, 1.15f); break;
	}
	if (G->Ambience) { for (int32 K = 0; K < Puffs; ++K) { G->Ambience->Puff(At, FMath::VRand() * 60.f + FVector(0.f, 0.f, 20.f), Big, .25f); } }
}

// ---------------------------------------------------------------- along with the motions in MazeCarry
namespace
{
	enum ESay : uint8 { Play, Take, Eat, Flame };
	/** At is how far through the motion it comes. Anything eaten may be gone from the hand after .6. */
	struct FMazeCue { uint8 Use; float At; ESay Say; const TCHAR* Group; float Vol; };
	const FMazeCue Cues[] = {
		{ Use_chop1, .30f, Play, TEXT("Swing_Light"), .9f }, { Use_hammer, .30f, Play, TEXT("Swing_Light"), .9f }, { Use_slash, .27f, Play, TEXT("Swing_Light"), 1.f }, { Use_reap, .28f, Play, TEXT("Swing_Light"), .9f }, { Use_stab1, .28f, Play, TEXT("Swing_Light"), .8f },
		{ Use_chop2, .31f, Play, TEXT("Swing_Heavy"), 1.f }, { Use_pick2, .31f, Play, TEXT("Swing_Heavy"), 1.f }, { Use_till2, .31f, Play, TEXT("Swing_Heavy"), .8f }, { Use_dig2, .28f, Play, TEXT("Swing_Light"), .6f }, { Use_rake2, .28f, Play, TEXT("Swing_Heavy"), .6f }, { Use_thrust2, .28f, Play, TEXT("Swing_Light"), .9f }, { Use_saw, .04f, Play, TEXT("Saw"), .9f },
		{ Use_bow, .08f, Play, TEXT("Bow_Draw"), .9f }, { Use_bow, .50f, Play, TEXT("Bow_Shoot"), 1.f }, { Use_throw, .36f, Play, TEXT("Swing_Light"), .9f }, { Use_scatter, .02f, Take, nullptr, .8f },
		{ Use_raise1, .30f, Flame, nullptr, .9f }, { Use_shake1, .30f, Flame, nullptr, .9f },
		{ Use_drink, .08f, Play, TEXT("Bottle_Open"), .8f }, { Use_drink, .36f, Eat, nullptr, 1.f }, { Use_drink, .57f, Eat, nullptr, .9f }, { Use_tip, .06f, Take, nullptr, .7f }, { Use_tip, .38f, Eat, nullptr, 1.f }, { Use_tip, .57f, Eat, nullptr, .8f },
		{ Use_drink2, .08f, Play, TEXT("Uncork"), .9f }, { Use_drink2, .36f, Eat, nullptr, 1.f }, { Use_drink2, .57f, Eat, nullptr, .9f }, { Use_pail, .10f, Play, TEXT("Water"), .35f }, { Use_pail, .36f, Eat, nullptr, 1.f }, { Use_pail, .57f, Eat, nullptr, .9f },
		{ Use_bite, .34f, Eat, nullptr, 1.f }, { Use_bite, .57f, Eat, nullptr, .7f }, { Use_cob, .32f, Eat, nullptr, 1.f }, { Use_cob, .56f, Eat, nullptr, .8f }, { Use_dangle, .36f, Eat, nullptr, 1.f }, { Use_dangle, .57f, Eat, nullptr, .8f }, { Use_scoop, .36f, Eat, nullptr, 1.f }, { Use_scoop, .57f, Eat, nullptr, .7f }, { Use_munch2, .34f, Eat, nullptr, 1.f }, { Use_munch2, .57f, Eat, nullptr, .8f },
		{ Use_wrap, .16f, Play, TEXT("Bandage"), 1.f }, { Use_dab, .24f, Play, TEXT("Bandage"), .8f }, { Use_strap, .14f, Take, nullptr, .8f }, { Use_strap, .26f, Play, TEXT("Bandage"), 1.f }, { Use_inject, .30f, Play, TEXT("Syringe"), 1.f }, { Use_pills, .12f, Play, TEXT("Pills"), 1.f }, { Use_pills, .55f, Eat, nullptr, .7f }, { Use_rummage, .05f, Play, TEXT("Medkit"), 1.f }, { Use_rummage, .50f, Play, TEXT("Bandage"), .8f },
		{ Use_hone, .18f, Play, TEXT("Hone"), 1.f }, { Use_show, .10f, Take, nullptr, .7f }, { Use_set1, .02f, Take, nullptr, .5f }, { Use_sethang, .02f, Take, nullptr, .5f }, { Use_hang1, .02f, Take, nullptr, .6f }, { Use_hang2, .02f, Take, nullptr, .6f }, { Use_set2, .02f, Take, nullptr, .5f }, { Use_heave2, .02f, Take, nullptr, .7f }, { Use_plant2, .02f, Take, nullptr, .6f }, { Use_stake2, .02f, Take, nullptr, .6f },
	};
}
void MazeUseNoise(const UObject* W, I X, uint8 Use, float Was, float Now, bool bLit, const FVector* At)
{
	for (const FMazeCue& Q : Cues)
	{
		if (Q.Use != Use || Was >= Q.At || Now < Q.At) { continue; }
		switch (Q.Say) { case Play: MazePlay(W, Q.Group, At, Q.Vol); break; case Take: MazePickNoise(W, X, At, Q.Vol); break; case Eat: MazeEatNoise(W, X, At, Q.Vol); break; default: MazePlay(W, bLit ? TEXT("Fire_On") : TEXT("Fire_Off"), At, Q.Vol); }
	}
}
