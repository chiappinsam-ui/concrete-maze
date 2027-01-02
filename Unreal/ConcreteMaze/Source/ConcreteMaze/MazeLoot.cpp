#include "MazeLoot.h"
#include "MazeActors.h"
#include "MazeAmbience.h"
#include "MazeGame.h"
#include "MazeJanitor.h"
#include "MazeNet.h"
#include "MazeVitals.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerStart.h"
#include "Net/UnrealNetwork.h"
DEFINE_LOG_CATEGORY_STATIC(LogMazeLoot, Log, All);
using I = EMazeItem;

// ---------------------------------------------------------------- what can be picked, and what comes apart
namespace
{
	/** E on a plant. Again is seconds until there is more, 0 means the plant comes up with it. Eat: straight into the mouth. */
	struct FPick { I From; I To; int32 N; float Again; float Eat[3]; const TCHAR* Word; };
	const FPick Picks[] = {
		{ I::AppleTree, I::Apple, 3, 180.f, {}, TEXT("Pick apples") }, { I::OrangeTree, I::Orange, 3, 180.f, {}, TEXT("Pick oranges") }, { I::PearTree, I::Pear, 3, 180.f, {}, TEXT("Pick pears") }, { I::BananaTree, I::BananaHand, 2, 210.f, {}, TEXT("Pick bananas") }, { I::GrapeVineTrellis, I::GrapeBunch, 3, 180.f, {}, TEXT("Pick grapes") },
		{ I::BerryBush, I::None, 0, 90.f, { 0.f, 14.f, 7.f }, TEXT("Eat berries") }, { I::StrawberryPlant, I::None, 0, 90.f, { 0.f, 8.f, 6.f }, TEXT("Eat strawberries") }, { I::BeanPoles, I::None, 0, 120.f, { 0.f, 16.f, 2.f }, TEXT("Eat beans") }, { I::ChilliPlant, I::None, 0, 90.f, { 0.f, 12.f, -8.f }, TEXT("Eat a chilli") },
		{ I::CornStalk, I::CornCob, 2, 0.f, {}, TEXT("Pick corn") }, { I::TomatoPlant, I::Tomato, 3, 150.f, {}, TEXT("Pick tomatoes") }, { I::CarrotPlant, I::Carrot, 1, 0.f, {}, TEXT("Pull up the carrot") }, { I::CabbagePlant, I::Cabbage, 1, 0.f, {}, TEXT("Cut the cabbage") }, { I::PotatoPlant, I::Potato, 3, 0.f, {}, TEXT("Dig up potatoes") }, { I::PumpkinPlant, I::Pumpkin, 1, 240.f, {}, TEXT("Pick the pumpkin") }, { I::WheatPatch, I::Wheat, 2, 0.f, {}, TEXT("Gather the wheat") },
	};
	const FPick* PickOf(I X) { for (const FPick& P : Picks) { if (P.From == X) { return &P; } } return nullptr; }
	/** What grows from what, in a soil row or a planter. */
	const TPair<I, I> Seeds[] = { { I::SeedsWheat, I::WheatPatch }, { I::SeedsCarrot, I::CarrotPlant }, { I::SeedsCabbage, I::CabbagePlant }, { I::SeedsTomato, I::TomatoPlant }, { I::SeedsPumpkin, I::PumpkinPlant }, { I::SeedsCorn, I::CornStalk }, { I::CornCob, I::CornStalk }, { I::Tomato, I::TomatoPlant }, { I::Carrot, I::CarrotPlant }, { I::Cabbage, I::CabbagePlant }, { I::Potato, I::PotatoPlant }, { I::Pumpkin, I::PumpkinPlant }, { I::GrainSack, I::WheatPatch }, { I::Apple, I::Sapling }, { I::Pear, I::Sapling }, { I::Orange, I::Sapling }, { I::BananaHand, I::BananaTree }, { I::GrapeBunch, I::GrapeVineTrellis }, { I::LettucePlant, I::LettucePlant }, { I::OnionPlant, I::OnionPlant } };
	I SeedOf(I X) { for (const TPair<I, I>& S : Seeds) { if (S.Key == X) { return S.Value; } } return I::None; }

	/** The packet of seeds that comes from a plant. */
	I PacketOf(I X) { for (const TPair<I, I>& S : Seeds) { if (S.Value == X && S.Key >= I::SeedsWheat && S.Key <= I::SeedsCorn) { return S.Key; } } return I::None; }
	enum EWork { Chop, Saw, Mine, Cut, Dig, Smash };
	struct FApart { I From; EWork How; int32 Tough; I A; int32 NA; I B; int32 NB; I Leaves; };
	const FApart Aparts[] = {
		{ I::TreeBroadleaf_A, Chop, 12, I::LogLong, 2, I::StickBundle, 1, I::TreeStump }, { I::TreeBroadleaf_B, Chop, 15, I::LogLong, 3, I::StickBundle, 1, I::TreeStump }, { I::TreePine, Chop, 12, I::LogLong, 3, I::Stick, 4, I::TreeStump }, { I::TreeDead, Chop, 6, I::LogShort, 2, I::Stick, 4, I::TreeStump },
		{ I::AppleTree, Chop, 8, I::LogShort, 2, I::Stick, 3, I::None }, { I::OrangeTree, Chop, 8, I::LogShort, 2, I::Stick, 3, I::None }, { I::PearTree, Chop, 8, I::LogShort, 2, I::Stick, 3, I::None }, { I::BananaTree, Chop, 5, I::BananaHand, 1, I::Stick, 1, I::None }, { I::Sapling, Chop, 2, I::Stick, 2, I::None, 0, I::None },
		{ I::TreeStump, Chop, 8, I::FirewoodSplit, 3, I::None, 0, I::None }, { I::LogLong, Chop, 6, I::LogShort, 2, I::None, 0, I::None }, { I::LogShort, Chop, 3, I::FirewoodSplit, 3, I::None, 0, I::None }, { I::LogBirch, Chop, 4, I::FirewoodSplit, 4, I::None, 0, I::None }, { I::PostSharpened, Chop, 3, I::Stick, 2, I::None, 0, I::None },
		{ I::LogLong, Saw, 6, I::Plank, 3, I::None, 0, I::None }, { I::LogBirch, Saw, 6, I::PlankWeathered, 3, I::None, 0, I::None }, { I::LogShort, Saw, 3, I::Plank, 1, I::Stick, 1, I::None },
		{ I::Bush, Cut, 4, I::Stick, 3, I::None, 0, I::None }, { I::Bush, Chop, 4, I::Stick, 3, I::None, 0, I::None }, { I::BerryBush, Chop, 4, I::Stick, 2, I::None, 0, I::None }, { I::Fern, Cut, 1, I::GrassTuft, 1, I::None, 0, I::None }, { I::HangingVine, Cut, 2, I::RopeCoil, 1, I::None, 0, I::None }, { I::Hammock, Cut, 3, I::RopeCoil, 1, I::BandageFolded, 1, I::None },
		{ I::Rock_Large, Mine, 9, I::Rock_Small, 5, I::None, 0, I::None },
		{ I::Crate, Smash, 4, I::Plank, 3, I::Nails, 1, I::None }, { I::Barrel, Smash, 5, I::Plank, 3, I::None, 0, I::None }, { I::Table, Smash, 5, I::Plank, 3, I::Nails, 1, I::None }, { I::Bench, Smash, 4, I::Plank, 2, I::None, 0, I::None }, { I::Stool, Smash, 3, I::Stick, 3, I::None, 0, I::None }, { I::FencePanel, Smash, 4, I::PlankWeathered, 3, I::None, 0, I::None }, { I::Gate, Smash, 4, I::PlankWeathered, 3, I::None, 0, I::None }, { I::Wheelbarrow, Smash, 5, I::Plank, 3, I::Nails, 1, I::None },
		{ I::Crate, Chop, 6, I::FirewoodSplit, 3, I::None, 0, I::None }, { I::Barrel, Chop, 6, I::FirewoodSplit, 3, I::None, 0, I::None },
	};
	int32 Power(const FMazeThing& T, EWork W) { const int32 P[] = { T.Chop, T.Saw, T.Mine, T.Cut, T.Dig, T.Smash }; return P[W]; }

