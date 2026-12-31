#include "MazeActors.h"
#include "MazeAmbience.h"
#include "MazeGame.h"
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
#include "PhysicsEngine/BodySetup.h"

AMazeMover::AMazeMover()
{
	PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.bStartWithTickEnabled = false;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body")); SetRootComponent(Body); Body->SetMobility(EComponentMobility::Movable); Body->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Steel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Steel")); Steel->SetupAttachment(Body); Steel->SetMobility(EComponentMobility::Movable); Steel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Paint = CreateDefaultSubobject<UDecalComponent>(TEXT("Paint")); Paint->SetupAttachment(Body); Paint->SetVisibility(false);
	Grind = CreateDefaultSubobject<UAudioComponent>(TEXT("Grind")); Grind->SetupAttachment(Body); Grind->bAutoActivate = false;
}
void AMazeMover::BeginPlay()
{
	Super::BeginPlay();
	if (AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>()) { Grind->SetSound(GM->Snd(Kind == EMazeMoverKind::Door ? TEXT("SW_DoorGrind_Loop") : TEXT("SW_WallGrind_Loop"))); Grind->AttenuationSettings = GM->Atten(1); Grind->SetPitchMultiplier(FMath::FRandRange(.88f, 1.1f)); }
}
FVector AMazeMover::Foot() const { FVector P = GetActorLocation(); P.Z = 60.f; return P; }
void AMazeMover::Pose(float A, const FVector& Jitter)
{
	const float Yaw = FMath::Lerp(YawA, YawB, A);
	const FVector P = Kind == EMazeMoverKind::Swing ? Pivot + FRotator(0.f, Yaw, 0.f).Vector() * 600.f : FMath::Lerp(LocA, LocB, A);
	SetActorLocationAndRotation(P + Jitter, FRotator(0.f, Yaw, 0.f));
}
void AMazeMover::Go(float To, float InWait)
{
	if (Target == To && Stage != 0) { return; }
	if (Stage == 0 && FMath::IsNearlyEqual(Alpha, To)) { return; }
	Target = To; From = Alpha; Clock = 0.f; Wait = InWait; Stage = 1; SetActorTickEnabled(true);
}
void AMazeMover::ResetMover() { Stage = 0; Alpha = Target = From = 0.f; Grind->Stop(); SetActorTickEnabled(false); Pose(0.f, FVector::ZeroVector); }
void AMazeMover::Strain(float Amount)
{
	// Menu: the shut doors heave against their locks.
	if (Stage != 0) { return; }
	const FVector Dir = (LocB - LocA).GetSafeNormal(); SetActorLocation(LocA + Dir * (2.2f + 1.6f * FMath::Sin(GetWorld()->GetTimeSeconds() * 47.f + LocA.X)) * Amount);
	if (Amount > 0.f) { if (AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>()) { GM->AddShake(Foot(), Amount * .5f); } Dust(GetWorld()->GetDeltaSeconds(), 5.f); }
}
void AMazeMover::Tick(float Dt)
{
	Super::Tick(Dt);
	AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>(); if (!GM || Stage == 0) { return; }
	Clock += Dt; const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0); const float Dist = Me ? FVector::Dist2D(Me->GetActorLocation(), GetActorLocation()) : 1.e6f;
	const bool bNear = Dist < 7000.f; const float T = GetWorld()->GetTimeSeconds(); const FVector Along = GetActorForwardVector(), Up = FVector::UpVector;
	auto Shiver = [&](float Cm) { return bNear ? (Along * FMath::PerlinNoise1D(T * 31.f + LocA.X) + GetActorRightVector() * FMath::PerlinNoise1D(T * 27.f + LocA.Y + 40.f) * .8f + Up * FMath::PerlinNoise1D(T * 35.f + 90.f) * .6f) * Cm : FVector::ZeroVector; };
	if (Stage == 1)
	{
		if (Clock < Wait) { return; }
		Stage = 2; Clock = 0.f;	if (bLead && bNear) { GM->PlayAt(TEXT("SW_DoorUnlock"), Foot() + Up * 140.f, .9f, FMath::FRandRange(.85f, 1.05f), 1); GM->Slam(Foot(), .4f); }
	}
	if (Stage == 2)
	{
		// The lock lets go: a sharp jolt, then it strains before it gives.
		const float J = FMath::Exp(-Clock * 9.f) * 3.5f; Pose(From, Shiver(1.6f) + Along * J); GM->AddShake(Foot(), .45f + .4f * FMath::Exp(-Clock * 5.f)); if (bNear) { Dust(Dt, 24.f); }
		if (Clock > .7f) { Stage = 3; Clock = 0.f; }
		return;
	}
	const float D = FMath::Max(Duration, .1f) * FMath::Max(FMath::Abs(Target - From), .15f), P = FMath::Clamp(Clock / D, 0.f, 1.f);
	Alpha = FMath::Lerp(From, Target, .22f * P + .78f * P * P);	// keeps gathering speed right up to the slam
	Pose(Alpha, Shiver(.9f)); GM->AddShake(Foot(), .55f + .45f * P);
	if (bNear) { Dust(Dt, 16.f + 18.f * P); if (!Grind->IsPlaying()) { Grind->FadeIn(.35f, 1.f, FMath::FRand() * 5.f); } Grind->SetVolumeMultiplier(FMath::Max(.001f, GM->FxVol() * (.65f + .35f * P))); Grind->SetWorldLocation(Foot() + Up * 100.f); }
	PushPlayer(Dt);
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
	AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>(); if (!GM || !GM->Ambience) { return; }
	const APlayerController* PC = GetWorld()->GetFirstPlayerController(); FVector Eye; FRotator R; PC->GetPlayerViewPoint(Eye, R); if (FVector::Dist2D(Eye, GetActorLocation()) > 3600.f) { return; }
	DustTimer += Dt * Rate; const FTransform X = GetActorTransform(); const FBox L = Body->GetStaticMesh() ? Body->GetStaticMesh()->GetBoundingBox() : FBox(FVector(-1.f), FVector(1.f));
	while (DustTimer > 1.f)
	{
		DustTimer -= 1.f; const float Side = FMath::RandBool() ? 1.f : -1.f; FVector P = X.TransformPosition(FVector(FMath::FRandRange(L.Min.X, L.Max.X), Side > 0 ? L.Max.Y : L.Min.Y, 0.f)); const FVector Out = X.TransformVectorNoScale(FVector(0.f, Side, 0.f));
		if (FMath::FRand() < .7f) { P.Z = FMath::FRandRange(4.f, 40.f); GM->Ambience->Puff(P + Out * 10.f, Out * FMath::FRandRange(30.f, 120.f) + FVector(0, 0, 25.f), 120.f, .38f); }
		else { P.Z = FMath::Min(X.GetLocation().Z + L.Max.Z, 2200.f) - FMath::FRandRange(0.f, 700.f); if (P.Z > 60.f) { GM->Ambience->Puff(P + Out * 12.f, Out * 15.f + FVector(0, 0, -230.f), 75.f, .32f); } }
	}
}
void AMazeMover::PushPlayer(float Dt) const
{
	ACharacter* Ch = UGameplayStatics::GetPlayerCharacter(this, 0); if (!Ch || !Body->GetStaticMesh()) { return; }
	// Never crush the player, or carry them up on a rising wall: slide them out sideways, clear of the slab.
	const FBox Box = Body->GetStaticMesh()->GetBoundingBox(); const FVector L = GetActorTransform().InverseTransformPosition(Ch->GetActorLocation()); const float R = Ch->GetCapsuleComponent()->GetScaledCapsuleRadius() + 3.f;
	const bool bRising = Kind == EMazeMoverKind::Sink && (Target > From ? LocB.Z > LocA.Z : LocA.Z > LocB.Z);
	if (L.X < Box.Min.X - R || L.X > Box.Max.X + R || L.Y < Box.Min.Y - R || L.Y > Box.Max.Y + R || L.Z > Box.Max.Z + (bRising ? 260.f : 0.f)) { return; }
	if (Kind == EMazeMoverKind::Sink && !bRising) { return; }
	const float Side = L.Y >= 0.f ? 1.f : -1.f, Goal = Side > 0.f ? Box.Max.Y + R : Box.Min.Y - R, Step = FMath::Clamp(Goal - L.Y, -650.f * Dt, 650.f * Dt);
	Ch->AddActorWorldOffset(GetActorTransform().TransformVectorNoScale(FVector(0.f, Step, 0.f)), false);
}

