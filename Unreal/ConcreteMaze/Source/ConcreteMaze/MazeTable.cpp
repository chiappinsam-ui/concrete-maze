#include "MazeTable.h"
#include "MazeActors.h"
#include "MazeGame.h"
#include "MazeJanitor.h"
#include "MazeNet.h"
#include "MazeSettings.h"
#include "MazeSky.h"
#include "Brushes/SlateColorBrush.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Net/UnrealNetwork.h"
#include "Rendering/DrawElements.h"
#include "UnrealClient.h"
DEFINE_LOG_CATEGORY_STATIC(LogMazeTable, Log, All);
static const FVector HutAt(3600.f, -13200.f, 0.f), MapMiddle(0.f, -185.f, 82.f);	// the middle of a cell, so the Janitor's way in stays open; the map from there
static constexpr float TableHalf = 101.f;
static uint32 Dice(int32 Slot, uint32 K) { return FCrc::MemCrc32(&Slot, sizeof(Slot), K); }
static FString ClackName(bool bPut) { return bPut ? FString::Printf(TEXT("SW_Clack_%d"), FMath::RandRange(1, 4)) : FString::Printf(TEXT("SW_Clack_Lift_%d"), FMath::RandRange(1, 2)); }

// ---------------------------------------------------------------- hut and table
AMazeTable::AMazeTable()
{
	PrimaryActorTick.bCanEverTick = true; bReplicates = true; bAlwaysRelevant = true; SetNetUpdateFrequency(20.f); SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	auto Make = [this](const TCHAR* Name, bool bSolid) { UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name); C->SetupAttachment(RootComponent); C->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision")); C->SetGenerateOverlapEvents(false); C->SetCanEverAffectNavigation(false); return C; };
	Hut = Make(TEXT("Hut"), true); Ground = Make(TEXT("Ground"), false); Top = Make(TEXT("Top"), true); Yard = Make(TEXT("Yard"), false); Lantern = Make(TEXT("Lantern"), false); Grass = Make(TEXT("Grass"), false);
	Top->SetRelativeLocation(MapMiddle); Yard->SetRelativeLocation(MapMiddle); Lantern->SetRelativeLocation(FVector(-155.f, -35.f, 180.f)); Lantern->SetCastShadow(false); Lantern->SetLightingChannels(false, true, false);	// glows by itself, or the flame right inside would burn it white
	 Grass->SetCastShadow(false); Grass->bAffectDistanceFieldLighting = false;
	Candle = CreateDefaultSubobject<UPointLightComponent>(TEXT("Candle")); Candle->SetupAttachment(Lantern); Candle->SetRelativeLocation(FVector(0.f, 0.f, 6.f)); Candle->SetIntensityUnits(ELightUnits::Candelas); Candle->SetIntensity(3.6f); Candle->SetAttenuationRadius(900.f); Candle->SetSourceRadius(1.2f); Candle->SetUseTemperature(true); Candle->SetTemperature(3500.f); Candle->SetVolumetricScatteringIntensity(.4f); Candle->MaxDrawDistance = 6000.f; Candle->MaxDistanceFadeRange = 1000.f;
	for (int32 K = 0; K < Kinds; ++K)
	{
		UInstancedStaticMeshComponent* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(*FString::Printf(TEXT("Pile%d"), K)); C->SetupAttachment(RootComponent); C->SetRelativeLocation(MapMiddle); C->SetMobility(EComponentMobility::Movable); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCanEverAffectNavigation(false); C->bAffectDistanceFieldLighting = false; C->bAffectDynamicIndirectLighting = false; C->SetCullDistances(1500, 1800); Piles.Add(C);
	}
	Slots.SetNumZeroed((Total + 1) / 2); Drawn.SetNumZeroed(Total);
}
AMazeTable* AMazeTable::Get(const UObject* Ctx) { const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr; if (W) { for (TActorIterator<AMazeTable> It(W); It; ++It) { return *It; } } return nullptr; }
bool AMazeTable::Planks()
{
	if (GetDefault<AMazeTable>()->bPlankHut) { return true; } const TCHAR* C = FCommandLine::Get(); return FParse::Param(C, TEXT("MazeHut")) || FParse::Param(C, TEXT("NetMap")) || FParse::Param(C, TEXT("MazeJan"));
}
FVector AMazeTable::Reach(const UObject* Ctx, const FVector& Where)
{
	const AMazeTable* T = Get(Ctx); if (!T) { return Where; } FVector L = T->GetActorTransform().InverseTransformPosition(Where); if (FMath::Abs(L.X) > 212. || L.Y < -342. || L.Y > 132.) { return Where; }
	L.X = FMath::Clamp(L.X, -150., 150.); L.Y = FMath::Clamp(L.Y, -30., 72.); return T->GetActorTransform().TransformPosition(L);
}
void AMazeTable::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const { Super::GetLifetimeReplicatedProps(OutLifetimeProps); DOREPLIFETIME(AMazeTable, Slots); }
UStaticMesh* AMazeTable::Mesh(const TCHAR* Name) { UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Maze/TwigHut/%s.%s"), Name, Name)); if (!M) { UE_LOG(LogMazeTable, Warning, TEXT("missing mesh %s"), Name); } return M; }
const TCHAR* AMazeTable::KindMesh(int32 K) { static const TCHAR* M[] = { TEXT("SM_MapWall_0"), TEXT("SM_MapWall_1"), TEXT("SM_MapWall_2"), TEXT("SM_MapWall_3"), TEXT("SM_MapMove"), TEXT("SM_MapPath"), TEXT("SM_MapDanger"), TEXT("SM_MapExit") }; return M[K]; }
int32 AMazeTable::KindOf(EMazePiece P, int32 Slot) { return P == EMazePiece::Wall ? int32(Dice(Slot, 1) % 4) : int32(P) + 2; }
const TCHAR* AMazeTable::PieceMesh(EMazePiece P, int32 Slot) { return KindMesh(KindOf(P, Slot)); }
FVector AMazeTable::Middle() const { return GetActorTransform().TransformPosition(MapMiddle); }
void AMazeTable::BeginPlay()
{
	Super::BeginPlay();
	Hut->SetStaticMesh(Mesh(TEXT("SM_Hut"))); Ground->SetStaticMesh(Mesh(TEXT("SM_HutFloor"))); Top->SetStaticMesh(Mesh(TEXT("SM_MapTable"))); Yard->SetStaticMesh(Mesh(TEXT("SM_MapYard"))); if (UStaticMesh* Pl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"))) { Yard->SetStaticMesh(Pl); Yard->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Maze/TwigHut/M_MapField.M_MapField"))); Yard->SetRelativeScale3D(FVector((2 * Yd + 1) * Cell / 100.f, (2 * Yd + 1) * Cell / 100.f, 1.f)); Yard->SetRelativeLocation(MapMiddle + FVector(0.f, 0.f, .12f)); } Lantern->SetStaticMesh(Mesh(TEXT("SM_HutLantern")));
	for (int32 K = 0; K < Kinds; ++K) { Piles[K]->SetStaticMesh(Mesh(KindMesh(K))); }
	MowGrass(); if (HasAuthority()) { Load(); } bDirty = true;
}
void AMazeTable::EndPlay(const EEndPlayReason::Type Reason) { if (HasAuthority() && SaveIn >= 0.f) { Save(); } Super::EndPlay(Reason); }
/** The yard's grass comes in 12 m squares. The one under the hut is swapped for a copy that leaves the floor bare. */
void AMazeTable::MowGrass()
{
	for (TActorIterator<AMazeInstances> It(GetWorld()); It; ++It)
	{
		UInstancedStaticMeshComponent* C = It->Instances; UStaticMesh* M = C ? C->GetStaticMesh().Get() : nullptr; if (!M || !M->GetName().StartsWith(TEXT("SM_GrassPatch"))) { continue; }
		for (int32 I = 0; I < C->GetInstanceCount(); ++I)
		{
			FTransform X; if (!C->GetInstanceTransform(I, X, true) || FVector::Dist2D(X.GetLocation(), GetActorLocation()) > 300.f) { continue; }
			UMaterialInterface* Mown = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Maze/TwigHut/M_HutGrass.M_HutGrass")); if (!Mown) { return; }
			Grass->SetStaticMesh(M); Grass->SetWorldTransform(X); UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Mown, this); D->SetVectorParameterValue(TEXT("HutAt"), FLinearColor(GetActorLocation())); Grass->SetMaterial(0, D); C->RemoveInstance(I); return;
		}
	}
}

