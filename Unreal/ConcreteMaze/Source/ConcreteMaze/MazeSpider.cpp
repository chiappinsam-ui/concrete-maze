#include "MazeSpider.h"
#include "Animation/AnimNodeBase.h"
#include "MazeActors.h"
#include "MazeAmbience.h"
#include "MazeBody.h"
#include "MazeGame.h"
#include "MazeHut.h"
#include "MazeNet.h"
#include "MazePlates.h"
#include "MazeSky.h"
#include "MazeTable.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Camera/PlayerCameraManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Net/UnrealNetwork.h"
#include "ReferenceSkeleton.h"
#include "UnrealClient.h"
DEFINE_LOG_CATEGORY_STATIC(LogSpider, Log, All);
namespace SpiderRig
{
	// Written by characters/mech_spider/game/3_rig_header.py from the Blender rig.
#include "MazeSpiderRig.inl"
	static const TCHAR* Leg[8] = { TEXT("L1"), TEXT("L2"), TEXT("L3"), TEXT("L4"), TEXT("R1"), TEXT("R2"), TEXT("R3"), TEXT("R4") };
	static const TCHAR* Seg[6] = { TEXT("Coxa"), TEXT("Femur"), TEXT("Patella"), TEXT("Tibia"), TEXT("Meta"), TEXT("Claw") };
	static const TCHAR* Ram[4] = { TEXT("Lift"), TEXT("Knee"), TEXT("Ankle"), TEXT("Claw") };
	static const int32 RamA[4] = { 0, 1, 3, 4 }, RamB[4] = { 1, 3, 4, 5 };
	}
static const TCHAR* SpiName(ESpider S) { static const TCHAR* N[] = { TEXT("Away"), TEXT("Roam"), TEXT("Listen"), TEXT("Stalk"), TEXT("Screech"), TEXT("Chase"), TEXT("Search"), TEXT("Kill"), TEXT("Hunt") }; return N[int32(S)]; }
static float SpiEase(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }
static float SpiMix(float A, float B, float Rate, float Dt) { return A + (B - A) * (1.f - FMath::Exp(-Rate * Dt)); }
static constexpr float SpiHalfHigh = 120.f;

// ---------------------------------------------------------------- pose
bool FMazeSpiderProxy::Evaluate(FPoseContext& Output)
{
	Output.ResetToRefPose(); if (!Bones.Num()) { return true; } const FBoneContainer& C = Output.Pose.GetBoneContainer();
	for (const FCompactPoseBoneIndex I : Output.Pose.ForEachBoneIndex())
	{
		const FCompactPoseBoneIndex Up = C.GetParentBoneIndex(I); if (Up.GetInt() < 0) { continue; } const int32 M = C.MakeMeshPoseIndex(I).GetInt(), P = C.MakeMeshPoseIndex(Up).GetInt(); if (!Bones.IsValidIndex(M) || !Bones.IsValidIndex(P)) { continue; }
		FTransform L = Bones[M].GetRelativeTransform(Bones[P]); L.NormalizeRotation(); Output.Pose[I] = L;
	}
	return true;
}
void UMazeSpiderAnim::NativeUpdateAnimation(float Dt) { Super::NativeUpdateAnimation(Dt); if (const AMazeSpider* S = Cast<AMazeSpider>(GetOwningActor())) { GetProxyOnGameThread<FMazeSpiderProxy>().Bones = S->Bones; } }

