#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "MazeBuild.generated.h"
class AMazePack; class AMazeCharacter; class UStaticMeshComponent; class UBoxComponent;

/** What the hammer builds, in the order the wheel goes through them. Names, prices and shapes are in MazeBuild.cpp. */
enum class EMazeBuild : uint8 { Floor, Wall, Doorway, Window, Door, Stairs, Roof, Gable, LowWall, Steps, Count };
struct FMazePart { const TCHAR* Name; const TCHAR* Icon; int32 Planks; int32 Nails; };
CONCRETEMAZE_API const FMazePart& MazePartOf(uint8 Piece);

/** Where a piece is. A house is a grid of 3 m squares and 2.85 m storeys round the first floor that was put down. */
USTRUCT()
struct FMazeSlot
{
	GENERATED_BODY()
	UPROPERTY() FVector Org = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() int8 X = 0;
	UPROPERTY() int8 Y = 0;
	UPROPERTY() int8 Z = 0;
	/** 0 fills the square, 1 stands on its +Y side, 2 on its +X side. */
	UPROPERTY() uint8 Edge = 0;
	/** Quarter turns for what fills a square. On a side: bit 1 turns the outside round, bit 2 makes a gable rise the other way. */
	UPROPERTY() uint8 Turn = 0;
	UPROPERTY() uint8 Piece = 0;
	FTransform Frame() const { return FTransform(FRotator(0.f, Yaw, 0.f), Org); }
	/** In the frame of the house. */
	FTransform Local() const;
	FTransform World() const { return Local() * Frame(); }
	bool SameHouse(const FMazeSlot& B) const { return FVector::DistSquared(Org, B.Org) < 1.; }
};

/** One piece of a house. The host decides, everybody sees it. Solid for players, for him and for everything that looks. */
UCLASS()
class CONCRETEMAZE_API AMazeBuild : public AActor
{
	GENERATED_BODY()
public:
	AMazeBuild();
	virtual void BeginPlay() override; virtual void Tick(float Dt) override; virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
	UPROPERTY(Replicated) FMazeSlot Slot; UPROPERTY(ReplicatedUsing = OnRep_Open) bool bOpen = false; UFUNCTION() void OnRep_Open();
	EMazeBuild Piece() const { return EMazeBuild(Slot.Piece); }
	void Knock(float Amount); void Use();
	/** It comes apart, for everybody. Some of the planks can be used again. */
	void Fall(int32 Planks); UFUNCTION(NetMulticast, Reliable) void Fell();
	bool bGone = false; float Hurt = 0.f, Pushed = 0.f;
	static AMazeBuild* Seen(const AMazeCharacter* C, const FVector& From, const FVector& Dir, float Reach);
	/** Puts the right meshes on two components. */
	static void Wear(const FMazeSlot& S, UStaticMeshComponent* Main, UStaticMeshComponent* Under);
private:
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Main; UPROPERTY() TObjectPtr<UStaticMeshComponent> Under; UPROPERTY() TArray<TObjectPtr<UBoxComponent>> Solid; float OpenA = 0.f;
};

/** Where things may go, what holds them up, and what he does to a house that is in his way. */
UCLASS()
class CONCRETEMAZE_API UMazeBuilder : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual bool DoesSupportWorldType(const EWorldType::Type Kind) const override { return Kind == EWorldType::Game || Kind == EWorldType::PIE; }
	virtual void Tick(float Dt) override; virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UMazeBuilder, STATGROUP_Tickables); }
	typedef TMap<uint32, AMazeBuild*> FHouse; static uint32 Key(uint8 Group, int32 X, int32 Y, int32 Z, uint8 Edge); static uint8 Group(uint8 Piece); static uint32 Key(const FMazeSlot& S) { return Key(Group(S.Piece), S.X, S.Y, S.Z, S.Edge); }
	FHouse House(const FMazeSlot& Of) const;
	/** Is there something for it to stand on, and nothing in its place? */
	static bool Held(const FHouse& H, const FMazeSlot& S); static bool Room(const FHouse& H, const FMazeSlot& S);
	/** Everything else that could be wrong with a place. Empty if nothing is. */
	FString Wrong(const FMazeSlot& S, const AMazePack* By) const;
	/** Turns it the way anybody would want it. Flip is how often the player has turned it on from there. */
	static void Face(const FHouse& H, FMazeSlot& S, float LookYaw, uint8 Flip);
	bool Find(const AMazePack* By, uint8 Piece, uint8 Flip, const FVector& From, const FVector& Dir, FMazeSlot& Out, FString& Why) const;
	AMazeBuild* Put(const FMazeSlot& S); void Settle(const FMazeSlot& Of); bool Loose(AMazeBuild* B) const; int32 Count() const;
	void Ghost(const FMazeSlot* S);
	static constexpr float Cell = 300.f;
	static constexpr float Storey = 285.f;
	static constexpr float High = 270.f;
	static constexpr int32 Most = 600;
	static constexpr int32 Storeys = 4;
private:
	UPROPERTY() TObjectPtr<AActor> Shade; UPROPERTY() TObjectPtr<UStaticMeshComponent> ShadeA; UPROPERTY() TObjectPtr<UStaticMeshComponent> ShadeB; uint64 ShadeAt = 0; int32 Run = -1, Dressed = -1; float Push = 0.f;
};

/** -MazeBuild: puts up a house with the hammer, walks through it and takes it down again. */
UCLASS()
class CONCRETEMAZE_API UMazeBuildTest : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override; virtual bool DoesSupportWorldType(const EWorldType::Type Kind) const override { return Kind == EWorldType::Game; }
	virtual void Tick(float Dt) override; virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UMazeBuildTest, STATGROUP_Tickables); }
private:
	int32 Step = 0, Fails = 0, Sub = 0; float T = 0.f; bool bShot = false; FMazeSlot Home; void Net();
	UPROPERTY() TObjectPtr<AActor> Eye; UPROPERTY() TObjectPtr<AActor> Eye2;
};