// ---------------------------------------------------------------- the map itself
int32 AMazeTable::SlotAt(const FVector2D& P, bool bWall)
{
	const float U = (P.X + Half) / Cell, V = (P.Y + Half) / Cell; if (U < -.4f || V < -.4f || U > N + .4f || V > N + .4f) { return -1; }
	const int32 I = FMath::Clamp(FMath::FloorToInt(U), 0, N - 1), J = FMath::Clamp(FMath::FloorToInt(V), 0, N - 1); if (!bWall) { return CellSlot(I, J); }
	const float L = FMath::Abs(U - I), R = FMath::Abs(I + 1 - U), A = FMath::Abs(V - J), B = FMath::Abs(J + 1 - V), M = FMath::Min(FMath::Min(L, R), FMath::Min(A, B));
	return M == L ? WallY(I, J) : M == R ? WallY(I + 1, J) : M == A ? WallX(I, J) : WallX(I, J + 1);
}
FVector2D AMazeTable::Spot(int32 Slot, float& Yaw)
{
	Yaw = 0.f; if (Slot < Lines) { return FVector2D((Slot % N + .5f) * Cell - Half, (Slot / N) * Cell - Half); }
	if (Slot < 2 * Lines) { Yaw = 90.f; const int32 S = Slot - Lines; return FVector2D((S % (N + 1)) * Cell - Half, (S / (N + 1) + .5f) * Cell - Half); }
	const int32 S = Slot - 2 * Lines; return FVector2D((S % N + .5f) * Cell - Half, (S / N + .5f) * Cell - Half);
}
bool AMazeTable::Locked(int32 Slot)
{
	constexpr int32 A = N / 2 - AMazeTable::Yd, B = N / 2 + AMazeTable::Yd; auto In = [](int32 V, int32 Lo, int32 Hi) { return V >= Lo && V <= Hi; };
	if (Slot < 0 || Slot >= Total) { return true; }
	if (Slot < Lines) { const int32 I = Slot % N, J = Slot / N; return In(I, A, B) && In(J, A, B + 1); }
	if (Slot < 2 * Lines) { const int32 S = Slot - Lines, I = S % (N + 1), J = S / (N + 1); return In(I, A, B + 1) && In(J, A, B); }
	const int32 S = Slot - 2 * Lines; return In(S % N, A, B) && In(S / N, A, B);
}
EMazePiece AMazeTable::Shown(int32 Slot) const { if (const FMine* M = Mine.Find(Slot)) { return M->P; } return Kept(Slot); }
int32 AMazeTable::Count(EMazePiece P) const { int32 C = 0; for (int32 S = 0; S < Total; ++S) { C += Shown(S) == P; } return C; }
void AMazeTable::Predict(int32 Slot, EMazePiece P) { FMine& M = Mine.FindOrAdd(Slot); M.P = P; M.Until = GetWorld()->GetTimeSeconds() + 1.5; bDirty = true; }
void AMazeTable::Apply(const TArray<uint32>& Moves)
{
	if (!HasAuthority()) { return; } bool bAny = false;
	for (const uint32 M : Moves) { const int32 S = M & 65535; const EMazePiece P = EMazePiece(M >> 16); if (Locked(S) || P >= EMazePiece::Count || !Fits(S, P) || Kept(S) == P) { continue; } Put(S, P); bAny = true; }
	if (bAny) { bDirty = true; SaveIn = 2.f; ForceNetUpdate(); }
}
void AMazeTable::OnRep_Slots() { bDirty = true; }
bool AMazeTable::Near(const APawn* P, float Reach) const
{
	const AMazeCharacter* C = Cast<AMazeCharacter>(P); if (!C || C->bGone) { return false; } const FVector L = GetActorTransform().InverseTransformPosition(C->GetActorLocation()) - MapMiddle;
	return FVector2D(FMath::Max(FMath::Abs(L.X) - TableHalf, 0.), FMath::Max(FMath::Abs(L.Y) - TableHalf, 0.)).Size() < Reach && FMath::Abs(L.Z) < 150.f;
}
FTransform AMazeTable::Pose(int32 Slot, EMazePiece P, float Drop) const
{
	// Set down by hand: never quite straight, never the same way round twice.
	float Yaw; const FVector2D S = Spot(Slot, Yaw); auto Rnd = [Slot](uint32 K) { return float(Dice(Slot, K) % 2001) / 1000.f - 1.f; }; const bool bW = IsWall(Slot);
	Yaw += bW ? (Dice(Slot, 2) & 1 ? 180.f : 0.f) + Rnd(3) * 2.2f : P == EMazePiece::Exit ? Rnd(3) * 25.f : Rnd(3) * 180.f; const float Off = bW ? .10f : .35f;
	return FTransform(FRotator(Drop * Rnd(6) * 9.f, Yaw, Drop * Rnd(7) * 9.f), FVector(S.X + Rnd(4) * Off, S.Y + Rnd(5) * Off, .05f + Drop * 2.6f), FVector((bW ? 1.f : 1.25f) * Small, Small * (bW ? 1.f : 1.25f), Small * 1.25f));
}
void AMazeTable::Clack(int32 Slot, bool bPut)
{
	AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>(); if (!G) { return; } float Yaw; const FVector At = GetActorTransform().TransformPosition(MapMiddle + FVector(Spot(FMath::Clamp(Slot, 0, Total - 1), Yaw), 0.f));
	G->PlayAt(*ClackName(bPut), At, bPut ? .5f : .35f, FMath::FRandRange(.9f, 1.12f), 0);
}
void AMazeTable::Changed()
{
	bDirty = false; const bool bFirst = Clock < 1.f; int32 Heard = 0;
	for (int32 S = 0; S < Total; ++S)
	{
		const EMazePiece P = Shown(S); if (uint8(P) == Drawn[S]) { continue; } Drawn[S] = uint8(P); if (P == EMazePiece::None) { Drops.Remove(S); } else if (!bFirst) { Drops.Add(S); }
		if (!bFirst && !Mine.Contains(S) && Heard < 3) { ++Heard; Clack(S, P != EMazePiece::None); }
	}
	Rebuild();
}
void AMazeTable::Rebuild()
{
	TArray<FTransform> X[Kinds]; constexpr int32 Lo = N / 2 - Yd, Hi = N / 2 + Yd; for (int32 I = Lo; I <= Hi; ++I) { for (const int32 S : { WallX(I, Lo), WallX(I, Hi + 1), WallY(Lo, I), WallY(Hi + 1, I) }) { if (I != N / 2) { X[KindOf(EMazePiece::Wall, S)].Add(Pose(S, EMazePiece::Wall, 0.f)); } } }	// the yard, four ways out
	for (int32 S = 0; S < Total; ++S) { const EMazePiece P = EMazePiece(Drawn[S]); if (P == EMazePiece::None) { continue; } const int32 K = KindOf(P, S); FDrop* D = Drops.Find(S); if (D) { D->Kind = K; D->Index = X[K].Num(); } X[K].Add(Pose(S, P, D ? FMath::Square(1.f - FMath::Min(D->Age / .11f, 1.f)) : 0.f)); }
	for (int32 K = 0; K < Kinds; ++K)
	{
		UInstancedStaticMeshComponent* C = Piles[K]; if (C->GetInstanceCount() == X[K].Num() && X[K].Num()) { C->BatchUpdateInstancesTransforms(0, X[K], false, false, true); }
		else { C->ClearInstances(); if (X[K].Num()) { C->AddInstances(X[K], false, false); } }
	}
}
void AMazeTable::TickDrops(float Dt)
{
	for (auto It = Drops.CreateIterator(); It; ++It)
	{
		FDrop& D = It.Value(); D.Age += FMath::Min(Dt, .05f); const float A = FMath::Min(D.Age / .11f, 1.f); if (Piles[D.Kind]->IsValidInstance(D.Index)) { Piles[D.Kind]->UpdateInstanceTransform(D.Index, Pose(It.Key(), EMazePiece(Drawn[It.Key()]), 1.f - A * A), false, false, true); } if (A >= 1.f) { It.RemoveCurrent(); }
	}
}
void AMazeTable::Tick(float Dt)
{
	Super::Tick(Dt); Clock += Dt; if (bDirty) { Changed(); } TickDrops(Dt); const double Now = GetWorld()->GetTimeSeconds();
	for (auto It = Mine.CreateIterator(); It; ++It) { if (Kept(It.Key()) == It.Value().P) { It.RemoveCurrent(); } else if (Now > It.Value().Until) { It.RemoveCurrent(); bDirty = true; } }	// the host said no
	const float F = Clock * 7.f; Candle->SetIntensity(3.6f * (1.f + .10f * FMath::PerlinNoise1D(F) + .07f * FMath::PerlinNoise1D(F * 2.7f + 40.f)));
	if (!HasAuthority()) { return; }
	if (SaveIn >= 0.f && (SaveIn -= Dt) < 0.f) { Save(); }
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It) { APlayerController* P = It->Get(); if (P && !AMazeHand::Of(P)) { FActorSpawnParameters S; S.Owner = P; GetWorld()->SpawnActor<AMazeHand>(AMazeHand::StaticClass(), FTransform::Identity, S); } }
}
FString AMazeTable::SlotName() const { return FString(FCommandLine::Get()).Contains(TEXT("-MazeTwig")) ? TEXT("MazeTableTest") : TEXT("MazeTable"); }
/** A map of another maze is no use. */
int32 AMazeTable::LayoutId() const
{
	uint32 H = 7; auto Mix = [](const FVector& V, uint32 K) { const int32 A[2] = { FMath::RoundToInt(V.X / 50.f), FMath::RoundToInt(V.Y / 50.f) }; return FCrc::MemCrc32(A, sizeof(A), K); };
	for (TActorIterator<AMazeMover> It(GetWorld()); It; ++It) { H += Mix(It->LocA, uint32(It->Kind) + 11); }	// in any order
	for (TActorIterator<AMazeExit> It(GetWorld()); It; ++It) { for (const FVector& V : It->Route) { H = Mix(V, H); } } return int32(H);
}
void AMazeTable::Save()
{
	SaveIn = -1.f; UMazeTableSave* S = Cast<UMazeTableSave>(UGameplayStatics::CreateSaveGameObject(UMazeTableSave::StaticClass())); S->Slots = Slots; S->Layout = LayoutId(); if (!UGameplayStatics::SaveGameToSlot(S, SlotName(), 0)) { UE_LOG(LogMazeTable, Warning, TEXT("could not save the map")); }
}
void AMazeTable::Load()
{
	const UMazeTableSave* S = UGameplayStatics::DoesSaveGameExist(SlotName(), 0) ? Cast<UMazeTableSave>(UGameplayStatics::LoadGameFromSlot(SlotName(), 0)) : nullptr; if (!S || S->Slots.Num() != Slots.Num() || S->Layout != LayoutId()) { return; }
	Slots = S->Slots; for (int32 K = 0; K < Total; ++K) { const EMazePiece P = Kept(K); if (P != EMazePiece::None && (Locked(K) || P >= EMazePiece::Count || !Fits(K, P))) { Put(K, EMazePiece::None); } } bDirty = true;
}
void UMazeHutBuilder::OnWorldBeginPlay(UWorld& W)
{
	Super::OnWorldBeginPlay(W); if (AMazeTable::Planks() || W.GetNetMode() == NM_Client || !TActorIterator<AMazeExit>(&W) || AMazeTable::Get(&W)) { return; } W.SpawnActor<AMazeTable>(AMazeTable::StaticClass(), FTransform(HutAt));
}