// ---------------------------------------------------------------- set up
AMazeSpider::AMazeSpider()
{
	PrimaryActorTick.bCanEverTick = true; bReplicates = true; bAlwaysRelevant = true; SetReplicatingMovement(true); SetNetUpdateFrequency(30.f); SetMinNetUpdateFrequency(15.f); AutoPossessAI = EAutoPossessAI::Disabled; SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UCapsuleComponent* C = GetCapsuleComponent(); C->InitCapsuleSize(115.f, SpiHalfHigh); C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore); C->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); C->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	UCharacterMovementComponent* M = GetCharacterMovement(); M->bRunPhysicsWithNoController = true; M->bOrientRotationToMovement = true; M->RotationRate = FRotator(0.f, 200.f, 0.f); M->MaxAcceleration = 1400.f; M->BrakingDecelerationWalking = 1600.f; M->MaxStepHeight = 45.f; M->GravityScale = 2.f; M->bUseRVOAvoidance = false; bUseControllerRotationYaw = false;
	USkeletalMeshComponent* B = GetMesh(); B->SetUsingAbsoluteLocation(true); B->SetUsingAbsoluteRotation(true); B->SetCollisionEnabled(ECollisionEnabled::NoCollision); B->SetGenerateOverlapEvents(false); B->bReceivesDecals = false; B->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose; B->BoundsScale = 1.8f;
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow")); Glow->SetupAttachment(B); Glow->SetIntensityUnits(ELightUnits::Candelas); Glow->SetIntensity(0.f); Glow->SetAttenuationRadius(300.f); Glow->SetSourceRadius(6.f); Glow->SetLightColor(FLinearColor(1.f, .34f, .12f)); Glow->SetCastShadows(false);
}
void AMazeSpider::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps); DOREPLIFETIME(AMazeSpider, State); DOREPLIFETIME(AMazeSpider, Victim); DOREPLIFETIME(AMazeSpider, Prey); DOREPLIFETIME(AMazeSpider, bWall); DOREPLIFETIME(AMazeSpider, WallN); DOREPLIFETIME(AMazeSpider, High); DOREPLIFETIME(AMazeSpider, Hold); DOREPLIFETIME(AMazeSpider, Smash); DOREPLIFETIME(AMazeSpider, Slump); DOREPLIFETIME(AMazeSpider, HitN); DOREPLIFETIME(AMazeSpider, RunFrom); DOREPLIFETIME(AMazeSpider, bOver); DOREPLIFETIME(AMazeSpider, bFlat);
}
AMazeSpider* AMazeSpider::Get(const UObject* Ctx) { if (const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr) { for (TActorIterator<AMazeSpider> It(W); It; ++It) { return *It; } } return nullptr; }
AMazeGameState* AMazeSpider::Maze() const { return GetWorld()->GetGameState<AMazeGameState>(); }
void AMazeSpider::BeginPlay()
{
	Super::BeginPlay(); USkeletalMeshComponent* B = GetMesh(); B->AddTickPrerequisiteActor(this);
	if (USkeletalMesh* S = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Maze/Spider/SK_Spider.SK_Spider"))) { B->SetSkeletalMesh(S); B->SetWorldScale3D(FVector(Size)); Glow->SetAttenuationRadius(300.f * Size); B->SetAnimInstanceClass(UMazeSpiderAnim::StaticClass()); Rig(); } else { UE_LOG(LogSpider, Warning, TEXT("no spider body")); }
	Learn(); if (HasAuthority()) { PutAway(); } else { OnRep_State(); }
}
void AMazeSpider::Rig()
{
	const FReferenceSkeleton& K = GetMesh()->GetSkeletalMeshAsset()->GetRefSkeleton(); const TArray<FTransform>& L = K.GetRefBonePose(); Ref.SetNum(L.Num()); for (int32 I = 0; I < L.Num(); ++I) { const int32 P = K.GetParentIndex(I); Ref[I] = P >= 0 ? L[I] * Ref[P] : L[I]; } Bones = Ref;
	auto Find = [&](const FString& N) { const int32 I = K.FindBoneIndex(FName(*N)); if (I < 0) { UE_LOG(LogSpider, Warning, TEXT("bone %s is missing"), *N); } return I; }; bRig = true;
	for (int32 I = 0; I < 8; ++I)
	{
		FLeg& G = Legs[I]; for (int32 S = 0; S < 6; ++S) { G.B[S] = Find(FString(SpiderRig::Leg[I]) + TEXT("_") + SpiderRig::Seg[S]); if (G.B[S] < 0) { bRig = false; return; } G.Rest[S] = Ref[G.B[S]]; G.J[S] = G.Rest[S].GetLocation(); }
		const int32 Tp = Find(FString(SpiderRig::Leg[I]) + TEXT("_Tip")); if (Tp < 0) { bRig = false; return; } G.J[6] = Ref[Tp].GetLocation(); G.F = (G.J[2] - G.J[1]).GetSafeNormal2D(); G.Yaw = 0.f; G.T = 0.f; G.Dur = .2f; G.bStep = false; G.Foot = G.From = G.To = G.Tip = G.J[6];
		for (int32 S = 0; S < 5; ++S) { const FVector D = G.J[S + 2] - G.J[S + 1]; G.Len[S] = D.Size(); G.Elev[S] = FMath::Atan2(D.Z, D | G.F); G.A[S] = 0.f; }
	}
	static const float RamR[4] = { 3.1f, 2.8f, 2.1f, 1.35f }; Rams.Reset();
	for (int32 I = 0; I < 8; ++I) { for (int32 R = 0; R < 4; ++R)
	{
		FRam M; const FString N = FString(SpiderRig::Leg[I]) + TEXT("_") + SpiderRig::Ram[R]; M.Barrel = Find(TEXT("barrel_") + N); M.Rod = Find(TEXT("rod_") + N); if (M.Barrel < 0 || M.Rod < 0) { bRig = false; return; } M.N = SpiderRig::Sleeves[R]; for (int32 S = 0; S < M.N; ++S) { M.Sleeve[S] = Find(FString::Printf(TEXT("sleeve%d_"), S + 1) + N); if (M.Sleeve[S] < 0) { bRig = false; return; } }
		M.Leg = I; M.SegA = SpiderRig::RamA[R]; M.SegB = SpiderRig::RamB[R]; M.E = SpiderRig::RamLen[I][R]; M.Max = M.E + (M.N + 1) * (M.E - 1.6f * RamR[R] * 1.1f); M.RB = Ref[M.Barrel]; M.RR = Ref[M.Rod]; M.DB = (M.RR.GetLocation() - M.RB.GetLocation()).GetSafeNormal(); M.DR = -M.DB; Rams.Add(M);
	} }
	Torso = { Find(TEXT("body")) }; Abd = Find(TEXT("abdomen")); for (int32 S = 0; S < 2; ++S) { const TCHAR* C = S ? TEXT("R") : TEXT("L"); Chel[S] = Find(FString(TEXT("chelicera_")) + C); Fang[S] = Find(FString(TEXT("fang_")) + C); const TCHAR* P[3] = { TEXT("1_Femur"), TEXT("2_Tibia"), TEXT("3_Claw") }; for (int32 Q = 0; Q < 3; ++Q) { Palp[S][Q] = Find(FString::Printf(TEXT("Palp_%s_%s"), C, P[Q])); } }
	if (Torso[0] < 0 || Abd < 0 || Chel[0] < 0 || Chel[1] < 0 || Fang[0] < 0 || Fang[1] < 0) { bRig = false; }
	UE_LOG(LogSpider, Display, TEXT("rig %s: %d bones, %d rams, L1 foot at %s"), bRig ? TEXT("ready") : TEXT("BROKEN"), Ref.Num(), Rams.Num(), *Legs[0].J[6].ToCompactString());
}
void AMazeSpider::PutAway()
{
	Edges.Reset(); if (Victim) { Victim->GetCharacterMovement()->SetMovementMode(MOVE_Walking); } Victim = nullptr; Prey = nullptr; Spot = nullptr; bWall = bFlat = false; Calm = SinceFun = Dawn = 0.f; Go(ESpider::Away); SetActorHiddenInGame(true); SetActorEnableCollision(false); GetCharacterMovement()->SetMovementMode(MOVE_None); GetCharacterMovement()->StopMovementImmediately(); SetActorLocation(FVector(0.f, 0.f, -3000.f), false, nullptr, ETeleportType::TeleportPhysics); GetMesh()->SetWorldLocation(FVector(0.f, 0.f, -3000.f));	// the body does not follow the actor by itself
}
void AMazeSpider::Go(ESpider S)
{
	if (!HasAuthority() || State == S) { return; } const ESpider Was = State; State = S; UE_LOG(LogSpider, Display, TEXT("SPI %s -> %s at %s t=%.1f%s"), SpiName(Was), SpiName(S), *GetActorLocation().ToCompactString(), Maze() ? Maze()->RunTime : 0.f, bWall ? TEXT(" on the wall") : TEXT(""));
	const bool bAway = S == ESpider::Away; SetActorHiddenInGame(bAway); SetActorEnableCollision(!bAway); GetCharacterMovement()->SetMovementMode(bAway ? MOVE_None : MOVE_Walking); OnRep_State(); ForceNetUpdate();
}
void AMazeSpider::OnRep_State()
{
	Since = 0.f; AMazeGameState* G = Maze(); if (!G) { return; } const FVector P = bPlaced ? Face() : GetActorLocation(); const APlayerController* PC = GetWorld()->GetFirstPlayerController(); const APawn* Me = PC ? PC->GetPawn() : nullptr;
	if (State == ESpider::Away) { bPlaced = false; ClimbA = ClimbS = FlatA = 0.f; Drops.Reset(); if (Gore) { Gore->ClearInstances(); } if (Puddle) { Puddle->ClearInstances(); } }
	else if (State == ESpider::Listen) { G->PlayAt(*FString::Printf(TEXT("SW_Spi_Listen_%d"), FMath::RandRange(1, 3)), P, .9f, FMath::FRandRange(.9f, 1.1f), 1); G->PlayAt(*FString::Printf(TEXT("SW_Spi_Hiss_%d"), FMath::RandRange(1, 3)), P, .6f, .9f, 0); }
	else if (State == ESpider::Screech) { G->PlayAt(TEXT("SW_Spi_Screech"), P, 1.f, FMath::FRandRange(.72f, .8f), 1); if (Me && Prey == Me) { G->Play2D(TEXT("SW_Jan_Sting"), .7f, .9f); } }
	else if (State == ESpider::Chase) { G->PlayAt(FMath::RandBool() ? TEXT("SW_Spi_Lunge_1") : TEXT("SW_Spi_Lunge_2"), P, 1.f, FMath::FRandRange(.72f, .84f), 1); G->PlayAt(*FString::Printf(TEXT("SW_Spi_Roar_%d"), FMath::RandRange(1, 3)), P, 1.f, 1.08f, 1); NextGrowl = 3.f; }
	else if (State == ESpider::Hunt) { NextGrowl = FMath::FRandRange(2.6f, 4.f); G->PlayAt(*FString::Printf(TEXT("SW_Spi_Roar_%d"), FMath::RandRange(1, 3)), P, 1.f, FMath::FRandRange(.92f, 1.04f), 1); if (Me && Prey == Me) { G->Play2D(TEXT("SW_Jan_Sting"), .55f, .85f); } }
	else if (State == ESpider::Search) { G->PlayAt(TEXT("SW_Spi_Lost"), P, .9f, FMath::FRandRange(.94f, 1.04f), 1); }
}
FVector AMazeSpider::Face() const { return bPlaced && Chel[0] >= 0 && Bones.IsValidIndex(Chel[1]) ? GetMesh()->GetComponentTransform().TransformPosition((Bones[Chel[0]].GetLocation() + Bones[Chel[1]].GetLocation()) * .5f) : GetActorLocation(); }

// ---------------------------------------------------------------- finding the way. Same map the Janitor uses, its own copy of it.
void AMazeSpider::Learn()
{
	if (Node.Num()) { return; }
	for (TActorIterator<AMazeExit> E(GetWorld()); E; ++E)
	{
		if (!E->Nodes.Num()) { continue; } for (const FVector2D& P : E->Nodes) { Bins.FindOrAdd(FIntPoint(FMath::FloorToInt(P.X / 1200.), FMath::FloorToInt(P.Y / 1200.))).Add(Node.Num()); Node.Add(AMazeFloor::On(this, FVector(P.X, P.Y, 0.))); }
		Near_.SetNum(Node.Num()); for (int32 I = 0; I + 1 < E->Links.Num(); I += 2) { const int32 A = E->Links[I], B = E->Links[I + 1]; if (Node.IsValidIndex(A) && Node.IsValidIndex(B)) { Near_[A].Add(B); Near_[B].Add(A); } } break;
	}
	if (!Node.Num()) { Node.Add(FVector::ZeroVector); Near_.SetNum(1); Bins.FindOrAdd(FIntPoint(0, 0)).Add(0); UE_LOG(LogSpider, Warning, TEXT("no map of the maze")); }
}
int32 AMazeSpider::CellAt(const FVector& P) const
{
	const FIntPoint C(FMath::FloorToInt(P.X / 1200.), FMath::FloorToInt(P.Y / 1200.)); int32 Best = -1, Plain = 0; double D = 1.e18, Dp = 1.e18;
	for (int32 R = 2; R < 200 && Dp > 1.e17; R *= 3) { for (int32 I = -R; I <= R; ++I) { for (int32 J = -R; J <= R; ++J) { if (const TArray<int32>* B = Bins.Find(C + FIntPoint(I, J))) { for (const int32 K : *B) { const double Q = FVector::DistSquared2D(Node[K], P); if (Q < Dp) { Dp = Q; Plain = K; } if (Q < D && Q < 1500. * 1500. && Clear(P, Node[K], 20.f)) { D = Q; Best = K; } } } } } }
	return Best >= 0 ? Best : Plain;
}
FVector AMazeSpider::Centre(int32 C) const { return Node.IsValidIndex(C) ? Node[C] : FVector::ZeroVector; }
bool AMazeSpider::Clear(const FVector& A, const FVector& B, float R) const { FCollisionQueryParams Q(NAME_None, false, this); return AMazeFloor::Way(GetWorld(), A, B, 115.f, R, Q); }
bool AMazeSpider::Open(int32 A, int32 B)
{
	if (A > B) { Swap(A, B); } const int64 K = int64(A) * 100000 + B; const float Now = GetWorld()->GetTimeSeconds(); if (const TPair<uint8, float>* E = Edges.Find(K)) { if (Now < E->Value) { return E->Key != 0; } }
	const FVector X = (Centre(A) + Centre(B)) * .5f; bool bMoves = X.SizeSquared2D() > FMath::Square(AMazePlates::R0 - 1400.f); if (const AMazeGameState* G = Maze()) { for (const AMazeMover* M : G->Movers) { if (M && (FVector::DistSquared2D(M->LocA, X) < 4.e6 || FVector::DistSquared2D(M->LocB, X) < 4.e6 || (M->Kind == EMazeMoverKind::Swing && FVector::DistSquared2D(M->Pivot, X) < 4.e6))) { bMoves = true; break; } } }
	const bool b = Clear(Centre(A), Centre(B), 110.f); Edges.Add(K, TPair<uint8, float>(b ? 1 : 0, bMoves ? Now + FMath::FRandRange(.7f, 1.3f) : 1.e9f)); return b;
}
AMazeSpider::FWay AMazeSpider::Flood(int32 Start, int32 Far, int32 Stop)
{
	FWay W; W.From.Init(-1, Node.Num()); W.Steps.Init(-1, Node.Num()); W.Steps[Start] = 0; TArray<int32> Q; Q.Add(Start);
	for (int32 K = 0; K < Q.Num(); ++K) { const int32 C = Q[K]; if (C == Stop) { break; } if (W.Steps[C] >= Far) { continue; } for (const int32 D : Near_[C]) { if (W.Steps[D] < 0 && Open(C, D)) { W.Steps[D] = W.Steps[C] + 1; W.From[D] = C; Q.Add(D); } } }
	return W;
}
void AMazeSpider::Head(const FVector& Where, float Speed, float Dt)
{
	if (Climbing()) { StuckFor = 0.f; return; } if (Speed > 1000.f) { const FVector Way = (Next - GetActorLocation()).GetSafeNormal2D(), Mv = GetVelocity().GetSafeNormal2D(); if (GetVelocity().Size2D() > 500.f) { Speed *= FMath::GetMappedRangeValueClamped(FVector2f(.35f, .96f), FVector2f(.42f, 1.f), float(Way | Mv)); } }
	const AMazeHut* Hut = AMazeHut::Get(this); const FVector To = Hut ? Hut->Via(GetActorLocation(), Where) : AMazeTable::Reach(this, Where), L = GetActorLocation(); GetCharacterMovement()->MaxWalkSpeed = Speed; NextPlan -= Dt;
	if (NextPlan <= 0.f)
	{
		// Straight there only if the whole of it fits. Otherwise down the middle of the lanes, cutting a corner only when there is room for its body.
		NextPlan = State == ESpider::Chase || State == ESpider::Hunt ? .07f : Speed > 450.f ? .16f : .3f; Next = To; const bool bClose = FVector::Dist2D(L, To) < 1000.f;
		if (!Clear(L, To, bClose ? 90.f : 400.f))
		{
			int32 T = CellAt(To); const FWay W = Flood(CellAt(L), 26, T); if (W.Steps[T] < 0) { float Best = 1.e9f; for (int32 C = 0; C < W.Steps.Num(); ++C) { if (W.Steps[C] >= 0) { const float D = FVector::Dist2D(Centre(C), To); if (D < Best) { Best = D; T = C; } } } }
			TArray<int32> Path; for (int32 C = T; C >= 0; C = W.From[C]) { Path.Insert(C, 0); } Next = Centre(Path[0]); bool bAny = false;
			for (const float Fat : { 400.f, 260.f, 100.f }) { for (int32 K = 0; K < FMath::Min(Path.Num(), 9); ++K) { if (Clear(L, Centre(Path[K]), Fat) && (K > 0 || FVector::Dist2D(L, Centre(Path[K])) > 120.f)) { Next = Centre(Path[K]); bAny = true; } } if (bAny) { break; } }
		}
	}
	// Keeps its flanks off the walls.
	if ((NextPush -= Dt) < 0.f) { NextPush = .07f; Push = FVector::ZeroVector; if (!bWall) { FCollisionQueryParams Q(NAME_None, false, this); const FVector A(L.X, L.Y, 190.f + AMazeFloor::At(this, L)); for (int32 I = 0; I < 12; ++I) { const FVector D = FRotator(0.f, I * 30.f, 0.f).Vector(); FHitResult H; if (GetWorld()->LineTraceSingleByChannel(H, A, A + D * 430.f, ECC_Camera, Q)) { Push -= D * FMath::Square(1.f - H.Distance / 430.f); } } const int32 Lg = Legs[1].J[6].X > 0.f ? 1 : 5; const float Lf = Legs[Lg].Side, Rt = Legs[6 - Lg].Side; if (Lf < 850.f && Rt < 850.f) { Push += FVector::CrossProduct(FVector::UpVector, BodyQ.GetForwardVector()).GetSafeNormal2D() * FMath::Clamp((Rt - Lf) * .5f / 130.f, -.8f, .8f); } } }
	const FVector Go = (Next - L).GetSafeNormal2D(); FVector Dir = Go + Push.GetClampedToMaxSize(1.f) * 1.4f; if ((Dir | Go) < .15f) { Dir += Go; } AddMovementInput(Dir.GetSafeNormal2D(), 1.f); StuckFor = GetVelocity().Size2D() < Speed * .15f ? StuckFor + Dt : 0.f;
	if (StuckFor > 1.2f) { StuckFor = 0.f; NextPlan = .7f; Next = Centre(CellAt(L)) + FVector(FMath::FRandRange(-200.f, 200.f), FMath::FRandRange(-200.f, 200.f), 0.f); if (State == ESpider::Roam) { PickRoam(false); } }
}
void AMazeSpider::PickRoam(bool bAwayFrom)
{
	const FWay W = Flood(CellAt(GetActorLocation()), 14); TArray<AMazeCharacter*> In; for (TActorIterator<AMazeCharacter> It(GetWorld()); It; ++It) { if (!It->bGone && It->GetPlayerState()) { In.Add(*It); } }
	const AMazeCharacter* Who = In.Num() ? In[FMath::RandRange(0, In.Num() - 1)] : nullptr; const float Close = FMath::GetMappedRangeValueClamped(FVector2f(20.f, 110.f), FVector2f(5200.f, 1700.f), SinceFun); const bool bNear = Who && !bAwayFrom && FMath::FRand() < .7f; float Best = -1.e9f; int32 T = CellAt(GetActorLocation());
	for (int32 C = 0; C < W.Steps.Num(); ++C) { if (W.Steps[C] < 1 || (!bNear && !bAwayFrom && W.Steps[C] > 9)) { continue; } const float D = Who ? FVector::Dist2D(Centre(C), Who->GetActorLocation()) : 0.f, V = FMath::FRandRange(0.f, 900.f) - (Been.Contains(C) ? 700.f : 0.f) - W.Steps[C] * 40.f + (bAwayFrom ? FMath::Min(D, 6000.f) : bNear ? -FMath::Abs(D - Close) : 0.f); if (V > Best) { Best = V; T = C; } }
	Goal = Centre(T); Been.Add(T); if (Been.Num() > 8) { Been.RemoveAt(0); }
}
void AMazeSpider::Appear()
{
	TArray<AMazeCharacter*> In; for (TActorIterator<AMazeCharacter> It(GetWorld()); It; ++It) { if (!It->bGone && It->GetPlayerState()) { In.Add(*It); } } if (!In.Num()) { return; }
	const FWay W = Flood(CellAt(In[FMath::RandRange(0, In.Num() - 1)]->GetActorLocation()), 14); TArray<int32> Can; int32 Far = -1, FarN = -1;
	for (int32 C = 0; C < W.Steps.Num(); ++C) { if (W.Steps[C] < 3) { continue; } float D = 1.e9f; bool bSeen = false; for (const AMazeCharacter* A : In) { D = FMath::Min(D, FVector::Dist2D(A->GetActorLocation(), Centre(C))); bSeen |= Clear(A->GetActorLocation(), Centre(C), 5.f); } if (bSeen || D < 3800.f) { continue; } if (W.Steps[C] >= 6) { Can.Add(C); } if (W.Steps[C] > FarN) { FarN = W.Steps[C]; Far = C; } }
	const int32 At = Can.Num() ? Can[FMath::RandRange(0, Can.Num() - 1)] : Far; if (At < 0) { return; } bWall = false; bPlaced = false;
	SetActorLocationAndRotation(Centre(At) + FVector(0.f, 0.f, SpiHalfHigh + 2.f), FRotator(0.f, FMath::RandRange(0, 3) * 90.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics); const bool bFirst = State == ESpider::Away; Calm = Lonely = 0.f; NextListen = 5.f; NextClimb = 1.2f; bFlat = false; if (bFirst) { SinceFun = 0.f; Calm = 15.f; } /* the first screech is the warning */ Been.Reset(); PickRoam(false); Go(ESpider::Roam); if (bFirst) { if (AMazeGameState* G = Maze()) { G->PlayAt(TEXT("SW_Spi_Screech"), GetActorLocation(), 1.f, .72f, 1); } }
}
bool AMazeSpider::Watched(float Near) const { for (TActorIterator<AMazeCharacter> It(GetWorld()); It; ++It) { if (!It->bGone && It->GetPlayerState() && (FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) < Near || Clear(It->GetActorLocation(), GetActorLocation(), 5.f))) { return true; } } return false; }

// ---------------------------------------------------------------- walls
bool AMazeSpider::WallAt(const FVector& P, const FVector& N, float H, FHitResult& Hit) const
{
	FCollisionQueryParams Q(NAME_None, false, this); const FVector A(P.X, P.Y, H); return GetWorld()->LineTraceSingleByChannel(Hit, A, A - N * 1500.f, ECC_Camera, Q) && FMath::Abs(Hit.ImpactNormal.Z) < .3f;
}
/** Is there a wall to push against on both sides here, this high up? */
bool AMazeSpider::Brace(const FVector& P, const FVector& V, float H) const
{
	const FVector S(-V.Y, V.X, 0.f); for (const float Sg : { 1.f, -1.f }) { FHitResult A; if (!WallAt(P, S * Sg, H, A) || A.Distance > 620.f || (A.ImpactNormal | (S * Sg)) < .8f) { return false; } } return true;
}
/** Can it keep going this way up there? It reaches over side openings, never over anything wider than itself. */
bool AMazeSpider::Bridge(const FVector& P, const FVector& V, float Far, float H) const
{
	// At a crossing there is nothing to either side, but the corners are still within reach.
	int32 Bare = 0; for (float D = 0.f; D <= Far; D += 250.f) { bool b = false; for (int32 I = 0; I < 8 && !b; ++I) { FHitResult A; b = WallAt(P + V * D, V.RotateAngleAxis(90.f + I * 45.f, FVector::UpVector), H, A) && A.Distance < (I % 2 ? 760.f : 640.f); } Bare = b ? 0 : Bare + 1; if (Bare > 2) { return false; } }
	FHitResult X; FCollisionQueryParams Q(NAME_None, false, this); const FVector A(P.X, P.Y, H + 127.f * Size); return !GetWorld()->SweepSingleByChannel(X, A, A + V * FMath::Min(Far, 900.f), FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(150.f), Q);
}
/** Straight up between the walls, a foot on either side. */
bool AMazeSpider::Climb(float InHigh)
{
	if (!HasAuthority() || bWall || ClimbS > 0.f) { return false; } const FVector L = GetActorLocation(); FVector V = bPuppet ? GetActorForwardVector() : (Next - L).GetSafeNormal2D(); if (V.IsNearlyZero()) { return false; } const float G = L.Z - SpiHalfHigh, Far = bPuppet ? 1500.f : FMath::Min(1500.f, float(FVector::Dist2D(L, Next)));
	if (!Brace(L, V, G + 260.f)) { return false; }
	FHitResult X; FCollisionQueryParams Q(NAME_None, false, this); const FVector A(L.X, L.Y, G + 320.f); if (GetWorld()->SweepSingleByChannel(X, A, FVector(L.X, L.Y, G + InHigh + 127.f * Size + 60.f), FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(170.f), Q)) { InHigh = float(X.Location.Z) - G - 127.f * Size - 120.f; }
	const bool bHunt = State == ESpider::Hunt; for (; InHigh > (bHunt ? 290.f : 650.f); InHigh -= bHunt ? 110.f : 200.f) { bool b = true; for (const float K : { .5f, 1.f, 1.25f }) { b = b && Brace(L, V, G + InHigh * K); } if (b && Bridge(L, V, Far, G + InHigh)) { High = InHigh; bWall = true; bFlat = false; NextFlat = bHunt ? FMath::FRandRange(.1f, .7f) : FMath::FRandRange(2.f, 7.f); ForceNetUpdate(); return true; } }
#if !UE_BUILD_SHIPPING
	UE_LOG(LogSpider, Verbose, TEXT("SPI cannot climb here"));
#endif
	return false;
}
/** Rolls over on to one wall and lies along it, if there is enough of it. */
bool AMazeSpider::Flatten()
{
	if (!HasAuthority() || !bWall || bFlat || ClimbS < (State == ESpider::Hunt ? 280.f : 650.f)) { return false; } const FVector L = GetActorLocation(); const FVector V = bPuppet ? GetActorForwardVector() : (State == ESpider::Hunt ? (GetVelocity().Size2D() > 250.f ? GetVelocity() : HuntDir) : Next - L).GetSafeNormal2D(), S(-V.Y, V.X, 0.f); const float H = L.Z - SpiHalfHigh + High + 290.f; const float First = FMath::RandBool() ? 1.f : -1.f, Under = State == ESpider::Hunt ? -FMath::Min(450.f, H - 130.f) : -450.f;
	for (const float Sg : { First, -First }) { FHitResult A; if (!WallAt(L, S * Sg, H, A) || Cast<AMazeMover>(A.GetActor()) || (A.ImpactNormal | (S * Sg)) < (State == ESpider::Hunt ? .88f : .95f)) { continue; } bool b = true; for (const float Dd : { -500.f, 500.f, 1000.f, 1500.f }) { const float D = State == ESpider::Hunt ? Dd * .6f : Dd; for (const float Z : { Under, 0.f, 350.f }) { FHitResult C; b = b && WallAt(L + V * D, S * Sg, H + Z, C) && FMath::Abs(C.Distance - A.Distance) < (State == ESpider::Hunt ? 260.f : 80.f); } } if (b) { WallN = A.ImpactNormal.GetSafeNormal2D(); bFlat = true; ForceNetUpdate(); return true; } }
	return false;
}
void AMazeSpider::LetGo() { if (HasAuthority() && bWall) { bWall = bFlat = false; NextClimb = State == ESpider::Hunt ? .35f : FMath::FRandRange(1.f, 3.f); ForceNetUpdate(); } }
void AMazeSpider::TickWall(float Dt)
{
	if (!bWall) { NextClimb -= Dt; return; } NextFlat -= Dt; if (Climbing() || (NextSide -= Dt) > 0.f) { return; } NextSide = .1f; if (State == ESpider::Listen) { return; }
	const FVector L = GetActorLocation(); const FVector V = bPuppet ? GetActorForwardVector() : (State == ESpider::Hunt && GetVelocity().Size2D() > 250.f ? GetVelocity() : State == ESpider::Hunt && bFlat ? FVector(FVector::CrossProduct(FVector::UpVector, WallN) * (float(FVector::CrossProduct(FVector::UpVector, WallN) | HuntDir) < 0.f ? -1.f : 1.f)) : Next - L).GetSafeNormal2D(); if (V.IsNearlyZero()) { return; } const float H = L.Z - SpiHalfHigh + High, Far = bPuppet ? 1400.f : FMath::Min(1400.f, float(FVector::Dist2D(L, Next)));
	// Lying along a wall, it gets up again well before that wall runs out.
	if (bFlat) { const FVector N = WallN, Al = (V - N * (V | N)).GetSafeNormal2D(); FHitResult A; bool b = WallAt(L, N, H + 290.f, A) && FMath::Abs(V | N) < .5f; if (State != ESpider::Listen) { for (const float Dd : { 350.f, 700.f, 1000.f }) { const float D = State == ESpider::Hunt ? Dd * .7f : Dd; FHitResult C; b = b && WallAt(L + Al * D, N, H + 290.f, C) && FMath::Abs(C.Distance - A.Distance) < (State == ESpider::Hunt ? 300.f : 120.f); } } if (!b) { bFlat = false; NextFlat = State == ESpider::Hunt ? .5f : FMath::FRandRange(1.5f, 5.f); ForceNetUpdate(); } }
	else if (!bPuppet && NextFlat < 0.f && (State == ESpider::Roam || State == ESpider::Stalk || State == ESpider::Hunt)) { NextFlat = Flatten() ? 0.f : State == ESpider::Hunt ? .3f : 1.f; }
	if (!Bridge(L, V, Far, H)) { UE_LOG(LogSpider, Display, TEXT("SPI comes down: nothing to hold ahead at %s"), *L.ToCompactString()); LetGo(); }
}

// ---------------------------------------------------------------- hunting
/** The loudest person it can make out, and how clearly. */
AMazeCharacter* AMazeSpider::Hear(float& Loud) const
{
	AMazeCharacter* Who = nullptr; Loud = 0.f; const float V = GetVelocity().Size2D(), Ears = State == ESpider::Chase || State == ESpider::Hunt ? 1.f : V > 60.f ? Deafened : 1.f;
	for (TActorIterator<AMazeCharacter> It(GetWorld()); It; ++It)
	{
		if (It->bGone || !It->GetPlayerState() || It->Held()) { continue; } const float S = It->GetVelocity().Size2D(), D = FVector::Dist2D(It->GetActorLocation(), GetActorLocation()); float R = (S > 560.f ? HearSprint : S > 260.f ? HearWalk : S > 50.f ? HearCreep : 0.f) * Ears;
		if (D < 330.f) { R = FMath::Max(R, 660.f); }	// close enough to feel you breathe
		const float K = R > 0.f ? 1.f - D / R : 0.f; if (K > Loud) { Loud = K; Who = *It; }
	}
	return Who;
}
/** In the open, close enough, and not behind it. Somebody stood still in the dark is hard to pick out. */
bool AMazeSpider::Sees(const AMazeCharacter* C, float& D) const
{
	const FVector P = C->GetActorLocation() + FVector(0.f, 0.f, 45.f), E = bPlaced ? BodyP + BodyQ.GetUpVector() * 115.f * Size : GetActorLocation() + FVector(0.f, 0.f, 150.f); D = FVector::Dist2D(P, E); float R = C->bTorch ? SeeLit : SeeDark; if (C->bIsCrouched) { R *= .6f; } if (!C->bTorch && C->GetVelocity().Size2D() < 30.f) { R *= .45f; } if (State == ESpider::Chase || State == ESpider::Hunt) { R = SeeLit * 1.3f; } if (D > R) { return false; }
	if (D > 800.f && State != ESpider::Chase && State != ESpider::Hunt && ((P - E).GetSafeNormal2D() | BodyQ.GetForwardVector().GetSafeNormal2D()) < -.3f) { return false; } FHitResult H; FCollisionQueryParams Q(NAME_None, false, this); Q.AddIgnoredActor(C); return !GetWorld()->LineTraceSingleByChannel(H, E, P, ECC_Camera, Q);
}
/** Are they looking at it? */
bool AMazeSpider::Looks(const AMazeCharacter* C) const { const FVector E = bPlaced ? BodyP + BodyQ.GetUpVector() * 115.f * Size : GetActorLocation(); return (C->GetBaseAimRotation().Vector() | (E - C->GetActorLocation() - FVector(0.f, 0.f, 70.f)).GetSafeNormal()) > .62f; }
void AMazeSpider::Think(float Dt)
{
	AMazeGameState* G = Maze(); AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>(); if (!G || !GM) { return; }
	if (!G->bRunning) { if (State != ESpider::Away && (State != ESpider::Kill || Since > KillFor() + 1.f)) { PutAway(); } return; }
	const float Dark = !bNightOnly || !G->Sky ? 1.f : G->Sky->Night; if (State == ESpider::Away) { if (bEnabled && Dark > .8f && G->RunTime > ArriveAfter && Since > 1.f) { Since = 0.f; Appear(); } return; }
	if (GetActorLocation().Z < -400.f) { PutAway(); return; } Calm = FMath::Max(0.f, Calm - Dt); SinceFun += Dt; TickWall(Dt); const FVector L = GetActorLocation();
	const bool bHunting = State == ESpider::Screech || State == ESpider::Chase || State == ESpider::Hunt || State == ESpider::Kill; Dawn = Dark < .45f ? Dawn + Dt : 0.f;
	if (Dawn > 0.f && !bHunting) { Calm = 2.f; if (Dawn - Dt <= 0.f || State != ESpider::Roam) { Prey = nullptr; PickRoam(true); Go(ESpider::Roam); } if (!Watched(1800.f) || Dawn > 75.f) { PutAway(); return; } }
	if (State == ESpider::Kill)
	{
		GetCharacterMovement()->StopMovementImmediately(); if (!Victim || Victim->bGone) { Victim = nullptr; Calm = 14.f; PickRoam(true); Go(ESpider::Roam); return; }
		// One swipe in passing and they are gone. Then it comes after them.
		if (Since < ThrowAt() + (bOver ? 1.1f : .35f)) { FVector D = (L - Hold).GetSafeNormal2D(); if (D.IsNearlyZero()) { D = -GetActorForwardVector(); } FVector To = Hold + D * 335.f; To.Z = L.Z; SetActorLocationAndRotation(FMath::VInterpTo(L, To, Dt, 12.f), (Since > ThrowAt() - .12f ? (FVector(Slump) - L).GetSafeNormal2D() : -D).Rotation()); }
		else { const FVector At = FVector(Slump) + FVector(HitN) * Short(Since); SetActorLocationAndRotation(FVector(At.X, At.Y, AMazeFloor::At(this, At) + SpiHalfHigh + 2.f), (-FVector(HitN)).Rotation(), false, nullptr, ETeleportType::TeleportPhysics); }
		if (Since > KillFor()) { AMazeCharacter* Who = Victim; ++Grabs; Victim = nullptr; Prey = nullptr; Calm = 16.f; SinceFun = 0.f; PickRoam(true); Go(ESpider::Roam); GM->PlayerOut(Who, true); }
		return;
	}
	float Loud = 0.f; AMazeCharacter* Who = nullptr; NextEar -= Dt; if (NextEar < 0.f) { NextEar = .15f; Who = Hear(Loud); }
	if ((NextEye -= Dt) < 0.f) { NextEye = .1f; AMazeCharacter* Was = Spot; Spot = nullptr; float Best = 1.e9f; for (TActorIterator<AMazeCharacter> It(GetWorld()); It; ++It) { float D = 0.f; if (!It->bGone && It->GetPlayerState() && !It->Held() && Sees(*It, D) && D < Best) { Best = D; Spot = *It; } } if (Spot != Was) { Stared = 0.f; } } if (Spot && Spot->bGone) { Spot = nullptr; }
	if (State != ESpider::Screech && State != ESpider::Chase && State != ESpider::Hunt && Dawn <= 0.f)
	{
		if (Spot && (Calm <= 0.f || FVector::Dist2D(Spot->GetActorLocation(), L) < 700.f))
		{
			// Seen. It simply goes.
			const FVector P = Spot->GetActorLocation(); Prey = Spot; Last = P; LastVel = Spot->GetVelocity();
			Quiet = 0.f; if (FVector::Dist2D(P, L) < 650.f || FMath::FRand() < KillAtOnce) { LetGo(); Go(ESpider::Chase); return; }
			HuntFor = FMath::FRandRange(HuntMin, HuntMax); Act = 0; ActT = FMath::FRandRange(1.6f, 3.f); Passes = 0; Still = UpT = FlatT = NextFront = 0.f; Nearest = 9999.f; HuntDir = (P - L).GetSafeNormal2D(); Front = Back = P; NextClimb = .2f; if (bWall) { High = FMath::Min(High, FMath::FRandRange(330.f, 620.f)); NextFlat = .2f; } Go(ESpider::Hunt); return;
		}
		else if (Who && (Calm <= 0.f || Loud > .75f))
		{
			// Something moved over there. Go and see.
			Last = Who->GetActorLocation(); LastVel = Who->GetVelocity(); const float Off = FMath::Lerp(600.f, 120.f, Loud); Goal = Last + FVector(FMath::FRandRange(-Off, Off), FMath::FRandRange(-Off, Off), 0.f); Goal.Z = 0.f; Prey = Who; if (State != ESpider::Stalk) { Go(ESpider::Stalk); }
		}
	}
	if (State == ESpider::Roam) { float D = 1.e9f; bool bWatched = false; for (TActorIterator<AMazeCharacter> It(GetWorld()); It; ++It) { if (!It->bGone && It->GetPlayerState()) { D = FMath::Min(D, FVector::Dist2D(It->GetActorLocation(), L)); bWatched |= Clear(It->GetActorLocation(), L, 5.f); } } Lonely = D > 6200.f && !bWatched ? Lonely + Dt : 0.f; if (Lonely > 8.f) { Lonely = 3.f; Appear(); return; } }
	switch (State)
	{
	case ESpider::Roam:
		Prey = nullptr; NextListen -= Dt; if (NextListen < 0.f && Dawn <= 0.f) { NextListen = FMath::FRandRange(7.f, 14.f); Go(ESpider::Listen); break; } if (!bWall && NextClimb < 0.f && ClimbS <= 0.f) { NextClimb = Climb(FMath::FRandRange(LowHang, HighHang)) ? 1.f : .5f; }
		if (FVector::Dist2D(L, Goal) < 190.f) { PickRoam(Dawn > 0.f); } Head(Goal, RoamSpeed * (Dawn > 0.f ? 1.6f : 1.f), Dt); break;
	case ESpider::Listen: GetCharacterMovement()->StopMovementImmediately(); if (Since > 3.2f) { if (LookLeft > 0 && --LookLeft > 0) { const FWay W = Flood(CellAt(L), 2); TArray<int32> C; for (int32 K = 0; K < W.Steps.Num(); ++K) { if (W.Steps[K] == 1 || W.Steps[K] == 2) { C.Add(K); } } if (C.Num()) { Goal = Centre(C[FMath::RandRange(0, C.Num() - 1)]); } Go(ESpider::Search); } else { LookLeft = 0; PickRoam(Calm > 0.f); Go(ESpider::Roam); } } break;
	case ESpider::Stalk:
	{
		const float D = Prey ? float(FVector::Dist2D(Prey->GetActorLocation(), L)) : 1.e9f; if (!bWall && ClimbS <= 0.f && NextClimb < 0.f && D > 1500.f) { NextClimb = Climb(FMath::FRandRange(LowHang, HighHang)) ? 1.f : .35f; }
		if (bWall && Spot && Spot == Prey && D < 760.f && !Climbing()) { LetGo(); NextClimb = 9.f; break; }	// right behind them: down it comes
		Head(Goal, FMath::GetMappedRangeValueClamped(FVector2f(1300.f, 2800.f), FVector2f(StalkSpeed, 1250.f), FMath::Min(D, float(FVector::Dist2D(L, Goal)) + 900.f)), Dt); if (FVector::Dist2D(L, Goal) < 200.f || Since > 18.f) { LookLeft = 2; Go(ESpider::Listen); } break;
	}
	case ESpider::Screech:
		if (Prey) { SetActorRotation(FMath::RInterpTo(GetActorRotation(), (Prey->GetActorLocation() - L).GetSafeNormal2D().Rotation(), Dt, 7.f)); Last = Prey->GetActorLocation(); LastVel = Prey->GetVelocity(); } LetGo(); if (Since > .65f) { Quiet = 0.f; Go(ESpider::Chase); } break;
	case ESpider::Chase:
	{
		SinceFun = 0.f; if (!Prey || Prey->bGone || Prey->Held()) { Prey = nullptr; LookLeft = 3; Goal = L; Go(ESpider::Search); break; } if (Who && Who != Prey && Loud > .5f && FVector::Dist2D(Who->GetActorLocation(), L) < FVector::Dist2D(Prey->GetActorLocation(), L) * .6f) { Prey = Who; }
		const float D = FVector::Dist2D(Prey->GetActorLocation(), L), S = Prey->GetVelocity().Size2D(); const bool bSight = Clear(L, Prey->GetActorLocation(), 8.f), bSeen = Spot == Prey;
		// It follows the noise. Stop dead, far enough away, and there is nothing to follow.
		const bool bKnows = D < (S > 560.f ? HearSprint * .75f : S > 260.f ? HearWalk * 1.3f : S > 50.f ? HearCreep * 1.4f   : 420.f) || (bSight && D < 650.f) || bSeen; Quiet = bKnows ? 0.f : Quiet + Dt; if (Quiet < .7f) { Last = Prey->GetActorLocation(); LastVel = Prey->GetVelocity(); }
		if (bWall) { LetGo(); } Head(Last, FMath::Min(ChaseSpeed + Since * 120.f, ChaseTop), Dt);
		if (D < 70.f * Size + 195.f && !bWall && ClimbS <= 0.f && FMath::Abs(Prey->GetActorLocation().Z - L.Z) < 190.f && bSight) { Seize(Prey); break; }
		if ((Since > ChaseFor || Dawn > 12.f) && D > 600.f) { Calm = 28.f; LookLeft = 1; Goal = L; Go(ESpider::Search); break; } if (Quiet > .7f && (FVector::Dist2D(L, Last) < 200.f || Quiet > 8.f)) { LookLeft = 3; Goal = Centre(CellAt(Last + LastVel.GetSafeNormal2D() * 900.f)); Go(ESpider::Search); } break;
	}
	case ESpider::Hunt: Hunt(Dt); break;
	case ESpider::Search: if (!bWall && ClimbS <= 0.f && NextClimb < 0.f) { NextClimb = Climb(FMath::FRandRange(LowHang, HighHang)) ? 1.f : .7f; } if (FVector::Dist2D(L, Goal) > 190.f && Since < 14.f) { Head(Goal, StalkSpeed * .9f, Dt); break; } Calm = LookLeft <= 1 ? FMath::Max(Calm, 5.f) : Calm; Go(ESpider::Listen); break;
	default: break;
	}
}

/** It has seen them, and it could have them now. Instead it runs along the walls beside them, over their heads, drops in front of them, hangs back, and comes again. Then it is over. */
void AMazeSpider::Hunt(float Dt)
{
	if (!Prey || Prey->bGone || Prey->Held()) { Prey = nullptr; LookLeft = 3; Goal = GetActorLocation(); Go(ESpider::Search); return; }
	if (Spot && Spot != Prey && FVector::Dist2D(Spot->GetActorLocation(), GetActorLocation()) < .45f * FVector::Dist2D(Prey->GetActorLocation(), GetActorLocation())) { Prey = Spot; }
	SinceFun = 0.f; const FVector L = GetActorLocation(), P = Prey->GetActorLocation(), Pv = Prey->GetVelocity(); const float D = FVector::Dist2D(P, L), S = Pv.Size2D(); const bool bUp = bWall && ClimbS > 250.f, bOn = ClimbS > 0.f, bSight = Clear(L, P, 8.f);
	if (S > 90.f) { HuntDir = FMath::VInterpTo(HuntDir, Pv.GetSafeNormal2D(), Dt, 4.f); } Still = S < 60.f ? Still + Dt : 0.f; UpT += bUp ? Dt : 0.f; FlatT += FlatA > .8f ? Dt : 0.f; Nearest = FMath::Min(Nearest, D);
	// Out of sight for long enough, and quiet with it, and it has to go looking again.
	Quiet = Spot == Prey || D < 1500.f || D < (S > 560.f ? HearSprint : S > 260.f ? HearWalk * 1.3f : S > 50.f ? HearCreep * 1.4f : 0.f) ? 0.f : Quiet + Dt; if (Quiet < .7f) { Last = P; LastVel = Pv; }
	if (Quiet > 3.5f || Dawn > 6.f) { LookLeft = 3; Goal = Centre(CellAt(Last + LastVel.GetSafeNormal2D() * 900.f)); LetGo(); Go(ESpider::Search); return; }
	// The end of it: time is up, they have given up, or they ran straight into it.
	const bool bBump = Since > 8.f && !bOn && D < 560.f && bSight; if ((Since > HuntFor && Act != 3) || Since > HuntFor + 6.f || (Still > 4.f && Since > 5.f) || bBump) { UE_LOG(LogSpider, Display, TEXT("SPI hunt over after %.1f s%s: on the walls %.0f%%, flat on one %.0f%%, went past %d times, nearest %.0f"), Since, bBump ? TEXT(" (ran into it)") : Still > 4.f ? TEXT(" (stood still)") : TEXT(""), 100.f * UpT / Since, 100.f * FlatT / Since, Passes, Nearest); LetGo(); Go(ESpider::Chase); return; }
	if ((NextFront -= Dt) < 0.f)
	{
		NextFront = .4f; const int32 C0 = CellAt(P); const FWay W = Flood(C0, 5); float Bf = -1.e9f, Bb = -1.e9f; Front = Back = P; for (int32 C = 0; C < W.Steps.Num(); ++C) { if (W.Steps[C] < 1) { continue; } const FVector X = Centre(C) - P; const float R = float(X.Size2D()), K = float(X.GetSafeNormal2D() | HuntDir), Far = -FMath::Abs(R - 2100.f); if (K > .2f && Far + K * 1500.f > Bf) { Bf = Far + K * 1500.f; Front = Centre(C); } if (K < -.2f && Far - K * 1500.f > Bb) { Bb = Far - K * 1500.f; Back = Centre(C); } }
	}
	if (!bWall && ClimbS <= 0.f && NextClimb < 0.f && Act != 2) { NextClimb = Climb(Act == 3 ? FMath::FRandRange(700.f, 1100.f) : FMath::FRandRange(310.f, 620.f)) ? .6f : .15f; }
	auto Turn_ = [&](int32 A, float For) { Act = A; ActT = For; NextPlan = 0.f; }; ActT -= Dt; const float Ahead = float((L - P) | HuntDir);
	switch (Act)
	{
	case 0:	// beside them, or breathing down their neck
	{
		const float Want = bUp ? 60.f : -1150.f, Gap = bUp ? Want - Ahead : D - 1150.f; const float V = FMath::Clamp(S + Gap * 1.7f, 0.f, 1750.f); if (bUp && Ahead > 550.f) { Head(P, 1350.f, Dt); } else if (!bUp && Ahead > 0.f && D < 1500.f) { Head(Front, 1500.f, Dt); } else if (V > 90.f) { Head(bUp && FMath::Abs(Ahead) < 700.f ? Front : P, V, Dt); }
		if (ActT < 0.f) { if (bUp && FMath::FRand() < .85f) { Turn_(1, 5.f); } else if (FMath::FRand() < .4f) { Turn_(3, FMath::FRandRange(2.2f, 3.6f)); } else { Turn_(0, FMath::FRandRange(1.5f, 3.f)); } } break;
	}
	case 1:	// past them, over their head, and out in front
		if (!bUp && D < 900.f && Ahead < 300.f) { Turn_(0, 2.f); break; } Head(Front, FMath::Max(1450.f, S * 2.1f), Dt); if (Ahead > 1500.f || FVector::Dist2D(L, Front) < 260.f || ActT < 0.f) { ++Passes; if (Ahead > 1400.f && Since > 7.f && FMath::FRand() < .55f) { LetGo(); } Turn_(2, FMath::FRandRange(1.f, 1.9f)); } break;
	case 2:	// there it is, in the way, looking at them
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), (P - L).GetSafeNormal2D().Rotation(), Dt, 9.f)); if (ActT < 0.f || D > 3200.f || (!bUp && D < 950.f && Since < 9.f)) { const float R = FMath::FRand(); Turn_(R < .65f ? 0 : 3, R < .65f ? FMath::FRandRange(1.8f, 3.6f) : FMath::FRandRange(2.f, 3.4f)); } break;
	default:	// gone. Where is it?
		if (FVector::Dist2D(L, Back) > 260.f) { Head(Back, 1250.f, Dt); } if (ActT < 0.f) { Turn_(FMath::RandBool() ? 0 : bUp ? 1 : 0, FMath::FRandRange(3.f, 5.f)); } break;
	}
}

