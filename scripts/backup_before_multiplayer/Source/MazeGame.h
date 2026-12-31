#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "MazeGame.generated.h"
class UCameraComponent; class USoundBase; class USoundAttenuation; class UAudioComponent; class AMazeAmbience; class AMazeMover; class UMaterialParameterCollection; class SMazeMenu; class SMazeHUD; class UMazeAnim; class USkeletalMeshComponent;

/** Runs the round: opens the doors, then shifts the maze on a timer (values in DefaultGame.ini). */
UCLASS(config = Game)
class CONCRETEMAZE_API AMazeGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AMazeGameMode();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	USoundBase* Snd(const TCHAR* Name);
	USoundAttenuation* Atten(int32 Range);	// 0 near, 1 carries across the maze
	void Play2D(const TCHAR* Name, float Vol = 1.f, float Pitch = 1.f);
	void PlayAt(const TCHAR* Name, const FVector& Where, float Vol, float Pitch, int32 Range);
	float FxVol() const; float AmbVol() const;
	UPROPERTY() TObjectPtr<AMazeAmbience> Ambience;
	float Strain = 0.f;
	void StartRun();
	void StopRun();
	void PlayerEscaped();
	void ForceShift() { NextShift = RunTime; }
	/** Something heavy is moving here this frame. Drives the vibrating walls and floor, grit, dust and rattle. */
	void AddShake(const FVector& Where, float Strength);
	/** One hard impact. Felt as a single thud, not a camera shake. */
	void Slam(const FVector& Where, float Strength);
	float ShakeAt(const FVector& P) const;
	UPROPERTY(config) float AmbientEvery = 9.f;	// average seconds between walls moving near the player
	UPROPERTY(config) float DoorOpenDelay = .7f;
	UPROPERTY(config) float FirstShiftAt = 60.f;
	UPROPERTY(config) float ShiftInterval = 75.f;
	bool bRunning = false; float RunTime = 0.f; float ShiftState = 0.f; float Rumble = 0.f;
private:
	struct FShake { FVector P = FVector::ZeroVector; float S = 0.f; }; TArray<FShake> Now, Slams; FShake Live[3];
	UPROPERTY() TArray<TObjectPtr<AMazeMover>> Movers; UPROPERTY() TObjectPtr<UMaterialParameterCollection> ShakeMPC; UPROPERTY() TObjectPtr<UAudioComponent> Rattle; float NextAmbient = 5.f; void UpdateShake(float Dt);
	float NextShift = 0.f, NextStrain = 3.f, NextDistant = 12.f, StrainClock = 9.f;
	UPROPERTY() TMap<FName, TObjectPtr<USoundBase>> Bank; UPROPERTY() TObjectPtr<USoundAttenuation> Near; UPROPERTY() TObjectPtr<USoundAttenuation> Far;
	UPROPERTY() TObjectPtr<UAudioComponent> Wind; UPROPERTY() TObjectPtr<UAudioComponent> Drone;
};

/** The player: a hazmat body you can see, walk, sprint, jump and crouch, first or third person. */
UCLASS()
class CONCRETEMAZE_API AMazeCharacter : public ACharacter
{
	GENERATED_BODY()
public:
	AMazeCharacter();
	virtual void Tick(float Dt) override;
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void Landed(const FHitResult& Hit) override;
	void DoMove(const FVector2D& Axis, bool bSprint);
	UPROPERTY(VisibleAnywhere, Category = Maze) TObjectPtr<UCameraComponent> Camera;
	/** Same body without the head, only seen from inside it. */
	UPROPERTY(VisibleAnywhere, Category = Maze) TObjectPtr<USkeletalMeshComponent> Own;
	void SetBody(bool bFemale);
	/** Look at the body from outside, at the menu. */
	void Pose(const FVector& Where, float Yaw);
	void FaceNow() { BodyYaw = GetActorRotation().Yaw; }
	UMazeAnim* Anim() const;
	float ViewA = 0.f; bool bFemaleNow = false;
	UPROPERTY(EditAnywhere, Category = Maze) float WalkSpeed = 480.f;
	UPROPERTY(EditAnywhere, Category = Maze) float SprintSpeed = 760.f;
	UPROPERTY(EditAnywhere, Category = Maze) float CrouchSpeed = 230.f;
	FVector LastSafe = FVector::ZeroVector;
	bool OnGrass() const;
	void Thud(float Strength) { DipVel -= 70.f * Strength; }
	bool bJumpHeld = false;
private:
	void TickBody(float Dt, bool bGround, float Speed); float Phase = .3f, BodyYaw = 0.f, TurnA = 0.f, TurnPhase = 0.f, TuckL = 0.f, TuckR = 0.f, Pull = 0.f, Arm = 0.f, EyeStand = 78.f, Lean = 0.f; bool bTurning = false, bBodySet = false;
	float AirTime = 0.f, StepSmooth = 0.f, LastZ = 0.f; bool bWasGround = false; int32 StepIdx = 0; void Footstep(float Vol, float Pitch);
	float Eye = 72.f, BobAmt = 0.f, Dip = 0.f, DipVel = 0.f, SafeTimer = 0.f, Roll = 0.f, FovNow = 90.f; bool bSprinting = false;
};

enum class EMazeScreen : uint8 { None, Main, Pause, Won };

UCLASS()
class CONCRETEMAZE_API AMazePlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void PlayerTick(float Dt) override;
	void ShowScreen(EMazeScreen Screen);
	void Play();
	void Resume();
	void ToMainMenu();
	void Leave();
	void Message(const FString& Text, float Seconds);
	float HintLeft = 0.f, MsgAge = 9.f, Intro = -1.f;
	void Respawn();
	bool bPicking = false; float PickA = 0.f;
	void ShowOff();	// stand the chosen character in front of the menu camera
	EMazeScreen Screen = EMazeScreen::Main;
	FString Msg; float MsgLeft = 0.f; float WonTime = 0.f;
private:
	TSharedPtr<SMazeMenu> Menu; TSharedPtr<SMazeHUD> Hud;
	UPROPERTY() TObjectPtr<AActor> MenuCam;
	FRotator MenuRot; float MenuClock = 0.f; bool bCrouchToggled = false; float Falling = -1.f;
	friend class AMazeGameMode; void BotDone();
	void Perf(float Dt); bool bPerf = false; int32 PerfStep = 0, PerfSpot = 0; double PerfGpu = 0; float PerfWorst = 0.f, PerfBase = 0.f; bool bBotB = false;
	void Bot(float Dt); bool bBot = false; int32 BotIdx = 1, BotPhase = 0, BotFalls = 0; float BotStuck = 0.f; bool bBotJump = false; FVector2D BotAxis = FVector2D::ZeroVector; FVector2D Look = FVector2D::ZeroVector; FVector MenuLoc = FVector::ZeroVector;
	void SelfTest(float Dt); bool bSelfTest = false; void BodyTest(float Dt); bool bBodyTest = false; TMap<FName, FVector> Plant; double SlideSum = 0; int32 SlideN = 0; float SlideMax = 0.f, HandMin = 0.f, HandMax = 0.f; int32 TestStep = -1; float TestClock = 0.f; FVector TestA; double FpsSum = 0; int32 FpsN = 0;
	void TestKey(const FKey& Key, bool bDown);
};
