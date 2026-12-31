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
	void ResetMover();
	void Strain(float Amount);
	bool IsMoving() const { return Stage != 0; }
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) EMazeMoverKind Kind = EMazeMoverKind::Slide;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) FVector LocA = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) FVector LocB = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) float YawA = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) float YawB = 0.f;
	/** Swinging walls turn around this pillar. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) FVector Pivot = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) float Delay = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) float Duration = 8.f;
	/** Moves by itself now and then near the player. Only ever opens extra shortcuts, never the only way through. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) bool bAmbient = false;
	/** One leaf of each door plays the unlock and slam, so pairs don't double up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Maze) bool bLead = true;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = Maze) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = Maze) TObjectPtr<UStaticMeshComponent> Steel;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = Maze) TObjectPtr<UDecalComponent> Paint;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = Maze) TObjectPtr<UAudioComponent> Grind;
	float Alpha = 0.f, Target = 0.f;
private:
	UPROPERTY(ReplicatedUsing = OnRep_Order) FMazeOrder Order; UFUNCTION() void OnRep_Order(); class AMazeGameState* Maze() const;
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

/** Dead flat walking surface, so bumps in the ground are only ever visual. */
UCLASS()
class CONCRETEMAZE_API AMazeFloor : public AActor
{
	GENERATED_BODY()
public:
	AMazeFloor();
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
};