// ---------------------------------------------------------------- hands
AMazeHand::AMazeHand()
{
	PrimaryActorTick.bCanEverTick = true; bReplicates = true; bOnlyRelevantToOwner = true; SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Held = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Held")); Held->SetupAttachment(RootComponent); Held->SetCollisionEnabled(ECollisionEnabled::NoCollision); Held->SetGenerateOverlapEvents(false); Held->SetVisibility(false); Held->bAffectDistanceFieldLighting = false;
}
AMazePlayerController* AMazeHand::PC() const { return Cast<AMazePlayerController>(GetOwner()); }
AMazeHand* AMazeHand::Of(const APlayerController* P) { if (P) { for (TActorIterator<AMazeHand> It(P->GetWorld()); It; ++It) { if (It->GetOwner() == P) { return *It; } } } return nullptr; }
bool AMazeHand::Busy(const APlayerController* P) { const AMazeHand* H = Of(P); return H && H->bOn; }
void AMazeHand::EndPlay(const EEndPlayReason::Type Reason) { if (Hud && HudWorld.IsValid()) { if (UGameViewportClient* V = HudWorld->GetGameViewport()) { V->RemoveViewportWidgetContent(Hud.ToSharedRef()); } } Hud.Reset(); Super::EndPlay(Reason); }
bool AMazeHand::ServerMoves_Validate(const TArray<uint32>& Moves) { return Moves.Num() <= 512; }
void AMazeHand::ServerMoves_Implementation(const TArray<uint32>& Moves)
{
	const AMazePlayerController* P = PC(); AMazeTable* T = AMazeTable::Get(this); const AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>(); if (P && T && G && G->bRunning && T->Near(P->GetPawn(), 240.f)) { T->Apply(Moves); }
}
void AMazeHand::Enter()
{
	AMazePlayerController* P = PC(); AMazeTable* T = AMazeTable::Get(this); AMazeCharacter* C = P ? Cast<AMazeCharacter>(P->GetPawn()) : nullptr; if (bOn || !T || !C) { return; }
	bOn = true; OnFor = 0.f; bDown = bRub = bSwept = false; SweepA = 0.f; Run = GetWorld()->GetGameState<AMazeGameState>()->RunId; Was = P->GetControlRotation(); C->bJumpHeld = false; C->StopJumping(); C->DoMove(FVector2D::ZeroVector, false);
	const FVector L = T->GetActorTransform().InverseTransformPosition(C->GetActorLocation()) - MapMiddle; if (Cur.IsZero()) { Cur = FVector2D(FMath::Clamp(L.X, -30., 30.), FMath::Clamp(L.Y, -30., 30.)); } Prev = Cur;
	FRotator Look = (T->Middle() - C->GetActorLocation()).Rotation(); Look.Pitch = -38.f; Look.Roll = 0.f; P->SetControlRotation(Look);
	if (!Cam) { Cam = GetWorld()->SpawnActor<ACameraActor>(); Cam->GetCameraComponent()->bConstrainAspectRatio = false; } Shoot(0.f, true); P->SetViewTargetWithBlend(Cam, .38f, VTBlend_EaseInOut, 2.f); if (AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>()) { G->Play2D(TEXT("SW_Clack_Lift_1"), .3f, .8f); }
}
void AMazeHand::Leave(bool bBlend)
{
	if (!bOn) { return; } bOn = false; Flush(true); Held->SetVisibility(false); AMazePlayerController* P = PC(); if (!P) { return; } Past.RemoveAll([](const TArray<TPair<int32, EMazePiece>>& S) { return !S.Num(); });
	if (P->GetViewTarget() == Cam && P->GetPawn()) { P->SetControlRotation(Was); if (bBlend) { P->SetViewTargetWithBlend(P->GetPawn(), .3f, VTBlend_EaseInOut, 2.f); } else { P->SetViewTarget(P->GetPawn()); } }
}
void AMazeHand::Tick(float Dt)
{
	Super::Tick(Dt); AMazePlayerController* P = PC(); if (!P) { if (HasAuthority()) { Destroy(); } return; } if (!P->IsLocalController()) { return; }
	if (!Hud) { if (UGameViewportClient* V = GetWorld()->GetGameViewport()) { HudWorld = GetWorld(); V->AddViewportWidgetContent(SAssignNew(Hud, SMazeMapHud).Hand(this), 6); } AddTickPrerequisiteActor(P); }
	const AMazeTable* T = AMazeTable::Get(this); const AMazeCharacter* C = Cast<AMazeCharacter>(P->GetPawn()); const AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>();
	const bool bCan = T && C && G && G->bRunning && P->Screen == EMazeScreen::None && !P->bWatching && P->Intro < 0.f && !C->Held() && C->GetCharacterMovement()->IsMovingOnGround();
	if (bOn) { if (!bCan || !T->Near(C, 170.f) || G->RunId != Run) { Leave(false); } else { Work(Dt); return; } }
	bool bReady = false; if (bCan && T->Near(C, 95.f)) { const FVector To = T->Middle() - C->GetActorLocation(); bReady = (To.GetSafeNormal2D() | P->GetControlRotation().Vector().GetSafeNormal2D()) > .35; }
	Prompt = FMath::FInterpConstantTo(Prompt, bReady ? 1.f : 0.f, Dt, 6.f); if (bReady && (P->WasInputKeyJustPressed(EKeys::E) || P->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top))) { Enter(); }
}
/** Straight down on the clay, close enough to fill the screen, closer on the wheel. */
void AMazeHand::Shoot(float Dt, bool bCut)
{
	const AMazeTable* T = AMazeTable::Get(this); int32 VW = 16, VH = 9; PC()->GetViewportSize(VW, VH); const float Aspect = VH > 0 ? float(VW) / VH : 1.7778f, Tan = .615f, High = 176.f, HY = High * Tan * Zoom, HX = HY * Aspect;
	auto Follow = [](double& At, double C, float H) { const float In = H * .74f; At = FMath::Clamp(At, C - In, C + In); const double Lim = FMath::Max(0.f, 104.f - H); At = FMath::Clamp(At, -Lim, Lim); }; Follow(CamAt.X, Cur.X, HX); Follow(CamAt.Y, Cur.Y, HY);
	if (bCut) { CamNow = CamAt; View = Zoom; } else { CamNow = FMath::Vector2DInterpTo(CamNow, CamAt, Dt, 13.f); View = FMath::FInterpTo(View, Zoom, Dt, 13.f); }
	Cam->GetCameraComponent()->SetFieldOfView(FMath::RadiansToDegrees(2.f * FMath::Atan(Tan * Aspect))); const FTransform X = T->GetActorTransform(); Cam->SetActorLocationAndRotation(X.TransformPosition(MapMiddle + FVector(CamNow, High * View)), X.GetRotation() * FRotator(-90.f, -90.f, 0.f).Quaternion());
}
bool AMazeHand::Do(int32 Slot, EMazePiece P)
{
	AMazeTable* T = AMazeTable::Get(this); if (!T || AMazeTable::Locked(Slot) || !AMazeTable::Fits(Slot, P)) { return false; } const EMazePiece Old = T->Shown(Slot); if (Old == P || !Past.Num()) { return false; }
	Past.Last().Emplace(Slot, Old); T->Predict(Slot, P); Out.Add(AMazeTable::Pack(Slot, P));
	if (AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>(); G && LastTap <= 0.f) { LastTap = .045f; const bool bPut = P != EMazePiece::None; G->Play2D(*ClackName(bPut), bPut ? .5f : .38f, FMath::FRandRange(.9f, 1.12f) * (P == EMazePiece::Moving ? .72f : P == EMazePiece::Trail ? 1.25f : 1.f)); } return true;
}
/** Dragging lays a straight run along one line, and turns the corner with you once you clearly head off it. */
void AMazeHand::Stroke(const FVector2D& From, const FVector2D& To)
{
	const EMazePiece P = bLift ? EMazePiece::None : Piece; constexpr int32 N = AMazeTable::N; constexpr float C = AMazeTable::Cell, H = AMazeTable::Half;
	if (Piece == EMazePiece::Trail) { const int32 K = FMath::Max(1, FMath::CeilToInt(FVector2D::Distance(From, To) / (C * .4f))); for (int32 I = 0; I <= K; ++I) { Do(AMazeTable::SlotAt(FMath::Lerp(From, To, double(I) / K), false), P); } return; }
	if (!AMazeTable::IsWall(First)) { return; }
	const bool bX = First < AMazeTable::Lines; const int32 S = bX ? First : First - AMazeTable::Lines, W = bX ? N : N + 1; const int32 Cell0 = bX ? S % W : S / W, Line = bX ? S / W : S % W; const float U = (To.X + H) / C, V = (To.Y + H) / C, A = bX ? U : V, B = bX ? V : U;
	auto At = [](bool X, int32 Line2, int32 K) { return X ? AMazeTable::WallX(K, Line2) : AMazeTable::WallY(Line2, K); };
	// A stone goes down once the hand is past the middle of its place.
	const int32 Goal = FMath::Clamp(A > Cell0 + .5f ? FMath::Max(Cell0, FMath::FloorToInt(A - .5f)) : FMath::Min(Cell0, FMath::FloorToInt(A + .5f)), 0, N - 1); for (int32 K = Last; ; K += Goal > K ? 1 : -1) { Do(At(bX, Line, K), P); if (K == Goal) { break; } } Last = Goal;
	if (FMath::Abs(B - Line) > .8f) { const int32 Line2 = FMath::Clamp(FMath::RoundToInt(A), 0, N), K = FMath::Clamp(B > Line ? Line : Line - 1, 0, N - 1); First = At(!bX, Line2, K); Last = K; Do(First, P); }
}
void AMazeHand::Rub(const FVector2D& From, const FVector2D& To)
{
	const int32 K = FMath::Max(1, FMath::CeilToInt(FVector2D::Distance(From, To) / (1.5f * AMazeTable::Small)));
	for (int32 I = 0; I <= K; ++I) { const FVector2D Q = FMath::Lerp(From, To, double(I) / K); const int32 W = AMazeTable::SlotAt(Q, true); if (W >= 0) { float Yaw; const FVector2D D = Q - AMazeTable::Spot(W, Yaw); if (FMath::Abs(Yaw > 45.f ? D.X : D.Y) < 1.9f * AMazeTable::Small) { Do(W, EMazePiece::None); } } const int32 S = AMazeTable::SlotAt(Q, false); if (S >= 0) { float Yaw; if (FVector2D::Distance(Q, AMazeTable::Spot(S, Yaw)) < 2.6f * AMazeTable::Small) { Do(S, EMazePiece::None); } } }
}
void AMazeHand::Undo()
{
	while (Past.Num() && !Past.Last().Num()) { Past.Pop(); } if (!Past.Num()) { return; } const TArray<TPair<int32, EMazePiece>> S = Past.Pop(); Past.AddDefaulted(); for (int32 I = S.Num() - 1; I >= 0; --I) { Do(S[I].Key, S[I].Value); } Past.Pop();
}
void AMazeHand::Sweep()
{
	AMazeTable* T = AMazeTable::Get(this); Past.AddDefaulted(); LastTap = 1.f; for (int32 S = 0; S < AMazeTable::Total; ++S) { Do(S, EMazePiece::None); } if (!Past.Last().Num()) { Past.Pop(); } else if (AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>()) { G->Play2D(TEXT("SW_Clack_Sweep"), .7f); }
}
void AMazeHand::Flush(bool bNow)
{
	if (!Out.Num() || (!bNow && SendIn > 0.f)) { return; } SendIn = .06f; for (int32 I = 0; I < Out.Num(); I += 400) { ServerMoves(TArray<uint32>(Out.GetData() + I, FMath::Min(400, Out.Num() - I))); } Out.Reset();
}
void AMazeHand::Ghost(float Dt)
{
	const AMazeTable* T = AMazeTable::Get(this); const bool bW = Piece == EMazePiece::Wall || Piece == EMazePiece::Moving; const int32 S = AMazeTable::SlotAt(Cur, bW); bOver = S >= 0 && T->Shown(S) == Piece; const bool bShow = S >= 0 && !AMazeTable::Locked(S) && !bOver && !bRub && !bDown && SweepA <= 0.f; Held->SetVisibility(bShow); if (!bShow) { return; }
	Held->SetStaticMesh(AMazeTable::Mesh(AMazeTable::PieceMesh(Piece, S))); float Yaw; const FVector2D Q = AMazeTable::Spot(S, Yaw); const FTransform X = T->GetActorTransform(); const FVector To = X.TransformPosition(MapMiddle + FVector(Q, 1.7f + .22f * FMath::Sin(OnFor * 4.f))); const FVector Now = Held->GetComponentLocation();
	Held->SetWorldLocationAndRotation(FVector::DistSquared(Now, To) > 900. ? To : FMath::VInterpTo(Now, To, Dt, 32.f), FMath::QInterpTo(Held->GetComponentQuat(), X.GetRotation() * FRotator(0.f, Yaw, 0.f).Quaternion(), Dt, 26.f));
}
void AMazeHand::Work(float Dt)
{
	AMazePlayerController* P = PC(); AMazeTable* T = AMazeTable::Get(this); const UMazeSettings* S = UMazeSettings::Get(); OnFor += Dt; LastTap -= Dt; SendIn -= Dt; Prompt = 0.f; auto Hit = [P](const FKey& K) { return P->WasInputKeyJustPressed(K); }; auto Held2 = [P](const FKey& K) { return P->IsInputKeyDown(K); };
	if (OnFor > .15f && (Hit(EKeys::E) || Hit(EKeys::Escape) || Hit(EKeys::Gamepad_FaceButton_Right) || Hit(EKeys::Gamepad_FaceButton_Top) || Hit(EKeys::Gamepad_Special_Right))) { Leave(); return; }
	if (Hit(EKeys::F)) { if (AMazeCharacter* C = Cast<AMazeCharacter>(P->GetPawn())) { C->ToggleTorch(); } }
	// The hand
	static const bool bTest = FString(FCommandLine::Get()).Contains(TEXT("-MazeTwig")); float MX = 0.f, MY = 0.f; P->GetInputMouseDelta(MX, MY); if (bTest) { MX = MY = 0.f; } auto Stick = [P](const FKey& K) { const float V = P->GetInputAnalogKeyState(K); return FMath::Abs(V) < .18f ? 0.f : V * FMath::Abs(V); };
	const float Slow = FMath::Lerp(.35f, 1.f, Zoom), Mouse = 1.5f * (S ? S->MouseSensitivity : 1.f) * Slow, Keys = 85.f * Slow * Dt;
	Cur.X += MX * Mouse + (Held2(EKeys::D) - Held2(EKeys::A) + Stick(EKeys::Gamepad_LeftX)) * Keys; Cur.Y -= MY * Mouse + (Held2(EKeys::W) - Held2(EKeys::S) + Stick(EKeys::Gamepad_LeftY)) * Keys; Cur.X = FMath::Clamp(Cur.X, -AMazeTable::Half - 1., AMazeTable::Half + 1.); Cur.Y = FMath::Clamp(Cur.Y, -AMazeTable::Half - 1., AMazeTable::Half + 1.);
	const float Wheel = (Hit(EKeys::MouseScrollUp) ? 1.f : 0.f) - (Hit(EKeys::MouseScrollDown) ? 1.f : 0.f) + (Stick(EKeys::Gamepad_RightY)) * Dt * 7.f; if (Wheel != 0.f) { const float Old = Zoom; Zoom = FMath::Clamp(Zoom * FMath::Pow(.84f, Wheel), .09f, 1.f); CamAt = Cur + (CamAt - Cur) * (Zoom / Old); }
	// Which piece
	static const FKey Num[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five }; constexpr int32 Many = int32(EMazePiece::Count) - 1; int32 Pick = int32(Piece) - 1; for (int32 I = 0; I < Many; ++I) { if (Hit(Num[I])) { Pick = I; } } if (Hit(EKeys::Q) || Hit(EKeys::Gamepad_RightShoulder)) { Pick = (Pick + 1) % Many; } if (Hit(EKeys::Gamepad_LeftShoulder)) { Pick = (Pick + Many - 1) % Many; }
	if (Pick != int32(Piece) - 1) { Piece = EMazePiece(Pick + 1); bDown = false; if (AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>()) { G->Play2D(TEXT("SW_UI_Tick"), .5f); } }
	// Put down, take up
	const bool bW = Piece == EMazePiece::Wall || Piece == EMazePiece::Moving, bPut = Held2(EKeys::LeftMouseButton) || Held2(EKeys::Gamepad_FaceButton_Bottom), bTake = Held2(EKeys::RightMouseButton) || Held2(EKeys::Gamepad_FaceButton_Left);
	if (!bRub && (Hit(EKeys::LeftMouseButton) || Hit(EKeys::Gamepad_FaceButton_Bottom))) { const int32 Q = AMazeTable::SlotAt(Cur, bW); if (Q >= 0 && !AMazeTable::Locked(Q)) { if (Past.Num() > 150) { Past.RemoveAt(0, 50); } Past.AddDefaulted(); bLift = T->Shown(Q) == Piece; bDown = true; First = Q; const int32 X = Q < AMazeTable::Lines ? Q % AMazeTable::N : (Q - AMazeTable::Lines) / (AMazeTable::N + 1); Last = X; Do(Q, bLift ? EMazePiece::None : Piece); } }
	if (bDown && bPut) { Stroke(Prev, Cur); } if (!bPut) { bDown = false; }
	if (!bDown && (Hit(EKeys::RightMouseButton) || Hit(EKeys::Gamepad_FaceButton_Left))) { Past.AddDefaulted(); bRub = true; Rub(Cur, Cur); } if (bRub && bTake) { Rub(Prev, Cur); } if (!bTake) { bRub = false; }
	if (!bDown && !bRub && (Hit(EKeys::Z) || Hit(EKeys::Gamepad_DPad_Left))) { Undo(); }
	// Clearing the whole table takes a moment, so nobody does it by accident.
	if (!bDown && !bRub && (Held2(EKeys::R) || Held2(EKeys::Gamepad_DPad_Down))) { if (!bSwept) { SweepA += Dt / 1.1f; if (SweepA >= 1.f) { bSwept = true; SweepA = 0.f; Sweep(); } } } else { bSwept = false; SweepA = 0.f; }
	Prev = Cur; Flush(false); Ghost(Dt); Shoot(Dt, false);
}