AMazeInstances::AMazeInstances() { Instances = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Instances")); SetRootComponent(Instances); Instances->SetMobility(EComponentMobility::Static); }
void AMazeInstances::Setup(UStaticMesh* Mesh, const TArray<FTransform>& Transforms, bool bCollide, bool bCastShadow, int32 CullDistance, bool bLighting)
{
	Modify(); Instances->Modify(); Instances->SetStaticMesh(Mesh); Instances->ClearInstances();
	Instances->SetCollisionProfileName(bCollide ? TEXT("BlockAll") : TEXT("NoCollision")); Instances->SetCastShadow(bCastShadow); Instances->SetCullDistances(CullDistance * 3 / 4, CullDistance); Instances->WorldPositionOffsetDisableDistance = 1800;
	Instances->bAffectDistanceFieldLighting = bLighting; Instances->bAffectDynamicIndirectLighting = bLighting; Instances->bVisibleInRayTracing = bLighting; Instances->SetCanEverAffectNavigation(false);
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
AMazeFloor::AMazeFloor() { Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box")); SetRootComponent(Box); Box->SetMobility(EComponentMobility::Static); Box->SetCollisionProfileName(TEXT("BlockAll")); Box->SetBoxExtent(FVector(30000.f, 30000.f, 100.f)); }

AMazeExit::AMazeExit()
{
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box")); SetRootComponent(Box);
	Box->SetBoxExtent(FVector(500.f, 150.f, 300.f)); Box->SetCollisionProfileName(TEXT("OverlapOnlyPawn")); Box->SetGenerateOverlapEvents(true);
}
void AMazeExit::NotifyActorBeginOverlap(AActor* Other)
{
	Super::NotifyActorBeginOverlap(Other);
	if (Other && Other == UGameplayStatics::GetPlayerCharacter(this, 0)) { if (AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>()) { GM->PlayerEscaped(); } }
}