// ---------------------------------------------------------------- body: where it is and which way is up
void AMazeSpider::Place(float Dt)
{
	const FVector L = GetActorLocation(), Floor(L.X, L.Y, L.Z - SpiHalfHigh - 1.f), V = GetVelocity(), Up = FVector::UpVector; if (bPlaced && FVector::Dist2D(BodyP, Floor) > 1100.f) { bPlaced = false; } const FVector P0 = BodyP, F0 = BodyQ.GetForwardVector();
	if (!bPlaced) { bPlaced = true; Fwd = GetActorForwardVector(); BodyP = Floor; BodyQ = FRotationMatrix::MakeFromXZ(Fwd, Up).ToQuat(); ClimbA = ClimbS = FlatA = Nose = 0.f; BodyV = FVector::ZeroVector; for (FLeg& G : Legs) { G.Foot = G.From = G.To = BodyP + BodyQ.RotateVector(FVector(G.J[6].Y, -G.J[6].X, 0.f) * .8f * Size); G.Round = FVector::ZeroVector; G.bStep = G.bAir = false; G.Nrm = Up; G.Look = 0.f; } }
	const bool bAngry = State == ESpider::Kill || State == ESpider::Screech || State == ESpider::Chase || State == ESpider::Hunt; FVector Flat = V.GetSafeNormal2D(); if (V.Size2D() < 60.f) { Flat = GetActorForwardVector(); } FVector Face = State == ESpider::Kill || State == ESpider::Screech ? GetActorForwardVector() : Flat, Ups = Up; const float Turn = State == ESpider::Chase || State == ESpider::Hunt ? 420.f : bAngry ? 260.f : 130.f;
	// Up and down between the walls. It is off the one wall before it starts down.
	FlatA = FMath::FInterpConstantTo(FlatA, bFlat && bWall && ClimbS > (State == ESpider::Hunt ? 260.f : 600.f) ? 1.f : 0.f, Dt, bAngry ? 2.6f : .8f); const float Top = bWall ? High : FlatA > .25f ? ClimbS : 0.f, Full = bAngry ? (bWall ? 900.f : 2000.f) : State == ESpider::Stalk ? (bWall ? 640.f : 1300.f) : 480.f, Rate = FMath::Min(Full, 70.f + 3.4f * FMath::Abs(Top - ClimbS)), S0 = ClimbS; ClimbS = FMath::FInterpConstantTo(ClimbS, Top, Dt, Rate); ClimbA = FMath::Clamp(ClimbS / 420.f, 0.f, 1.f);
	Nose = SpiMix(Nose, Dt > 1.e-4f ? FMath::Clamp((ClimbS - S0) / Dt / 480.f, -1.f, 1.f) * 40.f * (1.f - FlatA) : 0.f, 4.f, Dt);
	if (ClimbS > 0.f || FMath::Abs(Nose) > .5f)
	{
		// Everything turns about the middle of its body: nose up as it climbs, nose down as it comes back, and right over when it lies along a wall.
		const float Mid = 127.f * Size, F = SpiEase(FlatA); FVector Hub = Floor + Up * (ClimbS + Mid); const float Pit = FMath::DegreesToRadians(Nose);
		if (F > 0.f) { const FVector N = WallN; FHitResult H; if (WallAt(L, N, float(Hub.Z), H)) { WallOn = H.ImpactPoint; } const FVector On(L - N * float((L - WallOn) | N)); Hub = FMath::Lerp(Hub, FVector(On.X, On.Y, Hub.Z) + N * Mid, F); FVector Al = Flat - N * (Flat | N); if (!Al.Normalize()) { Al = FVector::CrossProduct(Up, N); } Ups = Up * FMath::Cos(F * UE_HALF_PI) + N * FMath::Sin(F * UE_HALF_PI); Face = Al; }
		const FVector F1 = Face, U1 = Ups; Face = F1 * FMath::Cos(Pit) + U1 * FMath::Sin(Pit); Ups = U1 * FMath::Cos(Pit) - F1 * FMath::Sin(Pit); const float K = FMath::Clamp(ClimbS / 300.f, 0.f, 1.f); BodyP = FMath::VInterpTo(BodyP, FMath::Lerp(Floor + Up * ClimbS, Hub - Ups * Mid, K), Dt, 22.f);
	}
	else { BodyP = FMath::VInterpTo(BodyP, Floor, Dt, 32.f); }
	if (State == ESpider::Kill && Since > LeapAt() && Since < StabAt()) { BodyP.Z = Floor.Z + 165.f * FMath::Sin((Since - LeapAt()) / (StabAt() - LeapAt()) * UE_PI); }
	const FQuat To = FRotationMatrix::MakeFromZX(Ups, Face).ToQuat(); const float Ang = FMath::RadiansToDegrees(BodyQ.AngularDistance(To)); BodyQ = FQuat::Slerp(BodyQ, To, FMath::Min(1.f - FMath::Exp((bAngry ? -11.f : -7.f) * Dt), Turn * Dt / FMath::Max(Ang, .01f))); BodyQ.Normalize();
	const FVector Vn = Dt > 1.e-4f ? (BodyP - P0) / Dt : FVector::ZeroVector; if (Vn.Size() < 4000.f) { BodyV = FMath::Lerp(BodyV, Vn, 1.f - FMath::Exp(-14.f * Dt)); Stats.MaxFall = FMath::Max(Stats.MaxFall, float(-Vn.Z)); }
	TurnV = SpiMix(TurnV, Dt > 1.e-4f ? FMath::RadiansToDegrees(float(FVector::CrossProduct(F0, BodyQ.GetForwardVector()) | BodyQ.GetUpVector())) / Dt : 0.f, 6.f, Dt);
	GetMesh()->SetWorldLocationAndRotation(BodyP, BodyQ * FQuat(FVector::UpVector, -UE_HALF_PI));	// the mesh faces along its own Y
}
/** Spreads its legs to fill whatever it is walking down. */
static float SpiRoom(const UWorld* W, const AActor* Me, const FVector& P, const FVector& Side) { float D = 900.f; FCollisionQueryParams Q(NAME_None, false, Me); for (const float Sg : { 1.f, -1.f }) { for (const float Z : { 120.f, 320.f }) { FHitResult H; const FVector A = P + FVector(0.f, 0.f, Z); if (W->LineTraceSingleByChannel(H, A, A + Side * Sg * 900.f, ECC_Camera, Q)) { D = FMath::Min(D, float(H.Distance)); } } } return D; }
/** Something for this foot to stand on: a wall in the way, the ground, or round the edge. */
bool AMazeSpider::Foothold(const FVector& Want, FVector& Out) const
{
	const FVector Up = BodyQ.GetUpVector(), C = BodyP + Up * 110.f * Size; FCollisionQueryParams Q(NAME_None, false, this); FHitResult H; const UWorld* W = GetWorld();
	if (W->LineTraceSingleByChannel(H, C, Want + Up * 45.f * Size, ECC_Camera, Q)) { Out = H.ImpactPoint; return true; }
	if (W->LineTraceSingleByChannel(H, Want + Up * 45.f * Size, Want - Up * 130.f * Size, ECC_Camera, Q)) { Out = H.ImpactPoint; return true; }
	const FVector In = BodyP - Up * 50.f * Size; if (W->LineTraceSingleByChannel(H, Want - Up * 50.f * Size, In, ECC_Camera, Q)) { Out = H.ImpactPoint; return true; }
	Out = Want; return false;
}
/** A hold on the wall out to this side, level with where the foot wants to be. */
bool AMazeSpider::Grip(const FVector& Want, float Sx, float HipX, FVector& Out, FVector& N) const
{
	const FQuat Mq = BodyQ * FQuat(FVector::UpVector, -UE_HALF_PI); const FVector R = Mq.UnrotateVector(Want - BodyP), A = BodyP + Mq.RotateVector(FVector(0.f, R.Y, R.Z)), D = Mq.RotateVector(FVector(Sx, 0.f, 0.f)).GetSafeNormal2D(); FHitResult H; FCollisionQueryParams Q(NAME_None, false, this);
	if (GetWorld()->LineTraceSingleByChannel(H, A, A + D * 690.f, ECC_Camera, Q) && !H.bStartPenetrating && FMath::Abs(H.ImpactNormal.Z) < .5f) { Out = H.ImpactPoint; N = H.ImpactNormal; return true; }
	Out = BodyP + Mq.RotateVector(FVector(Sx * (HipX + 78.f) * Size, R.Y * .82f, 62.f * Size)); N = BodyQ.GetUpVector(); return false;
}
void AMazeSpider::Feet(float Dt)
{
	AMazeGameState* G = Maze(); const UWorld* W = GetWorld(); const float V = BodyV.Size(), Spin = FMath::Abs(TurnV) * 2.1f * Size; const FQuat Mq = BodyQ * FQuat(FVector::UpVector, -UE_HALF_PI); const FVector Up = BodyQ.GetUpVector(), Hub = BodyP + Up * 110.f * Size; FCollisionQueryParams Q(NAME_None, false, this);
	// Longer strides first, then quicker ones. A wave runs forward from the back legs, each leg answering the one across from it.
	const float Go = FMath::Max(V, Spin), Stride = FMath::GetMappedRangeValueClamped(FVector2f(80.f, 700.f), FVector2f(85.f, 148.f), Go) * Size * (ClimbS > 90.f ? 1.f : FMath::GetMappedRangeValueClamped(FVector2f(340.f, 500.f), FVector2f(.62f, 1.f), FMath::Min(Legs[1].Side, Legs[5].Side))); Half = Go > 25.f ? FMath::Clamp(Stride / Go, .165f, .66f) : .6f; const bool bHigh = ClimbS > 90.f, bSpan = bHigh && FlatA < .5f, bSneak = ClimbS > 300.f && State != ESpider::Chase && State != ESpider::Hunt && State != ESpider::Screech; static const float Wave[8] = { .24f, .66f, .08f, .5f, .74f, .16f, .58f, 0.f };
	const bool bRoom = (NextRoom -= Dt) < 0.f; if (bRoom) { NextRoom = .1f; Room = ClimbA > .3f ? 900.f : SpiRoom(W, this, BodyP, FVector::CrossProduct(FVector::UpVector, BodyQ.GetForwardVector()).GetSafeNormal2D()); } Wide = SpiMix(Wide, FMath::Clamp((Room - 70.f) / (228.f * Size), .5f, .94f), 3.f, Dt);
	const float Was = GaitT; GaitT = FMath::Frac(GaitT + Dt / (2.f * Half)); const bool bReared = ClimbS <= 0.f && State == ESpider::Screech && Since > .1f; int32 Up8 = 0; for (const FLeg& K : Legs) { Up8 += K.bStep; } float Lean2 = 0.f;
	Squeeze = SpiMix(Squeeze, bHigh ? 0.f : FMath::Clamp((500.f - FMath::Min(Legs[1].Side, Legs[5].Side)) / 90.f, 0.f, 1.f), 4.f, Dt);
	for (int32 I = 0; I < 8; ++I)
	{
		FLeg& K = Legs[I]; const float Long = State == ESpider::Kill ? .9f : .78f; const float Sx = K.J[6].X > 0.f ? 1.f : -1.f, Sy = K.J[6].Y > 0.f ? 1.f : -1.f, NatY = K.J[6].Y * (I % 4 == 2 ? 1.f : Long);
		// Every leg measures its own room out to the side.
		if (bRoom) { K.Side = 900.f; if (FlatA < .5f) { const FVector Out = Mq.RotateVector(FVector(Sx, 0.f, 0.f)).GetSafeNormal2D(); for (const float Y : { 0.f, .5f, .9f }) { for (const float Z : { 110.f, 420.f }) { FHitResult H; const FVector A = BodyP + Mq.RotateVector(FVector(0.f, NatY * Y * Size, 0.f)) + FVector(0.f, 0.f, Z); if (W->LineTraceSingleByChannel(H, A, A + Out * 900.f, ECC_Camera, Q) && !H.bStartPenetrating) { K.Side = FMath::Min(K.Side, float(H.Distance)); } } } }
			FHitResult H; const FVector Fw = BodyQ.GetForwardVector() * Sy; K.Ahead = W->LineTraceSingleByChannel(H, Hub, Hub + Fw * 900.f, ECC_Camera, Q) ? float(H.Distance) : 900.f; }
		const bool bEnd = I % 4 == 0 || I % 4 == 3; const float HipX = FMath::Abs(float(K.J[1].X));
		K.Out = SpiMix(K.Out, bSpan ? FMath::Clamp(K.Side / Size, HipX + 62.f, FMath::Abs(float(K.J[6].X)) * 1.1f) : FMath::Min(bEnd ? FMath::Lerp(FMath::Abs(float(K.J[6].X)) * .92f, HipX + 52.f, Squeeze) : FMath::Abs(float(K.J[6].X)) * .92f, FMath::Max((K.Side - 32.f) / Size, FMath::Abs(float(K.J[1].X)) + 62.f)) * (1.f - .22f * K.Tuck), 6.f, Dt);
		// Squeezed, it reaches further fore and aft instead of bunching up its knees.
		const float HipY = FMath::Abs(float(K.J[1].Y)), Lat = FMath::Max(K.Out - HipX, 20.f), Nat = FMath::Abs(NatY) - float(K.J[1].Y) * Sy, Reach = FMath::Min(FMath::Sqrt(FMath::Max((bSpan ? 190.f * 190.f : 168.f * 168.f) - Lat * Lat, 0.f)), bEnd ? 165.f : Lat * 1.8f), Far = FMath::Min(FMath::Max(Nat, Reach), FMath::Max(K.Ahead / Size - 14.f - HipY, 30.f));
		const float HomeY = K.J[1].Y + Sy * Far; const FVector Home = BodyP + Mq.RotateVector(FVector(Sx * K.Out, HomeY, bSpan ? (I % 4 == 0 ? -4.f : I % 4 == 3 ? -14.f : -9.f) : 0.f)) * Size; const bool bFront = I == 0 || I == 4;
		if (bFront && State == ESpider::Kill && ClimbS <= 0.f && Arm(I, K, Dt)) { continue; }
		if (State == ESpider::Kill && Since > LeapAt() && Since < StabAt()) { K.bStep = K.bAir = false; K.Foot = FMath::VInterpTo(K.Foot, Home - Up * 10.f * Size * FMath::Sin((Since - LeapAt()) / (StabAt() - LeapAt()) * UE_PI), Dt, 20.f); K.From = K.To = K.Foot; continue; }
		if (bFront && bReared)
		{
			// Front pair up: a threat.
			const float S = I == 0 ? -1.f : 1.f, T = W->GetTimeSeconds(); K.bStep = false; K.Foot = FMath::VInterpTo(K.Foot, BodyP + Mq.RotateVector(FVector(S * 100.f + 12.f * FMath::Sin(T * 7.f + S), 200.f + 14.f * FMath::Sin(T * 5.f + S * 2.f), 265.f + 18.f * FMath::Sin(T * 8.f + S))) * Size, Dt, 9.f); K.From = K.To = K.Foot; continue;
		}
		if (K.bStep)
		{
			// Snatches the foot up, carries it over, and stabs it down.
			K.T += Dt / K.Dur; const float A = FMath::Min(K.T, 1.f), Across = SpiEase(A * 1.12f), Lift = FMath::Sin(FMath::Pow(A, 1.25f) * UE_PI); K.Foot = FMath::Lerp(K.From, K.To, Across) + K.Round * FMath::Sin(A * UE_PI) + (bSpan ? (Mq.RotateVector(FVector(-Sx, 0.f, 0.f)) * .30f) : Up) * (Lift * FMath::GetMappedRangeValueClamped(FVector2f(0.f, 500.f), FVector2f(32.f, 50.f), Go)) * (1.f - .6f * Squeeze) * Size;
			if (K.T >= 1.f)
			{
				K.bStep = false; K.Foot = K.To; K.Look = .1f; if (K.bAir) { continue; } ++Stats.Steps; BounceV -= FMath::GetMappedRangeValueClamped(FVector2f(0.f, 600.f), FVector2f(14.f, 30.f), Go) * (bSpan ? .5f : 1.f); const float Now = W->GetTimeSeconds();
				if (G && State != ESpider::Away && FMath::Abs(Now - LastStepAt) > .055f) { LastStepAt = Now; const bool bRun = V > 700.f; G->PlayAt(*FString::Printf(TEXT("SW_Spi_Step_%d"), LastStep = (LastStep + FMath::RandRange(0, 8)) % 10 + 1), K.Foot + Up * 5.f, FMath::FRandRange(.6f, .85f) * (bSneak ? .3f : bRun ? 1.15f : 1.f), FMath::FRandRange(.9f, 1.06f) * (bSneak ? .92f : 1.f), !bSneak && (bRun || I % 2 == 0) ? 1 : 0); if (!bSneak && (bRun || I % 2 == 0)) { G->Slam(K.Foot, bRun ? .34f : .16f); } }
			}
			continue;
		}
		if (K.bAir)
		{
			// Nothing on this side: the leg hangs ready, and takes hold as soon as there is something to hold.
			FVector At, N; if (!bSpan || Grip(Home + BodyV * .2f, Sx, HipX, At, N)) { K.bAir = false; } else { K.Foot = FMath::VInterpTo(K.Foot, At, Dt, 9.f); K.From = K.To = K.Foot; continue; }
		}
		Lean2 += K.J[6].X > 0.f ? 1.f : -1.f; const float Err = FVector::Dist(K.Foot, Home); const bool bPull = FVector::DistSquared(K.Tip, K.Foot) > FMath::Square(8.f * Size) && Err > 25.f * Size;
		// A foot that has ended up round a corner from the body lets go and finds somewhere else.
		bool bCut = false; if ((K.Look -= Dt) < 0.f) { K.Look = .12f; FHitResult H; bCut = W->LineTraceSingleByChannel(H, Hub, K.Foot, ECC_Camera, Q) && FVector::Dist(H.ImpactPoint, K.Foot) > 45.f; }
		const float Ph = FMath::Frac(GaitT + Wave[I]), Pw = FMath::Frac(Was + Wave[I]); const bool bTurn = Ph < Pw, bLost = (Err > 120.f * Size || bPull || bCut) && (Up8 < 5 || Err > 110.f * Size);
		if (bLost || (bTurn && Err > (Go > 25.f ? 8.f : 16.f) * Size))
		{
			K.bStep = true; ++Up8; K.T = 0.f; K.Dur = bLost ? FMath::Min(Half * .8f, .26f) : Half * .84f; K.From = K.Foot; const FVector Lead = (BodyV + FVector::CrossProduct(Up, Home - BodyP) * FMath::DegreesToRadians(FMath::Clamp(TurnV, -120.f, 120.f))) * (K.Dur + Half * .55f); FVector To; const FVector Aim = Home + Lead.GetClampedToMaxSize(FMath::Max(95.f * Size, V * .29f)); if (bSpan) { K.bAir = !Grip(Aim, Sx, HipX, To, K.Nrm); } else { K.bAir = false; Foothold(Aim, To); K.Nrm = Up; } K.To = To;
			// Something in the way of the swing: bring the foot in and round it.
			const FVector Mid = (K.From + K.To) * .5f + (bSpan ? Mq.RotateVector(FVector(-Sx * 20.f, 0.f, 0.f)) : Up * 35.f) * Size; FHitResult H; K.Round = W->LineTraceSingleByChannel(H, K.From + Up * 20.f, Mid, ECC_Camera, Q) || W->LineTraceSingleByChannel(H, Mid, K.To + Up * 20.f, ECC_Camera, Q) ? (Hub - Mid) * .45f : FVector::ZeroVector;
			if (G && FMath::FRand() < (V > 700.f ? .22f : .42f)) { G->PlayAt(*FString::Printf(TEXT("SW_Spi_Ram_%d"), FMath::RandRange(1, 8)), GetMesh()->GetComponentTransform().TransformPosition(Bones[K.B[3]].GetLocation()), FMath::FRandRange(.4f, .65f) * (bSneak ? .4f : 1.f), FMath::FRandRange(.88f, 1.1f) * (V > 450.f ? 1.25f : 1.f), 0); }
		}
	}
	Sway = SpiMix(Sway, Lean2 * 1.6f * (1.f - .7f * Squeeze), 5.f, Dt);	// its weight hangs over the legs that are down
}
/** The part of this leg that is inside a wall, or -1. Feet are allowed to touch what they stand on. */
int32 AMazeSpider::Touch(const FLeg& K, FHitResult& H) const
{
	const UWorld* W = GetWorld(); FCollisionQueryParams Q(NAME_None, false, this); for (int32 S = 1; S < 5; ++S) { if (W->LineTraceSingleByChannel(H, K.W[S], K.W[S + 1], ECC_Camera, Q)) { return S; } } return W->LineTraceSingleByChannel(H, K.W[5], FMath::Lerp(K.W[5], K.Tip, .8f), ECC_Camera, Q) ? 5 : -1;
}
/** For the automated runs: how much of it is inside a wall right now. */
void AMazeSpider::Clip()
{
	const UWorld* W = GetWorld(); FCollisionQueryParams Q(NAME_None, false, this); ++Stats.Ticks; Stats.ClipBody += W->OverlapAnyTestByChannel(HubW, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(24.f * Size), Q) || W->OverlapAnyTestByChannel(AbdW, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(38.f * Size), Q);
	static float Say = 0.f; const bool bSay = W->GetTimeSeconds() - Say > .2f || W->GetTimeSeconds() < Say; for (int32 I = 0; I < 8; ++I) { FHitResult H; const int32 S = Touch(Legs[I], H); if (S >= 0) { ++Stats.ClipLeg; if (bSay) { Say = W->GetTimeSeconds(); UE_LOG(LogSpider, Display, TEXT("SPICLIP leg %d part %d on %s/%s n %s at %s step %d tuck %.2f wall %.2f %s"), I, S, *GetNameSafe(H.GetActor()), *GetNameSafe(H.GetComponent()), *H.ImpactNormal.ToCompactString(), *(H.ImpactPoint - BodyP).ToCompactString(), Legs[I].bStep, Legs[I].Tuck, ClimbA, SpiName(State)); } } }
}