	bool Searchable(I X) { return X == I::Crate || X == I::Barrel || X == I::Basket || X == I::Backpack || X == I::Wheelbarrow; }
	bool Restful(I X) { return X == I::Bench || X == I::Stool || X == I::Hammock || X == I::Stretcher; }
	bool Wet(I X) { return X == I::WaterPump || X == I::WaterTrough; }
	bool Lights(I X) { return X == I::Campfire || X == I::Torch || X == I::Lantern; }
	bool Stock(I X, I& Gives, int32& N) { if (X == I::FirewoodPile) { Gives = I::FirewoodSplit; N = 8; return true; } if (X == I::PlankStack) { Gives = I::Plank; N = 6; return true; } return false; }
	bool IsPlant(I X) { const FString M = MazeThing(X).Mesh; return M.Contains(TEXT("/Trees/")) || M.Contains(TEXT("/Plants/")) || M.Contains(TEXT("/Crops/SM_")) && !M.Contains(TEXT("SM_Veg_")) || M.Contains(TEXT("/Fruit/")) && !M.Contains(TEXT("SM_Fruit_")); }
	FString Low(I X) { FString N = MazeThing(X).Name; return N.ToLower(); }
}

// ---------------------------------------------------------------- how it looks
/** The survival pack's own materials darken its colours twice in here. These are copies that don't, so the pack itself stays as it was. */
static void Colour(UStaticMeshComponent* C)
{
	C->EmptyOverrideMaterials(); const UStaticMesh* M = C->GetStaticMesh(); if (!M) { return; }
	for (int32 K = 0; K < M->GetStaticMaterials().Num(); ++K)
	{
		const UMaterialInterface* Was = M->GetMaterial(K); FString N = Was ? Was->GetName() : FString(); if (!N.RemoveFromStart(TEXT("M_SP_")) || N == TEXT("Glass") || N == TEXT("Flame")) { continue; }
		if (UMaterialInterface* Mine = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Maze/Pack/MP_SP_%s.MP_SP_%s"), *N, *N))) { C->SetMaterial(K, Mine); }
	}
}
void AMazeLoot::Wear(I X, bool bOn, UStaticMeshComponent* const* C)
{
	UStaticMesh* M[4] = {}; FVector O[4] = { FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector };
	switch (X)
	{
	case I::Torch: M[0] = MazePart(TEXT("Camp/Torch_Shaft")); M[1] = MazePart(TEXT("Camp/Torch_Head")); O[1].Z = 52.f; if (bOn) { M[3] = MazePart(TEXT("Camp/Torch_Flame")); O[3].Z = 55.f; } break;
	case I::Lantern: M[0] = MazePart(TEXT("Camp/Lantern_Frame")); M[1] = MazePart(TEXT("Camp/Lantern_Glass")); M[2] = MazePart(TEXT("Camp/Lantern_Handle")); O[2].Z = 20.f; if (bOn) { M[3] = MazePart(TEXT("Camp/Lantern_Flame")); } break;
	case I::Campfire: M[0] = MazePart(TEXT("Camp/Campfire_Stones")); M[1] = MazePart(TEXT("Camp/Campfire_Wood")); if (bOn) { M[3] = MazePart(TEXT("Camp/Campfire_Flame")); O[3].Z = 5.f; } break;
	case I::Crate: M[0] = MazePart(TEXT("Camp/Crate_Box")); M[1] = MazePart(TEXT("Camp/Crate_Lid")); O[1] = bOn ? FVector(0.f, 58.f, 2.f) : FVector(0.f, 0.f, 42.f); break;
	case I::Gate: M[0] = MazePart(TEXT("Camp/Gate_Posts")); M[1] = MazePart(TEXT("Camp/Gate_Gate")); O[1] = FVector(-64.f, 0.f, 65.f); break;
	default: M[0] = MazeMesh(X); break;
	}
	if (!M[0]) { M[0] = MazeMesh(X); }
	for (int32 K = 0; K < 4; ++K) { C[K]->SetStaticMesh(M[K]); C[K]->SetVisibility(M[K] != nullptr); if (K) { C[K]->SetRelativeLocation(O[K]); } Colour(C[K]); } C[3]->SetCastShadow(false);
}
float AMazeLoot::Glow(I X, float& H) { switch (X) { case I::Campfire: H = 55.f; return 46.f; case I::Torch: H = 72.f; return 24.f; case I::Lantern: H = 14.f; return 15.f; default: H = 0.f; return 0.f; } }

AMazeLoot::AMazeLoot()
{
	PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.bStartWithTickEnabled = false; bReplicates = true; SetNetUpdateFrequency(20.f); SetNetCullDistanceSquared(FMath::Square(9000.f)); NetDormancy = DORM_DormantAll; SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	static const FName N[] = { TEXT("Mesh"), TEXT("Second"), TEXT("Third"), TEXT("Flame") };
	for (int32 K = 0; K < 4; ++K) { C[K] = CreateDefaultSubobject<UStaticMeshComponent>(N[K]); C[K]->SetupAttachment(K ? static_cast<USceneComponent*>(C[0]) : GetRootComponent()); C[K]->SetCollisionEnabled(ECollisionEnabled::NoCollision); C[K]->SetGenerateOverlapEvents(false); C[K]->bAffectDistanceFieldLighting = false; C[K]->SetCullDistance(12000.f); }
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light")); Light->SetupAttachment(GetRootComponent()); Light->SetIntensityUnits(ELightUnits::Candelas); Light->SetLightColor(FLinearColor(1.f, .58f, .26f)); Light->SetAttenuationRadius(1500.f); Light->SetSourceRadius(6.f); Light->SetVisibility(false); Light->MaxDrawDistance = 6500.f; Light->MaxDistanceFadeRange = 1200.f;
}
void AMazeLoot::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const { Super::GetLifetimeReplicatedProps(OutLifetimeProps); DOREPLIFETIME(AMazeLoot, Item); DOREPLIFETIME(AMazeLoot, bOn); DOREPLIFETIME(AMazeLoot, bRipe); DOREPLIFETIME(AMazeLoot, Left); DOREPLIFETIME(AMazeLoot, GrowFrom); DOREPLIFETIME(AMazeLoot, GrowFor); DOREPLIFETIME(AMazeLoot, bArrow); DOREPLIFETIME(AMazeLoot, LeanBack); DOREPLIFETIME(AMazeLoot, bWildThing); }
void AMazeLoot::BeginPlay() { Super::BeginPlay(); Dress(); if (HasAuthority()) { for (TActorIterator<AMazeJanitor> J(GetWorld()); J; ++J) { J->MoveIgnoreActorAdd(this); } } }
bool AMazeLoot::Growing() const { const AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>(); return GrowFor > 0.f && G && G->Now() < GrowFrom + GrowFor; }
bool AMazeLoot::Standing() const { const FMazeThing& T = MazeThing(Item); return LeanBack != 0.f || !(T.Kind == EMazeKind::Tool || T.Kind == EMazeKind::Bow || Item == I::Syringe || Item == I::Oats || Item == I::KnifeSheath) || T.Size.Z < 1.3f * FMath::Max(T.Size.X, T.Size.Y); }
void AMazeLoot::Dress()
{
	if (Item == I::None || !HasActorBegunPlay()) { return; } const FMazeThing& T = MazeThing(Item);
	if (bArrow) { for (int32 K = 1; K < 4; ++K) { C[K]->SetStaticMesh(nullptr); } C[0]->SetStaticMesh(MazePart(TEXT("Tools/BowAndArrow_Arrow"))); Colour(C[0]); C[0]->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator(-90.f, 0.f, 0.f)); SetActorTickEnabled(HasAuthority()); return; }
	UStaticMeshComponent* const Raw[4] = { C[0], C[1], C[2], C[3] }; Wear(Item, bOn, Raw);
	const bool bStand = Standing(); const float Flat = FMath::Max(FMath::Min(T.Size.X, T.Size.Y) * .5f, 1.f); C[0]->SetRelativeLocationAndRotation(bStand ? FVector::ZeroVector : FVector(-T.Size.Z * .5f, 0.f, Flat), bStand ? FRotator(LeanBack, 0.f, 0.f) : FRotator(-90.f, 0.f, 90.f));
	// Furniture and trunks are solid for people. He climbs over them, and nothing here ever blocks a camera or a way through the maze.
	const bool bSolid = T.Kind == EMazeKind::Place && T.Long() > 45.f && !bFlying; for (UStaticMeshComponent* M : { C[0].Get(), C[1].Get() }) { M->SetCollisionEnabled(bSolid ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision); M->SetCollisionResponseToAllChannels(ECR_Ignore); M->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block); }
	float H = 0.f; const float Cd = Glow(Item, H); const bool bLit = Cd > 0.f && bOn; Light->SetVisibility(bLit); if (bLit) { Light->SetIntensity(Cd); Light->SetRelativeLocation(FVector(0.f, 0.f, H)); Light->SetAttenuationRadius(Item == I::Campfire ? 1900.f : 1400.f); }
	SetActorTickEnabled(bLit || GrowFor > 0.f || bFlying || Item == I::Gate || (HasAuthority() && (!bRipe || Gone > 0.f || Item == I::Nails || Item == I::PostSharpened || Item == I::Sapling)));
}
void AMazeLoot::Changed() { Dress(); FlushNetDormancy(); ForceNetUpdate(); }
FBox AMazeLoot::Box() const
{
	FBox B = C[0]->Bounds.GetBox(); if (C[1]->GetStaticMesh() && Item != I::Gate) { B += C[1]->Bounds.GetBox(); } const FVector L = GetActorLocation(); FVector H = B.GetExtent(), M = B.GetCenter();
	if (IsPlant(Item) && FMath::Max(H.X, H.Y) > 60.f) { const float W = MazeThing(Item).Size.Z > 180.f ? 38.f : 60.f; M.X = L.X; M.Y = L.Y; H.X = H.Y = W; }
	H = H.ComponentMax(FVector(9.f)); return FBox(M - H, M + H);
}
AMazeLoot* AMazeLoot::Put(UWorld* W, I X, const FVector& At, float Yaw, bool bWild, float Lean, uint8 InLeft, bool bInOn)
{
	FActorSpawnParameters S; S.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; const FTransform T(FRotator(0.f, Yaw, 0.f), At); AMazeLoot* L = W->SpawnActorDeferred<AMazeLoot>(StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn); if (!L) { return nullptr; }
	L->Item = X; L->LeanBack = Lean; L->bWildThing = bWild; L->bOn = bInOn; L->Left = MazeThing(X).Left ? (bWild ? uint8(MazeThing(X).Left) : InLeft) : 0; I G; int32 N; if (Stock(X, G, N)) { L->Left = uint8(InLeft ? InLeft : N); }
	if (X == I::Sapling && !bWild) { if (const AMazeGameState* GS = W->GetGameState<AMazeGameState>()) { L->GrowFrom = GS->Now(); L->GrowFor = 240.f; } } L->FinishSpawning(T); return L;
}
AMazeLoot* AMazeLoot::Throw(UWorld* W, I X, const FVector& From, const FVector& Vel, AActor* By)
{
	const FTransform T(Vel.Rotation(), From); AMazeLoot* L = W->SpawnActorDeferred<AMazeLoot>(StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn); if (!L) { return nullptr; }
	L->Item = X; L->bArrow = X == I::BowAndArrow; L->bFlying = true; L->Fly = Vel; L->Thrower = By; L->SetReplicatingMovement(true); L->NetDormancy = DORM_Never; L->FinishSpawning(T); L->SetActorTickEnabled(true); return L;
}
void AMazeLoot::Land(const FVector& At, const FVector& N)
{
	bFlying = false; if (bArrow) { SetActorLocation(At - Fly.GetSafeNormal() * 30.f); Gone = 25.f; } else { FHitResult H; const bool bDown = GetWorld()->LineTraceSingleByChannel(H, At + N * 14.f, At + N * 14.f - FVector(0.f, 0.f, 3000.f), ECC_Camera); if (!bDown) { Destroy(); return; } SetActorLocationAndRotation(H.ImpactPoint, FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f)); }
	Fx(At, uint8(bArrow ? EMazeNoise::Arrow : EMazeNoise::Land), Item); Dress(); if (!bArrow) { SetNetDormancy(DORM_DormantAll); } ForceNetUpdate();
}
void AMazeLoot::Tick(float Dt)
{
	Super::Tick(Dt); UWorld* W = GetWorld(); AMazeGameState* G = W->GetGameState<AMazeGameState>(); if (!G) { return; }
	if (Light->IsVisible()) { float H; const float T = W->GetTimeSeconds() * 7.f + GetUniqueID() % 97; Light->SetIntensity(Glow(Item, H) * (1.f + .16f * FMath::PerlinNoise1D(T) + .08f * FMath::PerlinNoise1D(T * 2.7f))); C[3]->SetRelativeScale3D(FVector(1.f, 1.f, 1.f + .14f * FMath::PerlinNoise1D(T * 1.3f))); C[3]->SetRelativeRotation(FRotator(0.f, T * 13.f, 0.f)); }
	if (Item == I::Gate) { const float To = bOn ? 96.f : 0.f; Gate = FMath::FInterpTo(Gate, To, Dt, 3.2f); C[1]->SetRelativeRotation(FRotator(0.f, Gate, 0.f)); if (FMath::Abs(Gate - To) < .2f) { SetActorTickEnabled(false); } return; }
	if (GrowFor > 0.f)
	{
		const float A = FMath::Clamp(float((G->Now() - GrowFrom) / GrowFor), 0.f, 1.f); SetActorScale3D(FVector(FMath::Lerp(.16f, 1.f, FMath::SmoothStep(0.f, 1.f, A))));
		if (A >= 1.f && HasAuthority()) { GrowFor = 0.f; if (Item == I::Sapling && !bWildThing) { const I T[] = { I::AppleTree, I::PearTree, I::OrangeTree, I::TreeBroadleaf_A }; Item = T[FMath::RandRange(0, 3)]; } Changed(); }
	}
	if (!HasAuthority()) { return; }
	if (bFlying)
	{
		const FVector A = GetActorLocation(); Fly.Z -= (bArrow ? 420.f : 980.f) * Dt; const FVector B = A + Fly * Dt; FHitResult H; FCollisionQueryParams Q(NAME_None, false, this); if (Thrower.IsValid()) { Q.AddIgnoredActor(Thrower.Get()); }
		if (AMazeJanitor* J = G->Janitor) { const FVector N = FMath::ClosestPointOnSegment(J->GetActorLocation(), A, B); if (FVector::Dist2D(N, J->GetActorLocation()) < 75.f && FMath::Abs(N.Z - J->GetActorLocation().Z) < 130.f && Stun(W, bArrow ? 5.f : 3.f)) { Fx(N, uint8(EMazeNoise::Body), Item); Land(N, FVector::UpVector); return; } }
		if (W->LineTraceSingleByChannel(H, A, B, ECC_Camera, Q)) { Land(H.ImpactPoint, H.ImpactNormal); return; } if (B.Z < -1500.f) { Destroy(); return; } SetActorLocationAndRotation(B, bArrow ? Fly.Rotation() : GetActorRotation() + FRotator(500.f * Dt, 0.f, 0.f)); return;
	}
	if (Gone > 0.f && (Gone -= Dt) <= 0.f) { Destroy(); return; }
	if (!bRipe && (RipeIn -= Dt) <= 0.f) { bRipe = true; Changed(); }
	if (Item == I::Nails || Item == I::PostSharpened) { if ((Clock -= Dt) > 0.f) { return; } Clock = .12f; const AMazeJanitor* J = G->Janitor; if (J && FVector::Dist2D(J->GetActorLocation(), GetActorLocation()) < 95.f && Stun(W, Item == I::Nails ? 4.f : 6.f)) { Fx(GetActorLocation(), uint8(EMazeNoise::Body), Item); Destroy(); } }
}
void AMazeLoot::Fx_Implementation(FVector_NetQuantize At, uint8 What, EMazeItem Of) { MazeNoise(this, At, EMazeNoise(What), Of); }
void AMazeLoot::Hear(const AMazePack* By, const FVector& At, EMazeNoise What) { if (By && By->Hands) { By->Hands->Hear(At, uint8(What), Item, false); } else { Fx(At, uint8(What), Item); } }
bool AMazeLoot::Stun(UWorld* W, float Seconds)
{
	UMazeLootMaster* M = W->GetSubsystem<UMazeLootMaster>(); AMazeGameState* G = W->GetGameState<AMazeGameState>(); AMazeJanitor* J = G ? G->Janitor.Get() : nullptr; if (!M || !J || J->State == EJanitor::Away || J->State == EJanitor::Kill || M->StunLeft > 0.f || M->StunRest > 0.f) { return false; }
	J->GetCharacterMovement()->StopMovementImmediately(); J->Prey = nullptr; J->Go(EJanitor::Search); J->SetActorTickEnabled(false); M->StunLeft = Seconds; M->StunRest = Seconds + 9.f; UE_LOG(LogMazeLoot, Display, TEXT("janitor stunned %.1f"), Seconds); return true;
}

