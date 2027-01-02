#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MazeActors.generated.h"
class UStaticMesh; class UStaticMeshComponent; class UInstancedStaticMeshComponent; class UBoxComponent; class UAudioComponent; class UDecalComponent;

UENUM(BlueprintType)
enum class EMazeMoverKind : uint8 { Door, Slide, Sink, Swing };

/** The host's latest instruction to one wall. */
USTRUCT()
struct FMazeOrder
{
	GENERATED_BODY()
	UPROPERTY() double At = 0.;	// shared clock, when the lock lets go
	UPROPERTY() float From = 0.f;
	UPROPERTY() float To = 0.f;
	UPROPERTY() uint8 N = 0;
	UPROPERTY() bool bGo = false;
};

/** One moving slab: half a giant door, or a wall that slides into its neighbour, sinks into the floor, or swings on a pillar. */
UCLASS()
class CONCRETEMAZE_API AMazeMover : public AActor
{
	GENERATED_BODY()
public:
	AMazeMover();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
	/** Head for pose A (0) or B (1). Unlocks with a jolt, drags itself up to speed, then slams home. */
	void Go(float To, float Wait);
	void ResetMover(); /** One of the doors round the starting field, not an exit. */ bool Yard() const { return LocA.SizeSquared2D() < 9.e8; }
	void Strain(float Amount);
	bool IsMoving() const { return Stage != 0; }
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) EMazeMoverKind Kind = EMazeMoverKind::Slide;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) FVector LocA = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) FVector LocB = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) float YawA = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) float YawB = 0.f;
	/** Swinging walls turn around this pillar. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) FVector Pivot = FVector::ZeroVector;
	/** How far out from the post the middle of a swinging wall is. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) float Reach = 600.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) float Delay = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) float Duration = 8.f;
	/** Moves by itself now and then near the player. Only ever opens extra shortcuts, never the only way through. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) bool bAmbient = false;
	/** One leaf of each door plays the unlock and slam, so pairs don't double up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) bool bLead = true;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = Maze) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = Maze) TObjectPtr<UStaticMeshComponent> Steel;
	/** Locking bolts of a door leaf. They pull back into the leaf before it moves, so it can stand level with the wall. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = Maze) TObjectPtr<UStaticMeshComponent> Bolts;
	/** Which way, and how far, the bolts pull back. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) float BoltBack = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = Maze) TObjectPtr<UDecalComponent> Paint;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = Maze) TObjectPtr<UAudioComponent> Grind;
	float Alpha = 0.f, Target = 0.f;
private:
	UPROPERTY(ReplicatedUsing = OnRep_Order) FMazeOrder Order; UFUNCTION() void OnRep_Order(); class AMazeGameState* Maze() const;
	void Bolt(float Out);
	int32 Stage = 0; float From = 0.f, DustTimer = 0.f;
	void Pose(float A, const FVector& Jitter); void PushPlayers(float Dt) const; void Dust(float Dt, float Rate); FVector Foot() const;
};

/** Every copy of one static mesh, drawn as a single batch. */
UCLASS()
class CONCRETEMAZE_API AMazeInstances : public AActor
{
	GENERATED_BODY()
public:
	AMazeInstances();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = Maze) TObjectPtr<UInstancedStaticMeshComponent> Instances;
	UFUNCTION(BlueprintCallable, Category = Maze) void Setup(UStaticMesh* Mesh, const TArray<FTransform>& Transforms, bool bCollide, bool bCastShadow, int32 CullDistance, bool bLighting);
	/** Editor helper: replace a mesh's collision with plain boxes. */
	UFUNCTION(BlueprintCallable, Category = Maze) static void SetMeshBoxes(UStaticMesh* Mesh, const TArray<FBox>& Boxes);
};

/** Dead flat walking surface for the maze, and the height of the land on the starting field. */
UCLASS()
class CONCRETEMAZE_API AMazeFloor : public AActor
{
	GENERATED_BODY()
public:
	AMazeFloor();
	/** Heights of the land in cm, row after row along X, LandStep apart, with the middle at zero. Empty is flat. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) TArray<float> Land; UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) int32 LandN = 0; UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) float LandStep = 75.f;
	/** How high the ground is here. 0 anywhere off the field. */
	static float At(const UObject* Ctx, const FVector& P);
	/** The same spot, on the ground. */
	static FVector On(const UObject* Ctx, const FVector& P) { return FVector(P.X, P.Y, At(Ctx, P)); }
	/** Could a ball this big get from A to B, High above the ground? Follows the hills instead of running into them. */
	static bool Way(const UWorld* W, const FVector& A, const FVector& B, float High, float R, const FCollisionQueryParams& Q);
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = Maze) TObjectPtr<UBoxComponent> Box;
};

/** Walk into this to escape. */
UCLASS()
class CONCRETEMAZE_API AMazeExit : public AActor
{
	GENERATED_BODY()
public:
	AMazeExit();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = Maze) TObjectPtr<UBoxComponent> Box;
	virtual void NotifyActorBeginOverlap(AActor* Other) override;
	/** Ways out before and after the shift, for the automated runs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) TArray<FVector> Route;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) TArray<FVector> RouteB;
	/** Places to measure frame rate from: x, y, yaw. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) TArray<FVector> Spots;
	/** Every place to stand and which ones are next to each other, for the Janitor. Whether the way between is open he looks for himself. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) TArray<FVector2D> Nodes;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) TArray<int32> Links;
	/** There are several ways out. This is the one that knows the routes. */
	static AMazeExit* Main(const UObject* Ctx);
};