// ---------------------------------------------------------------- legs and hydraulics
void AMazeSpider::Solve(float Dt)
{
	const float T = GetWorld()->GetTimeSeconds(), V = BodyV.Size(); const bool bUp = State == ESpider::Screech || State == ESpider::Kill, bStill = State == ESpider::Listen;
	Lean = SpiMix(Lean, FMath::Clamp((V - WasV) / FMath::Max(Dt, .001f) * .006f, -5.f, 5.f), 4.f, Dt); WasV = V; Roll = SpiMix(Roll, ClimbS > 0.f ? 0.f : FMath::Clamp(-TurnV * .06f, -7.f, 7.f), 4.f, Dt); BounceV += (-Bounce * 190.f - BounceV * 15.f) * FMath::Min(Dt, .03f); Bounce += BounceV * FMath::Min(Dt, .03f);
	// Listening, its head ticks round like a ratchet.
	if ((NextHead -= Dt) < 0.f) { NextHead = bStill ? FMath::FRandRange(.18f, .75f) : 1.f; HeadTo = bStill ? FMath::Clamp(HeadTo + FMath::FRandRange(6.f, 14.f) * (FMath::RandBool() ? 1.f : -1.f), -19.f, 19.f) : 0.f; } HeadYaw = SpiMix(HeadYaw, HeadTo, bStill ? 26.f : 4.f, Dt);
	const float Base = -Tall * (1.f - .75f * ClimbA); Sink = SpiMix(Sink, State == ESpider::Kill ? KillSink() : bStill ? Base * .45f : bUp ? Base - 12.f : V > 450.f ? Base * .8f : Base, State == ESpider::Kill ? 9.f : bStill ? 3.f : 5.f, Dt); Rear = SpiMix(Rear, bUp ? (State == ESpider::Kill ? (Since < ThrowAt() + .25f ? 17.f : Since > StabAt() - .1f && Since < StabAt() + 9.f ? -9.f : Since >= LeapAt() && Since < StabAt() ? 15.f : Since > LeapAt() - .6f && Since < LeapAt() ? -5.f : 0.f) : 19.f) : 0.f, 7.f, Dt); Jaw = SpiMix(Jaw, State == ESpider::Kill ? (Since < HitAt() ? .8f + .2f * FMath::Sin(Since * 31.f) : .5f + .5f * FMath::Sin(Since * 11.f)) : State == ESpider::Screech || State == ESpider::Chase || State == ESpider::Hunt ? .85f : .12f + .1f * FMath::Sin(T * 1.7f), 12.f, Dt);
	const float Bob = Bounce, Breath = 1.6f * FMath::Sin(T * 1.9f), Shake = State == ESpider::Screech ? 2.2f * FMath::Sin(T * 61.f) : 0.f; const FVector Hub(0.f, 0.f, 110.f);
	// Mesh space: Y forward, Z up. Raising the front is a turn from Y towards Z.
	const FQuat Tilt = FQuat(FVector(1.f, 0.f, 0.f), FMath::DegreesToRadians(Rear + Lean - FMath::Min(V * .005f, 3.5f))) * FQuat(FVector(0.f, 1.f, 0.f), FMath::DegreesToRadians(Roll + 1.3f * FMath::Sin(T * 1.1f))) * FQuat(FVector::UpVector, FMath::DegreesToRadians(HeadYaw)); const FTransform Body = FTransform(-Hub) * FTransform(Tilt, Hub + FVector(Shake + Sway, 0.f, -Sink + Bob + Breath)); const FTransform World = GetMesh()->GetComponentTransform();
	auto Set = [&](int32 B, const FTransform& X) { if (B >= 0) { Bones[B] = X; } }; for (int32 I = 0; I < Ref.Num(); ++I) { Bones[I] = I ? Ref[I] * Body : Ref[I]; }
	auto Hinge = [&](int32 B, const FVector& Ax, float Deg) { const FVector P = Ref[B].GetLocation(); return FTransform(-P) * FTransform(FQuat(Ax, FMath::DegreesToRadians(Deg)), P); };
	SwingV += (-BodyV.Z * .012f - Swing * 38.f - SwingV * 6.f) * Dt; Swing += SwingV * Dt; Set(Abd, Ref[Abd] * (Hinge(Abd, FVector(1.f, 0.f, 0.f), -Rear * .7f + 2.2f * FMath::Sin(T * 2.3f) + FMath::Clamp(Swing * 20.f, -7.f, 7.f) + (State == ESpider::Screech ? 2.f * FMath::Sin(T * 47.f) : 0.f)) * Body));
	for (int32 S = 0; S < 2; ++S) { const FTransform C = Hinge(Chel[S], FVector(1.f, 0.f, 0.f), 26.f * Jaw) * FTransform::Identity * Body; Set(Chel[S], Ref[Chel[S]] * C); Set(Fang[S], Ref[Fang[S]] * (Hinge(Fang[S], FVector(1.f, 0.f, 0.f), 46.f * Jaw) * C)); const float Wv = 9.f * FMath::Sin(T * (bUp ? 13.f : 2.6f) + S * 2.1f); if (Palp[S][0] >= 0) { const FTransform P = Hinge(Palp[S][0], FVector(1.f, 0.f, 0.f), Wv + 14.f * Jaw) * Body; for (int32 Q = 0; Q < 3; ++Q) { Set(Palp[S][Q], Ref[Palp[S][Q]] * P); } } }
	FTransform Move[8][6]; NextTouch -= Dt; const bool bTouch = NextTouch < 0.f; if (bTouch) { NextTouch = .05f; }
	for (int32 I = 0; I < 8; ++I)
	{
		FLeg& K = Legs[I]; const FVector Goal3 = Body.InverseTransformPosition(World.InverseTransformPosition(K.Foot + K.Nrm * (K.bAir ? 0.f : 2.6f * Size))); const auto& Lim = SpiderRig::Limit[I];
		// Swing the hip so the leg lines up with its foothold, then bend the five hinges in that one plane. Every joint stops where the real one would.
		float Yw = K.Yaw; for (int32 N = 0; N < 5; ++N) { const FQuat Q(FVector::UpVector, Yw); const FVector A = K.J[0] + Q.RotateVector(K.J[1] - K.J[0]), D = Goal3 - A, F = Q.RotateVector(K.F); if (D.SizeSquared2D() < 900.f) { break; } float E = FMath::Atan2(F.X * D.Y - F.Y * D.X, F.X * D.X + F.Y * D.Y); if (FMath::Abs(E) > 2.2f) { break; } Yw = FMath::Clamp(Yw + E, State == ESpider::Kill && I % 4 == 0 ? -1.15f : FMath::DegreesToRadians(Lim[0][0]), State == ESpider::Kill && I % 4 == 0 ? 1.15f : FMath::DegreesToRadians(Lim[0][1])); } K.Yaw = Yw;
		const FQuat Qy(FVector::UpVector, K.Yaw); const FVector H1 = K.J[0] + Qy.RotateVector(K.J[1] - K.J[0]), F = Qy.RotateVector(K.F), D = Goal3 - H1; const FVector2D Aim(D | F, D.Z); FVector2D P[6]; static const float Soft[5] = { 1.f, .55f, 1.f, 1.f, .35f };
		auto Lay = [&]() { float E = 0.f; P[0] = FVector2D::ZeroVector; for (int32 S = 0; S < 5; ++S) { E += K.A[S]; const float X = K.Elev[S] + E; P[S + 1] = P[S] + FVector2D(FMath::Cos(X), FMath::Sin(X)) * K.Len[S]; } }; const bool bBraced = ClimbS > 90.f && FlatA < .5f; const float Fold = bBraced ? 1.3f : FMath::Clamp((235.f - float(Aim.X)) / 70.f, 0.f, 1.f), Ease = 1.f - FMath::Exp((V > 700.f ? -15.f : bBraced ? -9.f : -5.f) * Dt); for (int32 S = 0; S < 5; ++S) { K.A[S] = FMath::Clamp(K.A[S] + (FMath::DegreesToRadians(SpiderRig::Tight[I][S]) * Fold - K.A[S]) * Ease, FMath::DegreesToRadians(Lim[S + 1][0]), FMath::DegreesToRadians(Lim[S + 1][1])); }
		for (int32 N = 0; N < 40; ++N) { Lay(); if (FVector2D::DistSquared(P[5], Aim) < .04f) { break; } for (int32 S = 4; S >= 0; --S) { const FVector2D A = P[5] - P[S], B = Aim - P[S]; if (A.SizeSquared() < 1.f || B.SizeSquared() < 1.f) { continue; } const float E = FMath::Clamp(float(FMath::Atan2(A.X * B.Y - A.Y * B.X, A | B)) * (N < 25 ? Soft[S] : 1.f), -.5f, .5f); K.A[S] = FMath::Clamp(K.A[S] + E, FMath::DegreesToRadians(Lim[S + 1][0]), FMath::DegreesToRadians(Lim[S + 1][1])); Lay(); } }
		Lay(); const FVector Ax = FVector::CrossProduct(F, FVector::UpVector); float E = 0.f; Move[I][0] = FTransform(-K.J[0]) * FTransform(Qy, K.J[0]) * Body;
		for (int32 S = 0; S < 5; ++S) { E += K.A[S]; Move[I][S + 1] = FTransform(-K.J[S + 1]) * FTransform(FQuat(Ax, E) * Qy, H1 + F * P[S].X + FVector::UpVector * P[S].Y) * Body; }
		for (int32 S = 0; S < 6; ++S) { Set(K.B[S], K.Rest[S] * Move[I][S]); } K.Tip = World.TransformPosition(Move[I][5].TransformPosition(K.J[6])); for (int32 S = 0; S < 6; ++S) { K.W[S] = World.TransformPosition(Move[I][S].TransformPosition(K.J[S])); } if (bTouch) { FHitResult H; K.Tuck = FMath::Clamp(K.Tuck + (Touch(K, H) >= 0 ? .14f : -.012f), 0.f, 1.f); } if (!K.bStep && ClimbS <= 0.f && State != ESpider::Kill && State != ESpider::Screech) { Stats.FootMiss = FMath::Max(Stats.FootMiss, float(FVector::Dist(K.Tip, K.Foot + K.Nrm * 2.6f * Size))); }
	}
	HubW = World.TransformPosition(Body.TransformPosition(FVector(0.f, 0.f, 112.f))); AbdW = World.TransformPosition(Body.TransformPosition(FVector(0.f, -112.f, 122.f)));
	// Each ram is pinned to two leg sections. The barrel and the rod point at each other and the sleeves share out the gap, so they can never come apart.
	for (const FRam& M : Rams)
	{
		const FTransform &Ma = Move[M.Leg][M.SegA], &Mb = Move[M.Leg][M.SegB]; const FVector A = Ma.TransformPosition(M.RB.GetLocation()), B = Mb.TransformPosition(M.RR.GetLocation()); const float L = FVector::Dist(A, B); const FVector D = (B - A) / FMath::Max(L, 1.f);
		const FQuat Qa = Ma.GetRotation(), Qb = Mb.GetRotation(); const FQuat Rb = FQuat::FindBetweenNormals(Qa.RotateVector(M.DB), D) * Qa * M.RB.GetRotation(), Rr = FQuat::FindBetweenNormals(Qb.RotateVector(M.DR), -D) * Qb * M.RR.GetRotation(); Set(M.Barrel, FTransform(Rb, A, M.RB.GetScale3D())); Set(M.Rod, FTransform(Rr, B, M.RR.GetScale3D()));
		for (int32 S = 0; S < M.N; ++S) { Set(M.Sleeve[S], FTransform(Rb, A + D * (FMath::Max(L - M.E, 0.f) * (S + 1.f) / (M.N + 1.f)), Ref[M.Sleeve[S]].GetScale3D())); } Stats.RamLong = FMath::Max(Stats.RamLong, L / M.Max); Stats.RamShort = FMath::Min(Stats.RamShort, L / M.E);
	}
	Glow->SetRelativeLocation(Body.TransformPosition(FVector(0.f, 92.f, 118.f))); Glow->SetIntensity(FMath::FInterpTo(Glow->Intensity, State == ESpider::Kill ? (Since > HitAt() ? 3.2f : 1.3f) : bUp || State == ESpider::Chase || State == ESpider::Hunt ? .6f : bStill ? .01f : .06f, Dt, 6.f));
}