// ---------------------------------------------------------------- on screen
namespace
{
	const FLinearColor MapInk(.90f, .89f, .85f), MapDim(.62f, .61f, .57f), MapOxide(.76f, .135f, .022f);
	FSlateFontInfo MapFace(bool bBold, int32 Size, int32 Spacing = 15)
	{
		static const TSharedPtr<const FCompositeFont> F[2] = { MakeShared<FStandaloneCompositeFont>(NAME_None, FPaths::ProjectContentDir() / TEXT("Maze/UI/MazeSans-Medium.ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad), MakeShared<FStandaloneCompositeFont>(NAME_None, FPaths::ProjectContentDir() / TEXT("Maze/UI/MazeSans-Bold.ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad) };
		FSlateFontInfo I(F[bBold], Size); I.LetterSpacing = Spacing; return I;
	}
}
int32 SMazeMapHud::OnPaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	const AMazeHand* H = Hand.Get(); const AMazePlayerController* P = H ? H->PC() : nullptr; if (!P || P->Screen != EMazeScreen::None || (!H->bOn && H->Prompt <= .001f)) { return Layer; }
	static const FSlateColorBrush White(FLinearColor::White);
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService(); const FVector2D Size = Geo.GetLocalSize();
	auto Box = [&](const FSlateBrush* B, FVector2D At, FVector2D S, const FLinearColor& C, int32 L) { FSlateDrawElement::MakeBox(Out, L, Geo.ToPaintGeometry(S, FSlateLayoutTransform(At)), B, ESlateDrawEffect::None, C); };
	auto Text = [&](const FString& T, const FSlateFontInfo& F, FVector2D At, const FLinearColor& C) { const FVector2D S = Measure->Measure(T, F); for (int32 K = 0; K < 2; ++K) { FSlateDrawElement::MakeText(Out, Layer + 3 + K, Geo.ToPaintGeometry(S, FSlateLayoutTransform(At + FVector2D(1 - K, 1 - K))), T, F, ESlateDrawEffect::None, K ? C : FLinearColor(0.f, 0.f, 0.f, .7f * C.A)); } return S; };
	auto Key = [&](const FString& T, FVector2D At, int32 Pt, float A) { const FSlateFontInfo F = MapFace(true, Pt, 30); const FVector2D S = Measure->Measure(T, F), B(FMath::Max(S.X + 20., S.Y + 6.), S.Y + 6.); Box(&White, At, B, FLinearColor(.75f, .74f, .70f, A * .8f), Layer + 1); Box(&White, At + FVector2D(1.5, 1.5), B - FVector2D(3., 3.), FLinearColor(.012f, .011f, .010f, A), Layer + 2); Text(T, F, At + (B - S) * .5, MapInk.CopyWithNewOpacity(A)); return B.X; };
	if (!H->bOn)
	{
		const float A = H->Prompt; const FString T = TEXT("Map the maze"); const FSlateFontInfo F = MapFace(false, 21); const double W = Measure->Measure(T, F).X + 50.; const FVector2D At(Size.X * .5 - W * .5, Size.Y * .66); const double K = Key(TEXT("E"), At, 19, A); Text(T, F, At + FVector2D(K + 12., 1.), MapInk.CopyWithNewOpacity(A)); return Layer + 5;
	}
	const float A = FMath::Clamp((H->OnFor - .2f) * 5.f, 0.f, 1.f); double Y = Size.Y * .5 - 300.; const double X = 46.;
	Box(&White, FVector2D(X - 26., Y - 22.), FVector2D(330., 578.), FLinearColor(.006f, .005f, .004f, A * .62f), Layer);
	static const TCHAR* Names[] = { TEXT("Wall"), TEXT("Wall that moves"), TEXT("Trail"), TEXT("Danger"), TEXT("Way out") };
	for (int32 I = 0; I < 5; ++I) { const bool bNow = int32(H->Piece) == I + 1; if (bNow) { Box(&White, FVector2D(X - 14., Y - 7.), FVector2D(300., 46.), MapOxide.CopyWithNewOpacity(A), Layer + 1); } Key(FString::FromInt(I + 1), FVector2D(X, Y), 19, A); Text(Names[I], MapFace(bNow, 23), FVector2D(X + 48., Y - 1.), (bNow ? MapInk : MapDim).CopyWithNewOpacity(A)); Y += 54.; }
	Y += 26.; static const TCHAR* Help[][2] = { { TEXT("LMB"), TEXT("Place, hold to lay a run") }, { TEXT("RMB"), TEXT("Take away") }, { TEXT("WHEEL"), TEXT("Look closer") }, { TEXT("Z"), TEXT("Undo") }, { TEXT("R"), TEXT("Hold to clear the table") }, { TEXT("E"), TEXT("Leave") } };
	for (int32 I = 0; I < 6; ++I) { const double K = Key(Help[I][0], FVector2D(X, Y), 14, A * .9f); Text(Help[I][1], MapFace(false, 16), FVector2D(X + K + 12., Y + 1.), MapDim.CopyWithNewOpacity(A)); if (I == 4 && H->SweepA > 0.f) { Box(&White, FVector2D(X, Y + 30.), FVector2D(240. * H->SweepA, 3.), MapOxide, Layer + 3); } Y += 40.; }
	if (const AMazeTable* T = AMazeTable::Get(H))
	{
		FVector2D S; if (P->ProjectWorldLocationToScreen(T->GetActorTransform().TransformPosition(FVector(H->Cur, 0.) + FVector(0.f, -185.f, 84.f)), S, true)) { S /= Geo.Scale; TArray<FVector2f> C; for (int32 I = 0; I <= 24; ++I) { const float Q = I * UE_TWO_PI / 24.f; C.Add(FVector2f(S) + 11.f * FVector2f(FMath::Cos(Q), FMath::Sin(Q))); } for (int32 K = 0; K < 2; ++K) { FSlateDrawElement::MakeLines(Out, Layer + 1 + K, Geo.ToPaintGeometry(), C, ESlateDrawEffect::None, (K ? (H->bOver ? MapOxide : MapInk) : FLinearColor(0.f, 0.f, 0.f, .8f)).CopyWithNewOpacity(A), true, K ? 2.f : 5.f); } Box(&White, S - FVector2D(1.5, 1.5), FVector2D(3., 3.), MapInk.CopyWithNewOpacity(A), Layer + 2); }
	}
	return Layer + 5;
}

