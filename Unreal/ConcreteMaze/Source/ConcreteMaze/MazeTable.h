#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/WorldSubsystem.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "MazeTable.generated.h"
class UStaticMeshComponent; class UInstancedStaticMeshComponent; class UPointLightComponent; class UStaticMesh; class ACameraActor; class AMazeHand; class SMazeMapHud;

/** What can lie on the map. Walls lie on the lines between cells, the rest inside a cell. */
enum class EMazePiece : uint8 { None, Wall, Moving, Trail, Danger, Exit, Count };

/** The host's map, kept between games. */
UCLASS()
class CONCRETEMAZE_API UMazeTableSave : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() TArray<uint8> Slots;
	/** Which maze it is a map of. */
	UPROPERTY() int32 Layout = 0;
};

/** The twig hut in the yard, and in it a clay table to map the maze on with little stones. One map, shared by everybody in the game.
 *  The table lies the same way round as the maze: 61 by 61 cells, 3 cm for every 12 m: the square part. Past that you are on your own. */
UCLASS(config = Game)
class CONCRETEMAZE_API AMazeTable : public AActor
{
	GENERATED_BODY()
public:
	static constexpr int32 N = 123; static constexpr int32 Yd = 21;	// the starting field is 43 squares wide
	 static constexpr int32 Lines = N * (N + 1); static constexpr int32 Total = 2 * Lines + N * N; static constexpr float Cell = 1.5122f; static constexpr float World = 1200.f / Cell; static constexpr float Small = Cell / 6.f; static constexpr float Half = N * Cell * .5f;
	AMazeTable();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
	static AMazeTable* Get(const UObject* Ctx);
	/** The plank hut (AMazeHut) instead of this one. DefaultGame.ini, [/Script/ConcreteMaze.MazeTable] bPlankHut=True. Its own test runs always get it. */
	UPROPERTY(config) bool bPlankHut = false; static bool Planks();
	/** For the Janitor: the nearest place he can stand to get at somebody in here. */
	static FVector Reach(const UObject* Ctx, const FVector& Where);
	// Slots: walls running along X, then walls running along Y, then cells.
	static int32 WallX(int32 I, int32 J) { return I + J * N; }
	static int32 WallY(int32 I, int32 J) { return Lines + I + J * (N + 1); }
	static int32 CellSlot(int32 I, int32 J) { return 2 * Lines + I + J * N; }
	static bool IsWall(int32 Slot) { return Slot < 2 * Lines; }
	static bool Fits(int32 Slot, EMazePiece P) { return P == EMazePiece::None || IsWall(Slot) == (P == EMazePiece::Wall || P == EMazePiece::Moving); }
	/** The slot this kind of piece would go into here. Centimetres from the middle of the map. -1 off the edge. */
	static int32 SlotAt(const FVector2D& P, bool bWall);
	static FVector2D Spot(int32 Slot, float& Yaw);
	/** The yard is built already. */
	static bool Locked(int32 Slot);
	static uint32 Pack(int32 Slot, EMazePiece P) { return uint32(Slot | (int32(P) << 16)); }
	/** What this machine shows, its own latest moves included. */
	EMazePiece Shown(int32 Slot) const;
	EMazePiece Kept(int32 Slot) const { return EMazePiece((Slots[Slot >> 1] >> ((Slot & 1) * 4)) & 15); }
	int32 Count(EMazePiece P) const;
	/** Show a move at once, before the host has answered. */
	void Predict(int32 Slot, EMazePiece P);
	/** Host only: make moves count. */
	void Apply(const TArray<uint32>& Moves);
	bool Near(const APawn* P, float Reach) const;
	void Save(); void Load(); FString SlotName() const; int32 LayoutId() const;
	FVector Middle() const; static UStaticMesh* Mesh(const TCHAR* Name); static const TCHAR* PieceMesh(EMazePiece P, int32 Slot);
	UPROPERTY(VisibleAnywhere, Category = Maze) TObjectPtr<UStaticMeshComponent> Hut;
	UPROPERTY(VisibleAnywhere, Category = Maze) TObjectPtr<UStaticMeshComponent> Ground;
	UPROPERTY(VisibleAnywhere, Category = Maze) TObjectPtr<UStaticMeshComponent> Top;
	UPROPERTY(VisibleAnywhere, Category = Maze) TObjectPtr<UStaticMeshComponent> Yard;
	UPROPERTY(VisibleAnywhere, Category = Maze) TObjectPtr<UStaticMeshComponent> Lantern;
	UPROPERTY(VisibleAnywhere, Category = Maze) TObjectPtr<UStaticMeshComponent> Grass;
	UPROPERTY(VisibleAnywhere, Category = Maze) TObjectPtr<UPointLightComponent> Candle;
private:
	friend class UMazeTableTest;
	/** Two slots to a byte. */
	UPROPERTY(ReplicatedUsing = OnRep_Slots) TArray<uint8> Slots; UFUNCTION() void OnRep_Slots();
	void Put(int32 Slot, EMazePiece P) { uint8& B = Slots[Slot >> 1]; const int32 S = (Slot & 1) * 4; B = uint8((B & ~(15 << S)) | (int32(P) << S)); }
	void Changed(); void Rebuild(); void TickDrops(float Dt); void MowGrass(); void Clack(int32 Slot, bool bPut); FTransform Pose(int32 Slot, EMazePiece P, float Drop) const;
	enum { Kinds = 8 }; static const TCHAR* KindMesh(int32 K); static int32 KindOf(EMazePiece P, int32 Slot);
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Piles;
	struct FMine { EMazePiece P = EMazePiece::None; double Until = 0.; }; TMap<int32, FMine> Mine;
	struct FDrop { int32 Kind = 0, Index = 0; float Age = 0.f; }; TMap<int32, FDrop> Drops;
	TArray<uint8> Drawn; bool bDirty = true; float SaveIn = -1.f, Clock = 0.f;
};