// ---------------------------------------------------------------- on every machine
void AMazeSpider::Noise(float Dt)
{
	AMazeGameState* G = Maze(); if (!G) { return; } const APlayerController* PC = GetWorld()->GetFirstPlayerController(); FVector Ear(1.e7f); FRotator R; if (PC) { PC->GetPlayerViewPoint(Ear, R); } const AMazeCharacter* C = PC ? Cast<AMazeCharacter>(PC->GetPawn()) : nullptr; const bool bOut = State != ESpider::Away && G->bRunning; const float D = FVector::Dist(Ear, BodyP), V = BodyV.Size();
	auto Make = [&](TObjectPtr<UAudioComponent>& A, const TCHAR* N, bool b3D) { if (!A) { if (USoundBase* S = G->Snd(N)) { A = b3D ? UGameplayStatics::SpawnSoundAttached(S, GetMesh(), NAME_None, FVector(0.f, 0.f, 110.f), EAttachLocation::KeepRelativeOffset, false, .001f, 1.f, 0.f, G->Atten(1), nullptr, false) : UGameplayStatics::CreateSound2D(this, S, 1.f, 1.f, 0.f, nullptr, false, false); if (A) { A->SetVolumeMultiplier(.001f); A->Play(); } } } };
	auto Vol = [&](TObjectPtr<UAudioComponent>& A, const TCHAR* N, float X, float Pitch, bool b3D) { if (X > .01f) { Make(A, N, b3D); } if (A) { if (X > .01f && !A->IsPlaying()) { A->Play(); } A->SetVolumeMultiplier(FMath::Max(.001f, X * G->FxVol())); A->SetPitchMultiplier(Pitch); if (X <= .01f && A->IsPlaying()) { A->Stop(); } } };
	// The whole machine goes quiet when it listens. That is the moment to stop moving.
	const bool bRage = State == ESpider::Chase || State == ESpider::Hunt || State == ESpider::Screech || State == ESpider::Kill; MotorV = FMath::FInterpTo(MotorV, !bOut || State == ESpider::Listen ? 0.f : ClimbS > 300.f && !bRage ? .1f : bRage ? .25f : State == ESpider::Stalk ? .3f : .6f, Dt, State == ESpider::Listen ? 7.f : 3.f); const bool bCreep = State == ESpider::Kill && Since > HitAt() && Since < LeapAt(); RageV = FMath::FInterpTo(RageV, bOut && bRage ? (bCreep ? .12f : .8f) : 0.f, Dt, bRage ? 6.f : 2.f); Vol(Motor, TEXT("SW_Spi_Motor_Loop"), MotorV, .66f + FMath::Min(V, 500.f) * .0005f, true); Vol(Rage, TEXT("SW_Spi_Rage_Loop"), RageV, .74f + FMath::Min(V, 800.f) * .00025f, true);
	const bool bIn = bOut && C && !C->bGone, bMine = bIn && Prey == C && (State == ESpider::Chase || State == ESpider::Hunt); DrumV = FMath::FInterpTo(DrumV, bMine ? .6f : 0.f, Dt, bMine ? 5.f : .8f); HeartV = FMath::FInterpTo(HeartV, bMyEyes && Dead && Since > HitAt() ? (Since > StabAt() + .9f ? .25f : 1.f) : bIn && !bMine && State != ESpider::Kill ? FMath::Square(FMath::Clamp(1.f - (D - 600.f) / 2400.f, 0.f, 1.f)) * .9f : 0.f, Dt, 2.f); Vol(Drums, TEXT("SW_Jan_Chase_Loop"), DrumV, .92f, false); Vol(Heart, TEXT("SW_Heart_Loop"), HeartV, 1.f + HeartV * .35f, false); PurrV = FMath::FInterpTo(PurrV, bOut && State != ESpider::Listen && Dead == nullptr ? (State == ESpider::Hunt ? .9f : State == ESpider::Stalk ? .75f : .3f) : bCreep ? 1.f : 0.f, Dt, 2.f); Vol(Purr, TEXT("SW_Spi_Purr_Loop"), PurrV, State == ESpider::Hunt ? 1.15f : 1.f, true); if (!bOut) { return; }
	// It growls: now and then on its rounds, all the time when it has somebody, low and slow when it is standing over them.
	if (State != ESpider::Listen && (State != ESpider::Kill || bCreep) && (NextGrowl -= Dt) < 0.f)
	{
		const bool bHunt = State == ESpider::Hunt || State == ESpider::Chase; NextGrowl = bHunt ? FMath::FRandRange(2.2f, 4.6f) : bCreep ? FMath::FRandRange(2.2f, 3.f) : State == ESpider::Stalk ? FMath::FRandRange(5.f, 9.f) : FMath::FRandRange(11.f, 24.f); const bool bBig = bHunt && FMath::FRand() < .22f;
		G->PlayAt(*(bBig ? FString::Printf(TEXT("SW_Spi_Roar_%d"), FMath::RandRange(1, 3)) : FString::Printf(TEXT("SW_Spi_Growl_%d"), FMath::RandRange(1, 7))), bPlaced ? Face() : BodyP, bHunt ? 1.f : bCreep ? .8f : .6f, FMath::FRandRange(.88f, 1.08f) * (bCreep ? .85f : 1.f), 1);
	}
	if (State != ESpider::Listen && (ClimbS < 300.f || bRage) && (NextHiss -= Dt) < 0.f) { NextHiss = FMath::FRandRange(bRage ? .5f : 1.6f, bRage ? 1.4f : 4.5f); G->PlayAt(*FString::Printf(TEXT("SW_Spi_Hiss_%d"), FMath::RandRange(1, 3)), BodyP, FMath::FRandRange(.35f, .7f), FMath::FRandRange(.85f, 1.2f), 0); }
	if (((State == ESpider::Roam && ClimbS > 300.f) || (State == ESpider::Stalk && ClimbS < 300.f)) && (NextScrape -= Dt) < 0.f) { NextScrape = FMath::FRandRange(9.f, 20.f); G->PlayAt(*FString::Printf(TEXT("SW_Spi_Scrape_%d"), FMath::RandRange(1, 4)), BodyP, .8f, FMath::FRandRange(.8f, 1.1f), 1); }
}
void AMazeSpider::Tick(float Dt)
{
	Super::Tick(Dt); Since += Dt; if (!Maze()) { return; } if (HasAuthority() && !bPuppet) { Think(Dt); } else if (HasAuthority()) { TickWall(Dt); }
	if (HasAuthority() && Climbing()) { GetCharacterMovement()->StopMovementImmediately(); ConsumeMovementInputVector(); } if (HasAuthority() && !bPuppet) { UCharacterMovementComponent* M = GetCharacterMovement(); M->MaxAcceleration = State == ESpider::Chase || State == ESpider::Hunt ? 9000.f : State == ESpider::Stalk ? 4000.f : 1500.f; M->BrakingDecelerationWalking = State == ESpider::Chase || State == ESpider::Hunt ? 7000.f : 1800.f; } if (State != ESpider::Away && bRig && Dt > 0.f) { Place(Dt); Death(Dt); Feet(Dt); Solve(Dt); } else if (Dead) { LetDrop(); } DeathView(Dt); Bleed(Dt);
#if !UE_BUILD_SHIPPING
	static const bool bWatch = FParse::Param(FCommandLine::Get(), TEXT("MazeSpider")) || FParse::Param(FCommandLine::Get(), TEXT("Spider")); if (bWatch && bPlaced && bRig) { Clip(); Stats.HighUp += ClimbS > 600.f; static float Say = 0.f; if ((Say += Dt) > 20.f) { Say = 0.f; UE_LOG(LogSpider, Display, TEXT("SPI walls: body inside %.2f%%, legs %.2f%% of the time so far, up high %.0f%%"), 100.f * Stats.ClipBody / Stats.Ticks, 12.5f * Stats.ClipLeg / Stats.Ticks, 100.f * Stats.HighUp / Stats.Ticks); } }
#endif
#if !UE_BUILD_SHIPPING
	static const bool bPics = FParse::Param(FCommandLine::Get(), TEXT("SpiderPics")) || FParse::Param(FCommandLine::Get(), TEXT("MazeSpider")); if (bPics && State == ESpider::Hunt && Prey)
	{
		static ACameraActor* Eye = nullptr; static float Next_ = 1.f; static int32 N = 0; APlayerController* Pc = GetWorld()->GetFirstPlayerController(); if (!Eye) { Eye = GetWorld()->SpawnActor<ACameraActor>(); Eye->GetCameraComponent()->bConstrainAspectRatio = false; Eye->GetCameraComponent()->SetFieldOfView(95.f); } const FVector E = Prey->GetActorLocation() + FVector(0.f, 0.f, 66.f); Eye->SetActorLocationAndRotation(E + (HubW - E).GetSafeNormal2D() * 60.f, (HubW - E).Rotation()); if (Pc && Pc->GetViewTarget() != Eye) { Pc->SetViewTarget(Eye); }
		if (Since < .1f) { Next_ = 1.f; } HuntFor = 30.f; if (Since > Next_ && N < 24) { Next_ += 1.1f; FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("SelfTest/spider_%d_hunt_%02d.png"), FParse::Param(FCommandLine::Get(), TEXT("MazeSpider")) ? 14 : 13, N), false, false); UE_LOG(LogSpider, Display, TEXT("SPI pic %d act %d wall %d flat %.2f up %.0f dist %.0f speed %.0f they %.0f"), N, Act, bWall, FlatA, ClimbS, FVector::Dist2D(E, GetActorLocation()), GetVelocity().Size2D(), Prey->GetVelocity().Size2D()); ++N; }
	}
	else if (bPics && Prey && State == ESpider::Chase) { APlayerController* Pc = GetWorld()->GetFirstPlayerController(); if (Pc && Pc->GetPawn() && Pc->GetViewTarget() != Pc->GetPawn()) { Pc->SetViewTarget(Pc->GetPawn()); } }
