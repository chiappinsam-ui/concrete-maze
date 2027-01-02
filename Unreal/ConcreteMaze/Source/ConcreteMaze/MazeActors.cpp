#include "MazeActors.h"
#include "MazeAmbience.h"
#include "MazeGame.h"
#include "MazeNet.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "PhysicsEngine/BodySetup.h"

AMazeMover::AMazeMover()
{
	PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.bStartWithTickEnabled = false; bReplicates = true; bAlwaysRelevant = true; NetDormancy = DORM_Initial; SetNetUpdateFrequency(10.f);
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body")); SetRootComponent(Body); Body->SetMobility(EComponentMobility::Movable); Body->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Steel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Steel")); Steel->SetupAttachment(Body); Steel->SetMobility(EComponentMobility::Movable); Steel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bolts = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Bolts")); Bolts->SetupAttachment(Body); Bolts->SetMobility(EComponentMobility::Movable); Bolts->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Paint = CreateDefaultSubobject<UDecalComponent>(TEXT("Paint")); Paint->SetupAttachment(Body); Paint->SetVisibility(false);
	Grind = CreateDefaultSubobject<UAudioComponent>(TEXT("Grind")); Grind->SetupAttachment(Body); Grind->bAutoActivate = false;
}
void AMazeMover::BeginPlay()
{
	Super::BeginPlay();
	if (AMazeGameState* GM = GetWorld()->GetGameState<AMazeGameState>()) { Grind->SetSound(GM->Snd(Kind == EMazeMoverKind::Door ? TEXT("SW_DoorGrind_Loop") : TEXT("SW_WallGrind_Loop"))); Grind->AttenuationSettings = GM->Atten(1); Grind->SetPitchMultiplier(FMath::FRandRange(.88f, 1.1f)); }
}
FVector AMazeMover::Foot() const { FVector P = GetActorLocation(); P.Z = 60.f; return P; }
void AMazeMover::Pose(float A, const FVector& Jitter)
{
	const float Yaw = FMath::Lerp(YawA, YawB, A);
	const FVector P = Kind == EMazeMoverKind::Swing ? Pivot + FRotator(0.f, Yaw, 0.f).Vector() * Reach : FMath::Lerp(LocA, LocB, A);
	SetActorLocationAndRotation(P + Jitter, FRotator(0.f, Yaw, 0.f));
}
void AMazeMover::Bolt(float Out) { if (Paint->IsVisible()) { Paint->SetHiddenInGame(Alpha > .93f); } if (BoltBack != 0.f) { Bolts->SetRelativeLocation(FVector(BoltBack * (1.f - FMath::SmoothStep(0.f, 1.f, Out)), 0.f, 0.f)); } }
void AMazeMover::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const { Super::GetLifetimeReplicatedProps(OutLifetimeProps); DOREPLIFETIME(AMazeMover, Order); }
AMazeGameState* AMazeMover::Maze() const { return GetWorld()->GetGameState<AMazeGameState>(); }
void AMazeMover::Go(float To, float InWait)
{
	AMazeGameState* GM = Maze(); if (!HasAuthority() || !GM) { return; }
	if (Target == To && Stage != 0) { return; }
	if (Stage == 0 && FMath::IsNearlyEqual(Alpha, To)) { return; }
	Order.From = Alpha; Order.To = To; Order.At = GM->Now() + InWait; Order.bGo = true; ++Order.N; FlushNetDormancy(); OnRep_Order();
}
void AMazeMover::ResetMover() { if (!HasAuthority()) { return; } const uint8 N = Order.N + 1; Order = FMazeOrder(); Order.N = N; FlushNetDormancy(); OnRep_Order(); }
void AMazeMover::OnRep_Order()
{
	if (!Order.bGo) { Stage = 0; Alpha = Target = From = 0.f; Grind->Stop(); SetActorTickEnabled(false); Pose(0.f, FVector::ZeroVector); Bolt(1.f); return; }
	From = Alpha = Order.From; Target = Order.To; Stage = 1; Pose(From, FVector::ZeroVector); SetActorTickEnabled(true);
}
void AMazeMover::Strain(float Amount)
{
	// Menu: the shut doors heave against their locks.
	if (Stage != 0) { return; }
	const FVector Dir = (LocB - LocA).GetSafeNormal(); SetActorLocation(LocA + Dir * (2.2f + 1.6f * FMath::Sin(GetWorld()->GetTimeSeconds() * 47.f + LocA.X)) * Amount);
	if (Amount > 0.f) { if (AMazeGameState* GM = GetWorld()->GetGameState<AMazeGameState>()) { GM->AddShake(Foot(), Amount * .5f); } Dust(GetWorld()->GetDeltaSeconds(), 5.f); }
}
void AMazeMover::Tick(float Dt)
{
	Super::Tick(Dt);
	AMazeGameState* GM = GetWorld()->GetGameState<AMazeGameState>(); if (!GM || Stage == 0) { return; }
	const APlayerController* PC = GetWorld()->GetFirstPlayerController(); FVector Me(1.e7f); FRotator MeR; if (PC) { PC->GetPlayerViewPoint(Me, MeR); } const float Dist = FVector::Dist2D(Me, GetActorLocation());
	// Where this move should be by now, by the shared clock.
	const float Since = float(GM->Now() - Order.At), D = FMath::Max(Duration, .1f) * FMath::Max(FMath::Abs(Target - From), .15f);
	const bool bNear = Dist < 7000.f; const float T = GetWorld()->GetTimeSeconds(); const FVector Along = GetActorForwardVector(), Up = FVector::UpVector;
	auto Shiver = [&](float Cm) { return bNear ? (Along * FMath::PerlinNoise1D(T * 31.f + LocA.X) + GetActorRightVector() * FMath::PerlinNoise1D(T * 27.f + LocA.Y + 40.f) * .8f + Up * FMath::PerlinNoise1D(T * 35.f + 90.f) * .6f) * Cm : FVector::ZeroVector; };
	if (Stage == 1)
	{
		if (Since < 0.f) { return; }
		if (Since > D + 1.2f) { Stage = 0; Alpha = Target; Pose(Alpha, FVector::ZeroVector); Bolt(Alpha < .01f ? 1.f : 0.f); SetActorTickEnabled(false); return; }	// joined after it finished
		if (Since > 1.4f) { Stage = 3; }	// joined partway
		else { Stage = 2; if (bLead && bNear) { GM->PlayAt(TEXT("SW_DoorUnlock"), Foot() + Up * 140.f, .9f, FMath::FRandRange(.85f, 1.05f), 1); GM->Slam(Foot(), .4f); } }
	}
	if (Stage == 2)
	{
		// The lock lets go: a sharp jolt, then it strains before it gives.
		const float J = FMath::Exp(-Since * 9.f) * 3.5f; Pose(From, Shiver(1.6f) + Along * J); GM->AddShake(Foot(), .45f + .4f * FMath::Exp(-Since * 5.f)); if (bNear) { Dust(Dt, 24.f); }
		if (From < .01f) { Bolt(1.f - Since / .6f); } if (Since > .7f) { Stage = 3; }
		return;
	}
	const float P = FMath::Clamp((Since - .7f) / D, 0.f, 1.f);
	Alpha = FMath::Lerp(From, Target, .22f * P + .78f * P * P);	// keeps gathering speed right up to the slam
	Pose(Alpha, Shiver(.9f)); Bolt(Target < From ? 1.f - Alpha / .05f : 0.f); GM->AddShake(Foot(), .55f + .45f * P);
	if (bNear) { Dust(Dt, 16.f + 18.f * P); if (!Grind->IsPlaying()) { Grind->FadeIn(.35f, 1.f, FMath::FRand() * 5.f); } Grind->SetVolumeMultiplier(FMath::Max(.001f, GM->FxVol() * (.65f + .35f * P))); Grind->SetWorldLocation(Foot() + Up * 100.f); }
	PushPlayers(Dt);
	if (P >= 1.f)
	{
		Stage = 0; Alpha = Target; Pose(Alpha, FVector::ZeroVector); SetActorTickEnabled(false); if (Grind->IsPlaying()) { Grind->FadeOut(.25f, 0.f); }
		if (bNear)
		{
			if (bLead) { GM->PlayAt(FMath::RandBool() ? TEXT("SW_WallStop_1") : TEXT("SW_WallStop_2"), Foot() + Up * 140.f, 1.f, FMath::FRandRange(.85f, 1.06f), 1); GM->Slam(Foot(), 1.f); }
			if (GM->Ambience) { const FBox Bx = Body->Bounds.GetBox(); for (int32 I = 0; I < 30; ++I) { GM->Ambience->Puff(FVector(FMath::FRandRange(Bx.Min.X, Bx.Max.X), FMath::FRandRange(Bx.Min.Y, Bx.Max.Y), FMath::FRandRange(10.f, 90.f)), FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), .15f) * 260.f, 230.f, .5f); } }
		}
	}
}
void AMazeMover::Dust(float Dt, float Rate)
{
	AMazeGameState* GM = GetWorld()->GetGameState<AMazeGameState>(); if (!GM || !GM->Ambience) { return; }
	const APlayerController* PC = GetWorld()->GetFirstPlayerController(); if (!PC) { return; } FVector Eye; FRotator R; PC->GetPlayerViewPoint(Eye, R); if (FVector::Dist2D(Eye, GetActorLocation()) > 3600.f) { return; }
	DustTimer += Dt * Rate; const FTransform X = GetActorTransform(); const FBox L = Body->GetStaticMesh() ? Body->GetStaticMesh()->GetBoundingBox() : FBox(FVector(-1.f), FVector(1.f));
	while (DustTimer > 1.f)
	{
		DustTimer -= 1.f; const float Side = FMath::RandBool() ? 1.f : -1.f; FVector P = X.TransformPosition(FVector(FMath::FRandRange(L.Min.X, L.Max.X), Side > 0 ? L.Max.Y : L.Min.Y, 0.f)); const FVector Out = X.TransformVectorNoScale(FVector(0.f, Side, 0.f));
		if (FMath::FRand() < .7f) { P.Z = FMath::FRandRange(4.f, 40.f); GM->Ambience->Puff(P + Out * 10.f, Out * FMath::FRandRange(30.f, 120.f) + FVector(0, 0, 25.f), 120.f, .38f); }
		else { P.Z = FMath::Min(X.GetLocation().Z + L.Max.Z * X.GetScale3D().Z, 3300.f) - FMath::FRandRange(0.f, 700.f); if (P.Z > 60.f) { GM->Ambience->Puff(P + Out * 12.f, Out * 15.f + FVector(0, 0, -230.f), 75.f, .32f); } }
	}
}
void AMazeMover::PushPlayers(float Dt) const
{
	if (!Body->GetStaticMesh()) { return; }
	// Never crush anyone, or carry them up on a rising wall: slide them out sideways, clear of the slab. The host moves everybody, each player also moves themselves so it feels immediate.
	const FVector Sc = GetActorScale3D(); FBox Box = Body->GetStaticMesh()->GetBoundingBox(); Box.Min *= Sc; Box.Max *= Sc; FTransform Here = GetActorTransform(); Here.SetScale3D(FVector::OneVector); const bool bRising = Kind == EMazeMoverKind::Sink && (Target > From ? LocB.Z > LocA.Z : LocA.Z > LocB.Z); if (Kind == EMazeMoverKind::Sink && !bRising) { return; }
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		ACharacter* Ch = *It; const AMazeCharacter* Pl = Cast<AMazeCharacter>(Ch); if ((Pl && Pl->bGone) || (!HasAuthority() && (!Pl || !Pl->IsLocallyControlled()))) { continue; }
		const FVector L = Here.InverseTransformPosition(Ch->GetActorLocation()); const float R = Ch->GetCapsuleComponent()->GetScaledCapsuleRadius() + 3.f;
		if (L.X < Box.Min.X - R || L.X > Box.Max.X + R || L.Y < Box.Min.Y - R || L.Y > Box.Max.Y + R || L.Z > Box.Max.Z + (bRising ? 260.f : 0.f)) { continue; }
		const float Side = L.Y >= 0.f ? 1.f : -1.f, Goal = Side > 0.f ? Box.Max.Y + R : Box.Min.Y - R, Step = FMath::Clamp(Goal - L.Y, -650.f * Dt, 650.f * Dt);
		Ch->AddActorWorldOffset(GetActorTransform().TransformVectorNoScale(FVector(0.f, Step, 0.f)), false);
	}
}

