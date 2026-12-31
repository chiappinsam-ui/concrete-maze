#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MazeSky.generated.h"
class UDirectionalLightComponent; class USkyLightComponent; class UStaticMeshComponent; class UMaterialParameterCollection; class APostProcessVolume;

/** Day and night. Reads the shared run clock, so everyone sees the same sky. Values in DefaultGame.ini. */
UCLASS(config = Game)
class CONCRETEMAZE_API AMazeSky : public AActor
{
	GENERATED_BODY()
public:
	AMazeSky();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	UPROPERTY(config) float DayMinutes = 9.f;	// 6:00 to 18:00
	UPROPERTY(config) float NightMinutes = 5.f;	// 18:00 to 6:00
	UPROPERTY(config) float StartHour = 14.67f;
	float Hour = 14.67f, Night = 0.f;
	/** Tests only: hold the clock here. */
	static float ForceHour;
private:
	float HourAt(float RunTime) const;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun; UPROPERTY() TObjectPtr<UDirectionalLightComponent> Moon; UPROPERTY() TObjectPtr<USkyLightComponent> Sky; UPROPERTY() TObjectPtr<UStaticMeshComponent> Dome; UPROPERTY() TObjectPtr<UMaterialParameterCollection> MPC; UPROPERTY() TObjectPtr<APostProcessVolume> Look;
	float SunPower = 7.5f, SkyPower = 3.3f, MinEV = -3.2f; FVector LastSun = FVector::ZeroVector;
};