// ---------------------------------------------------------------- automated check: run with -MazeTwig
bool UMazeTableTest::ShouldCreateSubsystem(UObject* Outer) const
{
#if !UE_BUILD_SHIPPING
	return FString(FCommandLine::Get()).Contains(TEXT("-MazeTwig"));
#else
	return false;
#endif
}
void UMazeTableTest::Key(const FKey& K, bool bDown) { if (APlayerController* P = GetWorld()->GetFirstPlayerController()) { P->InputKey(FInputKeyEventArgs::CreateSimulated(K, bDown ? IE_Pressed : IE_Released, bDown ? 1.f : 0.f)); } }
void UMazeTableTest::Check(const TCHAR* What, bool bOk, const FString& More) { Fails += !bOk; UE_LOG(LogMazeTable, Display, TEXT("HUT %s %s %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), What, *More); }
void UMazeTableTest::Shot(const TCHAR* Name) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("SelfTest/twig_") + Name + TEXT(".png"), true, false); }
void UMazeTableTest::Tick(float Dt) { Super::Tick(Dt); T += Dt; Sum += Dt; ++Frames; FString Role; if (FParse::Value(FCommandLine::Get(), TEXT("MazeTwigNet="), Role)) { Net(Dt); } else { Solo(Dt); } }
void UMazeTableTest::Solo(float Dt)
{
#if !UE_BUILD_SHIPPING
	UWorld* W = GetWorld(); AMazePlayerController* P = Cast<AMazePlayerController>(W->GetFirstPlayerController()); AMazeGameMode* GM = W->GetAuthGameMode<AMazeGameMode>(); AMazeCharacter* C = P ? Cast<AMazeCharacter>(P->GetPawn()) : nullptr; AMazeTable* B = AMazeTable::Get(W); AMazeHand* H = AMazeHand::Of(P); if (!C || !GM) { return; }
	auto Next = [&](int32 By = 1) { Step += By; T = 0.f; bShot = false; Sum = 0.; Frames = 0; }; auto At = [&](FVector L, float Yaw, float Pitch) { C->GetCharacterMovement()->StopMovementImmediately(); C->SetActorLocation(L, false, nullptr, ETeleportType::TeleportPhysics); P->SetControlRotation(FRotator(Pitch, Yaw, 0.f)); C->SetActorRotation(FRotator(0.f, Yaw, 0.f)); C->FaceNow(); };
	auto Look = [&](FVector From, FVector To, float Fov) { if (!Spy) { Spy = W->SpawnActor<ACameraActor>(); Spy->GetCameraComponent()->bConstrainAspectRatio = false; } Spy->GetCameraComponent()->SetFieldOfView(Fov); Spy->SetActorLocationAndRotation(From, (To - From).Rotation()); P->SetViewTarget(Spy); };
	auto Snap = [&](const TCHAR* N, float When) { if (!bShot && T > When) { bShot = true; Shot(N); UE_LOG(LogMazeTable, Display, TEXT("HUT fps %s %.0f"), N, Frames / FMath::Max(Sum, .001)); } }; auto Mid = [](int32 S) { float Y; return AMazeTable::Spot(S, Y); };
	const FVector O = HutAt; static TArray<uint8> Kept; static int32 Had = 0; static FVector Stood;
	switch (Step)
	{
	case 0: if (P->Screen == EMazeScreen::Main && T > 8.f) { Check(TEXT("hut_built"), B != nullptr); Check(TEXT("hand"), H != nullptr); if (!B || !H) { P->ConsoleCommand(TEXT("quit")); Next(1000); return; } GM->FirstShiftAt = 1.e6f; GM->AmbientEvery = 1.e6f; AMazeSky::ForceHour = 14.67f; P->Play(); Next(); } break;
	case 1: if (T > 6.f) { At(O + FVector(420.f, 700.f, 95.f), -90.f, 0.f); Look(O + FVector(-430.f, 720.f, 175.f), O + FVector(20.f, -60.f, 140.f), 62.f); Next(); } break;
	case 2: Snap(TEXT("01_outside"), 4.f); if (T > 4.6f)
		{
			FHitResult R; FCollisionQueryParams Q(NAME_None, false, C); const bool bWay = !W->SweepSingleByChannel(R, O + FVector(0.f, 900.f, 105.f), O + FVector(0.f, 0.f, 105.f), FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(50.f), Q); Check(TEXT("janitor_finds_the_door"), bWay, bWay ? TEXT("") : R.ImpactPoint.ToString());
			const bool bFit = !W->SweepSingleByChannel(R, O + FVector(0.f, 600.f, 106.f), O + FVector(0.f, -15.f, 106.f), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(52.f, 100.f), Q); Check(TEXT("janitor_fits"), bFit, bFit ? TEXT("") : R.ImpactPoint.ToString());
			Check(TEXT("walls_hide_you"), W->LineTraceSingleByChannel(R, O + FVector(-900.f, 0.f, 150.f), O + FVector(0.f, -40.f, 150.f), ECC_Camera, Q)); At(O + FVector(0.f, 330.f, 95.f), -90.f, -5.f); P->SetViewTarget(C); Next();
		} break;
	case 3: Snap(TEXT("02_doorway"), 3.f); if (T > 3.6f) { Check(TEXT("no_prompt_outside"), H->Prompt <= 0.f); Key(EKeys::W, true); Next(); } break;
	case 4: if (T > 1.6f) { Key(EKeys::W, false); Check(TEXT("walk_in_to_the_table"), C->GetActorLocation().Y < O.Y + 10.f && C->GetActorLocation().Y > O.Y - 60.f, C->GetActorLocation().ToString()); P->SetControlRotation(FRotator(-28.f, -90.f, 0.f)); Next(); } break;
	case 5: Snap(TEXT("03_table"), 1.8f); if (T > 2.4f) { Check(TEXT("prompt"), H->Prompt > .9f); Stood = C->GetActorLocation(); Key(EKeys::E, true); Next(); } break;
	case 6: if (T > .1f) { Key(EKeys::E, false); } if (T > 1.f) { Check(TEXT("lean_over"), H->bOn && P->GetViewTarget() == H->Cam); Key(EKeys::R, true); Next(); } break;	// start from an empty table
	case 7: if (T > 1.5f) { Key(EKeys::R, false); int32 Left = 0; for (int32 S = 0; S < AMazeTable::Total; ++S) { Left += B->Shown(S) != EMazePiece::None; } Check(TEXT("clear"), Left == 0, FString::FromInt(Left)); H->Past.Reset(); H->Cur = Mid(AMazeTable::WallX(5, 8)) + FVector2D(.6, -.9) * double(AMazeTable::Small); Next(); } break;
	case 8: if (T > .15f) { Key(EKeys::LeftMouseButton, true); Next(); } break;
	case 9: if (T > .15f) { Key(EKeys::LeftMouseButton, false); Check(TEXT("place"), B->Kept(AMazeTable::WallX(5, 8)) == EMazePiece::Wall && B->Count(EMazePiece::Wall) == 1); H->Cur = Mid(AMazeTable::WallX(3, 4)); Next(); } break;
	case 10: if (T > .1f && !bShot) { bShot = true; Key(EKeys::LeftMouseButton, true); T = .1f; } if (bShot) { const float A = (T - .2f) * 2.f; H->Cur = A < 1.f ? FMath::Lerp(Mid(AMazeTable::WallX(3, 4)), FVector2D(9. * AMazeTable::Cell - AMazeTable::Half, 4. * AMazeTable::Cell - AMazeTable::Half), FMath::Clamp(A, 0.f, 1.f)) : FMath::Lerp(FVector2D(9. * AMazeTable::Cell - AMazeTable::Half, 4. * AMazeTable::Cell - AMazeTable::Half), FVector2D(9. * AMazeTable::Cell - AMazeTable::Half, 9. * AMazeTable::Cell - AMazeTable::Half), FMath::Clamp(A - 1.f, 0.f, 1.f)); }
		if (T > 1.6f) { Key(EKeys::LeftMouseButton, false); int32 Ok = 0; for (int32 K = 3; K < 9; ++K) { Ok += B->Kept(AMazeTable::WallX(K, 4)) == EMazePiece::Wall; } for (int32 K = 4; K < 9; ++K) { Ok += B->Kept(AMazeTable::WallY(9, K)) == EMazePiece::Wall; } Check(TEXT("drag_round_a_corner"), Ok == 11 && B->Count(EMazePiece::Wall) == 12, FString::Printf(TEXT("%d of 11, %d down"), Ok, B->Count(EMazePiece::Wall))); Next(); } break;
	case 11: if (T > .1f) { Key(EKeys::Z, true); Next(); } break;
	case 12: if (T > .15f) { Key(EKeys::Z, false); Check(TEXT("undo_whole_run"), B->Count(EMazePiece::Wall) == 1, FString::FromInt(B->Count(EMazePiece::Wall))); H->Cur = Mid(AMazeTable::WallX(5, 8)); Next(); } break;
	case 13: if (T > .1f) { Key(EKeys::LeftMouseButton, true); Next(); } break;
	case 14: if (T > .1f) { Key(EKeys::LeftMouseButton, false); Check(TEXT("click_again_lifts"), B->Count(EMazePiece::Wall) == 0); H->Cur = Mid(AMazeTable::WallX(60, 60)); Next(); } break;
	case 15: if (T > .1f) { Key(EKeys::LeftMouseButton, true); Next(); } break;
	case 16: if (T > .1f) { Key(EKeys::LeftMouseButton, false); Check(TEXT("yard_is_fixed"), B->Count(EMazePiece::Wall) == 0); Had = 2; Next(); } break;
	case 17: { static const FKey K[] = { EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five }; const int32 I = Had - 2; if (T > .05f && T < .1f) { Key(K[I], true); } if (T > .15f && !bShot) { bShot = true; Key(K[I], false); H->Cur = Mid(I ? AMazeTable::CellSlot(20 + I * 2, 20) : AMazeTable::WallY(20, 20)); } if (T > .25f) { Key(EKeys::LeftMouseButton, true); Next(); } break; }
	case 18: if (T > .12f) { Key(EKeys::LeftMouseButton, false); Check(*FString::Printf(TEXT("piece_%d"), Had), B->Count(EMazePiece(Had)) == 1); if (++Had <= 5) { Next(-1); } else { H->Cur = Mid(AMazeTable::CellSlot(19, 20)); Next(); } } break;
	case 19: if (T > .1f && !bShot) { bShot = true; Key(EKeys::RightMouseButton, true); } if (T > .2f) { H->Cur = FMath::Lerp(Mid(AMazeTable::CellSlot(19, 20)), Mid(AMazeTable::CellSlot(28, 20)), FMath::Clamp((T - .2f) * 3.f, 0.f, 1.f)); } if (T > .8f) { Key(EKeys::RightMouseButton, false); int32 Left = 0; for (int32 S = 0; S < AMazeTable::Total; ++S) { Left += B->Kept(S) != EMazePiece::None; } Check(TEXT("rub_out"), Left == 0, FString::FromInt(Left)); Next(); } break;
	case 20:
		{
			// Lay out the real maze, walls that move as twigs, and see that the way through is a way through on the table too.
			TArray<uint32> M; AMazeExit* Ex = AMazeExit::Main(this); static TArray<FVector> In; In.Reset(); if (Ex) { for (const FVector& V : Ex->Route) { if (FMath::Max(FMath::Abs(V.X), FMath::Abs(V.Y)) > 73300.) { break; } In.Add(V); } } struct FWay { TArray<FVector> Route; } Way; Way.Route = In; const FWay* E = In.Num() ? &Way : nullptr; auto World = [](const FVector2D& Q) { return FVector(Q * double(AMazeTable::World), 300.); }; for (int32 S = 0; S < AMazeTable::Lines * 2; ++S) { if (AMazeTable::Locked(S)) { continue; } float Yaw; const FVector A = World(AMazeTable::Spot(S, Yaw)), D = FRotator(0.f, Yaw + 90.f, 0.f).Vector() * 330.f; FHitResult R; if (W->LineTraceSingleByChannel(R, A - D, A + D, ECC_Camera)) { M.Add(AMazeTable::Pack(S, Cast<AMazeMover>(R.GetActor()) ? EMazePiece::Moving : EMazePiece::Wall)); } }
			B->Apply(M); int32 Shut = 0, Steps = 0; for (int32 I = 3; E && I < E->Route.Num(); ++I) { const FVector2D U = (FVector2D(E->Route[I - 1]) + FVector2D(E->Route[I])) * .5 / double(AMazeTable::World); ++Steps; Shut += B->Kept(AMazeTable::SlotAt(U, true)) != EMazePiece::None; } Check(TEXT("table_matches_maze"), Steps > 30 && Shut == 0 && M.Num() > 700, FString::Printf(TEXT("%d pieces, %d of %d steps blocked"), M.Num(), Shut, Steps));
			M.Reset(); for (int32 I = 2; E && I < FMath::Min(26, E->Route.Num()); ++I) { M.Add(AMazeTable::Pack(AMazeTable::SlotAt(FVector2D(E->Route[I]) / double(AMazeTable::World), false), EMazePiece::Trail)); } M.Add(AMazeTable::Pack(AMazeTable::CellSlot(24, 9), EMazePiece::Danger)); M.Add(AMazeTable::Pack(AMazeTable::CellSlot(8, 21), EMazePiece::Danger)); if (E) { M.Add(AMazeTable::Pack(AMazeTable::SlotAt(FVector2D(E->Route.Last()) / double(AMazeTable::World), false), EMazePiece::Exit)); } B->Apply(M); H->Cur = FVector2D(31., 17.); Key(EKeys::One, true); Next();
		} break;
	case 21: if (T > .1f) { Key(EKeys::One, false); } Snap(TEXT("04_map"), 2.f); if (T > 2.6f) { B->Save(); Kept = B->Slots; for (uint8& V : B->Slots) { V = 0; } B->Load(); Check(TEXT("save_and_load"), B->Slots == Kept); H->Cur = FVector2D(9., -12.); for (int32 I = 0; I < 1; ++I) { Key(EKeys::MouseScrollUp, true); Key(EKeys::MouseScrollUp, false); } Next(); } break;
	case 22: if (!bShot && T < 1.f) { H->Zoom = .36f; } Snap(TEXT("05_close"), 2.f); if (T > 2.6f) { Key(EKeys::W, true); Next(); } break;
	case 23: if (T > .4f) { Key(EKeys::W, false); Check(TEXT("body_stays_put"), FVector::Dist(Stood, C->GetActorLocation()) < 2.f); H->Zoom = 1.f; AMazeSky::ForceHour = 0.f; Next(); } break;
	case 24: Snap(TEXT("06_map_night"), 5.f); if (T > 5.6f) { Key(EKeys::Escape, true); Next(); } break;
	case 25: if (T > .1f) { Key(EKeys::Escape, false); } if (T > .8f) { Check(TEXT("leave"), !H->bOn && P->GetViewTarget() == C && P->Screen == EMazeScreen::None); P->SetControlRotation(FRotator(-24.f, -90.f, 0.f)); Next(); } break;
	case 26: Snap(TEXT("07_table_night"), 3.f); if (T > 3.6f) { Key(EKeys::S, true); Next(); } break;
	case 27: if (T > 1.f) { Key(EKeys::S, false); Check(TEXT("walk_away"), FVector::Dist2D(Stood, C->GetActorLocation()) > 120.f); Look(O + FVector(-430.f, 720.f, 175.f), O + FVector(20.f, -60.f, 140.f), 62.f); Next(); } break;
	case 28: Snap(TEXT("08_outside_night"), 4.f); if (T > 4.6f) { AMazeSky::ForceHour = 14.67f; Look(O + FVector(-185.f, 95.f, 185.f), O + FVector(60.f, -200.f, 80.f), 84.f); At(O + FVector(165.f, -190.f, 95.f), 180.f, -30.f); Next(); } break;
	case 29: Snap(TEXT("09_inside"), 4.f); if (T > 4.6f) { P->SetViewTarget(C); At(O + FVector(158.f, -20.f, 95.f), 90.f, 0.f); Key(EKeys::S, true); Next(); } break;
	case 30: if (T > 1.2f) { Key(EKeys::S, false); AMazeJanitor* J = GM->GS()->Janitor; J->SetActorLocation(O + FVector(0.f, 1000.f, 102.f), false, nullptr, ETeleportType::TeleportPhysics); J->Prey = C; J->Go(EJanitor::Chase); Next(); } break;	// backed into the corner beside the table
	case 31: { const AMazeJanitor* J = GM->GS()->Janitor; const bool bGot = J->State == EJanitor::Kill; if (bGot || T > 14.f) { Check(TEXT("no_hiding_beside_the_table"), bGot, FString::Printf(TEXT("%.1f s, player %s janitor %s state %d"), T, *C->GetActorLocation().ToCompactString(), *J->GetActorLocation().ToCompactString(), int32(J->State))); UE_LOG(LogMazeTable, Display, TEXT("HUT DONE %d failed"), Fails); Next(); } break; }
	case 32: if (T > .8f) { P->ConsoleCommand(TEXT("quit")); Next(); } break;
	default: break;
	}
#endif
}
/** Two copies of the game: each lays a wall, both must end up with both. */
void UMazeTableTest::Net(float Dt)
{
#if !UE_BUILD_SHIPPING
	UWorld* W = GetWorld(); AMazePlayerController* P = Cast<AMazePlayerController>(W->GetFirstPlayerController()); AMazeGameState* G = W->GetGameState<AMazeGameState>(); UMazeNet* N = UMazeNet::Get(W); if (!P || !G || !N) { return; } static int32 S = 0; static double Began = FPlatformTime::Seconds(); const bool bHost = FString(FCommandLine::Get()).Contains(TEXT("MazeTwigNet=host")); auto Next = [&]() { ++S; T = 0.f; };
	if (FPlatformTime::Seconds() - Began > 150.) { Check(TEXT("net_time"), false, FString::FromInt(S)); P->ConsoleCommand(TEXT("quit")); return; }
	if (W->GetNetMode() == NM_Standalone) { if (S == 0 && T > (bHost ? 6.f : 22.f)) { S = 1; if (bHost) { N->Host(); } else { N->JoinAddress(TEXT("127.0.0.1")); } } return; } if (S < 2) { S = 2; T = 0.f; }
	AMazeCharacter* C = Cast<AMazeCharacter>(P->GetPawn()); AMazeTable* B = AMazeTable::Get(W); AMazeHand* H = AMazeHand::Of(P); const int32 Mine = bHost ? 6 : 24, Theirs = bHost ? 24 : 6;
	if (S == 2 && bHost && G->PlayerArray.Num() > 1 && T > 3.f && !bShot) { bShot = true; Shot(TEXT("net_lobby")); } if (S > 2 && S < 10) { bShot = false; }
	if (S == 2 && (!bHost || (G->PlayerArray.Num() > 1 && T > 5.f))) { if (bHost) { AMazeGameMode* GM = W->GetAuthGameMode<AMazeGameMode>(); GM->FirstShiftAt = GM->AmbientEvery = 1.e6f; P->Play(); } Next(); }
	else if (S == 3 && G->bRunning && G->RunTime > 7.f) { if (bHost) { float X = -60.f; for (TActorIterator<AMazeCharacter> It(W); It; ++It) { It->SetActorLocation(HutAt + FVector(X, -10.f, 95.f), false, nullptr, ETeleportType::TeleportPhysics); X += 120.f; } B->Apply([&] { TArray<uint32> M; for (int32 K = 0; K < AMazeTable::Total; ++K) { M.Add(AMazeTable::Pack(K, EMazePiece::None)); } return M; }()); } Next(); }
	else if (S == 4 && T > 3.f) { Check(TEXT("net_table"), B && H && C, FString::Printf(TEXT("%d %d"), B != nullptr, H != nullptr)); if (!B || !H) { P->ConsoleCommand(TEXT("quit")); return; } P->SetControlRotation(FRotator(-25.f, -90.f, 0.f)); Next(); }
	else if (S == 5 && T > .5f) { Key(EKeys::E, true); Next(); } else if (S == 6 && T > .5f) { Key(EKeys::E, false); Check(TEXT("net_lean_over"), H->bOn, C->GetActorLocation().ToString()); float Y; H->Cur = AMazeTable::Spot(AMazeTable::WallX(Mine, 10), Y); Next(); } else if (S == 7 && T > .2f) { Key(EKeys::LeftMouseButton, true); Next(); }
	else if (S == 8) { float Y; H->Cur = AMazeTable::Spot(AMazeTable::WallX(Mine, 10), Y) + FVector2D(FMath::Clamp(T * 20.f, 0.f, 13.f), 0.); if (T > 1.2f) { Key(EKeys::LeftMouseButton, false); Next(); } }
	else if (S == 9 && T > 5.f) { int32 A = 0, D = 0; for (int32 K = 0; K < 3; ++K) { A += B->Kept(AMazeTable::WallX(Mine + K, 10)) == EMazePiece::Wall; D += B->Kept(AMazeTable::WallX(Theirs + K, 10)) == EMazePiece::Wall; } Check(TEXT("net_both_see_both"), A == 3 && D == 3 && B->Count(EMazePiece::Wall) == 6, FString::Printf(TEXT("mine %d theirs %d all %d"), A, D, B->Count(EMazePiece::Wall))); Shot(bHost ? TEXT("net_host") : TEXT("net_join")); Next(); }
	else if (S == 10 && T > .2f && !bShot) { bShot = true; int32 M = 0, F = 0; for (TActorIterator<AMazeCharacter> It(W); It; ++It) { (It->bFemaleNow ? F : M)++; } Check(TEXT("net_one_man_one_woman"), M == 1 && F == 1 && C->bFemaleNow == !bHost, FString::Printf(TEXT("%d men %d women"), M, F)); }
	else if (S == 10 && T > (bHost ? 6.f : 2.f)) { UE_LOG(LogMazeTable, Display, TEXT("HUT DONE %d failed"), Fails); P->ConsoleCommand(TEXT("quit")); Next(); }
#endif
}