#endif
	 Noise(Dt);
	// Held: no moving, no looking away.
	APlayerController* PC = GetWorld()->GetFirstPlayerController(); AMazeCharacter* C = PC ? Cast<AMazeCharacter>(PC->GetPawn()) : nullptr; const bool bMe = C && State == ESpider::Kill && Victim == C; if (bMe != bPinned) { bPinned = bMe; PC->SetIgnoreMoveInput(bMe); PC->SetIgnoreLookInput(bMe); if (bMe) { C->GetCharacterMovement()->StopMovementImmediately(); if (!HasAuthority()) { C->GetCharacterMovement()->DisableMovement(); } } }
}

// ---------------------------------------------------------------- killing: snatched up, thrown into a wall, and one leg through the head
void AMazeSpider::Seize(AMazeCharacter* C)
{
	if (!HasAuthority() || !C) { return; } Victim = C; C->GetCharacterMovement()->StopMovementImmediately(); C->GetCharacterMovement()->DisableMovement();
	const UWorld* W = GetWorld(); FCollisionQueryParams Q(NAME_None, false, this); Q.AddIgnoredActor(C); const FVector L = GetActorLocation(), V = C->GetActorLocation(); const float Floor = L.Z - SpiHalfHigh - 1.f; FVector F = (V - L).GetSafeNormal2D(); if (F.IsNearlyZero()) { F = GetActorForwardVector(); }
	FHitResult H; FVector Up(V.X, V.Y, Floor + 205.f); if (W->SweepSingleByChannel(H, V, Up, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(30.f), Q)) { Up.Z = FMath::Max(float(H.Location.Z) - 20.f, float(V.Z) + 40.f); } Hold = Up;
	// Fifty metres. Straight down the corridor if there is that much of it. If not, up and over the walls into another one, with a good run at the end of it.
	auto Solid = [&](const FVector& P) { FHitResult G; const float Z = AMazeFloor::At(this, P); return W->LineTraceSingleByChannel(G, FVector(P.X, P.Y, Z + 110.f), FVector(P.X, P.Y, Z - 120.f), ECC_Camera, Q) && FMath::Abs(G.ImpactPoint.Z - Z) < 55.f; };
	auto Free = [&](const FVector& P, const FVector& D, float Max) { const float Z = AMazeFloor::At(this, P) + 170.f; float Len = Max; if (W->SweepSingleByChannel(H, FVector(P.X, P.Y, Z), FVector(P.X, P.Y, Z) + D * Max, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(95.f), Q)) { Len = H.Distance; } for (float K = 200.f; K < Len; K += 300.f) { if (!Solid(P + D * K)) { return FMath::Max(0.f, K - 250.f); } } return Len; };
	// Into a wall, hard and low, ten or twenty metres off. They bounce back into the middle of the lane, and there has to be a way down that lane to them.
	bOver = false; bool bWallHit = false; float Top = -1.e9f; const float Zf = AMazeFloor::At(this, V);
	for (int32 I = 0; I < 72; ++I)
	{
		const FVector D = FRotator(0.f, I * 5.f, 0.f).Vector(); const float Al = D | F; if (Al < -.45f) { continue; } FHitResult X; const FVector A(V.X, V.Y, Zf + 210.f); if (!W->SweepSingleByChannel(X, A, A + D * 2800.f, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(32.f), Q) || X.bStartPenetrating || FMath::Abs(X.ImpactNormal.Z) > .3f || X.Distance < 500.f || Cast<AMazeMover>(X.GetActor())) { continue; }
		const FVector Nw = X.ImpactNormal.GetSafeNormal2D(), Sm(X.Location.X, X.Location.Y, 0.f); const FVector Along = (D - Nw * (D | Nw)).GetSafeNormal2D(); FVector P0 = Sm + Nw * 270.f + Along * 130.f * (1.f - FMath::Abs(D | Nw)); if (!Solid(P0)) { continue; }
		for (int32 K = 0; K < 4; ++K)
		{
			const FVector Dir = FRotator(0.f, K * 90.f, 0.f).Vector(), Sd(-Dir.Y, Dir.X, 0.f); FVector P = P0; const float Z = AMazeFloor::At(this, P) + 190.f; float Rm[2]; for (int32 B = 0; B < 2; ++B) { FHitResult Y; const FVector O(P.X, P.Y, Z); Rm[B] = W->LineTraceSingleByChannel(Y, O, O + Sd * (B ? -900.f : 900.f), ECC_Camera, Q) ? float(Y.Distance) : 900.f; } if (Rm[0] + Rm[1] < 620.f) { continue; } if (FMath::Min(Rm[0], Rm[1]) < 360.f) { P += Sd * FMath::Clamp((Rm[0] - Rm[1]) * .5f, -260.f, 260.f); }
			const float Len = Free(P, Dir, 2600.f); if (Len < 1050.f || !Solid(P)) { continue; } const float Gap = float(X.Distance), Mark = FMath::Min(Len, 1900.f) * .5f - .9f * FMath::Abs(Gap - 1400.f) + 900.f * FMath::Abs(D | Nw) + 500.f * Al + 900.f * float((V - P).GetSafeNormal2D() | Dir) - .6f * float(FVector::Dist2D(P, P0));
			if (Mark > Top) { Top = Mark; bWallHit = true; HitN = Dir; Smash = FVector(Sm.X, Sm.Y, X.Location.Z) + Nw * 14.f; Slump = AMazeFloor::On(this, FVector(P.X, P.Y, 0.f)) + FVector(0.f, 0.f, 27.f); RunFrom = P + Dir * FMath::Clamp(float(FVector::Dist2D(V, P)) + 200.f, 1000.f, Len - 40.f); }
		}
	}
	if (!bWallHit)
	{
		// Nothing to throw them at: along the ground instead.
		float Best = -1.f; FVector Way = F; for (int32 I = 0; I < 72; ++I) { const FVector D = FRotator(0.f, I * 5.f, 0.f).Vector(); if ((D | F) < -.3f) { continue; } const float Len = Free(V, D, 1800.f); if (Len > Best) { Best = Len; Way = D; } }
		const float Gap = FMath::Clamp(Best - 120.f, 120.f, 1600.f); HitN = -Way; Slump = AMazeFloor::On(this, FVector(V.X, V.Y, 0.f) + Way * Gap) + FVector(0.f, 0.f, 27.f); RunFrom = FVector(V.X, V.Y, 0.f); Smash = FVector(Slump) + FVector(HitN) * FMath::Min(450.f, Lob() * .3f);
	}
	UE_LOG(LogSpider, Display, TEXT("SPI throws them %.0f m %s, comes %.0f m at them, %.1f s in all"), FVector::Dist2D(Hold, Smash) * .01f, bWallHit ? TEXT("into a wall") : TEXT("along the ground"), RunLen() * .01f, KillFor()); Go(ESpider::Kill);
}
float AMazeSpider::Short(float T) const
{
	const float A = SlowFrom(), B = LeapFrom(), Sl = SlowAt(), Le = LeapAt(); if (T < Sl) { return A + FMath::Min(RunLen() - A, 2600.f * (Sl - T)); } if (T < Le - .6f) { return FMath::Lerp(A, B, (T - Sl) / (Le - .6f - Sl)); }
	if (T < Le) { return B + 45.f * SpiEase((T - Le + .6f) / .5f); } return FMath::Lerp(B + 45.f, 690.f, SpiEase((T - Le) / (StabAt() - .03f - Le)));
}
float AMazeSpider::KillSink() const { const float Le = LeapAt(), Ts = StabAt(); return Since < ThrowAt() + .3f ? -48.f : Since < SlowAt() ? -56.f : Since < Le - .6f ? -34.f : Since < Le ? 22.f : Since < Ts - .05f ? -60.f : 12.f; }
/** What the front legs do with them. False while that leg is walking like the rest. */
bool AMazeSpider::Arm(int32 I, FLeg& K, float Dt)
{
	const FQuat Mq = BodyQ * FQuat(FVector::UpVector, -UE_HALF_PI); const float S = I == 0 ? -1.f : 1.f, T = Since, Ts = StabAt(); auto M = [&](float X, float Y, float Z) { return BodyP + Mq.RotateVector(FVector(X, Y, Z)) * Size; }; FVector Want; float Rate = 12.f;
	if (T < ThrowAt()) { Want = HeadP + Mq.RotateVector(FVector(S * 27.f, 0.f, 0.f)) - FVector(0.f, 0.f, 50.f); Rate = 60.f; }
	else if (T < ThrowAt() + .22f) { Want = M(S * 58.f, 255.f, 215.f); Rate = 24.f; }
	else if (I == 0 || T < LeapAt() - .12f) { return false; }
	else if (T < Ts - .08f) { Want = M(S * 42.f, 235.f, 200.f + 5.f * FMath::Sin(T * 23.f)); Rate = 14.f; }
	else if (T < Ts + 9.f) { const FVector In = HeadP - FVector(HitN) * 5.f - FVector(0.f, 0.f, 15.f); K.bStep = false; K.Foot = FMath::Lerp(K.From, In, FMath::Square(FMath::Clamp((T - Ts + .09f) / .09f, 0.f, 1.f))); K.To = K.Foot; if (T > Ts + .1f && StabMiss < 0.f) { StabMiss = float(FVector::Dist(K.Tip, In)); const FVector Nn = HitN, Sd = FVector::CrossProduct(FVector::UpVector, Nn); for (int32 Q = 0; Q < 6; ++Q) { const FVector D = K.W[Q] - K.Tip; UE_LOG(LogSpider, Display, TEXT("SPI stab joint %d: %.0f towards it, %.0f aside, %.0f up"), Q, D | Nn, D | Sd, D.Z); } } return true; }
	else { Want = M(S * 46.f, 215.f, 120.f); }
	K.bStep = false; K.Foot = FMath::VInterpTo(K.Foot, Want, Dt, Rate); K.From = K.To = K.Foot; return true;
}
void AMazeSpider::Death(float Dt)
{
	AMazeCharacter* V = State == ESpider::Kill ? Victim.Get() : nullptr; if (Dead && V != Dead) { LetDrop(); } if (!V) { return; }
	APlayerController* PC = GetWorld()->GetFirstPlayerController(); AMazeGameState* G = Maze(); const FVector Z = FVector::UpVector, N = HitN; const float T = Since, Th = ThrowAt(), Ti = HitAt(), Ts = StabAt();
	if (!Dead)
	{
		Dead = V; Beat = 0; StabMiss = -1.f; CamRoll = 0.f; CamOff = FVector::ZeroVector; const bool bLocal = PC && PC->GetPawn() == V; bMyEyes = bLocal && !bWatchDeath; Eye0 = bLocal ? V->Camera->GetComponentLocation() : V->GetActorLocation() + Z * 68.f; HeadP = Eye0; Rel = V->GetMesh()->GetRelativeTransform(); DeadQ = V->GetActorQuat(); AddTickPrerequisiteActor(V); AddTickPrerequisiteComponent(V->GetCharacterMovement()); V->SetActorEnableCollision(false); V->GetMesh()->AddTickPrerequisiteActor(this);
		if (bMyEyes)
		{
			FActorSpawnParameters SP; SP.ObjectFlags |= RF_Transient; CamR = V->Camera->GetComponentRotation(); Fov0 = V->Camera->FieldOfView; EyeCam = GetWorld()->SpawnActor<ACameraActor>(Eye0, CamR, SP); UCameraComponent* E = EyeCam->GetCameraComponent(); E->bConstrainAspectRatio = false; E->SetFieldOfView(Fov0);
			if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Maze/Spider/M_Spider_Hurt.M_Spider_Hurt"))) { Hurt = UMaterialInstanceDynamic::Create(M, this); E->PostProcessSettings.AddBlendable(Hurt, 1.f); } else { UE_LOG(LogSpider, Warning, TEXT("no hurt material")); }
			PC->SetViewTarget(EyeCam); V->GetMesh()->SetHiddenInGame(true); V->Torch->SetHiddenInGame(true);
		}
	}
	// Where their head is.
	auto Wob = [&](float K, float Sz) { return FVector(FMath::PerlinNoise1D(T * K), FMath::PerlinNoise1D(T * K + 31.f), FMath::PerlinNoise1D(T * K + 77.f)) * Sz; };
	if (T < Th) { HeadP = FMath::Lerp(Eye0, FVector(Hold), SpiEase(T / Th)); }
	else if (T < Ti) { const float A = (T - Th) / (Ti - Th), B = bOver ? SpiEase(A) : A; HeadP = FMath::Lerp(FVector(Hold), FVector(Smash), B) + Z * (bOver ? 4700.f * (1.f - FMath::Pow(FMath::Abs(2.f * B - 1.f), 8.f)) : FMath::Min(Lob() * .16f, 220.f) * B * (1.f - B)); }
	else
	{
		// Down hard, skidding on, then flat on their back looking up the corridor at what is coming.
		const float A = FMath::Clamp((T - Ti) / .85f, 0.f, 1.f), Ax = FMath::Clamp((A - .06f) / .94f, 0.f, 1.f), Dn = FMath::Clamp((A - .06f) / .44f, 0.f, 1.f), Up2 = FMath::Clamp((A - .5f) / .5f, 0.f, 1.f); HeadP = FMath::Lerp(FVector(Smash), FVector(Slump), 1.f - FMath::Square(1.f - Ax)); HeadP.Z = FMath::Lerp(float(Smash.Z), float(Slump.Z), Dn * Dn) + FMath::Abs(FMath::Sin(Up2 * UE_PI * 2.f)) * (1.f - Up2) * 34.f + .8f * FMath::Sin(T * 2.6f); if (T > Ts) { HeadP = FVector(Slump) - N * 4.f * (1.f - FMath::Exp(-(T - Ts) * 30.f)) - Z * 3.f + Wob(9.f, .5f) * FMath::Exp(-(T - Ts) * 1.2f); }
	}
	if (HasAuthority() || bMyEyes) { V->SetActorLocation(HeadP - Z * 66.f, false, nullptr, ETeleportType::TeleportPhysics); }
	{
		// Limp through the air, then flat on the ground, feet towards it. They see their own body lying there too.
		FVector U = Z, F = (BodyP - HeadP).GetSafeNormal2D(); if (T >= Th && T < Ti) { const FVector D = (FVector(Smash) - FVector(Hold)).GetSafeNormal2D(); const float Sp = (T - Th) * 2.4f; U = -D * FMath::Sin(Sp) + Z * FMath::Cos(Sp); F = D * FMath::Cos(Sp) + Z * FMath::Sin(Sp); } else if (T >= Ti) { U = (Z * .07f - N).GetSafeNormal(); F = (Z + N * .07f).GetSafeNormal(); }
		DeadQ = FQuat::Slerp(DeadQ, FRotationMatrix::MakeFromZX(U, F).ToQuat(), 1.f - FMath::Exp(-20.f * Dt)); const float Jolt = T > Ts ? 5.f * FMath::Exp(-(T - Ts) * 5.f) * FMath::Sin((T - Ts) * 34.f) : 0.f;
		V->GetMesh()->SetWorldLocationAndRotation(HeadP + DeadQ.RotateVector(Rel.GetLocation() - Z * (bMyEyes ? 82.f : 68.f)) + Z * Jolt * .5f, DeadQ * Rel.GetRotation());
		if (UMazeAnim* A = V->Anim()) { A->M.bGround = T < Th || T >= Ti; A->M.Vel = FVector2D::ZeroVector; A->M.Torch = 0.f; A->M.Inside = 0.f; A->M.Turn = 0.f; }
	}
	auto Say = [&](const TCHAR* Name, float Vol, float Pitch) { if (G) { if (bMyEyes) { G->Play2D(Name, Vol, Pitch); } else { G->PlayAt(Name, HeadP, Vol, Pitch, 1); } } }; auto Dust = [&](const FVector& P, const FVector& D, int32 Num) { if (G && G->Ambience) { for (int32 I = 0; I < Num; ++I) { G->Ambience->Puff(P, D * FMath::FRandRange(40.f, 200.f) + FMath::VRand() * (bMyEyes ? 50.f : 150.f), bMyEyes ? 60.f : 110.f, bMyEyes ? .22f : .5f); } } };
	if (Beat == 0) { ++Beat; Say(TEXT("SW_Spi_Step_3"), .9f, .8f); CamR.Pitch -= 12.f; }
	if (Beat == 1) { ++Beat; Say(TEXT("SW_Spi_Step_8"), 1.f, .7f); if (G) { G->Slam(HeadP, .8f); } }
	if (Beat == 2 && T > Th - .05f) { ++Beat; Say(TEXT("SW_Spi_Lunge_2"), 1.f, .9f); Say(TEXT("SW_Spi_Ram_5"), 1.f, .8f); }
	if (Beat == 3 && T > Ti) { ++Beat; Say(TEXT("SW_Spi_Land"), 1.f, 1.f); Say(TEXT("SW_Spi_Scrape_2"), .5f, 1.1f); if (G) { G->Slam(Smash, 1.2f); } if (bMyEyes) { Dust(HeadP - N * 120.f - Z * 20.f, -N, 3); } else { Dust(Smash, Z, 10); } CamR.Pitch -= 22.f; CamRoll = 48.f; }
	if (Beat == 4 && T > LeapAt() - .6f) { ++Beat; Say(TEXT("SW_Spi_Ram_5"), .9f, .75f); Say(TEXT("SW_Spi_Hiss_2"), 1.f, .8f); }
	if (Beat == 5 && T > LeapAt()) { ++Beat; Say(TEXT("SW_Spi_Lunge_1"), 1.f, 1.f); Say(TEXT("SW_Spi_Ram_7"), 1.f, 1.2f); }
	if (Beat == 6 && T > Ts) { ++Beat; Say(TEXT("SW_Spi_Stab"), 1.f, 1.f); Say(TEXT("SW_Spi_Gush"), .9f, 1.f); if (G) { G->Slam(HeadP, 1.1f); } }
	if (Beat == 7 && T > Ts + 1.35f) { ++Beat; }
	if (Beat == 8 && T > KillFor() - .5f) { ++Beat; if (bMyEyes && PC->PlayerCameraManager) { bFadeHeld = true; PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, .42f, FLinearColor::Black, false, true); } }
	if (!bMyEyes || !EyeCam) { return; }
	// Through their eyes.
	const float Fl = FMath::Clamp((T - Th) / (Ti - Th), 0.f, 1.f); FVector At = T > Ts - .05f ? HeadP + ((Legs[4].W[5] - Legs[4].Tip).GetSafeNormal() + N * .55f) * 400.f : T > LeapAt() ? FMath::Lerp(Face(), Legs[4].W[4], .5f) : Face(); if (T >= Th && T < Ti) { At = FVector(Smash) + (FVector(Smash) - FVector(Hold)).GetSafeNormal2D() * 300.f; } else if (T >= Ti && T < Ti + .25f) { At = HeadP + N * 300.f + Z * 260.f; }
	const float Rate = T < Th ? 11.f : T < Ti ? 15.f : T < Ts - .05f ? 5.f : 16.f; if (T < Ts + .06f) { CamR = FMath::RInterpTo(CamR, (At - HeadP).Rotation(), Dt, Rate); }
	if (T < Th) { CamRoll = 7.f * FMath::PerlinNoise1D(T * 6.f); } else if (T < Ti) { CamRoll = 26.f * FMath::Sin(Fl * UE_PI) + 14.f * Fl; } else { CamRoll = SpiMix(CamRoll, 4.f + 2.f * FMath::Sin(FMath::Min(T, Ts) * .9f), 4.f, Dt); }
	const float In_ = T - Ts, Knock = In_ > 0.f ? 4.5f * FMath::Exp(-In_ * 8.f) * FMath::Cos(In_ * 26.f) : 0.f, Shake = T < Th + .25f ? 6.f : T < Ti ? 1.6f : .5f + 9.f * FMath::Exp(-(T - Ti) * 5.f) + (T > LeapAt() && T < Ts ? 1.f : 0.f) + (In_ > 0.f ? 3.5f * FMath::Exp(-In_ * 7.f) - .3f : 0.f); FRotator Now = CamR + FRotator(FMath::PerlinNoise1D(T * 15.f) * Shake, FMath::PerlinNoise1D(T * 15.f + 40.f) * Shake, 0.f); Now.Pitch += Knock; PC->SetControlRotation(FRotator(FMath::Clamp(FRotator::NormalizeAxis(Now.Pitch), -88.f, 88.f), Now.Yaw, 0.f)); Now.Roll = CamRoll;
	// The claw goes in just under the eye, not through the middle of it, or they would be looking at the inside of it and see nothing. The blow knocks the head that far, then it is pinned.
	if (T > Ts - .03f && T < Ts + .14f) { const FVector Dl = (Legs[4].W[5] - Legs[4].Tip).GetSafeNormal(), Up_ = (Dl * (N | Dl) - N).GetSafeNormal(); const FVector On = Legs[4].Tip + Dl * ((HeadP - Legs[4].Tip) | Dl); CamOff = FMath::VInterpTo(CamOff, On + Up_ * 13.f - HeadP - Z * 5.f, Dt, 45.f); }
	EyeCam->SetActorLocationAndRotation(HeadP + Z * (T > Ti ? 5.f : 0.f) + CamOff, Now); UCameraComponent* E = EyeCam->GetCameraComponent(); E->SetFieldOfView(Fov0 + (T >= Th && T < Ti ? 16.f * (T - Th) / (Ti - Th) : T >= Ti ? 16.f * FMath::Exp(-(T - Ti) * 4.f) : 0.f));
	// Nothing bends or splits any more. They bleed: it runs down over their eyes, the edges close in on every heartbeat, and the lids get heavy.
	const float Ache = 0.f, Le = LeapAt(), Out = FMath::Clamp((T - Ti) / (Le - Ti), 0.f, 1.f), Beat_ = FMath::Pow(FMath::Max(0.f, FMath::Sin(T * 5.6f)), 4.f); auto Wink = [&](float At_, float Long_) { return FMath::Square(FMath::Sin(FMath::Clamp((T - At_) / Long_, 0.f, 1.f) * UE_PI)); };
	// Once it is in: a clear look at the blood coming out, then it fills their eyes, then nothing.
	const float Blood = T < Ti ? 0.f : T < Ts ? .30f + .45f * Out + .2f * Beat_ : .55f, Gush = T < Ti ? 0.f : T < Ts ? .06f + .34f * Out : .40f + .25f * SpiEase(In_ / 1.5f) + .6f * SpiEase((In_ - 1.4f) / .7f), Flash = In_ < 0.f ? 0.f : .30f * FMath::Exp(-In_ * 9.f) + SpiEase((In_ - 1.5f) / .6f);
	const float Lid = T < Ti ? 0.f : T < Le - .7f ? FMath::Max3(Wink(Ti + .25f, FMath::Max(SlowAt() - Ti - .1f, .9f)), .55f * Wink(SlowAt() + 1.3f, .8f), FMath::Max(.95f * Wink(SlowAt() + 2.9f, .9f), .12f * Out)) : In_ < 0.f ? .02f : SpiEase((In_ - 2.1f) / .6f);
	if (Hurt) { Hurt->SetScalarParameterValue(TEXT("Hurt"), 0.f); Hurt->SetScalarParameterValue(TEXT("Blood"), FMath::Min(Blood, 1.f)); Hurt->SetScalarParameterValue(TEXT("Split"), 0.f); Hurt->SetScalarParameterValue(TEXT("Gush"), Gush); Hurt->SetScalarParameterValue(TEXT("Flash"), Flash); Hurt->SetScalarParameterValue(TEXT("Lid"), Lid); Hurt->SetScalarParameterValue(TEXT("Pale"), T < Ti ? 0.f : (In_ > 0.f ? .4f : .75f) * Out); }
	FPostProcessSettings& S = E->PostProcessSettings; S.bOverride_SceneFringeIntensity = S.bOverride_VignetteIntensity = S.bOverride_MotionBlurAmount = true; S.SceneFringeIntensity = 4.f * Ache; S.VignetteIntensity = .4f + (T < Ti ? 0.f : (In_ > 0.f ? .25f : .5f) * Out + .3f * Beat_); S.MotionBlurAmount = .5f + .4f * FMath::Min(Ache, 1.f);
}
/** It is over, one way or another: everything goes back how it was. */
void AMazeSpider::LetDrop()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController(); if (IsValid(Dead)) { RemoveTickPrerequisiteActor(Dead); RemoveTickPrerequisiteComponent(Dead->GetCharacterMovement()); Dead->GetMesh()->RemoveTickPrerequisiteActor(this); Dead->Own->SetOnlyOwnerSee(true); Dead->GetMesh()->SetRelativeTransform(Rel); if (!Dead->bGone) { Dead->SetActorEnableCollision(true); } if (bMyEyes) { Dead->GetMesh()->SetHiddenInGame(false); Dead->Torch->SetHiddenInGame(false); } if (bMyEyes && PC && PC->GetViewTarget() == EyeCam) { PC->SetViewTarget(Dead); } }
	if (EyeCam) { EyeCam->Destroy(); EyeCam = nullptr; } Hurt = nullptr; Dead = nullptr; bMyEyes = false; Beat = 0;
}
/** The screen stays black behind the menu, and clears as soon as there is something else to look at. */
void AMazeSpider::DeathView(float Dt)
{
	if (!bFadeHeld || Dead) { return; } AMazePlayerController* PC = Cast<AMazePlayerController>(GetWorld()->GetFirstPlayerController()); if (!PC || (PC->Screen == EMazeScreen::Won && !PC->bWatching)) { return; } if (PC->Screen == EMazeScreen::None && !PC->bWatching && Cast<AMazeCharacter>(PC->GetPawn()) && Cast<AMazeCharacter>(PC->GetPawn())->bGone) { return; }
	bFadeHeld = false; if (PC->PlayerCameraManager && (PC->bWatching || PC->Screen != EMazeScreen::None || PC->PlayerCameraManager->FadeAmount >= 1.f)) { PC->PlayerCameraManager->StopCameraFade(); }
}

