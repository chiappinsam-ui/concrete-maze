#include "MazeSky.h"
#include "MazeNet.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
float AMazeSky::ForceHour = -1.f;

AMazeSky::AMazeSky()
{
	PrimaryActorTick.bCanEverTick = true; SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon")); Moon->SetupAttachment(RootComponent); Moon->SetMobility(EComponentMobility::Movable); Moon->bAtmosphereSunLight = true; Moon->AtmosphereSunLightIndex = 1; Moon->ForwardShadingPriority = 1; Moon->SetIntensity(0.f); Moon->SetLightColor(FLinearColor(.50f, .66f, 1.f)); Moon->LightSourceAngle = 1.3f; Moon->VolumetricScatteringIntensity = 1.2f; Moon->SetVisibility(false);
	Dome = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Dome")); Dome->SetupAttachment(RootComponent); Dome->SetMobility(EComponentMobility::Movable); Dome->SetCollisionEnabled(ECollisionEnabled::NoCollision); Dome->SetCastShadow(false); Dome->bAffectDistanceFieldLighting = false; Dome->bAffectDynamicIndirectLighting = false; Dome->bVisibleInRayTracing = false; Dome->SetWorldScale3D(FVector(8000.f));
}
void AMazeSky::BeginPlay()
{
	Super::BeginPlay();
	for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It) { Sun = Cast<UDirectionalLightComponent>(It->GetLightComponent()); SunPower = Sun->Intensity; }
	for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It) { Sky = It->GetLightComponent(); SkyPower = Sky->Intensity; }
	for (TActorIterator<APostProcessVolume> It(GetWorld()); It; ++It) { Look = *It; MinEV = Look->Settings.AutoExposureMinBrightness; }
	MPC = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Maze/Materials/MPC_Sky.MPC_Sky"));
	Dome->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"))); Dome->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Maze/Materials/M_SkyDome.M_SkyDome")));
	Tick(0.f);
}
float AMazeSky::HourAt(float T) const
{
	const float D = FMath::Max(DayMinutes, .1f) * 60.f, N = FMath::Max(NightMinutes, .1f) * 60.f, H = FMath::Fmod(StartHour + 18.f, 24.f);	// hours past 6:00
	const float P = FMath::Fmod((H < 12.f ? H / 12.f * D : D + (H - 12.f) / 12.f * N) + T, D + N); return FMath::Fmod((P < D ? P / D * 12.f : 12.f + (P - D) / N * 12.f) + 6.f, 24.f);
}
void AMazeSky::Tick(float Dt)
{
	Super::Tick(Dt); if (!Sun) { return; }
	const AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>(); if (ForceHour >= 0.f) { Hour = ForceHour; } else if (G && G->bRunning) { Hour = HourAt(G->RunTime); } else if (!G || G->RunId == 0 || G->RunTime <= 0.f) { Hour = StartHour; }
	// A tilted circle that passes through the sun's place in the original lighting at 14:40.
	const float A = FMath::DegreesToRadians((Hour - 12.f) * 15.f), Az = FMath::DegreesToRadians(193.3f), Top = FMath::DegreesToRadians(58.f);
	const FVector Noon(FMath::Cos(Az) * FMath::Cos(Top), FMath::Sin(Az) * FMath::Cos(Top), FMath::Sin(Top)), West(-FMath::Sin(Az), FMath::Cos(Az), 0.f); const FVector ToSun = (Noon * FMath::Cos(A) + West * FMath::Sin(A)).GetSafeNormal();
	const float El = FMath::RadiansToDegrees(FMath::Asin(ToSun.Z)); Night = 1.f - FMath::SmoothStep(-9.f, 7.f, El);
	const float SunK = FMath::SmoothStep(-1.5f, 7.f, El), MoonK = 1.f - FMath::SmoothStep(-5.f, 5.f, El);
	// A sun that creeps every frame means every shadow in the maze is drawn again every frame. Small steps nobody can see cost a fiftieth of that.
	auto Turn = [](UDirectionalLightComponent* L, const FVector& D) { if ((L->GetForwardVector() | D.GetSafeNormal()) < FMath::Cos(FMath::DegreesToRadians(.06))) { L->SetWorldRotation(D.Rotation()); } };
	Turn(Sun, -ToSun); Sun->SetIntensity(SunPower * SunK); if (Sun->IsVisible() != (SunK > .001f)) { Sun->SetVisibility(SunK > .001f); }
	const FVector ToMoon = (-ToSun + FVector(0.f, 0.f, .95f)).GetSafeNormal(); Turn(Moon, -ToMoon); Moon->SetIntensity(.24f * MoonK); if (Moon->IsVisible() != (MoonK > .001f)) { Moon->SetVisibility(MoonK > .001f); }
	const int32 First = SunK > .02f ? 1 : 0; if (Sun->ForwardShadingPriority != First) { Sun->SetForwardShadingPriority(First); Moon->SetForwardShadingPriority(1 - First); }	// whichever lights the fog
	if (Sky) { Sky->SetIntensity(FMath::Lerp(SkyPower, 2.2f, Night)); }
	if (Look) { Look->Settings.AutoExposureMinBrightness = FMath::Lerp(MinEV, -1.9f, 1.f - FMath::SmoothStep(-16.f, -6.f, El)); }	// let the night actually be dark
	if (MPC) { if (UMaterialParameterCollectionInstance* M = GetWorld()->GetParameterCollectionInstance(MPC)) { M->SetScalarParameterValue(TEXT("Night"), Night); } }
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController()) { if (PC->PlayerCameraManager) { Dome->SetWorldLocation(PC->PlayerCameraManager->GetCameraLocation() * FVector(1.f, 1.f, 0.f)); } }
}
