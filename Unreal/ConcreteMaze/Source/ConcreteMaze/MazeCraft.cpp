#include "MazeCraft.h"
#include "MazeGame.h"
#include "MazeLoot.h"
#include "MazeVitals.h"
#include "Engine/World.h"
#include "EngineUtils.h"
using I = EMazeItem;

// Tools, camp, farm, food, medicine. Everything starts from sticks, stones and grass, which lie all over the field.
static const FMazeCraft Crafts[] = {
	{ 0, I::Hatchet, 1, Craft_Hand, { { I::Stick, 2 }, { I::Rock_Small, 1 } } }, { 0, I::Knife, 1, Craft_Hand, { { I::Stick, 1 }, { I::Rock_Small, 2 } } }, { 0, I::Torch, 1, Craft_Hand, { { I::Stick, 1 }, { I::GrassTuft, 2 } } }, { 0, I::Hammer, 1, Craft_Hand, { { I::Stick, 2 }, { I::Rock_Small, 2 } } },
	{ 0, I::Hoe, 1, Craft_Hand, { { I::Stick, 3 }, { I::Rock_Small, 1 } } }, { 0, I::Shovel, 1, Craft_Hand, { { I::Stick, 3 }, { I::Rock_Small, 3 } } }, { 0, I::Pickaxe, 1, Craft_Hand, { { I::Stick, 3 }, { I::Rock_Small, 4 } } }, { 0, I::Axe, 1, Craft_Hand, { { I::Stick, 3 }, { I::Rock_Small, 3 }, { I::RopeCoil, 1 } } },
	{ 0, I::HandSaw, 1, Craft_Hand, { { I::Stick, 2 }, { I::Rock_Small, 2 }, { I::Nails, 1 } } }, { 0, I::Sickle, 1, Craft_Hand, { { I::Stick, 2 }, { I::Rock_Small, 2 }, { I::GrassTuft, 2 } } }, { 0, I::Spear, 1, Craft_Hand, { { I::Stick, 4 }, { I::Rock_Small, 1 }, { I::GrassTuft, 2 } } }, { 0, I::BowAndArrow, 1, Craft_Hand, { { I::Stick, 4 }, { I::RopeCoil, 1 } } },
	{ 0, I::Whetstone, 1, Craft_Hand, { { I::Rock_Small, 3 } } }, { 0, I::RopeCoil, 1, Craft_Hand, { { I::GrassTuft, 5 } } },

	{ 1, I::Campfire, 1, Craft_Hand, { { I::Stick, 5 }, { I::Rock_Small, 3 } } }, { 1, I::StickBundle, 1, Craft_Hand, { { I::Stick, 8 } } }, { 1, I::PostSharpened, 1, Craft_Hand, { { I::Stick, 4 } } }, { 1, I::Basket, 1, Craft_Hand, { { I::Stick, 4 }, { I::GrassTuft, 4 } } },
	{ 1, I::Crate, 1, Craft_Hand, { { I::Plank, 4 }, { I::Nails, 1 } } }, { 1, I::Barrel, 1, Craft_Hand, { { I::Plank, 5 }, { I::Nails, 1 } } }, { 1, I::Stool, 1, Craft_Hand, { { I::Stick, 3 }, { I::Plank, 1 } } }, { 1, I::Bench, 1, Craft_Hand, { { I::Plank, 3 } } },
	{ 1, I::Table, 1, Craft_Hand, { { I::Plank, 5 }, { I::Nails, 1 } } }, { 1, I::FencePanel, 1, Craft_Hand, { { I::Plank, 3 } } }, { 1, I::Gate, 1, Craft_Hand, { { I::Plank, 4 }, { I::Nails, 1 } } }, { 1, I::Ladder, 1, Craft_Hand, { { I::Stick, 8 }, { I::RopeCoil, 1 } } }, { 1, I::Hammock, 1, Craft_Hand, { { I::RopeCoil, 2 }, { I::GrassTuft, 6 } } }, { 1, I::Nails, 2, Craft_Fire, { { I::Rock_Small, 3 } } },

	{ 2, I::PlanterBed, 1, Craft_Hand, { { I::Plank, 4 }, { I::GrassTuft, 2 } } }, { 2, I::Bucket, 1, Craft_Hand, { { I::Plank, 3 }, { I::RopeCoil, 1 } } }, { 2, I::Waterskin, 1, Craft_Hand, { { I::GrassTuft, 6 }, { I::RopeCoil, 1 } } }, { 2, I::WaterPump, 1, Craft_Hand, { { I::Stick, 6 }, { I::Rock_Small, 6 }, { I::RopeCoil, 1 } } }, { 2, I::WaterTrough, 1, Craft_Hand, { { I::Plank, 6 }, { I::Nails, 1 } } },
	{ 2, I::SeedsWheat, 2, Craft_Hand, { { I::Wheat, 1 } } }, { 2, I::SeedsCarrot, 2, Craft_Hand, { { I::Carrot, 1 } } }, { 2, I::SeedsCabbage, 2, Craft_Hand, { { I::Cabbage, 1 } } }, { 2, I::SeedsTomato, 3, Craft_Hand, { { I::Tomato, 1 } } }, { 2, I::SeedsPumpkin, 3, Craft_Hand, { { I::Pumpkin, 1 } } }, { 2, I::SeedsCorn, 2, Craft_Hand, { { I::CornCob, 1 } } },

	{ 3, I::Bread, 1, Craft_Fire, { { I::Wheat, 3 }, { I::Water, 1 } } }, { 3, I::Oats, 3, Craft_Fire, { { I::Wheat, 2 }, { I::Water, 1 } } }, { 3, I::Stew, 1, Craft_Fire, { { I::Cabbage, 1 }, { I::Carrot, 1 }, { I::Water, 1 } } }, { 3, I::BowlAndSpoon, 1, Craft_Hand, { { I::LogShort, 1 } } },

	{ 4, I::Bandage, 1, Craft_Hand, { { I::GrassTuft, 4 } } }, { 4, I::BandageFolded, 1, Craft_Hand, { { I::Bandage, 1 }, { I::Wildflowers, 1 } } }, { 4, I::Splint, 1, Craft_Hand, { { I::Stick, 2 }, { I::RopeCoil, 1 } } }, { 4, I::MortarAndPestle, 1, Craft_Hand, { { I::Rock_Small, 4 } } },
	{ 4, I::MedicineBottle, 2, Craft_Mortar, { { I::Wildflowers, 3 } } }, { 4, I::Stretcher, 1, Craft_Hand, { { I::Stick, 4 }, { I::RopeCoil, 2 } } },
};
TConstArrayView<FMazeCraft> MazeCraft::All() { return Crafts; }
const TCHAR* MazeCraft::Page(int32 P) { static const TCHAR* N[] = { TEXT("TOOLS"), TEXT("CAMP"), TEXT("FARM"), TEXT("FOOD"), TEXT("MEDICINE") }; return N[FMath::Clamp(P, 0, Pages - 1)]; }
TArray<int32> MazeCraft::On(int32 P) { TArray<int32> R; for (int32 K = 0; K < int32(UE_ARRAY_COUNT(Crafts)); ++K) { if (Crafts[K].Page == P) { R.Add(K); } } return R; }

