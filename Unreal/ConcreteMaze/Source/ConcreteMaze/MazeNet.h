#pragma once
#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Engine/EngineBaseTypes.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "MazeNet.generated.h"
class USoundBase; class USoundAttenuation; class UAudioComponent; class AMazeAmbience; class AMazeMover; class UMaterialParameterCollection; class FOnlineSessionSearch;

/** Hosting, finding and joining games. Lives as long as the program does. */
UCLASS()
class CONCRETEMAZE_API UMazeNet : public UGameInstance
{
	GENERATED_BODY()
public:
	virtual void Init() override;
	virtual void Shutdown() override;
	static UMazeNet* Get(const UObject* Ctx);
	static constexpr int32 MaxPlayers = 8;
	void Host();
	void Find();
	void JoinFound(int32 I);
	void JoinAddress(const FString& Address);
	/** Drop out of whatever game this is and go back to the main menu. */
	void Quit();
	static FString MyAddress();
	struct FFound { FString Name; int32 Players = 0; int32 Ping = 0; };
	TArray<FFound> Found; int32 FoundSerial = 0; bool bSearching = false, bBusy = false;
	/** Why the last game ended, shown once on the main menu. */
	FString Notice;
private:
	TSharedPtr<FOnlineSessionSearch> Search; bool bQuitting = false;
	void OnCreated(FName Name, bool bOk); void OnFound(bool bOk); void OnJoined(FName Name, int32 Result); void DropSession(); void OpenHost();
	void OnNetFail(UWorld* W, UNetDriver* D, ENetworkFailure::Type T, const FString& Error); void OnTravelFail(UWorld* W, ETravelFailure::Type T, const FString& Error);
};

/** One player's name, body and result, known to everybody. */
UCLASS()
class CONCRETEMAZE_API AMazePlayerState : public APlayerState
{
	GENERATED_BODY()
public:
	AMazePlayerState();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
	UPROPERTY(Replicated) bool bFemale = false;
	UPROPERTY(Replicated) bool bOut = false;	// not in the maze any more
	UPROPERTY(Replicated) bool bDead = false;	// because the Janitor got them
	UPROPERTY(Replicated) float OutTime = 0.f;
	UPROPERTY(Replicated) bool bNamed = false;	// false until they have said who they are
	int32 Slot = -1;
};

/** The maze as every machine sees and hears it: the clock, shaking, sound and dust. The rules live in AMazeGameMode, on the host only. */
UCLASS()
class CONCRETEMAZE_API AMazeGameState : public AGameStateBase
{
	GENERATED_BODY()
public:
	AMazeGameState();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	double Now() const { return GetServerWorldTimeSeconds(); }
	USoundBase* Snd(const TCHAR* Name);
	USoundAttenuation* Atten(int32 Range);	// 0 near, 1 carries across the maze
	void Play2D(const TCHAR* Name, float Vol = 1.f, float Pitch = 1.f);
	void PlayAt(const TCHAR* Name, const FVector& Where, float Vol, float Pitch, int32 Range);
	float FxVol() const; float AmbVol() const;
	/** The game steps back while somebody close enough to hear is talking. Inside is 0 out on the grass and 1 between the walls. */
	float Duck = 1.f, Inside = 0.f;
	/** Something heavy is moving here this frame. Drives the vibrating walls and floor, grit, dust and rattle. */
	void AddShake(const FVector& Where, float Strength);
	/** One hard impact. Felt as a single thud, not a camera shake. */
	void Slam(const FVector& Where, float Strength);
	float ShakeAt(const FVector& P) const;
	UFUNCTION(NetMulticast, Reliable) void Say(const FString& Text);
	/** Players in finishing order, then the ones still inside. */
	TArray<AMazePlayerState*> Ranking() const;
	UPROPERTY() TObjectPtr<AMazeAmbience> Ambience;
	UPROPERTY() TObjectPtr<class AMazeSky> Sky;
	UPROPERTY() TObjectPtr<class AMazeHut> Hut;
	UPROPERTY() TObjectPtr<class AMazeJanitor> Janitor;
	/** Something else has come into the maze. */
	UFUNCTION(NetMulticast, Reliable) void JanitorIn(); UFUNCTION(NetMulticast, Reliable) void DoorsSay(uint8 What);
	/** On the host: the doors round the field are shut for the night, and this place is behind them. */
	bool bSealed = false; bool Safe(const FVector& P) const { return bSealed && FMath::Max(FMath::Abs(P.X), FMath::Abs(P.Y)) < 26300.f; }
	UPROPERTY(Replicated) bool bRunning = false;
	UPROPERTY(Replicated) int32 RunId = 0;
	UPROPERTY(Replicated) double RunStart = 0.;
	UPROPERTY(ReplicatedUsing = OnRep_Shifts) int32 Shifts = 0; UFUNCTION() void OnRep_Shifts();
	float RunTime = 0.f, Rumble = 0.f, Strain = 0.f;
	UPROPERTY() TArray<TObjectPtr<AMazeMover>> Movers;
private:
	struct FShake { FVector P = FVector::ZeroVector; float S = 0.f; }; TArray<FShake> Pulses, Slams; FShake Live[3]; void UpdateShake(float Dt);
	float NextStrain = 3.f, NextDistant = 12.f, StrainClock = 9.f;
	UPROPERTY() TMap<FName, TObjectPtr<USoundBase>> Bank; UPROPERTY() TObjectPtr<USoundAttenuation> NearA; UPROPERTY() TObjectPtr<USoundAttenuation> FarA;
	UPROPERTY() TObjectPtr<UAudioComponent> Wind; UPROPERTY() TObjectPtr<UAudioComponent> Drone; UPROPERTY() TObjectPtr<UAudioComponent> Rattle; UPROPERTY() TObjectPtr<UMaterialParameterCollection> ShakeMPC;
};

/** Sprint and jump height go through the same predicted path as walking, so the host and the player always agree on them. */
UCLASS()
class CONCRETEMAZE_API UMazeMovement : public UCharacterMovementComponent
{
	GENERATED_BODY()
public:
	virtual float GetMaxSpeed() const override;
	virtual float GetGravityZ() const override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual class FNetworkPredictionData_Client* GetPredictionData_Client() const override;
	float Walk = 480.f, Fast = 760.f, Back = 260.f, FastBack = 380.f; bool bSprint = false, bHold = false, bBack = false;
	/** How often, and how far, the host had to put this player right. For the network test. */
	virtual void OnClientCorrectionReceived(class FNetworkPredictionData_Client_Character& Data, float Stamp, FVector Loc, FVector Vel, FMovementBaseInterfaceData* Base, FName Bone, bool bHasBase, bool bRelative, uint8 Mode, FVector Gravity) override;
	int32 Fixes = 0; mutable float FixMax = 0.f;
};
