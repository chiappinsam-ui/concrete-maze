#include "MazeAmbience.h"
#include "MazeGame.h"
#include "MazeNet.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
// Keep a drifting particle inside a box that follows the camera, in one step however far the camera jumped.
static double Around(double X, double Lo, double Hi) { const double N = Hi - Lo, R = FMath::Fmod(X - Lo, N); return FMath::IsFinite(R) ? Lo + (R < 0. ? R + N : R) : Lo; }

AMazeAmbience::AMazeAmbience()
{
	PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	auto Make = [this](const TCHAR* N) { UInstancedStaticMeshComponent* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(N); C->SetupAttachment(RootComponent); C->SetMobility(EComponentMobility::Movable); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->bNeverDistanceCull = true; C->SetCanEverAffectNavigation(false); return C; };
	Dust = Make(TEXT("Dust")); Dust->SetCastShadow(false); Leaves = Make(TEXT("Leaves")); Leaves->SetCastShadow(false); Grit = Make(TEXT("Grit")); Grit->SetCastShadow(false);
	for (UInstancedStaticMeshComponent* C : { Dust.Get(), Leaves.Get(), Grit.Get() }) { C->bAffectDistanceFieldLighting = false; C->bAffectDynamicIndirectLighting = false; C->bVisibleInRayTracing = false; }
}
void AMazeAmbience::BeginPlay()
{
	Super::BeginPlay();
	Dust->SetNumCustomDataFloats(1);
	Dust->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"))); Dust->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Maze/Materials/M_Dust.M_Dust")));
	Leaves->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Maze/Meshes/SM_Leaf.SM_Leaf")));
	Puffs.SetNum(280); Drift.SetNum(110); Stones.SetNum(240);
	Grit->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"))); Grit->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Maze/Materials/M_Grit.M_Grit")));
	for (FStone& S : Stones) { const float K = FMath::Pow(FMath::FRand(), 2.5f) * 1.9f + .5f; S.S = FVector(FMath::FRandRange(.7f, 1.3f), FMath::FRandRange(.6f, 1.f), FMath::FRandRange(.45f, .8f)) * K / 100.f; S.R = FRotator(FMath::FRandRange(-20.f, 20.f), FMath::FRand() * 360.f, FMath::FRandRange(-20.f, 20.f)); S.P = FVector(FMath::FRandRange(-900.f, 900.f), FMath::FRandRange(-900.f, 900.f), 0.f); }
	const FTransform Hidden(FRotator::ZeroRotator, FVector(0, 0, -5000), FVector(.001f));
	for (int32 I = 0; I < Puffs.Num(); ++I) { Dust->AddInstance(Hidden, true); }
	for (int32 I = 0; I < Stones.Num(); ++I) { Grit->AddInstance(Hidden, true); }
	for (FLeaf& L : Drift)
	{
		L.R = FMath::VRand().Rotation(); L.Spin = FRotator(FMath::FRandRange(-160.f, 160.f), FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-160.f, 160.f)); L.Fall = FMath::FRandRange(35.f, 85.f); L.Phase = FMath::FRand() * 6.28f; L.Size = FMath::FRandRange(.7f, 1.5f);
		Leaves->AddInstance(Hidden, true);
	}
}
void AMazeAmbience::Puff(const FVector& Where, const FVector& Vel, float Size, float Strength)
{
	if (!Puffs.Num()) { return; }
	FPuff& P = Puffs[Next]; Next = (Next + 1) % Puffs.Num();
	P.P = Where; P.V = Vel; P.Age = 0.f; P.Life = FMath::FRandRange(2.2f, 4.2f); P.Size = Size * FMath::FRandRange(1.f, 1.8f); P.Rot = FMath::FRand() * 360.f; P.Strength = Strength;
}
void AMazeAmbience::Tick(float Dt)
{
	Super::Tick(Dt);
	const APlayerController* PC = GetWorld()->GetFirstPlayerController(); if (!PC || !PC->PlayerCameraManager) { return; }
	const FVector Cam = PC->PlayerCameraManager->GetCameraLocation(); const float T = GetWorld()->GetTimeSeconds();
	Xf.Reset(Puffs.Num());
	for (int32 I = 0; I < Puffs.Num(); ++I)
	{
		FPuff& P = Puffs[I]; P.Age += Dt; const float A = P.Age / P.Life;
		if (A >= 1.f) { Xf.Emplace(FRotator::ZeroRotator, FVector(0, 0, -5000), FVector(.001f)); continue; }
		P.V *= FMath::Exp(-1.3f * Dt); P.P += (P.V + FVector(14.f, 6.f, 9.f)) * Dt;
		const FVector ToCam = (Cam - P.P).GetSafeNormal(); const FQuat Face = FRotationMatrix::MakeFromZX(ToCam, FVector::UpVector).ToQuat() * FQuat(FVector::UpVector, FMath::DegreesToRadians(P.Rot + P.Age * 9.f));
		Xf.Emplace(Face, P.P, FVector(P.Size * (.45f + 1.25f * FMath::Sqrt(A)) / 100.f));
		Dust->SetCustomDataValue(I, 0, P.Strength * 1.7f * FMath::Min(A * 9.f, 1.f) * FMath::Pow(1.f - A, 1.4f), false);
	}
	// Never with the third flag on: that throws the whole thing away and adds it to the scene again, every frame, and everything waits for it.
	Dust->BatchUpdateInstancesTransforms(0, Xf, true, false, true);
	Xf.Reset(Drift.Num()); const FVector Half(1100.f, 1100.f, 600.f); const float Gust = .55f + .45f * FMath::Sin(T * .31f) + .3f * FMath::Sin(T * .83f + 1.f);
	for (FLeaf& L : Drift)
	{
		if (!bPlaced) { L.P = Cam + FVector(FMath::FRandRange(-1.f, 1.f) * Half.X, FMath::FRandRange(-1.f, 1.f) * Half.Y, FMath::FRandRange(-1.f, 1.f) * Half.Z); }
		L.P += FVector(95.f * Gust + 45.f * FMath::Sin(T * 1.7f + L.Phase), 40.f * Gust + 45.f * FMath::Cos(T * 1.3f + L.Phase), -L.Fall * (1.f + .5f * FMath::Sin(T * 2.3f + L.Phase))) * Dt; L.R += L.Spin * Dt * (.5f + Gust);
		for (int32 K = 0; K < 3; ++K) { L.P[K] = Around(L.P[K], Cam[K] - Half[K], Cam[K] + Half[K]); }
		Xf.Emplace(L.R, L.P, FVector(L.Size));
	}
	// Loose grit: lies still until the floor shakes, then dances.
	const AMazeGameState* GM = GetWorld()->GetGameState<AMazeGameState>(); const float Amt = GM ? GM->Rumble : 0.f; bool bAny = FVector::DistSquared2D(GritAt, Cam) > 2500.f;
	if (GM && Amt > .04f)
	{
		bAny = true; ShedTimer += Dt * 26.f * Amt;
		while (ShedTimer > 1.f)
		{
			// Dust shaken loose from whatever walls are around the player.
			ShedTimer -= 1.f; const float A = FMath::FRand() * 2.f * PI; const FVector S0(Cam.X, Cam.Y, FMath::FRandRange(260.f, 1300.f)); FHitResult H;
			if (GetWorld()->LineTraceSingleByChannel(H, S0, S0 + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * 1700.f, ECC_Visibility)) { Puff(H.ImpactPoint + H.ImpactNormal * 9.f, H.ImpactNormal * 14.f + FVector(0, 0, -170.f), 48.f, .34f); }
		}
	}
	for (const FStone& S : Stones) { bAny |= S.bAir; }
	if (bAny || !bPlaced)
	{
		GritAt = Cam; Xf.Reset(Stones.Num());
		for (FStone& S : Stones)
		{
			for (int32 K = 0; K < 2; ++K) { S.P[K] = Around(S.P[K], Cam[K] - 900.f, Cam[K] + 900.f); }
			const float Here = GM ? GM->ShakeAt(S.P) : 0.f;
			if (!S.bAir && Here > .05f && FMath::FRand() < Dt * 26.f * Here) { S.bAir = true; const float K = FMath::Sqrt(Here) * FMath::FRandRange(.45f, 1.f); S.V = FVector(FMath::FRandRange(-22.f, 22.f), FMath::FRandRange(-22.f, 22.f), 95.f) * K; S.Spin = FRotator(FMath::FRandRange(-700.f, 700.f), FMath::FRandRange(-500.f, 500.f), FMath::FRandRange(-700.f, 700.f)); }
			if (S.bAir) { S.V.Z -= 980.f * Dt; S.P += S.V * Dt; S.R += S.Spin * Dt; if (S.P.Z <= 0.f) { S.P.Z = 0.f; if (S.V.Z < -45.f) { S.V.Z *= -.32f; S.V *= .7f; } else { S.bAir = false; } } }
			const bool bYard = FMath::Abs(S.P.X) < 25300.f && FMath::Abs(S.P.Y) < 25300.f; Xf.Emplace(S.R, bYard ? FVector(S.P.X, S.P.Y, -60.f) : S.P + FVector(0, 0, S.S.Z * 45.f + .6f), S.S);
		}
		Grit->BatchUpdateInstancesTransforms(0, Xf, true, false, false);
		Xf.Reset(Drift.Num()); for (const FLeaf& L : Drift) { Xf.Emplace(L.R, L.P, FVector(L.Size)); }
	}
	bPlaced = true; Leaves->BatchUpdateInstancesTransforms(0, Xf, true, false, false);
}