AMazeInstances::AMazeInstances() { Instances = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Instances")); SetRootComponent(Instances); Instances->SetMobility(EComponentMobility::Static); }
void AMazeInstances::Setup(UStaticMesh* Mesh, const TArray<FTransform>& Transforms, bool bCollide, bool bCastShadow, int32 CullDistance, bool bLighting)
{
	Modify(); Instances->Modify(); Instances->SetStaticMesh(Mesh); Instances->ClearInstances();
	Instances->SetCollisionProfileName(bCollide ? TEXT("BlockAll") : TEXT("NoCollision")); Instances->SetCastShadow(bCastShadow); Instances->SetCullDistances(CullDistance * 3 / 4, CullDistance); Instances->WorldPositionOffsetDisableDistance = 1800;
	Instances->bAffectDistanceFieldLighting = bLighting; Instances->bAffectDynamicIndirectLighting = bLighting; Instances->bVisibleInRayTracing = bLighting; Instances->SetCanEverAffectNavigation(false); Instances->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Static;
	// Big trees stand still. One swaying crown overhead means the shadows of the whole wood are drawn again every frame.
	const FString Nm = GetNameSafe(Mesh); Instances->SetEvaluateWorldPositionOffset(!Nm.Contains(TEXT("Oak")) && !Nm.Contains(TEXT("Beech")) && !Nm.Contains(TEXT("Pine")));
	Instances->AddInstances(Transforms, false, false);
}
void AMazeInstances::SetMeshBoxes(UStaticMesh* Mesh, const TArray<FBox>& Boxes)
{
#if WITH_EDITOR
	if (!Mesh) { return; }
	Mesh->Modify(); Mesh->CreateBodySetup(); UBodySetup* BS = Mesh->GetBodySetup(); BS->Modify(); BS->RemoveSimpleCollision();
	for (const FBox& X : Boxes) { FKBoxElem E; E.Center = X.GetCenter(); const FVector S = X.GetSize(); E.X = S.X; E.Y = S.Y; E.Z = S.Z; BS->AggGeom.BoxElems.Add(E); }
	BS->CollisionTraceFlag = CTF_UseDefault; BS->InvalidatePhysicsData(); BS->CreatePhysicsMeshes(); Mesh->MarkPackageDirty();
#endif
}
AMazeExit* AMazeExit::Main(const UObject* Ctx) { AMazeExit* Any = nullptr; if (const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr) { for (TActorIterator<AMazeExit> It(W); It; ++It) { if (It->Route.Num()) { return *It; } Any = *It; } } return Any; }
float AMazeFloor::At(const UObject* Ctx, const FVector& P)
{
	static TWeakObjectPtr<AMazeFloor> Last; const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr; if (!W) { return 0.f; } AMazeFloor* F = Last.Get(); if (!F || F->GetWorld() != W) { F = nullptr; for (TActorIterator<AMazeFloor> It(W); It; ++It) { F = *It; break; } Last = F; }
	if (!F || F->LandN < 2 || F->Land.Num() < F->LandN * F->LandN) { return 0.f; } const int32 N = F->LandN; const double Half = (N - 1) * .5, U = P.X / F->LandStep + Half, V = P.Y / F->LandStep + Half; if (U < 0. || V < 0. || U >= N - 1 || V >= N - 1) { return 0.f; }
	const int32 I = int32(U), J = int32(V); const float X = float(U - I), Y = float(V - J); const float* H = F->Land.GetData() + J * N + I; return FMath::Lerp(FMath::Lerp(H[0], H[1], X), FMath::Lerp(H[N], H[N + 1], X), Y);
}
bool AMazeFloor::Way(const UWorld* W, const FVector& A, const FVector& B, float High, float R, const FCollisionQueryParams& Q)
{
	FHitResult H; const FCollisionShape S = FCollisionShape::MakeSphere(R); constexpr double Yard = 25900.; auto In = [](const FVector& P) { return FMath::Abs(P.X) < Yard && FMath::Abs(P.Y) < Yard; };
	if (!In(A) && !In(B)) { return !W->SweepSingleByChannel(H, FVector(A.X, A.Y, High), FVector(B.X, B.Y, High), FQuat::Identity, ECC_Camera, S, Q); }
	const int32 N = FMath::Clamp(FMath::CeilToInt(FVector::Dist2D(A, B) / 260.), 1, 60); const float Up = FMath::Max(High, R * 1.35f + 22.f); auto Spot = [&](float T) { const FVector P = FMath::Lerp(A, B, T); return FVector(P.X, P.Y, At(W, P) + Up); };
	FVector Was = Spot(0.f); for (int32 K = 1; K <= N; ++K) { const FVector P = Spot(float(K) / N); if (W->SweepSingleByChannel(H, Was, P, FQuat::Identity, ECC_Camera, S, Q)) { return false; } Was = P; } return true;
}
AMazeFloor::AMazeFloor() { Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box")); SetRootComponent(Box); Box->SetMobility(EComponentMobility::Static); Box->SetCollisionProfileName(TEXT("BlockAll")); Box->SetBoxExtent(FVector(160000.f, 160000.f, 100.f)); }

AMazeExit::AMazeExit()
{
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box")); SetRootComponent(Box);
	Box->SetBoxExtent(FVector(500.f, 150.f, 300.f)); Box->SetCollisionProfileName(TEXT("OverlapOnlyPawn")); Box->SetGenerateOverlapEvents(true);
}
void AMazeExit::NotifyActorBeginOverlap(AActor* Other)
{
	Super::NotifyActorBeginOverlap(Other);
	if (AMazeCharacter* C = HasAuthority() ? Cast<AMazeCharacter>(Other) : nullptr) { if (AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>()) { GM->PlayerOut(C); } }
}
