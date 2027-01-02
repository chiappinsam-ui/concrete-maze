#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "MazeGame.generated.h"
class UCameraComponent; class USoundBase; class USoundAttenuation; class UAudioComponent; class AMazeAmbience; class AMazeMover; class UMaterialParameterCollection; class SMazeMenu; class SMazeHUD; class UMazeAnim; class AMazeGameState; class AMazePlayerState; class AMazeCharacter; class USkeletalMeshComponent;

/** The rules, on the host only: starts runs, shifts the maze on a timer (values in DefaultGame.ini), decides who is out. */
UCLASS(config = Game)
class CONCRETEMAZE_API AMazeGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AMazeGameMode();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& Id, FString& Error) override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* PC) override;
	virtual void Logout(AController* Exiting) override;
	AMazeGameState* GS() const;
	void StartRun();
	void StopRun();
	/** Through the exit, or caught. */
	void PlayerOut(AMazeCharacter* C, bool bDead = false);
	UPROPERTY(config) bool bJanitor = true;
	void ForceShift();
	void PlaceForNow(AController* Who); void PlaceInLobby(AController* Who); void PlaceAtStart(AController* Who);
	UPROPERTY(config) float AmbientEvery = 9.f;	// average seconds between walls moving near a player
	UPROPERTY(config) float DoorOpenDelay = .7f;
	/** The four pairs round the field stand open by day. Hours on the clock; an hour of daylight is 45 seconds. */
	UPROPERTY(config) bool bDoorsShutAtNight = true; UPROPERTY(config) float DoorsWarn = 16.9f; UPROPERTY(config) float DoorsShut = 17.7f; UPROPERTY(config) float DoorsOpen = 6.3f;
	/** Tests hold the clock still and want the doors left alone, apart from the one that is about them. */
	static bool bTestDoors; bool bWarned = false; bool DoorsNight() const; void NightDoors();
	UPROPERTY(config) float FirstShiftAt = 60.f;
	UPROPERTY(config) float ShiftInterval = 75.f;
private:
	int32 SlotOf(AMazePlayerState* PS); void Put(AController* Who, const FVector& Where, const FRotator& Look); void CheckAllOut();
	float ShiftState = 0.f, NextShift = 0.f, NextAmbient = 5.f, CamYaw = 0.f; FVector CamAt = FVector::ZeroVector; bool bHaveCam = false, bAnyOut = false;
};

/** The player: a hazmat body you can see, walk, sprint, jump and crouch, first or third person. */
UCLASS()
class CONCRETEMAZE_API AMazeCharacter : public ACharacter
{
	GENERATED_BODY()
public:
	AMazeCharacter(const FObjectInitializer& Init);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
	/** Escaped: out of sight until the next run. */
	UPROPERTY(ReplicatedUsing = OnRep_Gone) bool bGone = false; UFUNCTION() void OnRep_Gone(); void SetGone(bool b);
	virtual void Tick(float Dt) override;
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void Landed(const FHitResult& Hit) override;
	void DoMove(const FVector2D& Axis, bool bSprint);
	UPROPERTY(VisibleAnywhere, Category = Maze) TObjectPtr<UCameraComponent> Camera;
	/** Same body without the head, only seen from inside it. */
	UPROPERTY(VisibleAnywhere, Category = Maze) TObjectPtr<USkeletalMeshComponent> Own;
	void SetBody(bool bFemale);
	void FaceNow() { BodyYaw = GetActorRotation().Yaw; }
	UMazeAnim* Anim() const;
	float ViewA = 0.f; bool bFemaleNow = false;
	/** The flashlight. Everyone sees it and its beam. */
	UPROPERTY(VisibleAnywhere, Category = Maze) TObjectPtr<class USpotLightComponent> Beam;
	UPROPERTY(VisibleAnywhere, Category = Maze) TObjectPtr<UStaticMeshComponent> Torch;
	UPROPERTY(VisibleAnywhere, Category = Maze) TObjectPtr<UStaticMeshComponent> TorchOwn;
	UPROPERTY(ReplicatedUsing = OnRep_Torch) bool bTorch = false; UFUNCTION() void OnRep_Torch(); UFUNCTION(Server, Reliable) void ServerTorch(bool b); void ToggleTorch();
	UPROPERTY(EditAnywhere, Category = Maze) float WalkSpeed = 480.f;
	UPROPERTY(EditAnywhere, Category = Maze) float SprintSpeed = 760.f;
	UPROPERTY(EditAnywhere, Category = Maze) float BackSpeed = 260.f;
	UPROPERTY(EditAnywhere, Category = Maze) float BackSprintSpeed = 380.f;	// half the forward sprint
	UPROPERTY(EditAnywhere, Category = Maze) float CrouchSpeed = 230.f;
	FVector LastSafe = FVector::ZeroVector;
	bool OnGrass() const;
	void Thud(float Strength) { DipVel -= 70.f * Strength; }
	bool bJumpHeld = false;
	/** The Janitor has hold of them. */
	bool Held() const;
private:
	void TickBody(float Dt, bool bGround, float Speed); void TickTorch(float Dt); float TorchA = 0.f, TorchWall = 0.f, TorchRun = 0.f, TorchPress = 9.f, BeamPower = 60.f; FRotator BeamRot = FRotator::ZeroRotator; float Phase = .3f, BodyYaw = 0.f, TurnA = 0.f, TurnPhase = 0.f, TuckL = 0.f, TuckR = 0.f, Pull = 0.f, Arm = 0.f, EyeStand = 78.f, Lean = 0.f; bool bTurning = false, bBodySet = false;
	float AirTime = 0.f, StepSmooth = 0.f, LastZ = 0.f; bool bWasGround = false; int32 StepIdx = 0; void Footstep(float Vol, float Pitch); void Sound(const TCHAR* Name, float Vol, float Pitch); FVector LastAt = FVector::ZeroVector; float FallVz = 0.f; bool bWasAir = false;
	float Eye = 72.f, BobAmt = 0.f, Dip = 0.f, DipVel = 0.f, SafeTimer = 0.f, Roll = 0.f, FovNow = 90.f; bool bSprinting = false, bTorchLit = false;
};

