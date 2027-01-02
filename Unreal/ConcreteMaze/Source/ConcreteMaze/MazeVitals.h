#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "MazeThings.h"
#include "MazeBuild.h"
#include "MazeVitals.generated.h"
class AMazePlayerController; class AMazeCharacter; class AMazeHands; class AMazeLoot; class UStaticMeshComponent; class SMazeVitals; class SMazePack;

/** One player's health, hunger, thirst and pack. The host decides, the owner sees. Belongs to their controller and looks after its own widgets, so nothing else has to know about it.
 *  To hand somebody something from anywhere on the host:  AMazePack::Give(Controller, EMazeItem::Water);   To hurt them:  AMazePack::Hurt(Controller, 20.f); */
UCLASS(config = Game)
class CONCRETEMAZE_API AMazePack : public AActor
{
	GENERATED_BODY()
public:
	/** The first four are the quick slots, keys 1 to 4. */
	static constexpr int32 Quick = 4; static constexpr int32 Cells = 16;
	enum EVital { Health, Food, Water, Vitals };
	AMazePack();
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
	static AMazePack* Of(const AController* Who);
	/** Host only. Returns how many did not fit. */
	static int32 Give(AController* Who, EMazeItem Item, int32 Many = 1, uint8 Left = 0);
	/** Host only. */
	static void Hurt(AController* Who, float Amount);

	// Balance. Any of these can be set in DefaultGame.ini under [/Script/ConcreteMaze.MazePack].
	UPROPERTY(config) float FoodMinutes = 26.f;		// full to empty, walking
	UPROPERTY(config) float WaterMinutes = 18.f;
	UPROPERTY(config) float SprintCost = 1.8f;		// times as fast while sprinting
	UPROPERTY(config) float StarveMinutes = 8.f;	// health, full to empty, with one of them at nothing. Twice as fast with both.
	UPROPERTY(config) float HealMinutes = 8.f;		// health, empty to full, while fed and watered
	UPROPERTY(config) float PitDamage = 20.f;
	/** True: going without food or water ends the run, slowly. False: it leaves you barely alive. Pits never kill, they only hurt. */
	UPROPERTY(config) bool bCanDie = true;
	/** Off: everybody starts with nothing and makes what they need. */
	UPROPERTY(config) bool bStarterKit = false;

	UPROPERTY(Replicated) float Vital[3];
	UPROPERTY(Replicated) TArray<FMazeStack> Slots;
	/** What ended the run, if it was not the Janitor. */
	enum ECause { Taken, Starved, Parched, Hurts, Trapped }; UPROPERTY(Replicated) uint8 Cause = 0;
	/** For the end screen, and for telling the others: "Sam" + " was taken". */
	static FText Title(const AController* Who); static const TCHAR* Fate(const AController* Who);
	/** Which slot is in the hand, or -1. */
	UPROPERTY(Replicated) int8 Held = -1; UPROPERTY(Replicated) uint8 Sharp = 0; UPROPERTY(Replicated) TObjectPtr<AMazeHands> Hands;
	EMazeItem HeldItem() const { return Has(Held) ? Slots[Held].Item : EMazeItem::None; } int32 Count(EMazeItem I) const; int32 Have(EMazeItem It) const; void Spend(EMazeItem It, int32 N); AMazeCharacter* Who() const;
	// Host only.
	bool Take(EMazeItem I, int32 N); bool TakeHeld(); void Feed(float H, float F, float W); void Fill(); void Cook();
	UFUNCTION(Client, Reliable) void ClientSay(const FString& T);
	UFUNCTION(Server, Reliable) void ServerHold(int8 Slot); UFUNCTION(Server, Reliable) void ServerAct(AMazeLoot* What, bool bTake); UFUNCTION(Server, Unreliable) void ServerSwing(); UFUNCTION(Server, Reliable) void ServerStrike(FVector_NetQuantizeNormal Dir); UFUNCTION(Server, Reliable) void ServerShoot(FVector_NetQuantizeNormal Dir);
	UFUNCTION(Server, Reliable) void ServerPlace(FVector_NetQuantize At, float Yaw); UFUNCTION(Server, Reliable) void ServerDrop(); UFUNCTION(Server, Reliable) void ServerLight(); UFUNCTION(Server, Reliable) void ServerMake(uint8 Recipe); UFUNCTION(Server, Reliable) void ServerCraft(uint8 Which); UFUNCTION(Server, Reliable) void ServerSamples(uint8 Page);
	UFUNCTION(Server, Reliable, WithValidation) void ServerUse(uint8 Slot);
	UFUNCTION(Server, Reliable, WithValidation) void ServerMove(uint8 From, uint8 To);

	// The hammer. All of it is in MazeBuild.cpp.
	UFUNCTION(Server, Reliable) void ServerBuild(const FMazeSlot& At); UFUNCTION(Server, Reliable) void ServerUnbuild(AMazeBuild* What); UFUNCTION(Server, Reliable) void ServerDoor(AMazeBuild* What);
	bool Building() const; int32 Planks() const; bool Afford(uint8 Piece) const; bool bBuild = true; uint8 BuildPick = 0, BuildFlip = 0; FString BuildWhy;

