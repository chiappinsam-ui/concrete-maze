#include "MazeBuild.h"
#include "MazeActors.h"
#include "MazeGame.h"
#include "MazeLoot.h"
#include "MazeNet.h"
#include "MazeNoise.h"
#include "MazeSky.h"
#include "MazeVitals.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerStart.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Net/UnrealNetwork.h"
#include "UnrealClient.h"
DEFINE_LOG_CATEGORY_STATIC(LogMazeBuild, Log, All);
using EB = EMazeBuild;

// ---------------------------------------------------------------- the pieces
static const FMazePart BuildParts[] = {
	{ TEXT("Floor"), TEXT("Build_Floor"), 2, 0 }, { TEXT("Wall"), TEXT("Build_Wall"), 2, 0 }, { TEXT("Doorway"), TEXT("Build_Doorway"), 2, 0 }, { TEXT("Window"), TEXT("Build_Window"), 2, 0 }, { TEXT("Door"), TEXT("Build_Door"), 1, 1 },
	{ TEXT("Stairs"), TEXT("Build_Stairs"), 3, 0 }, { TEXT("Roof"), TEXT("Build_Roof"), 2, 0 }, { TEXT("Gable end"), TEXT("Build_Gable"), 1, 0 }, { TEXT("Low wall"), TEXT("Build_LowWall"), 1, 0 }, { TEXT("Front steps"), TEXT("Build_Steps"), 1, 0 } };
static_assert(UE_ARRAY_COUNT(BuildParts) == int32(EB::Count), "one row for each piece");
const FMazePart& MazePartOf(uint8 Piece) { return BuildParts[FMath::Min<int32>(Piece, int32(EB::Count) - 1)]; }
namespace
{
	constexpr float BuildCell = UMazeBuilder::Cell, BuildHalf = BuildCell * .5f, BuildStorey = UMazeBuilder::Storey, BuildHigh = UMazeBuilder::High;
	enum EGroup : uint8 { G_Floor, G_Wall, G_Door, G_Stairs, G_Roof, G_Gable, G_Steps };
	bool OnSide(uint8 P) { return P != uint8(EB::Floor) && P != uint8(EB::Stairs) && P != uint8(EB::Roof); }
	const FIntPoint BuildWays[] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };	// a quarter turn each
	/** The side of a square that faces a way. */
	void SideOf(int32 X, int32 Y, int32 Way, int32& Ox, int32& Oy, uint8& Edge) { Edge = Way % 2 ? 1 : 2; Ox = X - (Way == 2); Oy = Y - (Way == 3); }
	/** Gable that rises towards its own +X, or the other one. */
	bool BuildMirrored(const FMazeSlot& S) { const bool bMinus = (S.Turn & 2) != 0, bRound = (S.Turn & 1) != 0; return bMinus != bRound; }

	struct FSolid { FVector C, E; FRotator R = FRotator::ZeroRotator; };
	/** What can be bumped into, in the piece's own space. Simpler than it looks, so nobody trips on a plank. */
	void Solids(const FMazeSlot& S, TArray<FSolid>& Out)
	{
		const float H = BuildHigh; auto Box = [&Out](double X0, double X1, double Y, double Z0, double Z1) { Out.Add({ FVector((X0 + X1) * .5, 0., (Z0 + Z1) * .5), FVector((X1 - X0) * .5, Y, (Z1 - Z0) * .5) }); };
		switch (EB(S.Piece))
		{
		case EB::Floor: Out.Add({ FVector(0., 0., -7.5), FVector(150., 150., 7.5) }); break;
		case EB::Wall: Box(-150., 150., 7., 0., H); break;
		case EB::Doorway: Box(-150., -54., 7., 0., H); Box(54., 150., 7., 0., H); Box(-54., 54., 7., 215., H); break;
		case EB::Window: Box(-150., -54., 7., 0., H); Box(54., 150., 7., 0., H); Box(-54., 54., 7., 197., H); Box(-54., 54., 7., 0., 97.); break;
		case EB::LowWall: Box(-150., 150., 7., 0., 100.); break;
		case EB::Door: Box(0., 106., 3., 0., 211.); break;
		case EB::Stairs: { const float A = FMath::RadiansToDegrees(FMath::Atan(BuildStorey / BuildCell)); const FRotator R(A, 0.f, 0.f); Out.Add({ FVector(0., 0., BuildStorey * .5) - R.RotateVector(FVector(0., 0., 6.)), FVector(206.9, 68., 6.), R }); } break;
		case EB::Roof: { const FRotator R(26.565f, 0.f, 0.f); Out.Add({ FVector(0., 0., 75.) + R.RotateVector(FVector(-15., 0., 9.)), FVector(182., 150., 8.), R }); } break;
		case EB::Gable: { const double M = BuildMirrored(S) ? -1. : 1.; for (const FVector2D& Q : { FVector2D(-100., 25.), FVector2D(-50., 50.), FVector2D(0., 75.), FVector2D(50., 100.), FVector2D(100., 125.) }) { Out.Add({ FVector((Q.X + 25.) * M, 0., Q.Y * .5), FVector(25., 7., Q.Y * .5) }); } } break;
		case EB::Steps: { const FRotator R(-31.8f, -90.f, 0.f); Out.Add({ FVector(0., -50., -31.) - R.RotateVector(FVector(0., 0., 5.)), FVector(60., 62., 5.), R }); } break;
		default: break;
		}
	}
	/** Roughly where it is, for aiming at. In the piece's own space. */
	FBox Rough(uint8 P)
	{
		switch (EB(P)) { case EB::Floor: return FBox(FVector(-150., -150., -12.), FVector(150., 150., 0.)); case EB::Stairs: return FBox(FVector(-140., -80., 0.), FVector(140., 80., 200.)); case EB::Roof: return FBox(FVector(-150., -150., 40.), FVector(150., 150., 110.)); case EB::Gable: return FBox(FVector(-140., -9., 0.), FVector(140., 9., 110.));
		case EB::LowWall: return FBox(FVector(-140., -9., 0.), FVector(140., 9., 100.)); case EB::Door: return FBox(FVector(0., -9., 0.), FVector(106., 9., 211.)); case EB::Steps: return FBox(FVector(-62., -95., -60.), FVector(62., -4., 0.)); default: return FBox(FVector(-140., -9., 0.), FVector(140., 9., 260.)); }
	}
	const TCHAR* BuildMeshOf(const FMazeSlot& S) { static const TCHAR* N[] = { TEXT("Floor"), TEXT("Wall"), TEXT("Doorway"), TEXT("Window"), TEXT("Door"), TEXT("Stairs"), TEXT("Roof"), TEXT("Gable"), TEXT("LowWall"), TEXT("Steps") }; return EB(S.Piece) == EB::Gable && BuildMirrored(S) ? TEXT("Gable2") : N[FMath::Min<int32>(S.Piece, int32(EB::Count) - 1)]; }
	void BuildDress(UStaticMeshComponent* C, const TCHAR* Name)
	{
		UStaticMesh* M = Name ? LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Maze/Build/SM_Build_%s.SM_Build_%s"), Name, Name)) : nullptr; C->EmptyOverrideMaterials(); C->SetStaticMesh(M); C->SetVisibility(M != nullptr);
		for (int32 K = 0; M && K < M->GetStaticMaterials().Num(); ++K) { const FString N = M->GetStaticMaterials()[K].MaterialSlotName.ToString().Contains(TEXT("Metal")) ? TEXT("Metal") : TEXT("Wood"); if (UMaterialInterface* Mi = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Maze/Pack/MP_SP_%s.MP_SP_%s"), *N, *N))) { C->SetMaterial(K, Mi); } }
	}
}
FTransform FMazeSlot::Local() const
{
	const FVector At(X * BuildCell + (Edge == 2 ? BuildHalf : 0.f), Y * BuildCell + (Edge == 1 ? BuildHalf : 0.f), Z * BuildStorey + (Piece == uint8(EB::Roof) || Piece == uint8(EB::Gable) ? BuildHigh : 0.f)); const float R = !Edge ? Turn * 90.f : (Edge == 2 ? 90.f : 0.f) + ((Turn & 1) ? 180.f : 0.f); FTransform L(FRotator(0.f, R, 0.f), At);
	// A hair bigger on one pair of sides, so two corner posts in one place don't fight over who is seen.
	if (Edge == 2) { L.SetScale3D(FVector(1.0028, 1., 1.)); } if (Piece == uint8(EB::Door)) { L = FTransform(FVector(-53., 0., 2.)) * L; } return L;
}

AMazeBuild::AMazeBuild()
{
	PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.bStartWithTickEnabled = false; bReplicates = true; SetNetUpdateFrequency(10.f); SetNetCullDistanceSquared(FMath::Square(16000.f)); NetDormancy = DORM_DormantAll; SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Main = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Main")); Under = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Under")); for (UStaticMeshComponent* C : { Main.Get(), Under.Get() }) { C->SetupAttachment(GetRootComponent()); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetGenerateOverlapEvents(false); }
}
void AMazeBuild::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const { Super::GetLifetimeReplicatedProps(OutLifetimeProps); DOREPLIFETIME(AMazeBuild, Slot); DOREPLIFETIME(AMazeBuild, bOpen); }
void AMazeBuild::Wear(const FMazeSlot& S, UStaticMeshComponent* A, UStaticMeshComponent* B) { BuildDress(A, BuildMeshOf(S)); BuildDress(B, S.Piece == uint8(EB::Floor) && !S.Z ? TEXT("Legs") : nullptr); }
void AMazeBuild::BeginPlay()
{
	Super::BeginPlay(); SetActorTransform(Slot.World()); Wear(Slot, Main, Under); TArray<FSolid> L; Solids(Slot, L);
	for (const FSolid& X : L)
	{
		UBoxComponent* B = NewObject<UBoxComponent>(this); B->SetBoxExtent(X.E, false); B->SetupAttachment(Main); B->SetRelativeLocationAndRotation(X.C, X.R); B->SetCollisionObjectType(ECC_WorldStatic); B->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); B->SetCollisionResponseToAllChannels(ECR_Block); B->SetGenerateOverlapEvents(false); B->SetCanEverAffectNavigation(false); B->CanCharacterStepUpOn = ECB_Yes; B->RegisterComponent(); Solid.Add(B);
	}
	OpenA = bOpen ? 1.f : 0.f; if (bOpen) { Main->SetRelativeRotation(FRotator(0.f, -96.f, 0.f)); }
}
void AMazeBuild::OnRep_Open() { SetActorTickEnabled(true); MazeNoise(this, Main->Bounds.Origin, bOpen ? EMazeNoise::GateOpen : EMazeNoise::GateShut, EMazeItem::Gate); }
void AMazeBuild::Tick(float Dt)
{
	// A door lets people through while it is on the move, so it can't push anybody into a wall.
	Super::Tick(Dt); const float To = bOpen ? 1.f : 0.f; OpenA = FMath::FInterpConstantTo(OpenA, To, Dt, 2.6f); Main->SetRelativeRotation(FRotator(0.f, -96.f * FMath::SmoothStep(0.f, 1.f, OpenA), 0.f)); const bool bDone = OpenA == To; bool bFree = bDone;
	if (bDone && Solid.Num()) { for (TActorIterator<AMazeCharacter> C(GetWorld()); C; ++C) { if (Main->Bounds.GetBox().ExpandBy(FVector(40.f, 40.f, 0.f)).IsInsideOrOn(C->GetActorLocation()) && FMath::Abs(Main->GetComponentTransform().InverseTransformPosition(C->GetActorLocation()).Y) < 46.f) { bFree = false; } } }
	for (UBoxComponent* B : Solid) { B->SetCollisionResponseToChannel(ECC_Pawn, bFree ? ECR_Block : ECR_Ignore); } if (bFree) { SetActorTickEnabled(false); }
}
void AMazeBuild::Use() { if (Piece() != EB::Door || bGone) { return; } bOpen = !bOpen; OnRep_Open(); FlushNetDormancy(); ForceNetUpdate(); }
void AMazeBuild::Knock(float Amount) { if (!bGone && (Hurt += Amount) >= (Piece() == EB::Door ? 9.f : 15.f)) { const FMazeSlot Was = Slot; Fall(FMath::Max(1, MazePartOf(Slot.Piece).Planks - 1)); if (UMazeBuilder* B = GetWorld()->GetSubsystem<UMazeBuilder>()) { B->Settle(Was); } } }
void AMazeBuild::Fall(int32 Planks)
{
	if (bGone || !HasAuthority()) { return; } FVector At = Main->Bounds.Origin; for (int32 K = 0; K < Planks; ++K) { FHitResult H; const FVector P = At + FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector() * FMath::FRandRange(20.f, 80.f); FCollisionQueryParams Q(NAME_None, false, this); if (GetWorld()->LineTraceSingleByChannel(H, P, P - FVector(0.f, 0.f, 1600.f), ECC_Camera, Q)) { AMazeLoot::Put(GetWorld(), EMazeItem::Plank, H.ImpactPoint, FMath::FRandRange(0.f, 360.f)); } }
	SetNetDormancy(DORM_Awake); Fell(); SetLifeSpan(1.5f);
}
void AMazeBuild::Fell_Implementation() { bGone = true; SetActorHiddenInGame(true); SetActorEnableCollision(false); MazeNoise(this, Main->Bounds.Origin, EMazeNoise::Break, EMazeItem::Crate); }
AMazeBuild* AMazeBuild::Seen(const AMazeCharacter* C, const FVector& From, const FVector& Dir, float Reach) { FHitResult H; FCollisionQueryParams Q(NAME_None, false, C); AMazeBuild* B = C && C->GetWorld()->LineTraceSingleByChannel(H, From, From + Dir * Reach, ECC_Camera, Q) ? Cast<AMazeBuild>(H.GetActor()) : nullptr; return B && !B->bGone ? B : nullptr; }