enum class EMazeScreen : uint8 { None, Main, Pause, Won, Lobby };

UCLASS()
class CONCRETEMAZE_API AMazePlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	AMazePlayerController();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void PlayerTick(float Dt) override;
	void ShowScreen(EMazeScreen Screen);
	void Play();
	/** Tell the host who this is. */
	void Hello();
	UFUNCTION(Server, Reliable, WithValidation) void ServerHello(const FString& Name, bool bF);
	UFUNCTION(Server, Reliable) void ServerRespawn();
	/** Voice, on its way from this player to the others. */
	UFUNCTION(Server, Unreliable) void ServerVoice(const TArray<uint8>& Data);
	UFUNCTION(Client, Unreliable) void ClientVoice(AMazePlayerState* From, const TArray<uint8>& Data);
	/** At the map table: from above, with the mouse. */
	void MapOpen(); void MapClose(); bool bMapping = false, bNearMap = false; float MapWipe = 0.f;
	UFUNCTION(Server, Reliable) void ServerMap(int16 Edge, bool bOn); UFUNCTION(Server, Reliable) void ServerMapWipe();
	void ShowOut(); void Watch(); EMazeScreen Lounge() const; AMazePlayerState* Me() const;
	struct FTag { FString Name; FVector2D P = FVector2D::ZeroVector; float A = 0.f, Talk = 0.f; }; TArray<FTag> Tags;
	bool bWatching = false; FString Watched;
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
	float VoiceRoom = 50.f; double VoiceAt = 0.;
	FRotator MenuRot; float MenuClock = 0.f; bool bCrouchToggled = false; float Falling = -1.f;
	friend class AMazeGameMode; void BotDone();
	void TickMap(float Dt); bool MapPoint(FVector& P) const; void MapStroke(int32 E, bool bOn); FVector2D MapAt = FVector2D::ZeroVector, MapTo = FVector2D::ZeroVector, MapCursor = FVector2D(-1., -1.); float MapZoom = 0.f, MapZoomTo = 0.f, MapFade = 0.f; int32 MapLast = -1; int8 MapBrush = -1; bool bWiped = false; void HutTest(float Dt); bool bHutTest = false; void VoiceTest(float Dt); bool bVoiceTest = false;
	void EnterRun(); void TickWatch(float Dt); void TickTags(); int32 SeenRun = 0, WatchIdx = 0; bool bSeenOut = false; UPROPERTY() TObjectPtr<AActor> SpecCam; FRotator WatchRot = FRotator(-14.f, 0.f, 0.f);
	class AMazeJanitor* HeldBy() const; bool bFading = false; void JanTest(float Dt); bool bJanTest = false; void GripTest(float Dt); bool bGripTest = false;
	void NetTest(float Dt); bool bNetTest = false; FString NetRole; int32 NetSeen = -1; bool bNetCrouch = false;
	void Perf(float Dt); bool bPerf = false; int32 PerfStep = 0, PerfSpot = 0; double PerfGpu = 0; float PerfWorst = 0.f, PerfBase = 0.f; bool bBotB = false;
	void Bot(float Dt); bool bBot = false; int32 BotIdx = 1, BotPhase = 0, BotFalls = 0; float BotStuck = 0.f; bool bBotJump = false; FVector2D BotAxis = FVector2D::ZeroVector; FVector2D Look = FVector2D::ZeroVector; FVector MenuLoc = FVector::ZeroVector;
	void SelfTest(float Dt); bool bSelfTest = false; void BodyTest(float Dt); bool bBodyTest = false; void SkyTest(float Dt); bool bSkyTest = false; TMap<FName, FVector> Plant; double SlideSum = 0; int32 SlideN = 0; float SlideMax = 0.f, HandMin = 0.f, HandMax = 0.f; int32 TestStep = -1; float TestClock = 0.f; FVector TestA; double FpsSum = 0; int32 FpsN = 0;
	void TestKey(const FKey& Key, bool bDown);
};