int32 MazeCraft::For(EMazeItem It) { for (int32 K = 0; K < int32(UE_ARRAY_COUNT(Crafts)); ++K) { if (Crafts[K].Makes == It) { return K; } } return INDEX_NONE; }
FString MazeCraft::Where(EMazeItem It)
{
	switch (It)
	{
	case I::Stick: return TEXT("On the ground, most of them in the woods"); case I::Rock_Small: return TEXT("On the ground, in the field and the woods"); case I::GrassTuft: return TEXT("Tall clumps, all over the field"); case I::Wildflowers: return TEXT("Growing in the field");
	case I::LogShort: return TEXT("Lying in the woods, or chop a dead tree"); case I::LogLong: return TEXT("Lying in the woods"); case I::Plank: return TEXT("Hit a log with a hand saw"); case I::Water: return TEXT("Build a water pump, fill a waterskin");
	case I::Wheat: case I::Carrot: case I::Cabbage: case I::Tomato: case I::Pumpkin: case I::CornCob: return TEXT("Dig a row with a hoe and plant seeds"); default: break;
	}
	const int32 R = For(It); if (R < 0) { return FString(); } FString T; for (const FMazeNeed& N : Crafts[R].Needs) { if (N.N) { T += FString::Printf(TEXT("%s%d %s"), T.IsEmpty() ? TEXT("Make it from ") : TEXT(", "), N.N, *FString(MazeThing(N.What).Name).ToLower()); } } return T;
}

// ---------------------------------------------------------------- rules
bool AMazePack::NearStation(uint8 At) const
{
	if (At == Craft_Hand) { return true; } const AMazeCharacter* C = Who(); if (!C) { return false; }
	for (TActorIterator<AMazeLoot> It(GetWorld()); It; ++It) { if ((At == Craft_Fire ? It->Item == I::Campfire && It->bOn : It->Item == I::MortarAndPestle) && FVector::Dist(It->GetActorLocation(), C->GetActorLocation()) < 480.f) { return true; } } return false;
}
/** Water counts from a bucket or a waterskin too. */
int32 AMazePack::Have(EMazeItem It) const { int32 N = Count(It); if (It == I::Water) { for (const FMazeStack& S : Slots) { N += S.Many && (S.Item == I::Bucket || S.Item == I::Waterskin) ? S.Left : 0; } } return N; }
void AMazePack::Spend(EMazeItem It, int32 N)
{
	const int32 Own = FMath::Min(Count(It), N); Take(It, Own); N -= Own; if (It != I::Water) { return; }
	for (FMazeStack& S : Slots) { if (S.Many && (S.Item == I::Bucket || S.Item == I::Waterskin)) { const int32 K = FMath::Min<int32>(S.Left, N); S.Left -= uint8(K); N -= K; } } ForceNetUpdate();
}
bool AMazePack::CanCraft(int32 Which, bool bStation) const
{
	if (Which < 0 || Which >= int32(UE_ARRAY_COUNT(Crafts))) { return false; } for (const FMazeNeed& N : Crafts[Which].Needs) { if (N.N && Have(N.What) < N.N) { return false; } } return !bStation || NearStation(Crafts[Which].At);
}
void AMazePack::ServerCraft_Implementation(uint8 Which)
{
	if (!Alive() || !CanCraft(Which, true)) { return; } const FMazeCraft& X = Crafts[Which]; for (const FMazeNeed& N : X.Needs) { Spend(N.What, N.N); }
	// No room: it lands at your feet.
	for (int32 Over = Give(PC(), X.Makes, X.Many); Over > 0; --Over) { AMazeLoot::Put(GetWorld(), X.Makes, Who()->GetActorLocation() - FVector(0.f, 0.f, 90.f), 0.f); ClientSay(TEXT("No room, it's at your feet")); } ForceNetUpdate();
}