// ---------------------------------------------------------------- what goes where
uint32 UMazeBuilder::Key(uint8 G, int32 X, int32 Y, int32 Z, uint8 Edge) { return uint32(G) | uint32(Edge) << 3 | uint32(uint8(Z + 8)) << 5 | uint32(uint8(X + 128)) << 13 | uint32(uint8(Y + 128)) << 21; }
uint8 UMazeBuilder::Group(uint8 P) { switch (EB(P)) { case EB::Floor: return G_Floor; case EB::Door: return G_Door; case EB::Stairs: return G_Stairs; case EB::Roof: return G_Roof; case EB::Gable: return G_Gable; case EB::Steps: return G_Steps; default: return G_Wall; } }
UMazeBuilder::FHouse UMazeBuilder::House(const FMazeSlot& Of) const { FHouse H; for (TActorIterator<AMazeBuild> It(GetWorld()); It; ++It) { if (!It->bGone && It->Slot.SameHouse(Of)) { H.Add(Key(It->Slot), *It); } } return H; }
int32 UMazeBuilder::Count() const { int32 N = 0; for (TActorIterator<AMazeBuild> It(GetWorld()); It; ++It) { N += !It->bGone; } return N; }
bool UMazeBuilder::Room(const FHouse& H, const FMazeSlot& S)
{
	const int32 X = S.X, Y = S.Y, Z = S.Z; if (Z < 0 || Z > Storeys || H.Contains(Key(S))) { return false; } auto Is = [&](uint8 G, int32 Az, uint8 E = 0) { return H.Contains(Key(G, X, Y, Az, E)); };
	switch (Group(S.Piece))
	{
	case G_Floor: return !Is(G_Stairs, Z - 1) && !Is(G_Roof, Z - 1) && !(Z == 0 && (H.Contains(Key(G_Steps, X, Y, 0, 1)) || H.Contains(Key(G_Steps, X, Y, 0, 2)) || H.Contains(Key(G_Steps, X, Y - 1, 0, 1)) || H.Contains(Key(G_Steps, X - 1, Y, 0, 2))));
	case G_Stairs: return Z < Storeys && !Is(G_Floor, Z + 1) && !Is(G_Roof, Z); case G_Roof: return !Is(G_Floor, Z + 1) && !Is(G_Stairs, Z); case G_Wall: return !Is(G_Gable, Z - 1, S.Edge); case G_Gable: return !Is(G_Wall, Z + 1, S.Edge);
	case G_Steps: { const int32 Bx = X + (S.Edge == 2), By = Y + (S.Edge == 1); return Z == 0 && H.Contains(Key(G_Floor, X, Y, 0, 0)) != H.Contains(Key(G_Floor, Bx, By, 0, 0)); } default: return true;
	}
}
bool UMazeBuilder::Held(const FHouse& H, const FMazeSlot& S)
{
	const int32 X = S.X, Y = S.Y, Z = S.Z, Bx = X + (S.Edge == 2), By = Y + (S.Edge == 1); auto Floor = [&](int32 Ax, int32 Ay, int32 Az) { return H.Contains(Key(G_Floor, Ax, Ay, Az, 0)); };
	auto Tall = [&](int32 Ax, int32 Ay, int32 Az, uint8 E) { AMazeBuild* const* B = H.Find(Key(G_Wall, Ax, Ay, Az, E)); return B && (*B)->Piece() != EB::LowWall; }; auto Walls = [&](int32 Az) { for (int32 W = 0; W < 4; ++W) { int32 Ox, Oy; uint8 E; SideOf(X, Y, W, Ox, Oy, E); if (Tall(Ox, Oy, Az, E)) { return true; } } return false; };
	switch (Group(S.Piece))
	{
	case G_Floor: if (Z > 0 && Walls(Z - 1)) { return true; } for (const FIntPoint& W : BuildWays) { if (Floor(X + W.X, Y + W.Y, Z)) { return true; } } return false;
	case G_Wall: return Floor(X, Y, Z) || Floor(Bx, By, Z) || Tall(X, Y, Z - 1, S.Edge);
	case G_Door: { AMazeBuild* const* B = H.Find(Key(G_Wall, X, Y, Z, S.Edge)); return B && (*B)->Piece() == EB::Doorway; }
	case G_Stairs: return Floor(X, Y, Z);
	case G_Roof: if (Walls(Z)) { return true; } for (const FIntPoint& W : BuildWays) { if (H.Contains(Key(G_Roof, X + W.X, Y + W.Y, Z, 0))) { return true; } } return false;
	case G_Gable: return Tall(X, Y, Z, S.Edge);
	case G_Steps: return Floor(X, Y, 0) || Floor(Bx, By, 0);
	default: return false;
	}
}
void UMazeBuilder::Face(const FHouse& H, FMazeSlot& S, float LookYaw, uint8 Flip)
{
	const int32 X = S.X, Y = S.Y, Z = S.Z, Bx = X + (S.Edge == 2), By = Y + (S.Edge == 1); const int32 Look = (FMath::RoundToInt((LookYaw - S.Yaw) / 90.f) % 4 + 4) % 4; auto Inside = [&](int32 Ax, int32 Ay) { for (int32 K = Z; K >= 0; --K) { if (H.Contains(Key(G_Floor, Ax, Ay, K, 0))) { return true; } } return false; };
	if (EB(S.Piece) == EB::Floor) { S.Turn = 0; return; } if (EB(S.Piece) == EB::Stairs) { S.Turn = uint8((Look + Flip) % 4); return; }
	if (EB(S.Piece) == EB::Roof)
	{
		int32 Best = Look, Most_ = -1; for (int32 K = 0; K < 4; ++K)
		{
			const int32 W = (Look + K) % 4, Back = (W + 2) % 4, Left = (W + 1) % 4, Right = (W + 3) % 4; int32 Ox, Oy, V = 0; uint8 E; SideOf(X, Y, Back, Ox, Oy, E); V += H.Contains(Key(G_Wall, Ox, Oy, Z, E)) ? 2 : 0; SideOf(X, Y, W, Ox, Oy, E); V += H.Contains(Key(G_Wall, Ox, Oy, Z, E)) ? 0 : 2;
			for (const int32 N : { Left, Right }) { if (AMazeBuild* const* R = H.Find(Key(G_Roof, X + BuildWays[N].X, Y + BuildWays[N].Y, Z, 0))) { V += (*R)->Slot.Turn == W ? 5 : -2; } } if (AMazeBuild* const* R = H.Find(Key(G_Roof, X + BuildWays[W].X, Y + BuildWays[W].Y, Z, 0))) { V += (*R)->Slot.Turn == Back ? 5 : -2; } if (V > Most_) { Most_ = V; Best = W; }
		}
		S.Turn = uint8((Best + Flip) % 4); return;
	}
	// Which side of it is outdoors: the one with no floor. Between two rooms, or up in the air, the far side.
	const bool bA = Inside(X, Y), bB = Inside(Bx, By); const int32 Plus = S.Edge == 1 ? 1 : 0; bool bOut = bA != bB ? bA : Look == Plus; if (EB(S.Piece) == EB::Steps) { Flip = 0; } if (Flip & 1) { bOut = !bOut; } S.Turn = uint8((S.Edge == 1) == bOut ? 1 : 0);
	if (EB(S.Piece) == EB::Door) { if (AMazeBuild* const* D = H.Find(Key(G_Wall, X, Y, Z, S.Edge))) { S.Turn = ((*D)->Slot.Turn ^ Flip) & 1; } }
	if (EB(S.Piece) == EB::Gable)
	{
		const int32 Ix = bB && !bA ? Bx : X, Iy = bB && !bA ? By : Y, Up = S.Edge == 1 ? 0 : 1, Down = Up + 2; bool bMinus = false; AMazeBuild* const* R = H.Find(Key(G_Roof, Ix, Iy, Z, 0)); if (R && ((*R)->Slot.Turn == Up || (*R)->Slot.Turn == Down)) { bMinus = (*R)->Slot.Turn == Down; } else { bMinus = !H.Contains(Key(G_Wall, X + BuildWays[Up].X, Y + BuildWays[Up].Y, Z, S.Edge)) && H.Contains(Key(G_Wall, X + BuildWays[Down].X, Y + BuildWays[Down].Y, Z, S.Edge)); }
		if (Flip & 2) { bMinus = !bMinus; } S.Turn |= bMinus ? 2 : 0;
	}
}
FString UMazeBuilder::Wrong(const FMazeSlot& S, const AMazePack* By) const
{
	const UWorld* W = GetWorld(); const FTransform X = S.World(); const FVector At = X.GetLocation(); if (FMath::Max(FMath::Abs(At.X), FMath::Abs(At.Y)) > 24600.) { return TEXT("You can only build out on the field"); }
	if (const AMazeGameState* G = W->GetGameState<AMazeGameState>()) { for (const AMazeMover* M : G->Movers) { if (M && FVector::DistSquared2D(M->GetActorLocation(), At) < FMath::Square(1100.)) { return TEXT("Too close to the doors"); } } }
	for (TActorIterator<APlayerStart> P(W); P; ++P) { if (FVector::DistSquared2D(P->GetActorLocation(), At) < FMath::Square(420.)) { return TEXT("Not where everybody starts"); } }
	if (EB(S.Piece) == EB::Floor && !S.Z) { for (const double A : { -148., 0., 148. }) { for (const double B : { -148., 0., 148. }) { const FVector P = X.TransformPosition(FVector(A, B, 0.)); const double Up = P.Z - AMazeFloor::At(this, P); if (Up < 18.) { return TEXT("The ground is too high here"); } if (Up > 172.) { return TEXT("The ground is too low here"); } } } }
	TArray<FSolid> L; Solids(S, L); for (TActorIterator<AMazeCharacter> C(W); C; ++C)
	{
		for (const FSolid& B : L) { const FVector P = B.R.UnrotateVector(X.InverseTransformPosition(C->GetActorLocation()) - B.C).GetAbs(); const float Tall = B.R.IsZero() ? 88.f : 62.f; if (P.X < B.E.X + 41. && P.Y < B.E.Y + 41. && P.Z < B.E.Z + Tall) { return By && By->Who() == *C ? TEXT("Step back a little") : TEXT("Somebody is in the way"); } }
	}
	if (EB(S.Piece) == EB::Steps) { return FString(); } if (EB(S.Piece) == EB::Floor) { L.Add({ FVector(0., 0., 105.), FVector(138., 138., 95.) }); }
	for (const FSolid& B : L)
	{
		TArray<FOverlapResult> R; W->OverlapMultiByChannel(R, X.TransformPosition(B.C), X.GetRotation() * B.R.Quaternion(), ECC_Camera, FCollisionShape::MakeBox((B.E - FVector(8.)).ComponentMax(FVector(3.))));
		for (const FOverlapResult& O : R) { const AActor* A = O.GetActor(); const AMazeBuild* Other = Cast<AMazeBuild>(A); if (!A || Cast<AMazeFloor>(A) || Cast<APawn>(A) || (Other && (Other->bGone || Other->Slot.SameHouse(S)))) { continue; } if (const UStaticMeshComponent* M = Cast<UStaticMeshComponent>(O.GetComponent())) { if (GetNameSafe(M->GetStaticMesh()).Contains(TEXT("Land"))) { continue; } } return TEXT("Something is in the way"); }
	}
	return FString();
}
bool UMazeBuilder::Find(const AMazePack* By, uint8 Piece, uint8 Flip, const FVector& From, const FVector& Dir, FMazeSlot& Out, FString& Why) const
{
	const AMazeCharacter* C = By->Who(); if (!C) { return false; } const UWorld* W = GetWorld(); const float Yaw = C->GetControlRotation().Yaw; Why.Reset(); FHitResult Hit; FCollisionQueryParams Q(NAME_None, false, C); const float Far = 540.f; const bool bHit = W->LineTraceSingleByChannel(Hit, From, From + Dir * Far, ECC_Camera, Q); const float Len = bHit ? Hit.Distance + 12.f : Far;
	// The house nearest to what is being looked at, and the place in it that the look goes through first.
	const AMazeBuild* Near = nullptr; double Nd = FMath::Square(900.); const FVector Mid = From + Dir * FMath::Min(Len, 300.f); for (TActorIterator<AMazeBuild> It(GetWorld()); It; ++It) { const double D = FVector::DistSquared(It->GetActorLocation(), Mid); if (!It->bGone && D < Nd) { Nd = D; Near = *It; } }
	if (Near)
	{
		const FHouse H = House(Near->Slot); FMazeSlot S; S.Org = Near->Slot.Org; S.Yaw = Near->Slot.Yaw; S.Piece = Piece; const FTransform F = S.Frame(); const FVector A = F.InverseTransformPosition(From), D = F.InverseTransformVectorNoScale(Dir); const int32 Cx = FMath::RoundToInt(A.X / Cell), Cy = FMath::RoundToInt(A.Y / Cell), Cz = FMath::FloorToInt((A.Z - 60.) / Storey);
		float Best = 1.e9f; FMazeSlot Won; const bool bSide = OnSide(Piece);
		for (int32 Z = FMath::Max(0, Cz - 1); Z <= FMath::Min(Storeys, Cz + 2); ++Z) { for (int32 X = Cx - 2; X <= Cx + 2; ++X) { for (int32 Y = Cy - 2; Y <= Cy + 2; ++Y) { if (FMath::Abs(X) > 100 || FMath::Abs(Y) > 100) { continue; } for (uint8 E = bSide ? 1 : 0; E <= (bSide ? 2 : 0); ++E)
		{
			S.X = int8(X); S.Y = int8(Y); S.Z = int8(Z); S.Edge = E; if (!Room(H, S) || !Held(H, S)) { continue; } Face(H, S, Yaw, Flip); const FTransform Lc = S.Local(); const FBox B = Rough(Piece); const FVector P0 = Lc.InverseTransformPosition(A), Pd = Lc.InverseTransformVectorNoScale(D);
			for (float T = 40.f; T <= Len; T += 18.f) { const double Off = FMath::Sqrt(B.ComputeSquaredDistanceToPoint(P0 + Pd * T)); if (Off < 46.) { const float V = T + float(Off) * 4.f; if (V < Best) { Best = V; Won = S; } } }
		} } } }
		if (Best < 1.e8f) { Out = Won; Why = Wrong(Won, By); return Why.IsEmpty(); }
	}
	if (EB(Piece) != EB::Floor)
	{
		static const TCHAR* Say[] = { TEXT("Look at the edge of a floor"), TEXT("Look at a doorway"), TEXT("Look at a floor"), TEXT("Look up, over a wall"), TEXT("Look at the top of a wall"), TEXT("Look at the outside edge of a floor") }; static const uint8 Which[] = { 0, 0, 0, 0, 1, 2, 3, 4, 0, 5 }; Why = Near ? Say[Which[FMath::Min<int32>(Piece, 9)]] : TEXT("Start with a floor"); return false;
	}
	// The first floor of a new house, level, and clear of the grass on the highest corner.
	if (!bHit || Hit.ImpactNormal.Z < .7f || Cast<AMazeBuild>(Hit.GetActor())) { Why = Near ? TEXT("Look at the edge of a floor") : TEXT("Look at the ground"); return false; } FMazeSlot S; S.Piece = Piece; S.Yaw = FRotator::NormalizeAxis(Yaw + Flip * 15.f); const FVector Me = C->GetActorLocation(); const double Gap = Flip % 6 ? 268. : 206.; FVector At = Hit.ImpactPoint; FVector Aw = (At - Me).GetSafeNormal2D(); if (Aw.IsNearlyZero()) { Aw = FRotator(0.f, Yaw, 0.f).Vector(); } At = Me + Aw * FMath::Max(FVector::Dist2D(At, Me), Gap);
	double Top = -1.e9; const FQuat R = FRotator(0.f, S.Yaw, 0.f).Quaternion(); for (const double A : { -150., 0., 150. }) { for (const double B : { -150., 0., 150. }) { Top = FMath::Max(Top, double(AMazeFloor::At(this, At + R.RotateVector(FVector(A, B, 0.))))); } } S.Org = FVector(At.X, At.Y, Top + 42.); Out = S; Why = Wrong(S, By); return Why.IsEmpty();
}
AMazeBuild* UMazeBuilder::Put(const FMazeSlot& S) { const FTransform T = S.World(); AMazeBuild* B = GetWorld()->SpawnActorDeferred<AMazeBuild>(AMazeBuild::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn); if (B) { B->Slot = S; B->FinishSpawning(T); } return B; }
/** Works up from the ground. Whatever that doesn't reach has nothing under it any more. */
static UMazeBuilder::FHouse BuildStanding(const UMazeBuilder::FHouse& H, const AMazeBuild* Without)
{
	UMazeBuilder::FHouse Ok; for (const auto& P : H) { if (P.Value != Without && P.Value->Piece() == EB::Floor && !P.Value->Slot.Z) { Ok.Add(P.Key, P.Value); } }
	for (bool bMore = true; bMore;) { bMore = false; for (const auto& P : H) { if (P.Value != Without && !Ok.Contains(P.Key) && UMazeBuilder::Held(Ok, P.Value->Slot)) { Ok.Add(P.Key, P.Value); bMore = true; } } } return Ok;
}
void UMazeBuilder::Settle(const FMazeSlot& Of) { const FHouse H = House(Of), Ok = BuildStanding(H, nullptr); for (const auto& P : H) { if (!Ok.Contains(P.Key)) { P.Value->Fall(1); } } }
bool UMazeBuilder::Loose(AMazeBuild* B) const { const FHouse H = House(B->Slot); return BuildStanding(H, B).Num() >= H.Num() - 1; }
void UMazeBuilder::Ghost(const FMazeSlot* S)
{
	if (!S) { if (Shade && !Shade->IsHidden()) { Shade->SetActorHiddenInGame(true); } return; }
	if (!Shade) { FActorSpawnParameters P; P.ObjectFlags |= RF_Transient; Shade = GetWorld()->SpawnActor<AActor>(P); USceneComponent* R = NewObject<USceneComponent>(Shade); Shade->SetRootComponent(R); R->RegisterComponent(); for (TObjectPtr<UStaticMeshComponent>* C : { &ShadeA, &ShadeB }) { *C = NewObject<UStaticMeshComponent>(Shade); (*C)->SetupAttachment(R); (*C)->SetCollisionEnabled(ECollisionEnabled::NoCollision); (*C)->SetCastShadow(false); (*C)->RegisterComponent(); } Dressed = -1; }
	const int32 Look = S->Piece * 4 + (S->Z ? 2 : 0) + (EB(S->Piece) == EB::Gable && BuildMirrored(*S) ? 1 : 0); if (Look != Dressed) { Dressed = Look; AMazeBuild::Wear(*S, ShadeA, ShadeB); if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Maze/Build/M_Build_Ghost.M_Build_Ghost"))) { for (UStaticMeshComponent* C : { ShadeA.Get(), ShadeB.Get() }) { for (int32 K = 0; K < C->GetNumMaterials(); ++K) { C->SetMaterial(K, M); } } } }
	Shade->SetActorTransform(S->World()); Shade->SetActorHiddenInGame(false); ShadeAt = GFrameCounter;
}
void UMazeBuilder::Tick(float Dt)
{
	Super::Tick(Dt); UWorld* W = GetWorld(); if (!W) { return; } if (Shade && GFrameCounter > ShadeAt + 1) { Ghost(nullptr); } if (!W->GetAuthGameMode<AMazeGameMode>()) { return; }
	const AMazeGameState* G = W->GetGameState<AMazeGameState>(); if (G && G->bRunning && G->RunId != Run) { Run = G->RunId; for (TActorIterator<AMazeBuild> It(W); It; ++It) { It->Destroy(); } }
	// Nothing keeps them out for ever. Whoever is stuck against a piece while trying to get somewhere beats on it until it gives.
	if ((Push += Dt) < .25f) { return; } const float Past = Push; Push = 0.f;
	for (TActorIterator<ACharacter> C(W); C; ++C)
	{
		if (Cast<AMazeCharacter>(*C) || C->IsHidden() || C->GetActorLocation().Z < -1000. || C->GetCharacterMovement()->GetCurrentAcceleration().SizeSquared2D() < 100. || C->GetVelocity().SizeSquared2D() > FMath::Square(130.)) { continue; }
		const FVector L = C->GetActorLocation(), To = C->GetCharacterMovement()->GetCurrentAcceleration().GetSafeNormal2D(); const float Rad = C->GetCapsuleComponent()->GetScaledCapsuleRadius(); AMazeBuild* Hit = nullptr; double D = FMath::Square(Rad + 45.);
		for (TActorIterator<AMazeBuild> It(W); It; ++It) { if (It->bGone || It->Piece() == EB::Roof || It->Piece() == EB::Gable || FVector::DistSquared(It->GetActorLocation(), L) > FMath::Square(700.)) { continue; } const FBox B = It->GetComponentsBoundingBox(false); if (B.Min.Z > L.Z + 120. || B.Max.Z < L.Z - 130.) { continue; } const FVector N = B.GetClosestPointTo(L); const double Sq = FVector::DistSquared2D(N, L); if (Sq < D && (Sq < 1. || ((N - L).GetSafeNormal2D() | To) > .2)) { D = Sq; Hit = *It; } }
		if (!Hit) { continue; } const float Was = Hit->Pushed; Hit->Pushed += Past; if (FMath::FloorToInt(Was / 1.1f) != FMath::FloorToInt(Hit->Pushed / 1.1f)) { for (TActorIterator<AMazeHands> Hn(W); Hn; ++Hn) { Hn->Hear(Hit->GetComponentsBoundingBox(false).GetCenter(), uint8(EMazeNoise::Knock), EMazeItem::Crate, false); break; } Hit->Knock(Hit->Piece() == EB::Door ? 2.3f : 1.9f); }
	}
}

// ---------------------------------------------------------------- the hammer
bool AMazePack::Building() const { return bBuild && HeldItem() == EMazeItem::Hammer; }
int32 AMazePack::Planks() const { return Count(EMazeItem::Plank) + Count(EMazeItem::PlankWeathered); }
bool AMazePack::Afford(uint8 Piece) const { const FMazePart& P = MazePartOf(Piece); return Planks() >= P.Planks && Count(EMazeItem::Nails) >= P.Nails; }
bool AMazePack::InBuild(AMazePlayerController* P, float Dt, const FVector& From, const FVector& Dir, AMazeLoot* L)
{
	UMazeBuilder* M = GetWorld()->GetSubsystem<UMazeBuilder>(); const bool bHammer = HeldItem() == EMazeItem::Hammer; if (!M) { return false; } auto Hit = [P](const FKey& A, const FKey& B) { return P->WasInputKeyJustPressed(A) || P->WasInputKeyJustPressed(B); }; const bool bE = P->IsInputKeyDown(EKeys::E) || P->IsInputKeyDown(EKeys::Gamepad_FaceButton_Top);
	// E opens a door whatever is in the hand. Held, with the hammer, it takes a piece down and gives back all that went into it.
	AMazeBuild* B = L || P->bNearMap ? nullptr : AMazeBuild::Seen(Who(), From, Dir, 290.f); const bool bDoor = B && B->Piece() == EMazeBuild::Door; if (B) { if (bDoor) { Tap = B->bOpen ? TEXT("Shut the door") : TEXT("Open the door"); } if (bHammer) { HoldFor = TEXT("Take it down"); } }
	if (B && (bDoor || bHammer) && Hit(EKeys::E, EKeys::Gamepad_FaceButton_Top)) { BuildPress = 0.f; BuildOn = B; }
	if (BuildPress >= 0.f) { if (!B || BuildOn.Get() != B) { BuildPress = -1.f; } else if (bE) { BuildPress += Dt; if (BuildPress > .6f && bHammer) { ServerUnbuild(B); BuildPress = -1.f; } } else { if (bDoor && BuildPress < .35f) { ServerDoor(B); } BuildPress = -1.f; } } if (bHammer && BuildPress > .12f) { HoldA = FMath::Clamp((BuildPress - .12f) / .48f, 0.f, 1.f); }
	if (!bHammer) { BuildGo = false; return false; } if (P->WasInputKeyJustPressed(EKeys::R)) { bBuild = !bBuild; Sfx(TEXT("SW_UI_Tick")); } if (!bBuild) { BuildGo = false; return false; }
	const int32 Step = int32(Hit(EKeys::MouseScrollDown, EKeys::Gamepad_DPad_Right)) - int32(Hit(EKeys::MouseScrollUp, EKeys::Gamepad_DPad_Left)), N = int32(EMazeBuild::Count); if (Step) { BuildPick = uint8((BuildPick + Step + N) % N); BuildFlip = 0; Sfx(TEXT("SW_UI_Hover"), .5f); } if (Hit(EKeys::RightMouseButton, EKeys::Gamepad_LeftTrigger)) { BuildFlip = uint8((BuildFlip + 1) % 24); Sfx(TEXT("SW_UI_Tick"), .5f, 1.15f); }
	FMazeSlot S; const bool bOk = M->Find(this, BuildPick, BuildFlip, From, Dir, S, BuildWhy); const FMazePart& Pt = MazePartOf(BuildPick); const bool bPay = Afford(BuildPick); if (bOk && !Hands->Busy()) { M->Ghost(&S); } if (bOk && !bPay) { BuildWhy = Count(EMazeItem::Nails) < Pt.Nails ? TEXT("You need nails. Make them at a fire") : TEXT("Not enough planks. Saw up a log"); }
	if (Hit(EKeys::LeftMouseButton, EKeys::Gamepad_RightTrigger) && !Hands->Busy()) { if (bOk && bPay) { Hands->Swing(); Hands->bStruck = true; ServerSwing(); BuildGo = true; BuildAt = S; } else { Say(BuildWhy); Sfx(TEXT("SW_UI_Back"), .4f); } }
	if (BuildGo && Hands->SwingT > .46f) { BuildGo = false; ServerBuild(BuildAt); } return true;
}
void AMazePack::ServerBuild_Implementation(const FMazeSlot& In)
{
	UMazeBuilder* M = GetWorld()->GetSubsystem<UMazeBuilder>(); FMazeSlot S = In; if (!M || !Alive() || HeldItem() != EMazeItem::Hammer || S.Piece >= uint8(EMazeBuild::Count) || S.Edge > 2 || S.Turn > 3 || (S.Edge > 0) != OnSide(S.Piece) || FMath::Abs(S.X) > 100 || FMath::Abs(S.Y) > 100 || S.Org.ContainsNaN() || !FMath::IsFinite(S.Yaw)) { return; }
	if (!Afford(S.Piece)) { ClientSay(TEXT("Not enough planks")); return; } if (M->Count() >= UMazeBuilder::Most) { ClientSay(TEXT("That's as much as will stand out here")); return; } if (FVector::Dist(S.World().GetLocation(), Who()->GetActorLocation()) > 950.) { return; }
	const UMazeBuilder::FHouse H = M->House(S); const bool bFirst = !H.Num() && S.Piece == uint8(EMazeBuild::Floor) && !S.X && !S.Y && !S.Z; if (!bFirst && (!UMazeBuilder::Room(H, S) || !UMazeBuilder::Held(H, S))) { return; } if (H.Num()) { S.Yaw = H.begin()->Value->Slot.Yaw; S.Org = H.begin()->Value->Slot.Org; }
	const FString Why = M->Wrong(S, this); if (!Why.IsEmpty()) { ClientSay(Why); return; } const FMazePart& P = MazePartOf(S.Piece); const int32 New = FMath::Min(P.Planks, Count(EMazeItem::Plank)); Take(EMazeItem::Plank, New); Take(EMazeItem::PlankWeathered, P.Planks - New); Take(EMazeItem::Nails, P.Nails);
	if (const AMazeBuild* B = M->Put(S)) { const FVector At = B->GetComponentsBoundingBox(true).GetCenter(); if (Hands) { Hands->Hear(At, uint8(EMazeNoise::Knock), EMazeItem::Crate, false); Hands->Hear(At, uint8(EMazeNoise::Drop), EMazeItem::Plank, false); } }
}
void AMazePack::ServerUnbuild_Implementation(AMazeBuild* B)
{
	UMazeBuilder* M = GetWorld()->GetSubsystem<UMazeBuilder>(); if (!M || !Alive() || !B || B->bGone || HeldItem() != EMazeItem::Hammer || FVector::Dist(B->GetActorLocation(), Who()->GetActorLocation()) > 750.) { return; } if (!M->Loose(B)) { ClientSay(TEXT("Something is standing on it")); return; }
	const FMazePart& P = MazePartOf(B->Slot.Piece); B->Fall(0); int32 Over = Give(PC(), EMazeItem::Plank, P.Planks); for (; Over > 0; --Over) { AMazeLoot::Put(GetWorld(), EMazeItem::Plank, Who()->GetActorLocation() - FVector(0.f, 0.f, 90.f), 90.f * Over); } if (P.Nails && Give(PC(), EMazeItem::Nails, P.Nails)) { AMazeLoot::Put(GetWorld(), EMazeItem::Nails, Who()->GetActorLocation() - FVector(0.f, 0.f, 90.f), 0.f); }
}
void AMazePack::ServerDoor_Implementation(AMazeBuild* B) { if (Alive() && B && FVector::Dist(B->GetActorLocation(), Who()->GetActorLocation()) < 420.) { B->Use(); } }

// ---------------------------------------------------------------- automated check
bool UMazeBuildTest::ShouldCreateSubsystem(UObject* Outer) const
{
#if !UE_BUILD_SHIPPING
	return FParse::Param(FCommandLine::Get(), TEXT("MazeBuild")) || FString(FCommandLine::Get()).Contains(TEXT("-MazeBuildNet="));
#else
	return false;
#endif
}
#if !UE_BUILD_SHIPPING
/** Somewhere flat and empty. */
static bool BuildFlat(const UWorld* W, const FVector& From, FVector& Spot)
{
	Spot = From; FRandomStream R(5); for (int32 J = 0; J < 4000; ++J)
	{
		const FVector Q = From + FVector(R.FRandRange(-9000.f, 9000.f), R.FRandRange(-9000.f, 9000.f), 0.); double Lo = 1.e9, Hi = -1.e9; for (int32 X = -1; X <= 6; ++X) { for (int32 Y = -2; Y <= 3; ++Y) { const double G = AMazeFloor::At(W, Q + FVector(X * 300., Y * 300., 0.)); Lo = FMath::Min(Lo, G); Hi = FMath::Max(Hi, G); } } if (Hi - Lo > 55. || FMath::Max(FMath::Abs(Q.X), FMath::Abs(Q.Y)) > 21000.) { continue; }
		FHitResult H; if (W->SweepSingleByChannel(H, FVector(Q.X - 300., Q.Y + 150., Hi + 260.), FVector(Q.X + 1800., Q.Y + 150., Hi + 260.), FQuat::Identity, ECC_Camera, FCollisionShape::MakeBox(FVector(50., 850., 170.)))) { continue; } Spot = FVector(Q.X, Q.Y, Hi); return true;
	}
	return false;
}
#endif
/** -MazeBuildNet=host or join: the one who joined does the building, and both have to see the same house. */
void UMazeBuildTest::Net()
{
#if !UE_BUILD_SHIPPING
	UWorld* W = GetWorld(); AMazePlayerController* P = Cast<AMazePlayerController>(W->GetFirstPlayerController()); AMazeGameState* G = W->GetGameState<AMazeGameState>(); UMazeNet* N = UMazeNet::Get(W); UMazeBuilder* M = W->GetSubsystem<UMazeBuilder>(); if (!P || !G || !N || !M) { return; }
	static int32 S = 0; static double Began = FPlatformTime::Seconds(); const bool bHost = FString(FCommandLine::Get()).Contains(TEXT("MazeBuildNet=host")); auto Next = [&] { ++S; T = 0.f; bShot = false; }; auto Check = [&](const TCHAR* What, bool bOk, const FString& More = FString()) { Fails += !bOk; UE_LOG(LogMazeBuild, Display, TEXT("BUILD %s %s %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), What, *More); };
	auto Tap = [&](const FKey& Key) { P->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f)); P->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f)); }; auto First = [&](EMazeBuild Q) { for (TActorIterator<AMazeBuild> It(W); It; ++It) { if (!It->bGone && It->Piece() == Q) { return *It; } } return static_cast<AMazeBuild*>(nullptr); };
	if (FPlatformTime::Seconds() - Began > 170.) { Check(TEXT("net_time"), false, FString::FromInt(S)); P->ConsoleCommand(TEXT("quit")); Began += 1.e6; return; }
	if (W->GetNetMode() == NM_Standalone) { if (S == 0 && T > (bHost ? 6.f : 24.f)) { S = 1; if (bHost) { N->Host(); } else { N->JoinAddress(TEXT("127.0.0.1")); } } return; } if (S < 2) { S = 2; T = 0.f; }
	AMazePack* K = AMazePack::Of(P); AMazeCharacter* C = Cast<AMazeCharacter>(P->GetPawn());
	if (S == 2 && (!bHost || (G->PlayerArray.Num() > 1 && T > 5.f))) { if (bHost) { AMazeGameMode* GM = W->GetAuthGameMode<AMazeGameMode>(); AMazeSky::ForceHour = 15.f; GM->FirstShiftAt = GM->AmbientEvery = 1.e6f; P->Play(); } Next(); }
	else if (S == 3 && G->bRunning && G->RunTime > 9.f && K && C)
	{
		if (bHost) { FVector Sp; BuildFlat(W, C->GetActorLocation(), Sp); int32 J = 0; for (TActorIterator<AMazePack> It(W); It; ++It, ++J) { for (FMazeStack& X : It->Slots) { X = FMazeStack(); } It->Slots[0].Item = EMazeItem::Hammer; It->Slots[0].Many = 1; for (int32 I = 1; I < 5; ++I) { It->Slots[I].Item = EMazeItem::Plank; It->Slots[I].Many = 5; } It->Held = 0; if (It->Hands) { It->Hands->Item = EMazeItem::Hammer; } It->ForceNetUpdate(); if (AMazeCharacter* B = It->Who()) { const FVector At(Sp.X - 260., Sp.Y + (*It == K ? 900. : 0.), Sp.Z + 130.); B->TeleportTo(At, FRotator::ZeroRotator, false, true); } } } Next();
	}
	else if (S == 4 && T > 1.5f && !bShot && K) { bShot = true; P->SetControlRotation(FRotator(-32.f, 0.f, 0.f)); }
	else if (S == 4 && T > 4.f && K) { if (!bHost) { Check(TEXT("net_offers_a_floor"), K->Building() && K->BuildWhy.IsEmpty(), K->BuildWhy); Tap(EKeys::LeftMouseButton); } Next(); }
	else if (S == 5 && T > 3.f) { AMazeBuild* F = First(EMazeBuild::Floor); Check(TEXT("net_floor_seen_by_both"), F && M->Count() == 1, FString::FromInt(M->Count())); if (!bHost && F && K && C) { Check(TEXT("net_paid_for"), K->Planks() == 18, FString::FromInt(K->Planks())); FMazeSlot X = F->Slot; X.Piece = uint8(EMazeBuild::Doorway); X.Edge = 2; K->ServerBuild(X); X.Piece = uint8(EMazeBuild::Door); K->ServerBuild(X); } if (bHost && F) { K->Slots[6].Item = EMazeItem::Nails; for (TActorIterator<AMazePack> It(W); It; ++It) { It->Slots[6].Item = EMazeItem::Nails; It->Slots[6].Many = 2; It->ForceNetUpdate(); if (*It != K && It->Who()) { It->Who()->TeleportTo(F->GetActorLocation() + FVector(0., 0., 95.), F->GetActorRotation(), false, true); } } } Next(); }
	else if (S == 6 && T > 2.f && !bShot) { bShot = true; if (AMazeBuild* F = First(EMazeBuild::Floor); F && !bHost && K) { FMazeSlot X = F->Slot; X.Edge = 2; X.Piece = uint8(EMazeBuild::Door); K->ServerBuild(X); X.Edge = 0; X.X = 3; X.Piece = uint8(EMazeBuild::Roof); K->ServerBuild(X); } }
	else if (S == 6 && T > 5.f) { Check(TEXT("net_doorway_and_door_seen_by_both"), First(EMazeBuild::Doorway) && First(EMazeBuild::Door) && M->Count() == 3, FString::FromInt(M->Count())); if (!bHost && K) { if (AMazeBuild* D = First(EMazeBuild::Door)) { K->ServerDoor(D); } } Next(); }
	else if (S == 7 && T > 3.f) { const AMazeBuild* D = First(EMazeBuild::Door); Check(TEXT("net_door_opens_for_both"), D && D->bOpen); if (!bHost && K) { if (AMazeBuild* X = First(EMazeBuild::Door)) { K->ServerUnbuild(X); } } Next(); }
	else if (S == 8 && T > 3.f) { Check(TEXT("net_taken_down_for_both"), !First(EMazeBuild::Door) && M->Count() == 2, FString::FromInt(M->Count())); FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("SelfTest/build_") + (bHost ? TEXT("net_host") : TEXT("net_join")) + TEXT(".png"), true, false); Next(); }
	else if (S == 9 && T > (bHost ? 5.f : 2.f)) { UE_LOG(LogMazeBuild, Display, TEXT("BUILD DONE %d failed"), Fails); P->ConsoleCommand(TEXT("quit")); Next(); }
