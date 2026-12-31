#include "MazeHut.h"
#include "MazeNet.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Net/UnrealNetwork.h"
DEFINE_LOG_CATEGORY_STATIC(LogMazeHut, Log, All);
static const TCHAR* MapSlot = TEXT("MazeMap"); static const FVector TableAt(-124.f, 0.f, 128.f), LampAt(-18.f, 0.f, 244.f);	// from the model, door towards +X

AMazeHut::AMazeHut()
{
	PrimaryActorTick.bCanEverTick = true; bReplicates = true; bAlwaysRelevant = true; SetNetUpdateFrequency(15.f); Bits.Init(0, (Edges + 31) / 32);
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body")); SetRootComponent(Body); Body->SetCollisionProfileName(TEXT("BlockAll")); Body->SetMobility(EComponentMobility::Movable);
	Lamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lamp")); Lamp->SetupAttachment(Body); Lamp->SetRelativeLocation(LampAt); Lamp->SetIntensityUnits(ELightUnits::Candelas); Lamp->SetIntensity(5.f); Lamp->SetLightColor(FLinearColor(1.f, .70f, .43f)); Lamp->SetAttenuationRadius(620.f); Lamp->SetSourceRadius(4.f); Lamp->SetCastShadows(true); Lamp->MaxDrawDistance = 5200.f; Lamp->MaxDistanceFadeRange = 900.f;
	for (int32 K = 0; K < 3; ++K) { UInstancedStaticMeshComponent* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(*FString::Printf(TEXT("Stones%d"), K)); C->SetupAttachment(Body); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCullDistances(1800, 2200); C->bAffectDistanceFieldLighting = false; Stones.Add(C); }
	Held = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Held")); Held->SetupAttachment(Body); Held->SetCollisionEnabled(ECollisionEnabled::NoCollision); Held->SetVisibility(false); Held->bAffectDistanceFieldLighting = false;
}
void AMazeHut::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const { Super::GetLifetimeReplicatedProps(OutLifetimeProps); DOREPLIFETIME(AMazeHut, Bits); }
AMazeHut* AMazeHut::Get(const UObject* Ctx) { const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr; const AMazeGameState* G = W ? W->GetGameState<AMazeGameState>() : nullptr; return G ? G->Hut.Get() : nullptr; }
void AMazeHut::BeginPlay()
{
	Super::BeginPlay();
	auto Mesh = [](const TCHAR* Id) { UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Maze/Hut/%s.%s"), Id, Id)); if (!M) { UE_LOG(LogMazeHut, Warning, TEXT("missing %s"), Id); } return M; };
	Body->SetStaticMesh(Mesh(TEXT("SM_Hut"))); for (int32 K = 0; K < 3; ++K) { Stones[K]->SetStaticMesh(Mesh(*FString::Printf(TEXT("SM_MapStone_%d"), K))); } Held->SetStaticMesh(Mesh(TEXT("SM_MapStone_0")));
	// The walls round the glade are there from the start: three squares a side, with the doorways left open.
	for (const int32 J : { 14, 16 }) { for (const int32 S : { 14, 17 }) { Locked.Add(EdgeAt(false, S, J)); Locked.Add(EdgeAt(true, J, S)); } }
	if (HasAuthority())
	{
		bKeep = !FString(FCommandLine::Get()).Contains(TEXT("-Maze"));	// test runs leave the player's own map alone
		if (bKeep) { if (const UMazeMapSave* S = Cast<UMazeMapSave>(UGameplayStatics::LoadGameFromSlot(MapSlot, 0))) { if (S->Bits.Num() == Bits.Num()) { Bits = S->Bits; } } }
		for (const int32 E : Locked) { Flip(E, true); }
	}
	Draw();
}
void AMazeHut::EndPlay(const EEndPlayReason::Type Reason) { if (SaveIn >= 0.f) { Save(); } Super::EndPlay(Reason); }
void AMazeHut::Tick(float Dt)
{
	Super::Tick(Dt); if (AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>()) { G->Hut = this; }
	if (SaveIn >= 0.f && (SaveIn -= Dt) < 0.f) { Save(); }
	const double Now = GetWorld()->GetRealTimeSeconds(); bool bOld = false; for (auto It = Mine.CreateIterator(); It; ++It) { if (Now > It->Value.Value) { It.RemoveCurrent(); bOld = true; } } if (bOld) { Draw(); }
}
void AMazeHut::Save() { SaveIn = -1.f; if (!bKeep) { return; } UMazeMapSave* S = Cast<UMazeMapSave>(UGameplayStatics::CreateSaveGameObject(UMazeMapSave::StaticClass())); S->Bits = Bits; UGameplayStatics::SaveGameToSlot(S, MapSlot, 0); }
void AMazeHut::Flip(int32 E, bool bOn) { if (Bits.IsValidIndex(E >> 5)) { const uint32 M = 1u << (E & 31), V = uint32(Bits[E >> 5]); Bits[E >> 5] = int32(bOn ? V | M : V & ~M); } }
void AMazeHut::Set(int32 E, bool bOn) { if (!HasAuthority() || E < 0 || E >= Edges || Fixed(E) || Has(E) == bOn) { return; } Flip(E, bOn); SaveIn = 2.f; ForceNetUpdate(); Draw(); }
void AMazeHut::Wipe() { if (!HasAuthority()) { return; } for (int32& B : Bits) { B = 0; } for (const int32 E : Locked) { Flip(E, true); } SaveIn = 2.f; ForceNetUpdate(); Draw(); }
void AMazeHut::Predict(int32 E, bool bOn) { if (E < 0 || E >= Edges || Fixed(E)) { return; } if (!HasAuthority()) { Mine.Add(E, TPair<bool, double>(bOn, GetWorld()->GetRealTimeSeconds() + 1.)); } Put(E, bOn, true); }
int32 AMazeHut::Count() const { int32 C = -Locked.Num(); for (const int32 B : Bits) { C += FMath::CountBits(uint32(B)); } return C; }
void AMazeHut::OnRep_Bits() { Draw(); }
/** Bring what stands on the table in line with the map, except for pieces this player has only just moved. */
void AMazeHut::Draw()
{
	const bool bFirst = !bDrawn; bDrawn = true; int32 Changes = 0;
	for (int32 E = 0; E < Edges; ++E) { bool b = Has(E); if (const TPair<bool, double>* M = Mine.Find(E)) { b = M->Key; } if (b != Shown.Contains(E)) { Put(E, b, !bFirst && ++Changes <= 2); } }
}
void AMazeHut::Put(int32 E, bool bOn, bool bSound)
{
	if (bOn == Shown.Contains(E)) { return; } FTransform T = EdgeAtWorld(E); if (!bOn) { T.SetScale3D(FVector(.0001f)); T.AddToTranslation(FVector(0.f, 0.f, -3.f)); }
	// A piece once made is only ever hidden, so nothing else on the board has to be renumbered.
	if (const TPair<int32, int32>* P = Placed.Find(E)) { Stones[P->Key]->UpdateInstanceTransform(P->Value, T, true, true, true); } else if (bOn) { const int32 K = (E * 7 + E / 31) % 3; Placed.Add(E, TPair<int32, int32>(K, Stones[K]->AddInstance(T, true))); }
	if (bOn) { Shown.Add(E); } else { Shown.Remove(E); }
	if (bSound) { if (AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>()) { G->PlayAt(*FString::Printf(TEXT("SW_Stone_%d"), FMath::RandRange(1, 4)), EdgeAtWorld(E).GetLocation(), bOn ? .6f : .4f, FMath::FRandRange(.93f, 1.08f) * (bOn ? 1.f : 1.2f), 0); } }
}
FVector AMazeHut::Board() const { return GetActorTransform().TransformPosition(TableAt); }
/** The board lies the same way round as the maze itself, so world X and Y are simply shrunk. */
FTransform AMazeHut::EdgeAtWorld(int32 E, float Lift) const
{
	const bool bY = E >= 32 * 31; const int32 K = bY ? E - 32 * 31 : E, W = bY ? 31 : 32, I = K % W, J = K / W; const uint32 H = uint32(E) * 2654435761u; auto Rnd = [H](int32 S) { return float((H >> S) & 255u) / 255.f - .5f; };
	const FVector P = bY ? FVector((I + .5f) * Cell - Half, J * Cell - Half, 0.f) : FVector(I * Cell - Half, (J + .5f) * Cell - Half, 0.f);
	return FTransform(FRotator(0.f, (bY ? 0.f : 90.f) + (H & 1u ? 180.f : 0.f) + Rnd(3) * 3.5f, 0.f), Board() + P + FVector(Rnd(9) * .18f, Rnd(17) * .18f, Lift), FVector(1.f, 1.f, 1.f + Rnd(22) * .10f));
}
int32 AMazeHut::Nearest(const FVector& World, float& Clear) const
{
	const FVector P = World - Board(); const float X = (P.X + Half) / Cell, Y = (P.Y + Half) / Cell; Clear = 0.f; if (X < -.4f || Y < -.4f || X > N + .4f || Y > N + .4f) { return -1; }
	const int32 I = FMath::Clamp(FMath::FloorToInt(X), 0, N - 1), J = FMath::Clamp(FMath::FloorToInt(Y), 0, N - 1); const float FX = X - I, FY = Y - J, D[4] = { FMath::Abs(FX), FMath::Abs(1.f - FX), FMath::Abs(FY), FMath::Abs(1.f - FY) }; int32 B = 0; for (int32 K = 1; K < 4; ++K) { if (D[K] < D[B]) { B = K; } }
	float Second = 1.f; for (int32 K = 0; K < 4; ++K) { if (K != B) { Second = FMath::Min(Second, D[K]); } } Clear = FMath::Clamp((Second - D[B]) * 2.f, 0.f, 1.f);
	return B == 0 ? EdgeAt(false, I, J) : B == 1 ? EdgeAt(false, I + 1, J) : B == 2 ? EdgeAt(true, I, J) : EdgeAt(true, I, J + 1);
}
void AMazeHut::Ghost(int32 E, bool bShow) { bShow &= E >= 0; if (bShow) { FTransform T = EdgeAtWorld(E, 2.2f); Held->SetWorldTransform(T); } if (Held->IsVisible() != bShow) { Held->SetVisibility(bShow); } }
bool AMazeHut::Inside(const FVector& P) const { const FVector L = P - GetActorLocation(); return FMath::Abs(L.X) < 246.f && FMath::Abs(L.Y) < 246.f && L.Z > 0.f && L.Z < 420.f; }
bool AMazeHut::Near(const FVector& Feet) const { const FVector L = Feet - Board(); return Inside(Feet) && FMath::Max(FMath::Abs(L.X), FMath::Abs(L.Y)) < 215.f; }
FVector AMazeHut::Via(const FVector& From, const FVector& To) const
{
	const bool A = Inside(From), B = Inside(To); if (A == B) { return To; } const FVector O = GetActorLocation(), In = O + FVector(165.f, 0.f, 0.f), Out = O + FVector(500.f, 0.f, 0.f); const FVector L = From - O;
	// Line up with the doorway first, then straight through it.
	const bool bLined = FMath::Abs(L.Y) < 14.f && L.X > 60.f && L.X < 560.f; return B ? (bLined ? In : Out) : (bLined ? Out : In);
}
