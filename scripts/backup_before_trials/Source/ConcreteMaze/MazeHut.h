#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/SaveGame.h"
#include "MazeHut.generated.h"
class UStaticMeshComponent; class UInstancedStaticMeshComponent; class UPointLightComponent;

UCLASS()
class CONCRETEMAZE_API UMazeMapSave : public USaveGame { GENERATED_BODY() public: UPROPERTY() TArray<int32> Bits; };

/** The hut in the glade. On its table is a slate of the whole maze, 31 by 31 squares, where players stand little stone walls. Everyone in the game shares the same map. */
UCLASS()
class CONCRETEMAZE_API AMazeHut : public AActor
{
	GENERATED_BODY()
public:
	AMazeHut();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
	static AMazeHut* Get(const UObject* Ctx);
	static constexpr int32 N = 31; static constexpr int32 Edges = 2 * 32 * 31; static constexpr float Cell = 6.4f; static constexpr float Half = N * Cell * .5f;
	/** Walls are numbered: first the ones between squares along X, then along Y. */
	static int32 EdgeAt(bool bAlongY, int32 I, int32 J) { return (bAlongY ? 32 * 31 : 0) + J * (bAlongY ? 31 : 32) + I; }
	/** Nearest wall to a spot on the board, -1 off it. Clear is how far the spot is from being between two walls, 0 to 1. */
	int32 Nearest(const FVector& World, float& Clear) const;
	FTransform EdgeAtWorld(int32 E, float Lift = 0.f) const;
	bool Has(int32 E) const { return Bits.IsValidIndex(E >> 5) && (uint32(Bits[E >> 5]) >> (E & 31) & 1u); }
	bool Fixed(int32 E) const { return Locked.Contains(E); }
	/** Shown at once here, and settled by the host. */
	void Predict(int32 E, bool bOn);
	/** Host only. */
	void Set(int32 E, bool bOn); void Wipe();
	int32 Count() const;
	FVector Board() const; bool Near(const FVector& Feet) const; bool Inside(const FVector& P) const;
	/** For somebody on foot: where to go next to get from here to there through the door. */
	FVector Via(const FVector& From, const FVector& To) const;
	void Ghost(int32 E, bool bShow);
	UPROPERTY(ReplicatedUsing = OnRep_Bits) TArray<int32> Bits; UFUNCTION() void OnRep_Bits();
private:
	void Draw(); void Put(int32 E, bool bOn, bool bSound); void Save(); void Flip(int32 E, bool bOn);
	TSet<int32> Locked; TMap<int32, TPair<int32, int32>> Placed; TSet<int32> Shown; TMap<int32, TPair<bool, double>> Mine; float SaveIn = -1.f; bool bKeep = false, bDrawn = false;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Body; UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Stones; UPROPERTY() TObjectPtr<UStaticMeshComponent> Held; UPROPERTY() TObjectPtr<UPointLightComponent> Lamp;
};