#endif
}
void UMazeBuildTest::Tick(float Dt)
{
	Super::Tick(Dt); T += Dt; if (FString(FCommandLine::Get()).Contains(TEXT("-MazeBuildNet="))) { Net(); return; }
#if !UE_BUILD_SHIPPING
	UWorld* W = GetWorld(); AMazePlayerController* P = Cast<AMazePlayerController>(W->GetFirstPlayerController()); AMazeGameMode* GM = W->GetAuthGameMode<AMazeGameMode>(); AMazePack* K = AMazePack::Of(P); AMazeCharacter* C = P ? Cast<AMazeCharacter>(P->GetPawn()) : nullptr; UMazeBuilder* M = W->GetSubsystem<UMazeBuilder>(); if (!GM || !C || !K || !M) { return; }
	auto Next = [&] { ++Step; T = 0.f; bShot = false; Sub = 0; }; auto Check = [&](const TCHAR* What, bool bOk, const FString& More = FString()) { Fails += !bOk; UE_LOG(LogMazeBuild, Display, TEXT("BUILD %s %s %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), What, *More); };
	auto Snap = [&](const TCHAR* N, float When) { if (!bShot && T > When) { bShot = true; FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("SelfTest/build_") + N + TEXT(".png"), true, false); } };
	auto Tap = [&](const FKey& Key) { P->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f)); P->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f)); };
	auto Kit = [&] { for (FMazeStack& S : K->Slots) { S = FMazeStack(); } K->Slots[0].Item = EMazeItem::Hammer; K->Slots[0].Many = 1; for (int32 J = 1; J < 12; ++J) { K->Slots[J].Item = J < 11 ? EMazeItem::Plank : EMazeItem::Nails; K->Slots[J].Many = 5; } K->Held = 0; };
	auto Press = [&](const FKey& Key, bool b) { P->InputKey(FInputKeyEventArgs::CreateSimulated(Key, b ? IE_Pressed : IE_Released, b ? 1.f : 0.f)); }; auto Get = [&](uint8 G, int32 X, int32 Y, int32 Z, uint8 E) { const UMazeBuilder::FHouse Hs = M->House(Home); AMazeBuild* const* B = Hs.Find(UMazeBuilder::Key(G, X, Y, Z, E)); return B ? *B : nullptr; };
	auto At = [&](double X, double Y, double Z) { return Home.Frame().TransformPosition(FVector(X, Y, Z)); };
	auto Stand = [&](const FVector& L, float Yaw, float Pitch) { C->GetCharacterMovement()->StopMovementImmediately(); C->SetActorLocation(L, false, nullptr, ETeleportType::TeleportPhysics); P->SetControlRotation(FRotator(Pitch, Yaw, 0.f)); C->SetActorRotation(FRotator(0.f, Yaw, 0.f)); C->FaceNow(); };
	auto Cam = [&](const FVector& A, const FVector& To, float Fov = 80.f) { if (!Eye) { Eye = W->SpawnActor<ACameraActor>(); } ACameraActor* E = Cast<ACameraActor>(Eye); E->GetCameraComponent()->bConstrainAspectRatio = false; E->GetCameraComponent()->SetFieldOfView(Fov); E->SetActorLocationAndRotation(A, (To - A).Rotation()); P->SetViewTarget(E); };
	auto Add = [&](EMazeBuild Q, int32 X, int32 Y, int32 Z, uint8 Edge, uint8 Flip = 0) { FMazeSlot S = Home; S.Piece = uint8(Q); S.X = int8(X); S.Y = int8(Y); S.Z = int8(Z); S.Edge = Edge; const UMazeBuilder::FHouse H = M->House(S); UMazeBuilder::Face(H, S, S.Yaw, Flip); const bool bR = UMazeBuilder::Room(H, S), bH = UMazeBuilder::Held(H, S); const FString Why = M->Wrong(S, K); if (!bR || !bH || !Why.IsEmpty()) { UE_LOG(LogMazeBuild, Display, TEXT("BUILD no: %s %d %d %d side %d room %d held %d %s"), MazePartOf(S.Piece).Name, X, Y, Z, Edge, bR, bH, *Why); return false; } return M->Put(S) != nullptr; };
	K->Vital[0] = K->Vital[1] = K->Vital[2] = 100.f; static FVector Spot; static int32 Was = 0;
	switch (Step)
	{
	case 0: if (P->Screen == EMazeScreen::Main && T > 8.f) { AMazeSky::ForceHour = 15.f; GM->FirstShiftAt = GM->AmbientEvery = 1.e6f; P->Play(); Next(); } break;
	case 1:
	{
		if (T < 12.f) { break; } for (int32 J = 0; J <= int32(EMazeBuild::Count); ++J) { FMazeSlot S; S.Piece = uint8(FMath::Min(J, int32(EMazeBuild::Count) - 1)); const FString N = FString(TEXT("T_Pack_")) + MazePartOf(S.Piece).Icon; if (!LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Maze/Pack/%s.%s"), *N, *N))) { Check(TEXT("icon"), false, N); } } for (const TCHAR* N : { TEXT("Floor"), TEXT("Legs"), TEXT("Wall"), TEXT("Doorway"), TEXT("Window"), TEXT("LowWall"), TEXT("Door"), TEXT("Stairs"), TEXT("Roof"), TEXT("Gable"), TEXT("Gable2"), TEXT("Steps") }) { UStaticMesh* Ms = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Maze/Build/SM_Build_%s.SM_Build_%s"), N, N)); Check(TEXT("mesh"), Ms != nullptr, FString(N) + (Ms ? TEXT(" ") + Ms->GetBoundingBox().ToString() : FString())); }
		const bool bGot = BuildFlat(W, C->GetActorLocation(), Spot);
		Check(TEXT("found_a_flat_spot"), bGot, Spot.ToCompactString()); Kit(); Stand(FVector(Spot.X - 260., Spot.Y, AMazeFloor::At(W, Spot - FVector(260., 0., 0.)) + 95.), 0.f, -32.f); Next(); break;
	}
	case 2: Snap(TEXT("01_first_floor"), 1.2f); if (T > 1.8f) { Check(TEXT("hammer_is_for_building"), K->Building()); Check(TEXT("offers_a_floor"), K->BuildWhy.IsEmpty(), K->BuildWhy); Was = K->Planks(); Tap(EKeys::LeftMouseButton); Next(); } break;
	case 3: if (T > 1.6f) { Check(TEXT("click_puts_it_down"), M->Count() == 1); Check(TEXT("costs_planks"), K->Planks() == Was - 2, FString::Printf(TEXT("%d to %d"), Was, K->Planks())); for (TActorIterator<AMazeBuild> It(W); It; ++It) { Home = It->Slot; } Home.Piece = 0; if (M->Count() != 1) { UE_LOG(LogMazeBuild, Display, TEXT("BUILD DONE %d failed"), Fails); P->ConsoleCommand(TEXT("quit")); Step = 99; break; } Tap(EKeys::MouseScrollDown); Stand(At(-60., 0., 95.), Home.Yaw, -12.f); Next(); } break;
	case 4: Snap(TEXT("02_wall_ghost"), 1.f); if (T > 1.5f) { Check(TEXT("wheel_picks_a_wall"), K->BuildPick == 1); Check(TEXT("offers_a_wall"), K->BuildWhy.IsEmpty(), K->BuildWhy); Tap(EKeys::LeftMouseButton); Next(); } break;
	case 5:
		if (T < 1.6f) { break; } { const UMazeBuilder::FHouse H = M->House(Home); AMazeBuild* const* B = H.Find(UMazeBuilder::Key(1, 0, 0, 0, 2)); Check(TEXT("wall_on_the_far_side"), M->Count() == 2 && B != nullptr, FString::FromInt(M->Count())); if (B) { const FVector Out = (*B)->GetActorTransform().TransformVectorNoScale(FVector(0., -1., 0.)); Check(TEXT("boards_face_out"), (Out | FRotator(0.f, Home.Yaw, 0.f).Vector()) > .9); (*B)->Destroy(); } }
		// The rest of the house goes up by the same rules. Three squares deep, two across, with a stair to one side.
		Stand(At(-900., -900., 200.), 0.f, 0.f); { int32 Ok = 0, Of = 0; auto Do = [&](bool b) { ++Of; Ok += b; }; FMazeSlot Bad = Home; Bad.Piece = uint8(EMazeBuild::Roof); Check(TEXT("no_roof_on_nothing"), !UMazeBuilder::Held(M->House(Home), Bad)); for (int32 X = 0; X < 2; ++X) { for (int32 Y = 0; Y < 2; ++Y) { if (X || Y) { Do(Add(EMazeBuild::Floor, X, Y, 0, 0)); } } }
		for (int32 Y = 0; Y < 2; ++Y) { Do(Add(Y ? EMazeBuild::Wall : EMazeBuild::Window, -1, Y, 0, 2)); Do(Add(Y ? EMazeBuild::Window : EMazeBuild::Wall, 1, Y, 0, 2)); } Do(Add(EMazeBuild::Doorway, 0, -1, 0, 1)); Do(Add(EMazeBuild::Door, 0, -1, 0, 1)); Do(Add(EMazeBuild::Window, 1, -1, 0, 1)); Do(Add(EMazeBuild::Wall, 0, 1, 0, 1)); Do(Add(EMazeBuild::Wall, 1, 1, 0, 1)); Do(Add(EMazeBuild::Steps, 0, -1, 0, 1));
		for (int32 X = 0; X < 2; ++X) { for (int32 Y = 0; Y < 2; ++Y) { Do(Add(EMazeBuild::Roof, X, Y, 0, 0)); } } for (const int32 Y : { -1, 1 }) { for (int32 X = 0; X < 2; ++X) { Do(Add(EMazeBuild::Gable, X, Y, 0, 1)); } }
		for (int32 X = 2; X < 5; ++X) { Do(Add(EMazeBuild::Floor, X, 0, 0, 0)); } Do(Add(EMazeBuild::Stairs, 3, 0, 0, 0)); Do(Add(EMazeBuild::Wall, 4, 0, 0, 2)); Do(Add(EMazeBuild::Floor, 4, 0, 1, 0)); Do(Add(EMazeBuild::LowWall, 4, 0, 1, 2)); Do(Add(EMazeBuild::LowWall, 4, 0, 1, 1)); Do(Add(EMazeBuild::LowWall, 3, 0, 0, 1)); Check(TEXT("whole_house_goes_up"), Ok == Of, FString::Printf(TEXT("%d of %d"), Ok, Of));
		const UMazeBuilder::FHouse H = M->House(Home); int32 Turned = 0; for (int32 X = 0; X < 2; ++X) { for (int32 Y = 0; Y < 2; ++Y) { AMazeBuild* const* R = H.Find(UMazeBuilder::Key(4, X, Y, 0, 0)); Turned += R && (*R)->Slot.Turn == (X ? 2 : 0); } } Check(TEXT("roof_makes_a_ridge"), Turned == 4, FString::FromInt(Turned)); } Cam(At(-620., -900., 260.), At(330., 130., 150.)); Next(); break;
	case 6: Snap(TEXT("03_house"), 2.5f); if (T > 3.2f) { Cam(At(1500., -900., 380.), At(650., 100., 170.)); Next(); } break;
	case 7: Snap(TEXT("04_side"), 1.5f); if (T > 2.f) { Cam(At(900., 1150., 330.), At(300., 100., 190.)); Next(); } break;
	case 8: Snap(TEXT("05_back"), 1.5f); if (T > 2.f) { P->SetViewTarget(C); Kit(); Stand(At(0., -430., 100.), Home.Yaw + 90.f, -3.f); Next(); } break;
	case 9: Snap(TEXT("06_at_the_door"), 1.f); if (T > 1.4f && Sub == 0) { Sub = 1; Stand(At(0., -300., 40.), Home.Yaw + 90.f, 0.f); } if (T > 2.2f && Sub == 1) { Sub = 2; Check(TEXT("says_open"), K->Tap.Contains(TEXT("Open")), K->Tap); if (AMazeBuild* D = Get(2, 0, -1, 0, 1)) { K->ServerDoor(D); } } if (T > 3.2f && Sub == 2) { Sub = 3; Press(EKeys::W, true); } if (T > 4.5f) { Press(EKeys::W, false); const FVector L = Home.Frame().InverseTransformPosition(C->GetActorLocation()); Check(TEXT("up_the_steps_and_in"), L.Y > -110. && FMath::Abs(L.Z - 92.) < 12., L.ToCompactString()); Check(TEXT("indoors_isnt_grass"), !C->OnGrass()); Stand(At(-60., 420., 95.), Home.Yaw - 50.f, 4.f); Next(); } break;
	case 10: Snap(TEXT("07_inside"), 1.5f); if (T > 2.f) { Press(EKeys::S, true); Next(); } break;
	case 11: if (T > 1.5f) { Press(EKeys::S, false); const FVector L = Home.Frame().InverseTransformPosition(C->GetActorLocation()); Check(TEXT("walls_are_solid"), L.X > -160. && L.Y < 460. && FMath::Abs(L.Z - 92.) < 12., L.ToCompactString()); Stand(At(660., 0., 95.), Home.Yaw, 10.f); Next(); } break;
	case 12: Snap(TEXT("08_stairs"), .6f); if (T > 1.f && Sub == 0) { Sub = 1; Press(EKeys::W, true); } if (T > 2.35f) { Press(EKeys::W, false); const FVector L = Home.Frame().InverseTransformPosition(C->GetActorLocation()); Check(TEXT("up_the_stairs"), L.X > 1060. && FMath::Abs(L.Z - 377.) < 14., L.ToCompactString()); Stand(At(1200., 0., 380.), Home.Yaw + 180.f, -12.f); Next(); } break;
	case 13: Snap(TEXT("09_from_upstairs"), 1.f); if (T > 1.5f) { AMazeBuild* F = Get(1, 4, 0, 0, 2); Check(TEXT("wont_pull_the_wall_from_under_it"), F && !M->Loose(F)); Kit(); Was = K->Planks(); const int32 N = M->Count(); if (AMazeBuild* L = Get(1, 4, 0, 1, 1)) { Stand(At(1200., 0., 380.), Home.Yaw + 180.f, -12.f); K->ServerUnbuild(L); } Check(TEXT("take_down_gives_it_back"), M->Count() == N - 1 && K->Planks() == Was + 1, FString::Printf(TEXT("%d pieces %d planks"), M->Count() - N, K->Planks() - Was)); Stand(At(-900., -900., 200.), 0.f, 0.f); if (F) { F->Knock(99.f); } Next(); } break;
	case 14: if (T > .5f) { const UMazeBuilder::FHouse H = M->House(Home); Check(TEXT("upstairs_comes_down_with_it"), !H.Contains(UMazeBuilder::Key(0, 4, 0, 1, 0)) && !H.Contains(UMazeBuilder::Key(1, 4, 0, 1, 2)) && H.Contains(UMazeBuilder::Key(0, 4, 0, 0, 0))); P->SetViewTarget(C); Kit(); K->BuildPick = 6; Stand(At(660., 0., 95.), Home.Yaw + 180.f, 0.f); Next(); } break;
	case 15: Snap(TEXT("10_menu"), 1.f); if (T > 1.5f) { Tap(EKeys::R); Next(); } break;
	case 16: if (T > .5f) { Check(TEXT("r_goes_back_to_smashing"), !K->Building()); Was = Get(1, 0, 1, 0, 1) != nullptr; FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; if (ACharacter* Z = W->SpawnActor<ACharacter>(At(40., 700., 130.), FRotator::ZeroRotator, Sp)) { Z->GetCharacterMovement()->bRunPhysicsWithNoController = true; Z->GetCharacterMovement()->SetMovementMode(MOVE_Falling); Eye2 = Z; } Cam(At(-500., 1250., 330.), At(150., 450., 120.)); Next(); } break;
	case 17: if (ACharacter* Z = Cast<ACharacter>(Eye2)) { Z->AddMovementInput(Home.Frame().TransformVectorNoScale(FVector(0., -1., 0.)), 1.f); } if (T > 4.f && Sub == 0) { Sub = 1; Check(TEXT("walls_keep_it_out_for_a_while"), Was && Get(1, 0, 1, 0, 1)); } Snap(TEXT("11_broken_in"), 12.5f); if (T > 13.f) { { const FVector Zl = Eye2 ? Home.Frame().InverseTransformPosition(Eye2->GetActorLocation()) : FVector::ZeroVector; Check(TEXT("but_not_for_ever"), !Get(1, 0, 1, 0, 1), Zl.ToCompactString()); } UE_LOG(LogMazeBuild, Display, TEXT("BUILD DONE %d failed"), Fails); P->ConsoleCommand(TEXT("quit")); Next(); } break;
	default: break;
	}
#endif
}
