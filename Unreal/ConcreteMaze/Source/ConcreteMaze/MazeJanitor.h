#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "GameFramework/Character.h"
#include "MazeBody.h"
#include "MazeJanitor.generated.h"
class AMazeCharacter; class AMazeGameState; class UAudioComponent; class UPointLightComponent;

UENUM()
enum class EJanitor : uint8 { Away, Roam, Check, Scream, Chase, Search, Kill };

/** Blends his clips. The stride runs on ground covered, so hands and boots stay planted. */
UCLASS(Transient)
class CONCRETEMAZE_API UJanitorAnim : public UAnimInstance
{
	GENERATED_BODY()
public:
	virtual void NativeUpdateAnimation(float Dt) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FMazeAnimProxy(this); }
	EJanitor State = EJanitor::Roam; float Speed = 0.f, Phase = 0.f, Since = 0.f, Look = 0.f, RunA = 0.f;
	static float Stride(float RunA) { return FMath::Lerp(175.f, 430.f, RunA); }
private:
	enum { Idle, Walk, Run, Scream, Search, Kill, Count };
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> Clip; float W[Count] = {}, Clock = 0.f; bool bFirst = true;
};

/** The Janitor. Thinks on the host only: wanders the maze, listens and looks for people, runs them down. Everybody sees and hears him. */
UCLASS(config = Game)
class CONCRETEMAZE_API AMazeJanitor : public ACharacter
{
	GENERATED_BODY()
	friend class UMazeBigTest;
public:
	AMazeJanitor();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
	/** Out of the maze until the next run. */
	void PutAway();
	/** Hands are on this player. They can't move. */
	bool Holds(const AMazeCharacter* C) const { return State == EJanitor::Kill && Victim == C && C; }
	FVector Face() const;
	UPROPERTY(ReplicatedUsing = OnRep_State) EJanitor State = EJanitor::Away; UFUNCTION() void OnRep_State();
	UPROPERTY(Replicated) TObjectPtr<AMazeCharacter> Victim;
	/** Who he is after, or listening to. */
	UPROPERTY(Replicated) TObjectPtr<AMazeCharacter> Prey;
	float Since = 0.f;
	static constexpr float KillTime = 1.8f;
	UPROPERTY(config) float ArriveAfter = 30.f;	// seconds into a run
	/** Comes out after dark and is gone again by morning. */
	UPROPERTY(config) bool bNightOnly = true;
	UPROPERTY(config) float RoamSpeed = 200.f;
	UPROPERTY(config) float CheckSpeed = 300.f;
	UPROPERTY(config) float ChaseSpeed = 690.f;	// players walk at 480 and sprint at 760
	UPROPERTY(config) float ChaseTop = 742.f;
	/** How long he can keep that up before he has to let someone go. */
	UPROPERTY(config) float ChaseFor = 32.f;
	UPROPERTY(config) float SightRange = 4200.f;
	/** Test runs hold him in one state. */
	int32 Puppet = -1; void Go(EJanitor S);
	int32 Grabs = 0;
private:
	void Think(float Dt); void Appear(); void Steps(float Dt); AMazeGameState* Maze() const; float Calm = 0.f, Dawn = 0.f; bool Watched(float Near) const;
	// Getting about: the maze is 31 by 31 cells of 12 m, and which walls are open is checked as he goes, because they move.
	struct FWay { TArray<int32> From; TArray<int32> Steps; }; FWay Flood(int32 Start, int32 Far, int32 Stop = -1); bool Open(int32 A, int32 B); bool Clear(const FVector& A, const FVector& B, float R) const;
	int32 CellAt(const FVector& P) const; FVector Centre(int32 C) const; TMap<int64, TPair<uint8, float>> Edges; void Learn(); TArray<FVector> Node; TArray<TArray<int32>> Near_; TMap<FIntPoint, TArray<int32>> Bins;
	void Head(const FVector& To, float Speed, float Dt); void PickRoam(bool bAwayFrom); bool Sees(const AMazeCharacter* C, float& Dist) const;
	FVector Goal = FVector::ZeroVector, LastSeen = FVector::ZeroVector, LastVel = FVector::ZeroVector, Next = FVector::ZeroVector; float Lonely = 0.f, NextPlan = 0.f, SeenFor = 0.f, LostFor = 0.f, StuckFor = 0.f, Pause = 0.f, SinceFun = 0.f, NextEar = 0.f; int32 Looks = 0; TArray<int32> Been;
	float Phase = 0.f, NextMoan = 8.f, NextCrack = 4.f, HeartV = 0.f, ChaseV = 0.f; int32 LastHand = 0;
	UPROPERTY() TObjectPtr<UAudioComponent> Breath; UPROPERTY() TObjectPtr<UAudioComponent> Heart; UPROPERTY() TObjectPtr<UAudioComponent> Drums; UPROPERTY() TObjectPtr<UPointLightComponent> Eye;
};