	// What this machine shows.
	bool Has(int32 I) const { return Slots.IsValidIndex(I) && Slots[I].Many > 0 && Slots[I].Item != EMazeItem::None; }
	bool Helps(int32 I) const; FString Tap, HoldFor; float HoldA = 0.f; void Grab(int32 I); void HoldFrom(int32 I); int32 Recipe() const; static FString RecipeName(int32 R);
	bool NearStation(uint8 At) const; bool CanCraft(int32 Which, bool bStation = true) const;
	void Use(int32 I); void Move(int32 From, int32 To); void Open(); void Shut() { bWantShut = true; } bool IsOpen() const { return Pack.IsValid(); }
	AMazePlayerController* PC() const; void Sfx(const TCHAR* Name, float Vol = 1.f, float Pitch = 1.f) const;
	float Shown[Vitals], Trail[Vitals], Pop[Cells] = {}; float ShowA = 0.f, OpenA = 0.f, NoteLeft = 0.f; FString Note;
	TSharedPtr<SMazePack> Pack;
private:
	friend class UMazeVitalsTest; friend class SMazePack; friend class AMazePlates; friend class UMazeThingsTest; friend class UMazeBuildTest; bool InBuild(AMazePlayerController* P, float Dt, const FVector& From, const FVector& Dir, AMazeLoot* L); FMazeSlot BuildAt; bool BuildGo = false; float BuildPress = -1.f; TWeakObjectPtr<AMazeBuild> BuildOn; void InHand(AMazePlayerController* P, float Dt, bool bKeys); bool Aim(FVector& From, FVector& Dir) const; void ShowGhost(bool bShow); bool Alive() const;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Ghost[4]; EMazeItem GhostOf = EMazeItem::None; float GhostTurn = 0.f, Pressed = -1.f, NextSwing = 0.f, NextShot = 0.f, NextDig = 0.f; bool bGhostOk = false, bEating = false; FVector GhostAt = FVector::ZeroVector, PutAt = FVector::ZeroVector; float PutYaw = 0.f; EMazeItem Going = EMazeItem::None;	// on its way out of the hand
	 TWeakObjectPtr<AMazeLoot> Sees, On; int32 NextPage = 0;
	void Rules(float Dt); void Fresh(); void Kit(); void Harm(float Amount, uint8 Why, bool bKills = true); void Local(AMazePlayerController* P, float Dt); void Close(bool bGameKeys); void Say(const FString& T);
	TSharedPtr<SMazeVitals> Hud; TWeakObjectPtr<UWorld> HudWorld; float Prev[Vitals], Hold[Vitals] = {}; TArray<FMazeStack> Old; bool bWantShut = false, bFell = false, bWasLive = false; int32 Run = -1, SeenRun = -1; float OpenFor = 0.f;
};

/** Gives every player a pack. */
UCLASS()
class CONCRETEMAZE_API UMazePackGiver : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual bool DoesSupportWorldType(const EWorldType::Type T) const override { return T == EWorldType::Game || T == EWorldType::PIE; }
	virtual void Tick(float Dt) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UMazePackGiver, STATGROUP_Tickables); }
private:
	float Wait = 0.f;
};

/** The three bars and the quick slots. */
class SMazeVitals : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMazeVitals) {} SLATE_ARGUMENT(TWeakObjectPtr<AMazePack>, Of) SLATE_END_ARGS()
	void Construct(const FArguments& Args) { Of = Args._Of; SetVisibility(EVisibility::HitTestInvisible); SetCanTick(false); ForceVolatile(true); }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1., 1.); }
private:
	TWeakObjectPtr<AMazePack> Of;
};

/** The open pack. */
class SMazePack : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMazePack) {} SLATE_ARGUMENT(TWeakObjectPtr<AMazePack>, Of) SLATE_END_ARGS()
	void Construct(const FArguments& Args);
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1., 1.); }
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnMouseButtonDown(const FGeometry& Geo, const FPointerEvent& E) override;
	virtual FReply OnMouseButtonDoubleClick(const FGeometry& Geo, const FPointerEvent& E) override;
	virtual FReply OnMouseButtonUp(const FGeometry& Geo, const FPointerEvent& E) override;
	virtual FReply OnMouseMove(const FGeometry& Geo, const FPointerEvent& E) override;
	virtual void OnMouseCaptureLost(const FCaptureLostEvent& E) override { Down = -1; bDrag = false; }
	virtual FReply OnKeyDown(const FGeometry& Geo, const FKeyEvent& Key) override;
	virtual FReply OnKeyUp(const FGeometry& Geo, const FKeyEvent& Key) override;
	/** The board is drawn 1360 by 680 and made smaller if the window is. Slots are measured on the board. */
	static FGeometry Board(const FGeometry& Geo, float Rise = 0.f); static FVector2D SlotAt(int32 Slot); int32 Under(const FGeometry& Geo, const FPointerEvent& E) const;
	int32 Sel = 0, Over = -1; bool bDrag = false; FVector2D Cur = FVector2D::ZeroVector; void Go(AMazePack* K);
	/** The crafting page, in place of the right half. */
	bool bCraft = false; int32 Page = 0, Pick = 0, CraftOver = -1; int32 Recipe() const; void Make(AMazePack* K); void Turn(AMazePack* K, int32 To); int32 CraftAt(const FVector2D& M) const;
private:
	TWeakObjectPtr<AMazePack> Of; int32 Down = -1; FVector2D From = FVector2D::ZeroVector;
};

/** -MazeVitals: plays it with real keys and checks the result. -MazeVitalsNet=host / join does it between two copies of the game. */
UCLASS()
class CONCRETEMAZE_API UMazeVitalsTest : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type Kind) const override { return Kind == EWorldType::Game; }
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual void Tick(float Dt) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UMazeVitalsTest, STATGROUP_Tickables); }
private:
	void Solo(); void Net(); void Things(); void Carry(); void Crafting(); void Mixing(); void Tap(const FKey& K); void Check(const TCHAR* What, bool bOk, const FString& More = FString()); void Shot(const TCHAR* Name); void Mouse(AMazePack* K, int32 From, int32 To);
	int32 Step = 0, Fails = 0; float T = 0.f; bool bShot = false;
};
