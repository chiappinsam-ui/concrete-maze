#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Engine/NetSerialization.h"
#include "GameFramework/Character.h"
#include "Subsystems/WorldSubsystem.h"
#include "MazeSpider.generated.h"
class AMazeCharacter; class AMazeGameState; class UAudioComponent; class UPointLightComponent;

UENUM()
enum class ESpider : uint8 { Away, Roam, Listen, Stalk, Screech, Chase, Search, Kill, Hunt };

/** Takes the pose the spider worked out for itself and hands it to the mesh. */
USTRUCT()
struct FMazeSpiderProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()
	FMazeSpiderProxy() {}
	FMazeSpiderProxy(UAnimInstance* I) : FAnimInstanceProxy(I) {}
	virtual bool Evaluate(FPoseContext& Output) override;
	TArray<FTransform> Bones;	// in the mesh's own space, by mesh bone
};
UCLASS(Transient)
class CONCRETEMAZE_API UMazeSpiderAnim : public UAnimInstance
{
	GENERATED_BODY()
public:
	virtual void NativeUpdateAnimation(float Dt) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FMazeSpiderProxy(this); }
};

/** The mechanical spider. Hunts by sound, and by sight once something is in the open. Its own machinery deafens it while it moves, so it keeps stopping to listen. Lives up between the walls with a foot on either side, and comes down behind people.
 *  Thinks on the host only. Every machine places the feet, bends the legs and drives the hydraulics for itself. */
UCLASS(config = Game)
class CONCRETEMAZE_API AMazeSpider : public ACharacter
{
	GENERATED_BODY()
public:
	AMazeSpider();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
	static AMazeSpider* Get(const UObject* Ctx);
	void PutAway();
	void Go(ESpider S);
	/** Host: take to the nearest wall, or come off it. */
	bool Climb(float InHigh); void LetGo();
	UPROPERTY(ReplicatedUsing = OnRep_State) ESpider State = ESpider::Away; UFUNCTION() void OnRep_State();
	UPROPERTY(Replicated) TObjectPtr<AMazeCharacter> Victim;
	UPROPERTY(Replicated) TObjectPtr<AMazeCharacter> Prey;
	/** The wall it is on. */
	UPROPERTY(Replicated) bool bWall = false;
	UPROPERTY(Replicated) FVector_NetQuantizeNormal WallN = FVector(1.f, 0.f, 0.f);
	UPROPERTY(Replicated) float High = 600.f;

	// Any of these can be set in DefaultGame.ini under [/Script/ConcreteMaze.MazeSpider].
	UPROPERTY(config) bool bEnabled = true;
	UPROPERTY(config) bool bNightOnly = true;
	UPROPERTY(config) float ArriveAfter = 50.f;		// seconds into a run
	UPROPERTY(config) float RoamSpeed = 540.f;		// players walk at 480 and sprint at 760
	UPROPERTY(config) float StalkSpeed = 640.f;
	UPROPERTY(config) float ChaseSpeed = 1650.f;
	UPROPERTY(config) float ChaseTop = 2000.f;
	/** How long it plays with somebody before it finishes them, and how often it does not bother. */
	UPROPERTY(config) float HuntMin = 12.f;
	UPROPERTY(config) float HuntMax = 30.f;
	UPROPERTY(config) float KillAtOnce = .12f;
	UPROPERTY(config) float ChaseFor = 34.f;		// seconds before it gives up
	/** How big it is. 1 is six metres across. */
	UPROPERTY(config) float Size = 2.3f;
	/** How far it stands up on its legs, in hundredths of its size. */
	UPROPERTY(config) float Tall = 70.f;
	/** How far off it hears sprinting, walking and creeping while it is standing still to listen. Standing still yourself makes no sound at all. */
	UPROPERTY(config) float HearSprint = 5600.f;
	UPROPERTY(config) float HearWalk = 2600.f;
	UPROPERTY(config) float HearCreep = 480.f;
	/** What is left of its hearing while its own legs are going. */
	UPROPERTY(config) float Deafened = .8f;
	/** How far off it sees somebody, with their torch on and with it off, and the heights it likes to keep to. */
	UPROPERTY(config) float SeeLit = 5200.f;
	UPROPERTY(config) float SeeDark = 3300.f;
	UPROPERTY(config) float LowHang = 1200.f;
	UPROPERTY(config) float HighHang = 2400.f;

