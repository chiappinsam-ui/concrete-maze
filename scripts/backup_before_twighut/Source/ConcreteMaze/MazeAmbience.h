#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MazeAmbience.generated.h"
class UInstancedStaticMeshComponent;

/** Dust kicked up by moving stone, loose grit that jumps when the floor shakes, and leaves on the wind. */
UCLASS()
class CONCRETEMAZE_API AMazeAmbience : public AActor
{
	GENERATED_BODY()
public:
	AMazeAmbience();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	void Puff(const FVector& Where, const FVector& Drift, float Size, float Strength = 1.f);
private:
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Dust;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Leaves;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Grit;
	struct FStone { FVector P = FVector::ZeroVector, V = FVector::ZeroVector, S = FVector::OneVector; FRotator R = FRotator::ZeroRotator, Spin = FRotator::ZeroRotator; bool bAir = false; };
	TArray<FStone> Stones; float ShedTimer = 0.f; bool bGritMoved = true; FVector GritAt = FVector(1.e9f);
	struct FPuff { FVector P = FVector::ZeroVector, V = FVector::ZeroVector; float Age = 99.f, Life = 1.f, Size = 0.f, Rot = 0.f, Strength = 0.f; };
	struct FLeaf { FVector P = FVector::ZeroVector; FRotator R = FRotator::ZeroRotator, Spin = FRotator::ZeroRotator; float Fall = 60.f, Phase = 0.f, Size = 1.f; };
	TArray<FPuff> Puffs; TArray<FLeaf> Drift; TArray<FTransform> Xf; int32 Next = 0; bool bPlaced = false;
};
