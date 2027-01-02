#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "MazeThings.h"
#include "MazeCarry.h"
#include "MazeNoise.h"
#include "MazeLoot.generated.h"
class UStaticMeshComponent; class UPointLightComponent; class AMazePack; class AMazeCharacter; class AMazePlayerController; class AController;

/** One thing lying, standing or growing in the maze. The host decides everything, players only ask. Sleeps on the network until something happens to it. */
UCLASS()
class CONCRETEMAZE_API AMazeLoot : public AActor
{
	GENERATED_BODY()
public:
	AMazeLoot();
	virtual void BeginPlay() override; virtual void Tick(float Dt) override; virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
	/** Host only. Lean stands a tool against whatever is behind it. */
	static AMazeLoot* Put(UWorld* W, EMazeItem Item, const FVector& At, float Yaw, bool bWild = false, float Lean = 0.f, uint8 Left = 0, bool bOn = false);
	static AMazeLoot* Throw(UWorld* W, EMazeItem Item, const FVector& From, const FVector& Vel, AActor* By);
	/** What somebody is looking at, or could hit. */
	static AMazeLoot* Seen(const AMazeCharacter* C, const FVector& From, const FVector& Dir, float Reach);
	/** What a tap of E does here and what holding it does. Either can be empty. */
	void Prompt(const AMazePack* By, FString& Tap, FString& Hold) const;
	void Act(AMazePack* By, bool bTake); bool Strike(AMazePack* By, const FMazeThing& With, int32 Times); FBox Box() const; bool Growing() const; bool Standing() const;
	/** Host only: he staggers and loses his thread for a while. False if he is not there or has only just got over the last one. */
	static bool Stun(UWorld* W, float Seconds);
	UPROPERTY(ReplicatedUsing = OnRep_Look) EMazeItem Item = EMazeItem::None;
	UPROPERTY(ReplicatedUsing = OnRep_Look) bool bOn = false;	// lit, open or already searched
	UPROPERTY(Replicated) bool bRipe = true;
	UPROPERTY(Replicated) uint8 Left = 0;
	UPROPERTY(Replicated) double GrowFrom = 0.; UPROPERTY(Replicated) float GrowFor = 0.f;
	UPROPERTY(ReplicatedUsing = OnRep_Look) bool bArrow = false;
	UPROPERTY(Replicated) float LeanBack = 0.f; UPROPERTY(Replicated) bool bWildThing = false;
	UFUNCTION() void OnRep_Look() { Dress(); }
	/** What is done to it, for everybody to hear. Goes out by way of somebody's hands when it can, because those are still there after the thing is gone. */
	UFUNCTION(NetMulticast, Unreliable) void Fx(FVector_NetQuantize At, uint8 What, EMazeItem Of); void Hear(const AMazePack* By, const FVector& At, EMazeNoise What);
	/** Puts the right meshes on a set of four components: whole, or in parts when one of them moves, opens or burns. */
	static void Wear(EMazeItem I, bool bOn, UStaticMeshComponent* const* C); static float Glow(EMazeItem I, float& Height);
	UPROPERTY() TObjectPtr<UStaticMeshComponent> C[4]; UPROPERTY() TObjectPtr<UPointLightComponent> Light;
private:
	void Dress(); void Changed(); void Drop(EMazeItem I, int32 N); void Become(EMazeItem I); void Land(const FVector& At, const FVector& N);
	int32 Hurt = 0; float RipeIn = 0.f, Clock = 0.f, Gate = 0.f, Rested = -99.f, Gone = 0.f; FVector Fly = FVector::ZeroVector; bool bFlying = false; TWeakObjectPtr<AActor> Thrower;
	friend class UMazeThingsTest;
};

/** What one player is holding, for everybody to see. Bends their arm to it and swings it. */
UCLASS()
class CONCRETEMAZE_API AMazeHands : public AActor
{
	GENERATED_BODY()
public:
	AMazeHands();
	virtual void Tick(float Dt) override; virtual void EndPlay(const EEndPlayReason::Type Reason) override; virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
	UPROPERTY(Replicated) TObjectPtr<AMazeCharacter> Body; UPROPERTY(Replicated) EMazeItem Item = EMazeItem::None; UPROPERTY(Replicated) bool bLit = true;
	UPROPERTY(ReplicatedUsing = OnRep_Swings) uint8 Swings = 0; UFUNCTION() void OnRep_Swings();
	/** A sound for everybody. Not me: the owner has already heard it. */
	UFUNCTION(NetMulticast, Unreliable) void Hear(FVector_NetQuantize At, uint8 What, EMazeItem Of, bool bNotMe);
	/** The owner's own machine doesn't wait for the host to say what is in the hand. */
	EMazeItem Mine = EMazeItem::None; bool bMine = false;
	void Swing() { SwingT = 0.f; bStruck = false; bBack = !bBack; } bool Busy() const { return SwingT < 1.f || Up < .8f; } EMazeItem Showing() const { return Now; }
	float SwingT = 9.f; bool bStruck = true; float Length() const;
private:
	void Attach(AMazeCharacter* B, bool bLeft); void Pose(float Dt); void Seat(float Slide); void String(float Drawn, bool bArrow);
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Out[5]; UPROPERTY() TObjectPtr<UStaticMeshComponent> In[5]; UPROPERTY() TObjectPtr<UPointLightComponent> Light;
	EMazeItem Now = EMazeItem::None; bool bLeftNow = false, bFem = false, bLitNow = true, bOwn = false; float Up = 0.f, Wall = 0.f, Slid = 0.f; bool bBack = false; FMazeCarry How = {}; TWeakObjectPtr<AMazeCharacter> On; friend class UMazeThingsTest;
};

/** Fills the maze when a run starts, and looks after the Janitor while he is seeing stars. */
UCLASS(config = Game)
class CONCRETEMAZE_API UMazeLootMaster : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual bool DoesSupportWorldType(const EWorldType::Type Kind) const override { return Kind == EWorldType::Game || Kind == EWorldType::PIE; }
	virtual void Tick(float Dt) override; virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UMazeLootMaster, STATGROUP_Tickables); }
	/** 1 is about 260 things. 0 leaves the maze empty. In DefaultGame.ini under [/Script/ConcreteMaze.MazeLootMaster]. */
	UPROPERTY(config) float Plenty = 1.f;
	float StunLeft = 0.f, StunRest = 0.f; int32 Placed = 0, Asked = 0;
private:
	struct FWant { EMazeItem I; int32 Group; float Out; }; TArray<FWant> Want; TMap<int32, FTransform> Groups; int32 Run = -1; float Half = 0.f; FRandomStream R; void Plan(); bool Spot(float Radius, float High, FVector& At, float& Yaw, bool& bWall); bool Free(const FVector& At, float Radius, float High) const; FVector StartAt = FVector::ZeroVector; TArray<FVector> Taken, Trees;
};