// ---------------------------------------------------------------- E
void AMazeLoot::Prompt(const AMazePack* By, FString& Tap, FString& Hold) const
{
	const FString N = Low(Item); const I H = By->HeldItem(); if (bFlying || bArrow) { return; } if (Growing()) { Tap = FString::Printf(TEXT("-%s, still growing"), MazeThing(Item).Name); if (!IsPlant(Item)) { return; } }
	const bool bBig = IsPlant(Item) && MazeThing(Item).Size.Z > 180.f && Item != I::Sapling; const FString Take = bBig && MazeThing(H).Dig < 3 ? FString() : TEXT("Take ") + N; if (!Tap.IsEmpty()) { Hold = Take; return; }
	I G; int32 K;
	if (const FPick* P = PickOf(Item)) { Tap = bRipe ? FString(P->Word) : FString::Printf(TEXT("-Nothing to pick yet")); Hold = Take; }
	else if (Stock(Item, G, K)) { Tap = FString::Printf(TEXT("Take %s, %d left"), *Low(G), Left); Hold = Take; }
	else if (Wet(Item)) { Tap = By->Count(I::Waterskin) + By->Count(I::Bucket) ? TEXT("Drink and fill up") : TEXT("Drink"); Hold = Take; }
	else if (Item == I::Campfire) { Tap = MazeThing(H).Edible() && bOn ? FString::Printf(TEXT("Cook and eat %s"), *Low(H)) : bOn ? TEXT("Put it out") : TEXT("Light it"); Hold = Take; }
	else if (Lights(Item)) { Tap = bOn ? TEXT("Put it out") : TEXT("Light it"); Hold = Take; }
	else if (Item == I::Gate) { Tap = bOn ? TEXT("Shut") : TEXT("Open"); Hold = Take; }
	else if (Searchable(Item) && !bOn && bWildThing) { Tap = TEXT("Search ") + N; Hold = Take; }
	else if (Restful(Item)) { Tap = TEXT("Rest"); Hold = Take; }
	else if (Item == I::Ladder) { Tap = TEXT("Climb"); Hold = Take; }
	else if (Item == I::MortarAndPestle) { Tap = By->Count(I::MushroomCluster) || By->Count(I::Wildflowers) ? TEXT("Make medicine") : TEXT("-Bring mushrooms or wildflowers"); Hold = Take; }
	else if (Item == I::PlanterBed || Item == I::SoilRow) { Tap = SeedOf(H) != I::None ? TEXT("Plant ") + Low(H) : TEXT("-Hold something to plant"); Hold = Take; }
	else if (bBig && Take.IsEmpty()) { Tap = TEXT("-An axe fells it, a shovel digs it up"); }
	else { Tap = Take; }
}
void AMazeLoot::Drop(I X, int32 N) { for (int32 K = 0; K < N && X != I::None; ++K) { const float A = FMath::FRandRange(0.f, 360.f); FVector P = GetActorLocation() + FRotator(0.f, A, 0.f).Vector() * FMath::FRandRange(25.f, 95.f) + FVector(0.f, 0.f, 60.f); FHitResult H; if (GetWorld()->LineTraceSingleByChannel(H, GetActorLocation() + FVector(0.f, 0.f, 60.f), P, ECC_Camera)) { P = H.ImpactPoint + H.ImpactNormal * 15.f; } if (GetWorld()->LineTraceSingleByChannel(H, P, P - FVector(0.f, 0.f, 400.f), ECC_Camera)) { Put(GetWorld(), X, H.ImpactPoint + FVector(0.f, 0.f, MazeThing(X).Size.Z < 40.f ? K * 1.5f : 0.f), FMath::FRandRange(0.f, 360.f)); } } }
void AMazeLoot::Become(I X) { Item = X; Hurt = 0; bOn = false; bRipe = true; GrowFor = 0.f; LeanBack = 0.f; Changed(); }
void AMazeLoot::Act(AMazePack* By, bool bTake)
{
	FString Tap, Hold; Prompt(By, Tap, Hold); const FVector At = GetActorLocation() + FVector(0.f, 0.f, 40.f); const I H = By->HeldItem(); const bool bOnlyTake = Hold.IsEmpty() && Tap.StartsWith(TEXT("Take "));
	if (bTake || bOnlyTake)
	{
		if (!bOnlyTake && Hold.IsEmpty()) { By->ClientSay(TEXT("You need a shovel for that")); return; } I G; int32 N; const uint8 Was = Stock(Item, G, N) ? 0 : Left; if (AMazePack::Give(By->PC(), Item, 1, Was)) { By->ClientSay(TEXT("Your pack is full")); return; }
		Hear(By, At, EMazeNoise::Pick); Destroy(); return;
	}
	if (Tap.IsEmpty() || Tap.StartsWith(TEXT("-"))) { return; } I G; int32 K;
	if (const FPick* P = PickOf(Item))
	{
		if (P->To == I::None) { By->Feed(P->Eat[0], P->Eat[1], P->Eat[2]); }
		else { const int32 N = P->N * (MazeThing(H).Cut >= 3 ? 2 : 1), Over = AMazePack::Give(By->PC(), P->To, N); if (Over == N) { By->ClientSay(TEXT("Your pack is full")); return; } Drop(P->To, Over); if (const I Sd = PacketOf(Item); Sd != I::None && FMath::FRand() < .75f) { AMazePack::Give(By->PC(), Sd, 1); } }
		Hear(By, At, P->To == I::None ? EMazeNoise::Eat : EMazeNoise::Harvest); if (P->Again <= 0.f) { Destroy(); return; } bRipe = false; RipeIn = P->Again; Changed(); return;
	}
	if (Stock(Item, G, K)) { if (AMazePack::Give(By->PC(), G, 1)) { By->ClientSay(TEXT("Your pack is full")); return; } Hear(By, At, EMazeNoise::Pick); if (--Left == 0) { Destroy(); } else { Changed(); } return; }
	if (Wet(Item)) { By->Feed(0.f, 0.f, 35.f); By->Fill(); Hear(By, At, EMazeNoise::Water); return; }
	if (Item == I::Campfire && bOn && MazeThing(H).Edible()) { By->Cook(); Hear(By, At, EMazeNoise::Cook); return; }
	if (Lights(Item) || Item == I::Gate) { bOn = !bOn; Hear(By, At, Item == I::Gate ? (bOn ? EMazeNoise::GateOpen : EMazeNoise::GateShut) : bOn ? EMazeNoise::FireOn : EMazeNoise::FireOff); Changed(); return; }
	if (Searchable(Item))
	{
		static const I Finds[] = { I::SeedsWheat, I::SeedsWheat, I::SeedsCarrot, I::SeedsCabbage, I::SeedsTomato, I::SeedsPumpkin, I::SeedsCorn, I::Water, I::Water, I::Beans, I::Beans, I::Oats, I::Oats, I::Bandage, I::BandageFolded, I::MedicineBottle, I::Apple, I::Potato, I::CornCob, I::Nails, I::RopeCoil, I::Plank, I::Whetstone, I::Knife, I::Lantern, I::Waterskin, I::Rock_Small, I::Syringe, I::Medkit };
		bOn = true; Hear(By, At, EMazeNoise::Search); const int32 N = FMath::RandRange(1, 3); for (int32 J = 0; J < N; ++J) { const I X = Finds[FMath::RandRange(0, int32(UE_ARRAY_COUNT(Finds)) - 1)]; if (AMazePack::Give(By->PC(), X, 1, uint8(MazeThing(X).Left))) { Drop(X, 1); } } Changed(); return;
	}
	if (Restful(Item)) { const float T = GetWorld()->GetTimeSeconds(); if (T - Rested < 45.f) { By->ClientSay(TEXT("You've only just got up")); return; } Rested = T; By->Feed(12.f, 0.f, 0.f); Hear(By, At, EMazeNoise::Rest); By->ClientSay(TEXT("That's better")); return; }
	if (Item == I::Ladder) { if (AMazeCharacter* C2 = By->Who()) { C2->LaunchCharacter(FVector(0.f, 0.f, 760.f), false, true); Hear(By, At, EMazeNoise::Climb); } return; }
	if (Item == I::MortarAndPestle) { const I X = By->Count(I::MushroomCluster) ? I::MushroomCluster : I::Wildflowers; if (By->Take(X, 1)) { AMazePack::Give(By->PC(), I::MedicineBottle, 1); Hear(By, At, EMazeNoise::Grind); } return; }
	if (Item == I::PlanterBed || Item == I::SoilRow)
	{
		const I X = SeedOf(H); if (X == I::None) { return; } const float High = Item == I::PlanterBed ? 24.f : 8.f; const FVector Along = GetActorForwardVector(); FVector Best = FVector::ZeroVector; bool bFound = false;
		for (const float D : { 0.f, 55.f, -55.f }) { const FVector P = GetActorLocation() + Along * D + FVector(0.f, 0.f, High); bool bBusy = false; for (TActorIterator<AMazeLoot> It(GetWorld()); It; ++It) { bBusy |= *It != this && IsPlant(It->Item) && FVector::Dist2D(It->GetActorLocation(), P) < 40.f; } if (!bBusy) { Best = P; bFound = true; break; } }
		if (!bFound) { By->ClientSay(TEXT("No room left in the soil")); return; } if (!By->TakeHeld()) { return; } if (AMazeLoot* L = Put(GetWorld(), X, Best, FMath::FRandRange(0.f, 360.f))) { const AMazeGameState* GS = GetWorld()->GetGameState<AMazeGameState>(); L->GrowFrom = GS->Now(); L->GrowFor = X == I::Sapling ? 240.f : 120.f; L->Changed(); } Hear(By, At, EMazeNoise::Plant);
	}
}
bool AMazeLoot::Strike(AMazePack* By, const FMazeThing& With, int32 Times)
{
	if (bFlying || bArrow) { return false; } const FVector At = Box().GetCenter();
	if (With.Dig >= 3 && IsPlant(Item)) { Hurt += Times * 2; Hear(By, GetActorLocation() + FVector(0.f, 0.f, 12.f), EMazeNoise::Dig); if (Hurt >= (MazeThing(Item).Size.Z > 180.f ? 8 : 2)) { if (AMazePack::Give(By->PC(), Item, 1)) { By->ClientSay(TEXT("Your pack is full")); Hurt = 0; return true; } Destroy(); } return true; }
	const FApart* Best = nullptr; int32 P = 0; for (const FApart& A : Aparts) { if (A.From == Item && Power(With, A.How) > P) { P = Power(With, A.How); Best = &A; } }
	if (!Best) { if (With.Cut && IsPlant(Item) && MazeThing(Item).Size.Z < 180.f) { if (PickOf(Item) && bRipe && !Growing()) { Act(By, false); } else { Hear(By, At, EMazeNoise::Leaves); } return true; } return false; }
	Hurt += P * Times; Hear(By, At, Best->How == Mine ? EMazeNoise::Mine : Best->How == Cut ? EMazeNoise::Leaves : Best->How == Chop ? EMazeNoise::Chop : EMazeNoise::Knock); if (Hurt < Best->Tough) { return true; }
	Hear(By, At, EMazeNoise::Break); if (Best->How == Smash && Searchable(Item) && !bOn && bWildThing) { Act(By, false); } Drop(Best->A, Best->NA); Drop(Best->B, Best->NB); if (Best->Leaves != I::None) { Become(Best->Leaves); } else { Destroy(); } return true;
}
AMazeLoot* AMazeLoot::Seen(const AMazeCharacter* Who, const FVector& From, const FVector& Dir, float Reach)
{
	if (!Who) { return nullptr; } AMazeLoot* Best = nullptr; float BestD = 1.e9f; const FVector To = From + Dir * Reach;
	for (TActorIterator<AMazeLoot> It(Who->GetWorld()); It; ++It)
	{
		if (It->bFlying || It->bArrow || FVector::DistSquared(It->GetActorLocation(), From) > FMath::Square(Reach + 260.f)) { continue; } FBox B = It->Box(); const float Small = B.GetExtent().GetMax(); if (Small < 30.f) { B = B.ExpandBy(5.f); }
		if (!B.IsInsideOrOn(From) && !FMath::LineBoxIntersection(B, From, To, To - From)) { continue; } FVector Hit, N; float T = 0.f; if (!B.IsInsideOrOn(From) && !FMath::LineExtentBoxIntersection(B, From, To, FVector::ZeroVector, Hit, N, T)) { continue; }
		const float D = T * Reach + FMath::Min(Small, 90.f) * .8f; if (D < BestD) { FHitResult H; FCollisionQueryParams Q(NAME_None, false, Who); if (T > .02f && Who->GetWorld()->LineTraceSingleByChannel(H, From, From + Dir * FMath::Max(T * Reach - 12.f, 1.f), ECC_Camera, Q)) { continue; } BestD = D; Best = *It; }
	}
	return Best;
}