/** Blood: a burst out of the back as the claw goes through, then it pumps out on every heartbeat, runs down and pools. */
void AMazeSpider::Bleed(float Dt)
{
	constexpr int32 Lots = 3400; const float T = Dead ? Since - StabAt() : -99.f, T0 = Dead ? Since - HitAt() - .7f : -99.f; const FVector N = HitN, Z = FVector::UpVector; if (T0 >= 0.f && (T0 - Dt < 0.f || !Drops.Num())) { Drops.Reset(); NextDrop = 0; Spurt = 0.f; FDrop Pool; Pool.P = HeadP; Pool.P.Z = float(Slump.Z) - 26.f; Pool.R = 2.f; Pool.bDown = true; Pool.V = FVector::ZeroVector; for (int32 I = 0; I < 7; ++I) { Drops.Add(Pool); } }
	auto Add = [&](const FVector& P, const FVector& V, float R) { FDrop D; D.P = P; D.V = V; D.R = R; if (Drops.Num() < Lots) { Drops.Add(D); } else { Drops[7 + NextDrop++ % (Lots - 7)] = D; } };
	auto Spread_ = [&]() { for (int32 I = 0; I < 7 && I < Drops.Num(); ++I) { const float R0 = Drops[0].R; const FVector O = I ? FRotator(0.f, I * 61.f + 20.f, 0.f).Vector() * R0 * (.38f + .16f * (I % 3)) : FVector::ZeroVector; if (I) { Drops[I].R = R0 * (.35f + .11f * ((I * 5) % 4)); } Drops[I].P.X = Slump.X + O.X; Drops[I].P.Y = Slump.Y + O.Y; } };
	if (T0 >= 0.f && T < 0.f && Drops.Num()) { Drops[0].R = FMath::Min(Drops[0].R + Dt * 5.5f, 30.f); Spread_(); Spurt += Dt * 16.f; while (Spurt > 1.f) { Spurt -= 1.f; Add(HeadP + N * 9.f, N * FMath::FRandRange(10.f, 70.f) + FMath::VRand() * 45.f, FMath::FRandRange(.25f, .7f)); } }
	if (T >= 0.f && T < 3.f)
	{
		if (T - Dt < 0.f) { for (int32 I = 0; I < 420; ++I) { Add(HeadP - N * 12.f, -N * FMath::FRandRange(150.f, 750.f) + Z * FMath::FRandRange(-40.f, 330.f) + FMath::VRand() * 190.f, .12f + .8f * FMath::Cube(FMath::FRand())); } for (int32 I = 0; I < 380; ++I) { Add(HeadP + N * 9.f + Z * 5.f, N * FMath::FRandRange(50.f, 430.f) + Z * FMath::FRandRange(20.f, 330.f) + FMath::VRand() * 130.f, .05f + .3f * FMath::Cube(FMath::FRand())); } }
		// Pumped out on the heartbeat in two jets, one either side of the leg, each beat a bit weaker.
		const float Ph = FMath::Fmod(T, .68f), Push_ = (Ph < .36f ? FMath::Sin(Ph / .36f * UE_PI) : 0.f) * FMath::Exp(-T * .3f) + .10f; Spurt += Dt * 5200.f * Push_; const FVector Dl = (Legs[4].W[5] - Legs[4].Tip).GetSafeNormal(), Hole = Legs[4].Tip + Dl * (((HeadP - Legs[4].Tip) | Dl) + 11.f) + (bMyEyes ? (Dl * (N | Dl) - N).GetSafeNormal() * 4.f : FVector::ZeroVector); const FVector Side = FVector::CrossProduct(Z, N);
		while (Spurt > 1.f) { Spurt -= 1.f; const float Sg = FMath::RandBool() ? 1.f : -1.f, Hard = Push_ * FMath::FRandRange(.72f, 1.05f); const FVector Ve = N * 130.f * Hard + Z * (400.f * Hard + 25.f) + Side * Sg * (95.f * Hard + 12.f) + FMath::VRand() * 17.f; Add(Hole + Side * Sg * 4.f + Ve * (Dt * FMath::FRand()), Ve, .035f + .17f * FMath::Square(FMath::Square(FMath::FRand()))); } Drops[0].R = FMath::Min(Drops[0].R + Dt * 19.f, 62.f); Spread_();
	}
	if (!Drops.Num()) { return; }
	auto Make = [&](const TCHAR* Shape) { UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this); C->SetUsingAbsoluteLocation(true); C->SetUsingAbsoluteRotation(true); C->SetUsingAbsoluteScale(true); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false); C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Shape)); if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Maze/Spider/M_Spider_Blood.M_Spider_Blood"))) { C->SetMaterial(0, M); } C->RegisterComponent(); C->SetWorldTransform(FTransform::Identity); return C; };
	if (!Gore) { Gore = Make(TEXT("/Engine/BasicShapes/Sphere.Sphere")); } if (!Puddle) { Puddle = Make(TEXT("/Engine/BasicShapes/Sphere.Sphere")); }
	static TArray<FTransform> X, Y; X.Reset(); Y.Reset(); const float Ground = float(Slump.Z) - 27.f;
	for (int32 I = 0; I < Drops.Num(); ++I)
	{
		FDrop& D = Drops[I]; D.Age += Dt; if (!D.bDown) { D.V.Z -= 980.f * Dt; D.P += D.V * Dt; if (D.P.Z < Ground + 1.f) { D.P.Z = Ground + .6f + I * .002f; D.bDown = true; D.R *= FMath::FRandRange(2.f, 4.6f); } }
		if (D.bDown) { Y.Add(FTransform(FRotator(0.f, I * 47.f, 0.f), FVector(D.P.X, D.P.Y, Ground + 1.1f), FVector(D.R * .024f, D.R * .02f, FMath::Clamp(D.R * .0015f, .010f, .032f)))); } else if (bMyEyes && FVector::DistSquared(D.P, HeadP) < (T < 0.f ? 90.f * 90.f : 11.f * 11.f)) { continue; } else { const float Sp = float(D.V.Size()), Rr = bMyEyes ? FMath::Min(D.R, float(FVector::Dist(D.P, HeadP + CamOff)) * .0065f) : D.R; X.Add(FTransform(D.V.Rotation(), D.P, FVector(Rr + FMath::Min(Sp * .0085f, 4.5f), Rr, Rr) * .02f)); }
	}
	// What runs down the metal. Their eye cannot move any more, so each run is laid on the line from the eye to the blade, a little this side of it.
	if (bMyEyes && EyeCam && T > .05f)
	{
		const FVector Dl = (Legs[4].W[5] - Legs[4].Tip).GetSafeNormal(), C = EyeCam->GetActorLocation(), On = Legs[4].Tip + Dl * ((C - Legs[4].Tip) | Dl), Sd = FVector::CrossProduct(Dl, (C - On).GetSafeNormal()); const FQuat Q = Dl.ToOrientationQuat(); FRandomStream Rn(5);
		for (int32 I = 0; I < 520; ++I) { const float Up_ = 7.f + 60.f * FMath::Pow(Rn.FRand(), 2.1f), Sx = Rn.FRandRange(-2.5f, 2.5f), W0 = .035f + .15f * FMath::Square(Rn.FRand()), Ln = Rn.FRandRange(1.5f, 4.f) + Up_ * .16f * Rn.FRand(), Late = Rn.FRand() * .5f, K = FMath::Clamp((T - .05f - Late) / .25f, 0.f, 1.f); if (K <= 0.f) { continue; } const FVector P = On + Dl * FMath::Max(6.f, Up_ - T * (2.f + W0 * 30.f)) + Sd * Sx; X.Add(FTransform(Q, C + (P - C) * .62f, FVector(Ln * (.4f + .6f * K), W0 * K, W0 * K) * .62f * .02f)); }
	}
	auto Show = [](UInstancedStaticMeshComponent* C, const TArray<FTransform>& A) { if (!A.Num()) { if (C->GetInstanceCount()) { C->ClearInstances(); } } else if (C->GetInstanceCount() != A.Num()) { C->ClearInstances(); C->AddInstances(A, false, true); } else { C->BatchUpdateInstancesTransforms(0, A, true, true, true); } }; Show(Gore, X); Show(Puddle, Y);
}

