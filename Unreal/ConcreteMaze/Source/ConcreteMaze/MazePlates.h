#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "MazePlates.generated.h"
class UInstancedStaticMeshComponent; class UStaticMesh; class AMazeCharacter; class UAudioComponent;

/** The last stretch: eight rings of tall steel plates, each turning on its own post. Rings work in pairs. When a pair swings shut, edge hooked over edge, whoever is between them is trapped.
 *  One plate always closes late. Everything runs off the shared clock, so every machine sees the same thing with nothing sent over the network. */
UCLASS(config = Game)
class CONCRETEMAZE_API AMazePlates : public AActor
{
	GENERATED_BODY()
public:
	AMazePlates();
	virtual void OnConstruction(const FTransform& T) override;
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	static constexpr int32 Rows = 8; static constexpr int32 Sectors = 84; static constexpr float R0 = 125800.f; static constexpr float Step = 1600.f;
	UPROPERTY(config) float OpenFor = 26.f;		// seconds the way stays open
	UPROPERTY(config) float TurnFor = 5.f;		// seconds to swing shut
	UPROPERTY(config) float LateBy = 5.f;		// then one last gap stays open this long
	UPROPERTY(config) float ShutFor = 20.f;		// sealed
	UPROPERTY(config) float DieAfter = 14.f;	// seconds sealed in before it is over
	float Cycle() const { return OpenFor + TurnFor + LateBy + 4.f + ShutFor + 4.f; }
	/** Between the two rings of a pair? Gives the pair and the sector. */
	static bool Between(const FVector& P, int32& Pair, int32& Sector);
	/** Seconds into this cell's cycle. */
	float Clock(int32 Pair, int32 Sector) const;
	float SealedAt() const { return OpenFor + TurnFor + LateBy + 4.f; }
	/** Time to walk through without being caught in it. */
	bool Good(const FVector& P, float Need) const;
	static AMazePlates* Get(const UObject* Ctx);
	void Build(bool bSolid);
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Cells;
private:
	static int32 Count(int32 Row) { return 16; }	// even, so the middle of a sector is always a gap
	static uint32 Hash(int32 A, int32 B, int32 C) { return FCrc::MemCrc32(&A, 4, FCrc::MemCrc32(&B, 4, FCrc::MemCrc32(&C, 4, 77))); }
	/** Plates stand in twos. Straight ones point along the way through and make a quarter turn to shut. The twos beside them stand across it and make a half turn the other way. The next row is the other way about. */
	static bool Straight(int32 Row, int32 I) { return ((I / 2 + Row) & 1) == 0; }
	float Shut(int32 Row, int32 Sector, int32 I, float T) const; void Pose(int32 Row, int32 Sector, float T, TArray<FTransform>& Out) const; void Push(ACharacter* C, float Dt) const;
	TArray<float> Last; UPROPERTY() TObjectPtr<UAudioComponent> Groan; TMap<TWeakObjectPtr<AMazeCharacter>, float> Stuck; int32 Warned = -1; float Rumble = 0.f;
	friend class UMazeBigTest;
};

/** -MazeBig: walks the whole map of the maze before and after the shift, photographs every kind of moving part, then gets itself trapped. */
UCLASS()
class CONCRETEMAZE_API UMazeBigTest : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type Ty) const override { return Ty == EWorldType::Game; }
	virtual void Tick(float Dt) override; virtual bool IsTickableWhenPaused() const override { return true; }
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UMazeBigTest, STATGROUP_Tickables); }
private:
	void Nav(const TCHAR* Name); void Hunt(float Dt); int32 S = 0, K = 0; float T = 0.f; double Sum = 0.; int32 N = 0;
};