/** One player's hands over the table: finds the table, leans over it, moves the stones. Belongs to their controller, so it can talk to the host. */
UCLASS()
class CONCRETEMAZE_API AMazeHand : public AActor
{
	GENERATED_BODY()
public:
	AMazeHand();
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	/** This player is bent over the map, so the keys belong to the table. */
	static bool Busy(const APlayerController* PC);
	static AMazeHand* Of(const APlayerController* PC);
	UFUNCTION(Server, Reliable, WithValidation) void ServerMoves(const TArray<uint32>& Moves);
	bool bOn = false; float Prompt = 0.f, SweepA = 0.f, OnFor = 0.f; EMazePiece Piece = EMazePiece::Wall; FVector2D Cur = FVector2D::ZeroVector; bool bOver = false; float View = 1.f;
	class AMazePlayerController* PC() const;
	void Enter(); void Leave(bool bBlend = true);
private:
	void Work(float Dt); void Stroke(const FVector2D& From, const FVector2D& To); void Rub(const FVector2D& From, const FVector2D& To); bool Do(int32 Slot, EMazePiece P); void Undo(); void Sweep(); void Flush(bool bNow); void Ghost(float Dt); void Shoot(float Dt, bool bCut);
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Held; UPROPERTY() TObjectPtr<ACameraActor> Cam; TSharedPtr<SMazeMapHud> Hud; TWeakObjectPtr<UWorld> HudWorld;
	TArray<TArray<TPair<int32, EMazePiece>>> Past; TArray<uint32> Out; float SendIn = 0.f, LastTap = 0.f, Zoom = 1.f; FVector2D CamAt = FVector2D::ZeroVector, CamNow = FVector2D::ZeroVector; FRotator Was = FRotator::ZeroRotator; int32 Run = 0;
	bool bDown = false, bRub = false, bLift = false, bSwept = false; int32 First = -1, Last = -1; FVector2D Prev = FVector2D::ZeroVector;
	friend class UMazeTableTest;
};

/** Puts the hut up when the maze loads, unless somebody has placed one in the level by hand. */
UCLASS()
class CONCRETEMAZE_API UMazeHutBuilder : public UWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual void OnWorldBeginPlay(UWorld& W) override;
	virtual bool DoesSupportWorldType(const EWorldType::Type T) const override { return T == EWorldType::Game || T == EWorldType::PIE; }
};

/** "E Map the maze", the tray of pieces, and the ring that shows where the hand is. */
class SMazeMapHud : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMazeMapHud) {} SLATE_ARGUMENT(TWeakObjectPtr<AMazeHand>, Hand) SLATE_END_ARGS()
	void Construct(const FArguments& Args) { Hand = Args._Hand; SetVisibility(EVisibility::HitTestInvisible); SetCanTick(false); ForceVolatile(true); }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1., 1.); }
private:
	TWeakObjectPtr<AMazeHand> Hand;
};

/** -MazeTwig: walks up to the table, works it with real key presses, and checks the result. -MazeTwigNet=host / join does the same between two copies of the game. */
UCLASS()
class CONCRETEMAZE_API UMazeTableTest : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type Kind) const override { return Kind == EWorldType::Game; }
	virtual void Tick(float Dt) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UMazeTableTest, STATGROUP_Tickables); }
private:
	void Solo(float Dt); void Net(float Dt); void Key(const FKey& K, bool bDown); void Check(const TCHAR* What, bool bOk, const FString& More = FString()); void Shot(const TCHAR* Name);
	int32 Step = 0, Fails = 0; float T = 0.f; double Sum = 0.; int32 Frames = 0; bool bShot = false; TObjectPtr<ACameraActor> Spy;
};