// ---------------------------------------------------------------- in the hand
AMazeHands::AMazeHands()
{
	PrimaryActorTick.bCanEverTick = true; bReplicates = true; bAlwaysRelevant = true; SetNetUpdateFrequency(20.f); SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	static const TCHAR* N[] = { TEXT("Mesh"), TEXT("Second"), TEXT("Third"), TEXT("Flame"), TEXT("Fifth") };
	for (int32 S = 0; S < 2; ++S) { UStaticMeshComponent* Up0 = nullptr; for (int32 K = 0; K < 5; ++K) { UStaticMeshComponent* M = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("%s%d"), N[K], S)); M->SetupAttachment(K ? static_cast<USceneComponent*>(Up0) : GetRootComponent()); if (!K) { Up0 = M; } M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetGenerateOverlapEvents(false); M->bAffectDistanceFieldLighting = false; if (S) { M->SetCastShadow(false); } (S ? In : Out)[K] = M; } }
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light")); Light->SetupAttachment(GetRootComponent()); Light->SetIntensityUnits(ELightUnits::Candelas); Light->SetLightColor(FLinearColor(1.f, .58f, .26f)); Light->SetAttenuationRadius(1500.f); Light->SetSourceRadius(5.f); Light->SetVisibility(false);
}
void AMazeHands::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const { Super::GetLifetimeReplicatedProps(OutLifetimeProps); DOREPLIFETIME(AMazeHands, Body); DOREPLIFETIME(AMazeHands, Item); DOREPLIFETIME(AMazeHands, bLit); DOREPLIFETIME_CONDITION(AMazeHands, Swings, COND_SkipOwner); }
void AMazeHands::Hear_Implementation(FVector_NetQuantize At, uint8 What, EMazeItem Of, bool bNotMe) { if (bNotMe && bMine) { return; } MazeNoise(this, At, EMazeNoise(What), Of); }
void AMazeHands::OnRep_Swings() { if (!bMine) { Swing(); } }
void AMazeHands::EndPlay(const EEndPlayReason::Type Reason) { if (AMazeCharacter* B = On.Get()) { if (UMazeAnim* An = B->Anim()) { An->M.Item = 0.f; } } Super::EndPlay(Reason); }
float AMazeHands::Length() const { return FMath::Max(MazeCarry(Now).Long, .1f); }
static FVector HandVec(const float (&V)[3]) { return FVector(V[0], V[1], V[2]); }
static void HandFlip(float (&V)[3], int32 Axis) { V[Axis] = -V[Axis]; }
void AMazeHands::Attach(AMazeCharacter* B, bool bLeft)
{
	UMazeAnim* An = B->Anim(); if (!An || !MazeMesh(Now)) { return; } How = MazeCarry(Now);
	// The left hand alone: takes its own side of something big, and anything else the mirrored way.
	if (bLeft && !How.bLeft) { if (How.Two == 2) { FMemory::Memcpy(How.P1, How.P2, sizeof(How.P1)); FMemory::Memcpy(How.Along1, How.Along2, sizeof(How.Along1)); FMemory::Memcpy(How.Knuckles1, How.Knuckles2, sizeof(How.Knuckles1)); How.Thick1 = How.Thick2; } else { const int32 Axis = How.bMirrorX ? 0 : 1; HandFlip(How.P1, Axis); HandFlip(How.Along1, Axis); HandFlip(How.Knuckles1, Axis); } }
	const FName Bone = bLeft ? TEXT("hand_l") : TEXT("hand_r"); bLeftNow = bLeft; bFem = B->bFemaleNow; On = B;
	for (int32 S = 0; S < 2; ++S)
	{
		TObjectPtr<UStaticMeshComponent>* C = S ? In : Out; C[0]->AttachToComponent(S ? B->Own.Get() : B->GetMesh(), FAttachmentTransformRules::KeepRelativeTransform, Bone); for (int32 K = 1; K < 5; ++K) { C[K]->SetRelativeTransform(FTransform::Identity); } C[4]->SetStaticMesh(nullptr);
		UStaticMeshComponent* const Raw[4] = { C[0], C[1], C[2], C[3] }; AMazeLoot::Wear(Now, bLitNow, Raw);
		auto Part = [C](int32 K, const TCHAR* N) { if (UStaticMesh* M = MazePart(N)) { C[K]->SetStaticMesh(M); Colour(C[K]); } };
		if (Now == I::BowAndArrow) { Part(0, TEXT("Tools/BowAndArrow_Bow")); Part(1, TEXT("Tools/BowAndArrow_Grip")); Part(2, TEXT("Tools/BowAndArrow_String")); Part(3, TEXT("Tools/BowAndArrow_String")); Part(4, TEXT("Tools/BowAndArrow_Arrow")); }
		if (Now == I::BowlAndSpoon) { Part(0, TEXT("Camp/BowlAndSpoon_Bowl")); Part(1, TEXT("Camp/BowlAndSpoon_Spoon")); C[1]->SetRelativeLocationAndRotation(FVector(1.5f, 2.5f, 5.5f), FRotationMatrix::MakeFromY(FVector(.25f, .8f, .55f)).ToQuat()); }
	}
	Seat(0.f); if (Now == I::BowAndArrow) { String(0.f, true); }
}
/** Puts the thing in the fist. Slide moves the fist along it. */
void AMazeHands::Seat(float Slide)
{
	AMazeCharacter* B = On.Get(); UMazeAnim* An = B ? B->Anim() : nullptr; if (!An) { return; } Slid = Slide; const FMazeHand& H = bLeftNow ? An->HandL : An->Hand;
	const FQuat Q = FRotationMatrix::MakeFromXY(H.Barrel, H.Out).ToQuat() * FRotationMatrix::MakeFromXY(HandVec(How.Along1), HandVec(How.Knuckles1)).ToQuat().Inverse(); const FVector P = HandVec(How.P1) * How.Size + HandVec(How.Along1) * Slide;
	const FTransform Rel(H.H.Inverse() * Q, H.H.Inverse().RotateVector(H.Around(How.Thick1) - Q.RotateVector(P)), FVector(How.Size)); Out[0]->SetRelativeTransform(Rel); In[0]->SetRelativeTransform(Rel);
}
/** Bends the bowstring to where it is being pulled, with the arrow on it. */
void AMazeHands::String(float Drawn, bool bArrow)
{
	const FVector Nock(-16.8f - Drawn, 0.f, 3.5f); for (TObjectPtr<UStaticMeshComponent>* C : { &Out[0], &In[0] })
	{
		for (int32 K = 2; K < 4; ++K) { const UStaticMesh* M = C[K]->GetStaticMesh(); if (!M) { continue; } const FBox Bx = M->GetBoundingBox(); const FVector Tip(-16.8f, 0.f, K == 2 ? 67.f : -67.f), D = Tip - Nock; const FVector Sc(1.f, 1.f, D.Size() / FMath::Max(Bx.GetSize().Z, 1.)); const FQuat Q = FQuat::FindBetweenVectors(FVector::UpVector, D); C[K]->SetRelativeTransform(FTransform(Q, (Nock + Tip) * .5f - Q.RotateVector(Bx.GetCenter() * Sc), Sc)); }
		C[4]->SetRelativeLocationAndRotation(Nock + FVector(0.f, 1.9f * FMath::Clamp(1.f - Drawn / 60.f, 0.f, 1.f), 1.5f), FQuat::FindBetweenVectors(FVector::UpVector, FVector::ForwardVector)); C[4]->SetRelativeScale3D(FVector(bArrow ? 1.f : .001f));
	}
}
void AMazeHands::Tick(float Dt)
{
	Super::Tick(Dt); const APlayerController* PC = Cast<APlayerController>(GetOwner()); bMine = PC && PC->IsLocalController(); AMazeCharacter* B = Body; if (bMine && PC->GetPawn()) { B = Cast<AMazeCharacter>(PC->GetPawn()); }
	if (HasAuthority() && !PC) { Destroy(); return; }
	if (!B || !B->Anim() || !B->GetMesh()->GetSkeletalMeshAsset()) { for (int32 K = 0; K < 5; ++K) { Out[K]->SetVisibility(false); In[K]->SetVisibility(false); } Light->SetVisibility(false); return; }
	if (On.Get() != B) { AddTickPrerequisiteActor(B); B->GetMesh()->AddTickPrerequisiteActor(this); B->Own->AddTickPrerequisiteActor(this); Up = 0.f; Now = I::None; On = B; }
	// Lower, change over, raise. With the flashlight up in the right hand, everything else goes in the left.
	const I Wants = B->bGone || B->Held() ? I::None : bMine ? Mine : Item; const bool bLeft = B->bTorch || MazeCarry(Wants).bLeft; const bool bSwap = Wants != Now || (Now != I::None && (bLeft != bLeftNow || bFem != B->bFemaleNow));
	Up = FMath::FInterpConstantTo(Up, bSwap || Now == I::None ? 0.f : 1.f, Dt, bSwap ? 9.f : 5.f); if (bSwap && Up <= 0.f) { Now = Wants; bLitNow = bLit; SwingT = 9.f; if (Now != I::None) { Attach(B, bLeft); } }
	if (Now != I::None && bLitNow != bLit) { bLitNow = bLit; Attach(B, bLeftNow); } if (SwingT < 1.f) { const float Was = SwingT; SwingT += Dt / Length(); const FVector Ear = B->GetActorLocation() + FVector(0.f, 0.f, 45.f) + B->GetActorForwardVector() * 30.f; MazeUseNoise(this, Now, How.Use, Was, SwingT, bLitNow, bMine ? nullptr : &Ear); }
	bOwn = bMine && B->ViewA < .4f; const bool bShow = Now != I::None && Up > .02f; for (int32 K = 0; K < 5; ++K) { const bool bHas = Out[K]->GetStaticMesh() != nullptr; Out[K]->SetVisibility(bShow && bHas && !bOwn); In[K]->SetVisibility(bShow && bHas && bOwn); }
	float H = 0.f; const float Cd = AMazeLoot::Glow(Now, H); const bool bLight = bShow && Cd > 0.f && bLitNow; Light->SetVisibility(bLight);
	if (bLight) { const float T = GetWorld()->GetTimeSeconds() * 7.f; Light->SetIntensity(Cd * Up * (1.f + .14f * FMath::PerlinNoise1D(T) + .07f * FMath::PerlinNoise1D(T * 2.7f))); const FTransform X = (bOwn ? In : Out)[0]->GetComponentTransform(); Light->SetWorldLocation(X.TransformPosition(FVector(0.f, 0.f, H)) + B->GetActorForwardVector() * 8.f); for (UStaticMeshComponent* F : { Out[3].Get(), In[3].Get() }) { F->SetRelativeRotation(FRotator(0.f, T * 13.f, 0.f)); } }
	Pose(Dt);
}
void AMazeHands::Pose(float Dt)
{
	AMazeCharacter* B = On.Get(); UMazeAnim* An = B ? B->Anim() : nullptr; if (!An) { return; } FMazeMotion& M = An->M; const float A = FMath::SmoothStep(0.f, 1.f, Up); M.Item = Now == I::None ? 0.f : A; if (M.Item <= 0.f) { M.Item2 = M.ItemTwist = 0.f; return; }
	const bool bLocal = B->IsLocallyControlled(); const FRotator Look = bLocal ? FRotator(FRotator::NormalizeAxis(B->GetControlRotation().Pitch), B->GetControlRotation().Yaw, 0.f) : FRotator(FRotator::NormalizeAxis(B->GetBaseAimRotation().Pitch), B->GetActorRotation().Yaw, 0.f); const float Sd = bLeftNow ? -1.f : 1.f;
	const FVector Head = bOwn ? B->Camera->GetComponentLocation() : B->GetActorLocation() + FVector(0.f, 0.f, B->bIsCrouched ? 44.f : B->bFemaleNow ? 70.f : 78.f) + B->GetActorForwardVector() * 8.f; const FRotator Hold(Look.Pitch * (bOwn ? .88f : .5f), Look.Yaw, 0.f);
	// How far through the motion, and what that does to the fist, the thing and the other hand.
	float Y[12]; MazeMove(How.Use == Use_slash && bBack ? uint8(Use_slashB) : How.Use, SwingT, Y); const bool bPair = (How.Two || How.bArm) && !B->bTorch, bHang = How.Thumb[1] < -.9f && !How.Two;
	FVector Rest = HandVec(How.At); if (!bOwn) { Rest += bHang ? FVector(-9.f, 12.f, -28.f) : FVector(-4.f, How.Two ? 0.f : 6.f, -14.f); }
	// Breathing and the stride, a little.
	const float Time = GetWorld()->GetTimeSeconds(), Go = FMath::Clamp(float(B->GetVelocity().Size2D()) / 700.f, 0.f, 1.f), Cy = 2.f * PI * M.Phase; FVector Sway(-3.f * Go, FMath::Sin(Cy) * 1.4f * Go, FMath::Sin(Time * 1.7f) * .25f - FMath::Cos(2.f * Cy) * 1.5f * Go);
	// A wall in front: closer to the chest rather than through the concrete.
	FHitResult H; FCollisionQueryParams Q(NAME_None, false, B); const float Reach = Rest.X + 26.f; const bool bWall = GetWorld()->SweepSingleByChannel(H, Head, Head + Hold.RotateVector(FVector(Reach, Rest.Y * Sd * .5f, Rest.Z * .5f)), FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(6.f), Q); Wall = FMath::FInterpTo(Wall, bWall ? 1.f - H.Time : 0.f, Dt, bWall ? 16.f : 7.f); Sway.X -= FMath::Min(Wall * Reach, 17.f);
	auto Side = [Sd](FVector V) { V.Y *= Sd; return V; }; const FQuat Turn = FQuat(FVector::UpVector, FMath::DegreesToRadians(Y[4])) * FQuat(FVector::RightVector, FMath::DegreesToRadians(Y[3] - 30.f * Wall)) * FQuat(FVector::ForwardVector, -FMath::DegreesToRadians(Y[5]));
	const FVector Fist = Side(Rest + Sway + FVector(Y[0], Y[1], Y[2])), U = Side(Turn.RotateVector(HandVec(How.Thumb))), F = Side(Turn.RotateVector(HandVec(How.Front))), Down(0.f, 0.f, -34.f * (1.f - A)); if (FMath::Abs(Y[6] - Slid) > .05f) { Seat(Y[6]); }
	// The other hand: on the thing, wherever that has gone, or held out by itself.
	FVector Fist2, U2, F2; const FVector Own(Y[8], Y[9], Y[10]);
	if (How.bArm) { Fist2 = Side(HandVec(How.At2) + Own + Sway + (bOwn ? FVector::ZeroVector : FVector(-4.f, 6.f, -14.f))); U2 = Side(HandVec(How.Thumb2)); F2 = Side(HandVec(How.Front2)); }
	else { const FQuat Lie = FRotationMatrix::MakeFromXY(U, F).ToQuat() * FRotationMatrix::MakeFromXY(HandVec(How.Along1), HandVec(How.Knuckles1)).ToQuat().Inverse(); const bool bShaft = How.Two == 1 && !How.bLeft; Fist2 = Fist + Lie.RotateVector((HandVec(How.P2) - HandVec(How.P1)) * How.Size - HandVec(How.Along1) * Y[6] + (bShaft ? HandVec(How.Along2) * Y[8] : FVector::ZeroVector)) + (bShaft ? FVector::ZeroVector : Side(Own)); U2 = Lie.RotateVector(HandVec(How.Along2)); F2 = Lie.RotateVector(HandVec(How.Knuckles2)); }
	const FTransform X = B->GetMesh()->GetComponentTransform(); auto Pt = [&](const FVector& V) { return X.InverseTransformPosition(Head + Hold.RotateVector(V + Down)); }; auto Dr = [&](const FVector& V) { return X.InverseTransformVectorNoScale(Hold.RotateVector(V)); };
	M.bItemLeft = bLeftNow; M.ItemGrip = Pt(Fist); M.ItemUp = Dr(U); M.ItemFwd = Dr(F); M.ItemThick = How.Thick1; M.ItemTwist = Y[11] * Sd; M.bItemBoth = bPair && How.Two; M.Item2 = bPair ? FMath::Clamp(Y[7], 0.f, 1.f) : 0.f; M.Item2Grip = Pt(Fist2); M.Item2Up = Dr(U2); M.Item2Fwd = Dr(F2); M.Item2Thick = How.Thick2;
	if (Now == I::BowAndArrow) { const bool bDraw = bPair && SwingT < .51f && Y[7] > .9f; const float Twang = SwingT > .51f && SwingT < .75f ? 2.5f * FMath::Sin(SwingT * 160.f) * (1.f - (SwingT - .51f) / .24f) : 0.f; String(bDraw ? FMath::Max(-Y[8], 0.f) : Twang, SwingT < .51f || SwingT >= 1.f); }
}