	/** Takes hold of someone. What follows is worked out from these four on every machine: where it lifts them, what it throws them into, and where they end up. */
	void Seize(AMazeCharacter* C);
	UPROPERTY(Replicated) FVector_NetQuantize Hold = FVector::ZeroVector; UPROPERTY(Replicated) FVector_NetQuantize Smash = FVector::ZeroVector; UPROPERTY(Replicated) FVector_NetQuantize Slump = FVector::ZeroVector; UPROPERTY(Replicated) FVector_NetQuantizeNormal HitN = FVector(1.f, 0.f, 0.f);
	/** Where it comes running from, and whether they went over the walls to get there. HitN points back the way it comes. */
	UPROPERTY(Replicated) FVector_NetQuantize RunFrom = FVector::ZeroVector; UPROPERTY(Replicated) bool bOver = false;
	float Lob() const { return float(FVector::Dist2D(Hold, Slump)); } float RunLen() const { return FMath::Max(330.f, float(FVector::Dist2D(RunFrom, Slump))); } float SlowFrom() const { return FMath::Min(RunLen(), 1700.f); } float LeapFrom() const { return FMath::Max(900.f, SlowFrom() - 650.f); }
	float ThrowAt() const { return .12f; } float HitAt() const { return ThrowAt() + (bOver ? 2.5f : FMath::Clamp(float(FVector::Dist2D(Hold, Smash)) / 2600.f, .3f, 1.f)); } float SlowAt() const { return HitAt() + FMath::Max(1.f, (RunLen() - SlowFrom()) / 2600.f); } float LeapAt() const { return SlowAt() + 5.2f; } float StabAt() const { return LeapAt() + .36f; } float KillFor() const { return StabAt() + 3.1f; }
	/** How far short of them it is by now: there in a rush, then slowly, a pause, and a spring. */ float Short(float T) const;
	FVector HeadP = FVector::ZeroVector; bool bWatchDeath = false; float StabMiss = -1.f;
	FVector Face() const; float Since = 0.f; int32 Grabs = 0; bool bPuppet = false;
	TArray<FTransform> Bones;
	/** For the automated check. */
	struct FStats { float FootMiss = 0.f, RamLong = 0.f, RamShort = 9.f; int32 Steps = 0, Ticks = 0, ClipBody = 0, ClipLeg = 0, HighUp = 0; float MaxFall = 0.f; } Stats;
	/** Just off the ground, or on its way down. It keeps still underneath itself until that is over. */ bool Climbing() const { return bWall ? ClimbS < (State == ESpider::Hunt ? 150.f : FMath::Min(High - 40.f, 480.f)) : ClimbS > 0.f && State != ESpider::Hunt && State != ESpider::Chase; } float Height() const { return ClimbS; } float Rolled() const { return FlatA; } float Space() const { return Room; } float Spread() const { return Wide; } int32 Holding() const { int32 N = 0; for (const FLeg& K : Legs) { N += !K.bAir; } return N; }
	/** Lies flat along one wall instead of bracing between two. */
	UPROPERTY(Replicated) bool bFlat = false; bool bSpans = false; FVector MidWas = FVector::ZeroVector;
private:
	AMazeGameState* Maze() const;
	// ---- killing
	void Death(float Dt); void DeathView(float Dt); void LetDrop(); float KillSink() const; UPROPERTY() TObjectPtr<AMazeCharacter> Dead; UPROPERTY() TObjectPtr<class ACameraActor> EyeCam; UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Hurt; FVector Eye0 = FVector::ZeroVector; FRotator CamR = FRotator::ZeroRotator; FQuat DeadQ = FQuat::Identity; FTransform Rel; FVector CamOff = FVector::ZeroVector; float CamRoll = 0.f, Fov0 = 90.f; int32 Beat = 0; bool bMyEyes = false, bFadeHeld = false;
	struct FDrop { FVector P, V; float R = 1.f, Age = 0.f; bool bDown = false; }; TArray<FDrop> Drops; float Spurt = 0.f; int32 NextDrop = 0; UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Gore; UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Puddle;
	// ---- thinking
	/** Its own sounds carry much further than anything else in the maze. */ void Say(const FString& Name, const FVector& Where, float Vol, float Pitch); class USoundAttenuation* Carry(); UPROPERTY() TObjectPtr<class USoundAttenuation> FarA; UPROPERTY() TObjectPtr<class UAudioComponent> Hydro; float HydroV = 0.f, LastRamAt = 0.f;
	void Think(float Dt); void Hunt(float Dt); int32 Passes = 0; float Tail = 1000.f, ActT = 0.f, HuntFor = 15.f, Still = 0.f, NextGrowl = 4.f, PurrV = 0.f, UpT = 0.f, FlatT = 0.f, Nearest = 9999.f; FVector HuntDir = FVector::ZeroVector; UPROPERTY() TObjectPtr<class UAudioComponent> Purr; void Appear(); bool Watched(float Near) const; AMazeCharacter* Hear(float& Loud) const; void PickRoam(bool bAwayFrom); void Head(const FVector& To, float Speed, float Dt); void TickWall(float Dt); bool WallAt(const FVector& P, const FVector& N, float H, FHitResult& Hit) const;
	struct FWay { TArray<int32> From, Steps; }; FWay Flood(int32 Start, int32 Far, int32 Stop = -1); bool Open(int32 A, int32 B); bool Clear(const FVector& A, const FVector& B, float R) const; int32 CellAt(const FVector& P) const; FVector Centre(int32 C) const; void Learn();
	TMap<int64, TPair<uint8, float>> Edges; TArray<FVector> Node; TArray<TArray<int32>> Near_; TMap<FIntPoint, TArray<int32>> Bins; TArray<int32> Been;
	FVector Goal = FVector::ZeroVector, Last = FVector::ZeroVector, LastVel = FVector::ZeroVector, Next = FVector::ZeroVector; float NextPlan = 0.f, NextListen = 5.f, NextEar = 0.f, NextClimb = 3.f, Calm = 0.f, Quiet = 0.f, StuckFor = 0.f, SinceFun = 0.f, Lonely = 0.f, Dawn = 0.f, WallGone = 0.f, NextSide = 0.f, NextFlat = 6.f, NextEye = 0.f, Stared = 0.f; UPROPERTY() TObjectPtr<AMazeCharacter> Spot; int32 LookLeft = 0, LastStep = 1;
	// ---- body, on every machine
	struct FLeg { bool bAir = false; FVector Nrm = FVector::UpVector; int32 B[6]; FVector J[7]; float Len[5], Elev[5], A[5], Yaw; FVector F; FTransform Rest[6]; FVector Foot, From, To, Round; float T, Dur, Look, Tuck = 0.f, Side = 900.f, Ahead = 900.f, Out = 120.f; bool bStep; FVector Tip, W[6]; };
	struct FRam { int32 Barrel, Rod, Sleeve[4]; int32 Leg, SegA, SegB, N; float E, Max; FTransform RB, RR; FVector DB, DR; };
	FLeg Legs[8]; TArray<FRam> Rams; TArray<FTransform> Ref; TArray<int32> Torso; int32 Abd = -1, Chel[2] = { -1, -1 }, Fang[2] = { -1, -1 }, Palp[2][3]; bool bRig = false;
	void Rig(); void Place(float Dt); void Feet(float Dt); void Solve(float Dt); bool Foothold(const FVector& Want, FVector& Out) const; void Noise(float Dt); bool Arm(int32 I, FLeg& K, float Dt); void Clip(); int32 Touch(const FLeg& K, FHitResult& H) const; bool Brace(const FVector& P, const FVector& V, float H) const; bool Bridge(const FVector& P, const FVector& V, float Far, float H) const; bool Grip(const FVector& Want, float Sx, float HipX, FVector& Out, FVector& N) const; bool Sees(const AMazeCharacter* C, float& D) const; bool Looks(const AMazeCharacter* C) const; void Bleed(float Dt);
	FVector BodyP = FVector::ZeroVector, BodyV = FVector::ZeroVector, WallOn = FVector::ZeroVector, Push = FVector::ZeroVector, HubW = FVector::ZeroVector, AbdW = FVector::ZeroVector; FQuat BodyQ = FQuat::Identity; float ClimbA = 0.f, ClimbS = 0.f, NextPush = 0.f, Bounce = 0.f, BounceV = 0.f, HeadYaw = 0.f, HeadTo = 0.f, NextHead = 0.f, TurnV = 0.f, Roll = 0.f, Lean = 0.f, WasV = 0.f, Sway = 0.f, NextTouch = 0.f, Squeeze = 0.f, FlatA = 0.f, Nose = 0.f, LastStepAt = 0.f, Sink = 0.f, Rear = 0.f, Jaw = 0.f, GaitT = 0.f, Half = .3f, Swing = 0.f, SwingV = 0.f; bool bPlaced = false; FVector Fwd = FVector(1.f, 0.f, 0.f);
	float Wide = .8f, Room = 500.f, NextRoom = 0.f; bool bStretch[8] = {}; float NextScrape = 5.f, NextHiss = 2.f, MotorV = 0.f, RageV = 0.f, HeartV = 0.f, DrumV = 0.f; bool bPinned = false;
	UPROPERTY() TObjectPtr<UAudioComponent> Motor; UPROPERTY() TObjectPtr<UAudioComponent> Rage; UPROPERTY() TObjectPtr<UAudioComponent> Heart; UPROPERTY() TObjectPtr<UAudioComponent> Drums; UPROPERTY() TObjectPtr<UPointLightComponent> Glow;
};

/** Brings the spider into every game. Keeps out of the automated runs unless they ask for it with -Spider. */
UCLASS()
class CONCRETEMAZE_API UMazeSpiderNest : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual bool DoesSupportWorldType(const EWorldType::Type T) const override { return T == EWorldType::Game || T == EWorldType::PIE; }
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual void Tick(float Dt) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UMazeSpiderNest, STATGROUP_Tickables); }
private:
	bool bDone = false; void Test(); int32 Run = 0, Step = 0, Frames = 0; float Clk = 0.f; double Sum = 0.;
};