// ---------------------------------------------------------------- bringing it in
void UMazeSpiderNest::Tick(float Dt)
{
	UWorld* W = GetWorld(); if (!W) { return; }
	if (!bDone)
	{
		AMazeGameMode* GM = W->GetAuthGameMode<AMazeGameMode>(); if (!GM || !GM->GS() || !W->HasBegunPlay()) { return; } bDone = true;
#if !UE_BUILD_SHIPPING
		const TCHAR* Cmd = FCommandLine::Get(); if (FString(Cmd).Contains(TEXT("-Maze")) && !FParse::Param(Cmd, TEXT("MazeSpider")) && !FParse::Param(Cmd, TEXT("Spider"))) { return; }
#endif
		W->SpawnActor<AMazeSpider>(FVector(0.f, 0.f, -3000.f), FRotator::ZeroRotator);
	}
	// A new run starts without it, however the last one ended.
	if (AMazeSpider* S = AMazeSpider::Get(W); S && S->HasAuthority()) { if (const AMazeGameState* G = W->GetGameState<AMazeGameState>(); G && G->RunId != Run) { Run = G->RunId; S->PutAway(); } }
	Test();
}
/** -MazeSpider: looks at it from every side, puts it on a wall, drops it, and lets it hunt. Numbers in the log, pictures in Saved/SelfTest. */
void UMazeSpiderNest::Test()
{
#if !UE_BUILD_SHIPPING
	static const bool bOn = FParse::Param(FCommandLine::Get(), TEXT("MazeSpider")); if (!bOn) { return; } UWorld* W = GetWorld(); AMazePlayerController* P = Cast<AMazePlayerController>(W->GetFirstPlayerController()); AMazeCharacter* C = P ? Cast<AMazeCharacter>(P->GetPawn()) : nullptr; AMazeGameState* G = W->GetGameState<AMazeGameState>(); AMazeGameMode* GM = W->GetAuthGameMode<AMazeGameMode>(); AMazeSpider* S = AMazeSpider::Get(W); const AMazeExit* E = AMazeExit::Main(W); if (!C || !G || !GM || !S || !E) { return; }
	const float Dt = FApp::GetDeltaTime(); Clk += Dt; Sum += Dt; ++Frames; static ACameraActor* Cam = nullptr; static FVector At, Dir, Side; static int32 Fails = 0; auto Nxt = [&](float Keep = 0.f) { ++Step; Clk = Keep; Sum = 0.; Frames = 0; };
	auto Shot = [&](const TCHAR* X) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("SelfTest/spider_") + X + TEXT(".png"), false, false); UE_LOG(LogSpider, Display, TEXT("SPITEST shot %s fps %.0f"), X, Frames / FMath::Max(Sum, .001)); };
	auto Look = [&](const FVector& From, const FVector& To, float Fov) { if (!Cam) { Cam = W->SpawnActor<ACameraActor>(); Cam->GetCameraComponent()->bConstrainAspectRatio = false; } Cam->GetCameraComponent()->SetFieldOfView(Fov); Cam->SetActorLocationAndRotation(From, (To - From).Rotation()); if (P->GetViewTarget() != Cam) { P->SetViewTarget(Cam); } };
	auto Check = [&](const TCHAR* X, bool b, const FString& M) { Fails += !b; UE_LOG(LogSpider, Display, TEXT("SPITEST %s %s %s"), b ? TEXT("PASS") : TEXT("FAIL"), X, *M); };
	auto Mid = [&]() { return S->GetMesh()->GetComponentLocation() + S->GetMesh()->GetComponentQuat().GetUpVector() * (90.f + S->Tall) * S->Size; };
	switch (Step)
	{
	case 0: if (Clk > 7.f) { Check(TEXT("out_of_sight_until_it_arrives"), S->IsHidden() && S->GetMesh()->GetComponentLocation().Z < -2000.f, FString::Printf(TEXT("body at %s"), *S->GetMesh()->GetComponentLocation().ToCompactString())); AMazeSky::ForceHour = 13.f; GM->FirstShiftAt = GM->AmbientEvery = 1.e6f; GM->bJanitor = false; S->bPuppet = true; P->Play(); Nxt(); } break;
	case 1:
		if (Clk > 12.f)
		{
			// A long straight corridor, out in the maze proper.
			float Best = 0.f; FRandomStream Rn(7); for (int32 K = 0; K < 2500; ++K) { const FVector2D Q = E->Nodes[Rn.RandRange(0, E->Nodes.Num() - 1)]; if (Q.Size() < 40000. || Q.Size() > 90000.) { continue; } for (int32 A = 0; A < 4; ++A) { const FVector D = FRotator(0.f, A * 90.f, 0.f).Vector(), Sd(-D.Y, D.X, 0.f), O(Q, 300.); FHitResult H, L1, L2, L3, L4; W->LineTraceSingleByChannel(H, O - D * 400.f, O + D * 6000.f, ECC_Camera); const float Len = H.bBlockingHit ? H.Distance : 6000.f; if (Len <= Best || Len < 2500.f) { continue; } bool b = true; for (int32 J = 0; J < 6; ++J) { b &= W->LineTraceSingleByChannel(L1, O + D * J * 400.f, O + D * J * 400.f + Sd * 1100.f, ECC_Camera) && FMath::Abs(L1.ImpactNormal.Z) < .2f && L1.Distance > 300.f && W->LineTraceSingleByChannel(L2, O + D * J * 400.f, O + D * J * 400.f - Sd * 1100.f, ECC_Camera) && L2.Distance > 300.f && L1.Distance + L2.Distance < 860.f; } if (b) { Best = Len; At = FVector(Q, 0.) + Sd * (L1.Distance - L2.Distance) * .5f; Dir = D; Side = Sd; } } }
			Check(TEXT("corridor"), Best > 0.f, FString::Printf(TEXT("%.0f long at %s"), Best, *At.ToCompactString())); C->SetActorHiddenInGame(true); C->SetActorLocation(At - Dir * 250.f + FVector(0, 0, 95.f), false, nullptr, ETeleportType::TeleportPhysics);
			S->SetActorLocationAndRotation(At + Dir * 500.f + FVector(0, 0, 122.f), Dir.Rotation(), false, nullptr, ETeleportType::TeleportPhysics); S->Go(ESpider::Roam); Nxt();
		} break;
	case 2: Look(At + Dir * 2150.f + Side * 120.f + FVector(0, 0, 165.f), Mid(), 78.f); if (Clk > 5.f) { C->SetActorHiddenInGame(false); UE_LOG(LogSpider, Display, TEXT("SPITEST room %.0f, spread %.2f, body %.0f up"), S->Space(), S->Spread(), Mid().Z); Shot(TEXT("1_day")); Nxt(); } break;
	case 3: Look(At + Dir * 1230.f - Side * 200.f + FVector(0, 0, 170.f), Mid() + Dir * 60.f, 80.f); if (Clk > 1.5f) { Shot(TEXT("2_close")); Nxt(); } break;
	case 4:	// walk, then run, past the camera
	case 5: { const float Sp = Step == 4 ? 300.f : 1800.f; S->GetCharacterMovement()->MaxAcceleration = Step == 4 ? 1500.f : 9000.f; if (Clk < .1f) { S->SetActorLocation(At + FVector(0, 0, 122.f), false, nullptr, ETeleportType::TeleportPhysics); } if (Clk < .9f) { S->Stats = AMazeSpider::FStats(); } S->GetCharacterMovement()->MaxWalkSpeed = Sp; S->AddMovementInput(Dir, 1.f); Look(At + Dir * 2700.f + Side * 200.f + FVector(0, 0, 150.f), Mid(), 70.f); static bool bShot = false; if (!bShot && Clk > (Step == 4 ? 3.2f : 1.15f)) { bShot = true; Shot(Step == 4 ? TEXT("3_walk") : TEXT("4_run")); } if (Clk > (Step == 4 ? 4.5f : 2.2f)) { bShot = false; Check(Step == 4 ? TEXT("walk") : TEXT("run"), S->Stats.FootMiss < (Step == 4 ? 45.f : 110.f) && S->Stats.RamLong <= 1.f && S->Stats.RamShort >= 1.f && S->Stats.Steps > 8, FString::Printf(TEXT("foot off by %.1f cm, rams %.2f of full reach, %.2f shortest, %d steps, body in walls %.1f%%, legs %.1f%%"), S->Stats.FootMiss, S->Stats.RamLong, S->Stats.RamShort, S->Stats.Steps, 100.f * S->Stats.ClipBody / FMath::Max(1, S->Stats.Ticks), 12.5f * S->Stats.ClipLeg / FMath::Max(1, S->Stats.Ticks))); Nxt(); } break; }
	case 6:	// up between the walls, along, and over on to one of them
	{
		static int32 Q = 0; if (Clk < .1f) { S->GetCharacterMovement()->MaxAcceleration = 1500.f; S->SetActorLocationAndRotation(At + Dir * 500.f + FVector(0, 0, 122.f), Dir.Rotation(), false, nullptr, ETeleportType::TeleportPhysics); break; } if (Clk < 1.f) { break; } if (!S->bWall && Q == 0) { S->Stats = AMazeSpider::FStats(); if (S->Climb(1500.f)) { Q = 1; } else if (Clk > 1.9f) { Check(TEXT("climb"), false, TEXT("nowhere to climb")); Q = 9; Nxt(); break; } }
		S->GetCharacterMovement()->MaxWalkSpeed = 260.f; S->AddMovementInput(Dir, 1.f); const FVector L = S->GetActorLocation(); if (Q < 3) { Look(FVector(L.X, L.Y, 0.f) + Dir * 900.f + Side * 120.f + FVector(0, 0, 170.f), Mid(), 88.f); } else { Look(FVector(L.X, L.Y, Mid().Z) + Dir * 1250.f + FVector(S->WallN) * 180.f + FVector(0, 0, 120.f), Mid(), 80.f); }
		if (Q == 1 && S->Height() > 620.f) { Q = 2; Shot(TEXT("5_climbing")); } if (Q == 2 && Clk > 7.5f) { Shot(TEXT("6_over_you")); Check(TEXT("climb"), S->bWall && S->Height() > S->High - 60.f && S->Holding() >= 5, FString::Printf(TEXT("%.0f up, %d feet holding, body in walls %.1f%%, legs %.1f%%"), S->Height(), S->Holding(), 100.f * S->Stats.ClipBody / FMath::Max(1, S->Stats.Ticks), 12.5f * S->Stats.ClipLeg / FMath::Max(1, S->Stats.Ticks))); S->Stats = AMazeSpider::FStats(); S->Flatten(); Q = 3; }
		if (Q == 3 && Clk > 10.5f) { Q = 4; Shot(TEXT("6b_on_the_wall")); } if (Q == 4 && Clk > 11.f) { Check(TEXT("along_the_wall"), S->bFlat && S->Rolled() > .95f, FString::Printf(TEXT("rolled %.2f, %.0f up, body in walls %.1f%%, legs %.1f%%"), S->Rolled(), S->Height(), 100.f * S->Stats.ClipBody / FMath::Max(1, S->Stats.Ticks), 12.5f * S->Stats.ClipLeg / FMath::Max(1, S->Stats.Ticks))); Nxt(); }
	} break;
	case 7:	// and down again, head first
	{
		static int32 Q = 0; const FVector L = S->GetActorLocation(); Look(FVector(L.X, L.Y, 0.f) + Dir * 1150.f + Side * 120.f + FVector(0, 0, 170.f), Mid(), 85.f); if (Q == 0 && Clk > .3f) { Q = 1; S->Stats = AMazeSpider::FStats(); S->LetGo(); } if (Q == 1 && S->Height() < 900.f) { Q = 2; Shot(TEXT("7_coming_down")); } if (Q == 2 && S->Height() < 250.f) { Q = 3; Shot(TEXT("7b_on_to_the_floor")); }
		if (Clk > 9.f) { Check(TEXT("comes_down"), S->Height() <= 0.f && Mid().Z < 560.f && S->Stats.MaxFall < 900.f, FString::Printf(TEXT("height %.0f, fastest %.0f cm/s, body in walls %.1f%%, legs %.1f%%"), Mid().Z, S->Stats.MaxFall, 100.f * S->Stats.ClipBody / FMath::Max(1, S->Stats.Ticks), 12.5f * S->Stats.ClipLeg / FMath::Max(1, S->Stats.Ticks))); S->Go(ESpider::Listen); Nxt(); }
	} break;
	case 8: Look(S->GetActorLocation() + S->GetActorForwardVector() * 1350.f + FVector(0, 0, 60.f), Mid(), 85.f); if (Clk > 1.5f && S->State == ESpider::Listen) { S->Prey = C; S->Go(ESpider::Screech); } if (S->State == ESpider::Screech && S->Since > .8f) { Shot(TEXT("8_screech")); Nxt(); } break;
	case 9:	// night, and it is let off the lead
		if (Clk < .5f) { break; } AMazeSky::ForceHour = 23.f; S->bNightOnly = false; P->SetViewTarget(C); C->SetActorHiddenInGame(false); C->SetActorLocation(At + FVector(0, 0, 95.f), false, nullptr, ETeleportType::TeleportPhysics); S->SetActorLocation(At + Dir * 1750.f + FVector(0, 0, 122.f), false, nullptr, ETeleportType::TeleportPhysics); S->LetGo(); S->Go(ESpider::Listen); S->bPuppet = false; if (C->bTorch) { C->ToggleTorch(); } Nxt(); break;
	case 10:	// standing still: it must not notice
		P->SetControlRotation(Dir.Rotation()); if (Clk > 3.f) { Check(TEXT("waits_for_it"), S->State == ESpider::Listen || S->State == ESpider::Roam || S->State == ESpider::Stalk, SpiName(S->State)); Nxt(); } break;
	case 11:	// now walk about until it comes
		if (S->State == ESpider::Hunt)
		{
			static FVector Run_ = FVector::ZeroVector; static float Flip = 0.f; if (Run_.IsZero()) { Run_ = -Dir; } FHitResult Hw; FCollisionQueryParams Qw(NAME_None, false, C); Qw.AddIgnoredActor(S); const FVector Ew = C->GetActorLocation(); if ((Flip -= Dt) < 0.f && W->LineTraceSingleByChannel(Hw, Ew, Ew + Run_ * 500.f, ECC_Camera, Qw)) { Run_ *= -1.f; Flip = 1.5f; } const FVector Cn = At + Dir * ((Ew - At) | Dir); P->SetControlRotation((Run_ * 600.f + (Cn - Ew) * FVector(1.f, 1.f, 0.f)).Rotation()); C->DoMove(FVector2D(0., 1.), false);
		}
		else if (S->State != ESpider::Kill) { P->SetControlRotation((Mid() - C->GetActorLocation()).Rotation()); } if (S->State != ESpider::Kill && S->State != ESpider::Hunt) { C->DoMove(FVector2D(FMath::Sin(Clk * 1.2f) > 0.f ? 1. : -1., 0.), false); } { static int32 Q = 0; if (Q == 0 && S->State == ESpider::Chase && FVector::Dist2D(S->GetActorLocation(), C->GetActorLocation()) < 1250.f) { Q = 1; Shot(TEXT("9_coming")); } if (S->State == ESpider::Kill) { static int32 D = 0; const float Th = S->ThrowAt(), Ti = S->HitAt(), Ts = S->StabAt(); const float At8[11] = { .09f, Th + .2f, Th + (Ti - Th) * .5f, Th + (Ti - Th) * .85f, Ti + .1f, S->SlowAt() + .9f, S->LeapAt() - .75f, S->LeapAt() + .2f, Ts + .15f, Ts + .85f, Ts + 1.75f }; static const TCHAR* Nm[11] = { TEXT("10_a_hit"), TEXT("10_b_lobbed"), TEXT("10_c_flying"), TEXT("10_d_falling"), TEXT("10_e_lands"), TEXT("10_f_walks_up"), TEXT("10_g_closer"), TEXT("10_h_pounce"), TEXT("10_i_stab"), TEXT("10_j_blood"), TEXT("10_k_after") }; if (D < 11 && S->Since > At8[D]) { Shot(Nm[D]); ++D; } } }
		if (P->Screen == EMazeScreen::Won || Clk > 85.f) { Check(TEXT("stab_lands"), S->StabMiss >= 0.f && S->StabMiss < 25.f, FString::Printf(TEXT("claw %.0f cm from where it should be"), S->StabMiss)); Check(TEXT("hunts_and_catches"), P->Screen == EMazeScreen::Won, FString::Printf(TEXT("after %.0f s, state %s"), Clk, SpiName(S->State))); Nxt(); } break;
	case 12: if (Clk > 3.f) { Shot(TEXT("11_out")); P->Play(); Nxt(); } break;
	case 13: if (Clk > 8.f) { Check(TEXT("gone_on_a_new_run"), S->State == ESpider::Away, SpiName(S->State)); Check(TEXT("can_move_again"), C->GetCharacterMovement()->MovementMode == MOVE_Walking && !P->IsMoveInputIgnored() && !P->IsLookInputIgnored(), TEXT("")); Check(TEXT("sees_again"), P->GetViewTarget() == C && !C->GetMesh()->bHiddenInGame && P->PlayerCameraManager->FadeAmount < .5f, FString::Printf(TEXT("looking from %s, fade %.2f"), *GetNameSafe(P->GetViewTarget()), P->PlayerCameraManager->FadeAmount)); Nxt(); } break;
	case 14:	// and once more, as the others see it
		if (Clk < .5f) { break; } AMazeSky::ForceHour = 13.f; C->SetActorLocation(At + Dir * 650.f + FVector(0, 0, 95.f), false, nullptr, ETeleportType::TeleportPhysics); S->SetActorLocationAndRotation(At + Dir * 180.f + FVector(0, 0, 122.f), Dir.Rotation(), false, nullptr, ETeleportType::TeleportPhysics); S->bWatchDeath = true; S->Go(ESpider::Listen); Nxt(); break;
	case 15: if (Clk > 1.f) { S->Seize(C); Nxt(); } break;
	case 16:
		{
			static int32 D = 0; if (S->State == ESpider::Kill) { const bool bFar = S->Since > S->ThrowAt() + .5f; const FVector Sl = S->Slump, Hn = S->HitN, Sd(-Hn.Y, Hn.X, 0.f); if (bFar) { Look(FVector(Sl.X, Sl.Y, 0.f) - Hn * 330.f + Sd * 230.f + FVector(0, 0, 150.f), S->Since < S->HitAt() ? FVector(S->Smash) + FVector(0, 0, 120.f) : S->Since < S->StabAt() - .6f ? Sl + Hn * 900.f + FVector(0, 0, 150.f) : S->HeadP + Hn * 90.f + FVector(0, 0, 60.f), 84.f); } else { Look(FVector(At.X, At.Y, 0.f) + Dir * 1500.f + Side * 170.f + FVector(0, 0, 240.f), FMath::Lerp(S->HeadP, Mid(), .35f), 82.f); } const float Th = S->ThrowAt(), Ti = S->HitAt(), Ts = S->StabAt(); const float When[6] = { .09f, Th + .2f, S->SlowAt() + .3f, S->LeapAt() - .8f, S->LeapAt() + .2f, Ts + .35f }; static const TCHAR* Nm[6] = { TEXT("12_o1_hit"), TEXT("12_o2_lobbed"), TEXT("12_o3_walks_up"), TEXT("12_o4_closer"), TEXT("12_o5_pounce"), TEXT("12_o6_stab") }; if (D < 6 && S->Since > When[D]) { Shot(Nm[D]); ++D; } }
			if ((D >= 6 && S->State != ESpider::Kill) || Clk > 35.f) { Check(TEXT("seen_by_others"), D >= 6, FString::Printf(TEXT("%d shots, claw %.0f cm off"), D, S->StabMiss)); UE_LOG(LogSpider, Display, TEXT("SPITEST DONE, %d failed"), Fails); P->ConsoleCommand(TEXT("quit")); Nxt(); }
		} break;
	default: break;
	}
#endif
}