// ---------------------------------------------------------------- filling the maze
void UMazeLootMaster::Plan()
{
	Want.Reset(); Groups.Reset(); Taken.Reset(); Placed = Asked = 0; if (Plenty <= 0.f) { return; } int32 Grp = 1; auto Many = [this](float N) { return FMath::Max(1, FMath::RoundToInt(N * Plenty)); };
	auto Set = [&](std::initializer_list<I> L, float Out) { bool bFirst = true; for (const I X : L) { Want.Add({ X, Grp, bFirst ? 0.f : Out }); bFirst = false; } ++Grp; }; auto One = [&](I X, float N) { for (int32 K = 0; K < Many(N); ++K) { Want.Add({ X, 0, 0.f }); } };
	// Something to start with, not far from where you wake up.
	Want.Add({ I::Campfire, -1, 0.f }); for (const I X : { I::Crate, I::Stool, I::Waterskin, I::Apple, I::SeedsWheat, I::Stick, I::Stick, I::Stick, I::Rock_Small, I::Rock_Small, I::GrassTuft, I::GrassTuft }) { Want.Add({ X, -1, 190.f }); }
	for (int32 K = 0; K < Many(4); ++K) { Set({ I::Campfire, I::Bench, I::Stool, I::Crate, I::CookingPot, I::BowlAndSpoon, I::FirewoodSplit, I::FirewoodSplit, I::Potato, I::Beans }, 200.f); }
	for (int32 K = 0; K < Many(3); ++K) { Set({ I::PlanterBed, I::CarrotPlant, I::CabbagePlant, I::TomatoPlant, I::PotatoPlant, I::Bucket }, 210.f); Set({ I::CornStalk, I::CornStalk, I::WheatPatch, I::PumpkinPlant, I::OnionPlant, I::LettucePlant, I::Scarecrow }, 230.f); Set({ I::StrawberryPlant, I::StrawberryPlant, I::BerryBush, I::Fern, I::ChilliPlant, I::Wildflowers }, 170.f); }
	Set({ I::WaterPump, I::WaterTrough, I::Bucket }, 170.f); Set({ I::Table, I::Bench, I::Lantern, I::BowlAndSpoon, I::MortarAndPestle }, 160.f); Set({ I::GraveMarker, I::GraveMarker, I::Wildflowers, I::Shovel }, 170.f); Set({ I::TreeStump, I::Axe, I::LogShort, I::LogShort, I::FirewoodPile }, 190.f); Set({ I::PlankStack, I::HandSaw, I::Hammer, I::Nails, I::LogBirch }, 190.f); Set({ I::Stretcher, I::MedicineBottle, I::BandageFolded, I::Splint }, 130.f);
	One(I::WaterPump, 4); One(I::WaterTrough, 2); One(I::Crate, 7); One(I::Barrel, 9); One(I::Basket, 3); One(I::Backpack, 5); One(I::Wheelbarrow, 2);
	for (const I X : { I::AppleTree, I::OrangeTree, I::PearTree, I::BananaTree, I::GrapeVineTrellis }) { One(X, 2); } for (const I X : { I::TreeBroadleaf_A, I::TreeBroadleaf_B, I::TreePine, I::TreeDead, I::BeanPoles, I::Hammock, I::LogLong, I::Gate, I::FencePanel, I::Ladder, I::SoilRow, I::Rock_Large }) { One(X, 1); } One(I::Rock_Large, 3); One(I::Bush, 5); One(I::Fern, 6); One(I::GrassTuft, 8); One(I::HangingVine, 3); One(I::Sapling, 2);
	for (const I X : { I::Water, I::Beans, I::Oats }) { One(X, 5); } for (const I X : { I::Apple, I::Orange, I::Pear, I::BananaHand, I::GrapeBunch, I::CornCob, I::Tomato, I::Carrot, I::Cabbage, I::Potato, I::Pumpkin, I::GrainSack }) { One(X, 1.5f); } One(I::MushroomCluster, 6); One(I::Wildflowers, 3);
	for (const I X : { I::Axe, I::Hatchet, I::Knife, I::KnifeSheath, I::Machete, I::Hammer, I::Mallet, I::Pickaxe, I::Hoe, I::Shovel, I::Rake, I::Pitchfork, I::Sickle, I::HandSaw, I::Spear, I::BowAndArrow, I::Whetstone }) { One(X, 1); } One(I::Nails, 2); One(I::RopeCoil, 3); One(I::Torch, 4); One(I::Lantern, 3); One(I::Waterskin, 2); One(I::PostSharpened, 3);
	One(I::Bandage, 5); One(I::BandageFolded, 3); One(I::MedicineBottle, 3); One(I::Syringe, 2); One(I::Splint, 2); One(I::Medkit, 2); One(I::Stick, 8); One(I::StickBundle, 1); One(I::Plank, 3); One(I::PlankWeathered, 3); One(I::FirewoodSplit, 3); One(I::Rock_Small, 9);
	// Loose stones and sticks to pick up, all over the field and the woods.
	auto Field = [&](I X, int32 N) { for (int32 K = 0; K < N; ++K) { Want.Add({ X, -2, 0.f }); } }; Field(I::Rock_Small, 45); Field(I::Stick, 60); Field(I::GrassTuft, 45); Field(I::WheatPatch, 16); Field(I::SeedsWheat, 14); for (const I X : { I::SeedsCarrot, I::SeedsCabbage, I::SeedsTomato, I::SeedsPumpkin, I::SeedsCorn }) { Field(X, 6); } Field(I::StickBundle, 4); Field(I::FirewoodSplit, 7); Field(I::MushroomCluster, 8); Field(I::Wildflowers, 8); Field(I::Rock_Large, 4);
	Asked = Want.Num(); Algo::Reverse(Want);
}
// The maze itself stays bare. Everything there is to find is out on the starting field.
static constexpr float Yard = 25800.f;
bool UMazeLootMaster::Free(const FVector& At, float Rad, float High) const
{
	if (FMath::Max(FMath::Abs(At.X), FMath::Abs(At.Y)) > Yard - 700.f) { return false; } const UWorld* W = GetWorld(); FHitResult H; const float G0 = AMazeFloor::At(W, At); const FVector Gr(At.X, At.Y, G0); if (!W->LineTraceSingleByChannel(H, Gr + FVector(0.f, 0.f, 120.f), Gr - FVector(0.f, 0.f, 90.f), ECC_Camera) || H.ImpactNormal.Z < (Rad > 60.f && High < 1.f ? .975f : .93f) || FMath::Abs(H.ImpactPoint.Z - G0) > 28.f) { return false; }
	const float R2 = FMath::Max(Rad, 12.f); if (W->OverlapAnyTestByChannel(FVector(At.X, At.Y, G0 + R2 * 1.04f + 34.f), FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(R2))) { return false; } if (High > 150.f && W->OverlapAnyTestByChannel(FVector(At.X, At.Y, G0 + 215.f), FQuat::Identity, ECC_Camera, FCollisionShape::MakeCapsule(FMath::Max(R2, 60.f), 150.f))) { return false; }
	for (const FVector& T : Taken) { if (FVector::DistSquared2D(FVector(T.X, T.Y, 0.f), At) < FMath::Square(T.Z + Rad + 12.f)) { return false; } }
	if (const AMazeGameState* G = W->GetGameState<AMazeGameState>()) { for (const AMazeMover* M : G->Movers) { if (M && FVector::DistSquared2D(M->GetActorLocation(), At) < FMath::Square(950.f + Rad)) { return false; } } } return true;
}
bool UMazeLootMaster::Spot(float Rad, float High, FVector& At, float& Yaw, bool& bWall)
{
	for (int32 K = 0; K < 60; ++K)
	{
		const float Out = FMath::Min(Half, Yard - 900.f); FVector P(R.FRandRange(-Out, Out), R.FRandRange(-Out, Out), 0.f); if (FMath::Max(FMath::Abs(P.X), FMath::Abs(P.Y)) < 700.f || FVector::DistSquared2D(P, StartAt) < FMath::Square(350.f) || !Free(P, 30.f, 0.f)) { continue; }
		// Against the nearest wall, out of the way.
		P.Z = AMazeFloor::At(GetWorld(), P); float Near = 1.e9f; FHitResult Best; for (int32 D = 0; D < 4; ++D) { FHitResult H; const FVector Dir = FRotator(0.f, D * 90.f, 0.f).Vector(); if (GetWorld()->LineTraceSingleByChannel(H, P + FVector(0.f, 0.f, 70.f), P + Dir * 1500.f + FVector(0.f, 0.f, 70.f), ECC_Camera) && H.Distance < Near) { Near = H.Distance; Best = H; } }
		bWall = Near < 1.e8f; if (bWall) { FVector N = Best.ImpactNormal; N.Z = 0.f; N = N.GetSafeNormal(); if (N.IsNearlyZero()) { continue; } const FVector Q = FVector(Best.ImpactPoint.X, Best.ImpactPoint.Y, 0.f) + N * (Rad + 26.f); P = Q; Yaw = N.Rotation().Yaw; } else { Yaw = R.FRandRange(0.f, 360.f); }
		if (!Free(P, Rad, High)) { continue; } At = P; return true;
	}
	return false;
}
void UMazeLootMaster::Tick(float Dt)
{
	Super::Tick(Dt); UWorld* W = GetWorld(); if (!W || !W->GetAuthGameMode<AMazeGameMode>()) { return; } AMazeGameState* G = W->GetGameState<AMazeGameState>(); if (!G) { return; }
	StunRest = FMath::Max(0.f, StunRest - Dt); if (StunLeft > 0.f && ((StunLeft -= Dt) <= 0.f || !G->bRunning)) { StunLeft = 0.f; if (G->Janitor) { G->Janitor->SetActorTickEnabled(true); } }
	if (G->RunId != Run && G->bRunning && G->RunTime > .3f)
	{
		Run = G->RunId; for (TActorIterator<AMazeLoot> It(W); It; ++It) { It->Destroy(); } Half = 0.f; for (TActorIterator<AMazeExit> E(W); E; ++E) { for (const TArray<FVector>* L : { &E->Route, &E->RouteB }) { for (const FVector& P : *L) { Half = FMath::Max(Half, float(FMath::Max(FMath::Abs(P.X), FMath::Abs(P.Y)))); } } } if (Half < 2000.f) { Half = 9000.f; } Half *= .97f;
		for (TActorIterator<APlayerStart> S(W); S; ++S) { StartAt = FVector(S->GetActorLocation().X, S->GetActorLocation().Y, 0.f); break; } R.Initialize(int32(FPlatformTime::Cycles64() & 0x7fffffff)); Plan();
	}
	for (int32 K = 0; K < 6 && Want.Num(); ++K)
	{
		const FWant X = Want.Pop(); const FMazeThing& T = MazeThing(X.I); const bool bTree = T.Size.Z > 260.f && T.Kind == EMazeKind::Place && FString(T.Verb) == TEXT("Plant"); const float Rad = bTree ? 70.f : FMath::Max(T.Size.X, T.Size.Y) * .5f, High = bTree ? T.Size.Z : 0.f; FVector At; float Yaw = 0.f; bool bWall = false, bOk = false;
		if (X.Group == 0) { bOk = Spot(Rad, High, At, Yaw, bWall); }
		else if (X.Group == -2) { for (int32 J = 0; J < 40 && !bOk; ++J) { At = FVector(R.FRandRange(1000.f - Yard, Yard - 1000.f), R.FRandRange(1000.f - Yard, Yard - 1000.f), 0.f); bOk = Free(At, FMath::Max(Rad, 30.f), High); } Yaw = R.FRandRange(0.f, 360.f); }
		else
		{
			// A camp or a garden: the first thing finds the place, the rest gather round it.
			if (X.Out <= 0.f) { if (X.Group < 0) { for (int32 J = 0; J < 200 && !bOk; ++J) { At = StartAt + FRotator(0.f, R.FRandRange(0.f, 360.f), 0.f).Vector() * R.FRandRange(420.f, 900.f + J * 6.f); bOk = Free(At, 130.f, 0.f); } } else { bOk = Spot(150.f, 0.f, At, Yaw, bWall) || Spot(Rad, High, At, Yaw, bWall); } if (bOk) { Groups.Add(X.Group, FTransform(FRotator(0.f, Yaw, 0.f), AMazeFloor::On(W, At))); } }
			else if (const FTransform* C = Groups.Find(X.Group)) { for (int32 J = 0; J < 30 && !bOk; ++J) { const float A = R.FRandRange(0.f, 360.f); At = C->GetLocation() + FRotator(0.f, A, 0.f).Vector() * R.FRandRange(X.Out * .5f, X.Out * (1.f + J * .03f)); Yaw = A + 180.f + R.FRandRange(-25.f, 25.f); At.Z = AMazeFloor::At(W, At); bOk = Free(At, Rad, High) && !W->LineTraceTestByChannel(C->GetLocation() + FVector(0.f, 0.f, 60.f), At + FVector(0.f, 0.f, 60.f), ECC_Camera); } }
		}
		if (!bOk) { continue; } At.Z = AMazeFloor::At(W, At); FHitResult H; if (W->LineTraceSingleByChannel(H, At + FVector(0.f, 0.f, 120.f), At - FVector(0.f, 0.f, 90.f), ECC_Camera)) { At.Z = H.ImpactPoint.Z; }
		const bool bTall = bWall && (T.Kind == EMazeKind::Tool || T.Kind == EMazeKind::Bow || X.I == I::Ladder || X.I == I::PostSharpened) && T.Size.Z > 30.f; float Lean = 0.f; if (bTall) { Lean = 13.f; } if (X.I == I::HangingVine && bWall) { At -= FRotator(0.f, Yaw, 0.f).Vector() * 14.f; }
		if (bTall) { At += FRotator(0.f, Yaw, 0.f).Vector() * (T.Size.Z * .2f - 12.f); } const bool bLong = T.Size.X > 1.6f * T.Size.Y || X.I == I::PlanterBed || X.I == I::Crate; if (AMazeLoot::Put(W, X.I, At, Yaw + (bLong ? 90.f : 0.f), true, Lean, 0, X.I == I::Campfire && X.Group != 0 && R.FRand() < .6f)) { ++Placed; Taken.Add(FVector(At.X, At.Y, Rad)); }
	}
}
