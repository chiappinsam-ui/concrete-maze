#include "MazeJanitor.h"
#include "MazeActors.h"
#include "MazeGame.h"
#include "MazeHut.h"
#include "MazeNet.h"
#include "MazePlates.h"
#include "MazeSky.h"
#include "MazeTable.h"
#include "Animation/AnimSequence.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
DEFINE_LOG_CATEGORY_STATIC(LogJanitor, Log, All);
static const TCHAR* Named(EJanitor S) { static const TCHAR* N[] = { TEXT("Away"), TEXT("Roam"), TEXT("Check"), TEXT("Scream"), TEXT("Chase"), TEXT("Search"), TEXT("Kill") }; return N[int32(S)]; }

// ---------------------------------------------------------------- animation
void UJanitorAnim::NativeUpdateAnimation(float Dt)
{
	Super::NativeUpdateAnimation(Dt);
	if (!Clip.Num()) { for (const TCHAR* N : { TEXT("Idle"), TEXT("Walk"), TEXT("Run"), TEXT("Scream"), TEXT("Search"), TEXT("Kill") }) { Clip.Add(LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Maze/Janitor/A_Jan_%s.A_Jan_%s"), N, N))); } }
	Clock += Dt; float To[Count] = {}; const float Move = FMath::Clamp((Speed - 15.f) / 90.f, 0.f, 1.f);
	if (State == EJanitor::Scream) { To[Scream] = 1.f; } else if (State == EJanitor::Kill) { To[Kill] = 1.f; }
	else { To[Run] = Move * RunA; To[Walk] = Move * (1.f - RunA); To[State == EJanitor::Search ? Search : Idle] = 1.f - Move; }
	const float Rate = State == EJanitor::Kill ? 26.f : State == EJanitor::Scream ? 14.f : 9.f; float Sum = 0.f; for (int32 I = 0; I < Count; ++I) { W[I] = bFirst ? To[I] : W[I] + (To[I] - W[I]) * (1.f - FMath::Exp(-Rate * Dt)); Sum += W[I]; } bFirst = false;
	FMazeAnimProxy& P = GetProxyOnGameThread<FMazeAnimProxy>(); P.M = FMazeMotion(); P.M.Twist = Look; P.Clips.Reset();
	for (int32 I = 0; I < Count; ++I)
	{
		if (!Clip[I] || W[I] < .004f) { continue; } const float L = Clip[I]->GetPlayLength(); FMazeAnimProxy::FClip C; C.Seq = Clip[I]; C.Weight = W[I] / FMath::Max(Sum, .001f);
		C.Time = I == Walk || I == Run ? Phase * L : I == Scream || I == Kill ? FMath::Min(Since, L) : FMath::Fmod(I == Search ? Since : Clock, L); P.Clips.Add(C);
	}
}

// ---------------------------------------------------------------- body
AMazeJanitor::AMazeJanitor()
{
	PrimaryActorTick.bCanEverTick = true; bReplicates = true; bAlwaysRelevant = true; SetReplicatingMovement(true); SetNetUpdateFrequency(30.f); SetMinNetUpdateFrequency(15.f); AutoPossessAI = EAutoPossessAI::Disabled; SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UCapsuleComponent* C = GetCapsuleComponent(); C->InitCapsuleSize(52.f, 100.f); C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore); C->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); C->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	UCharacterMovementComponent* M = GetCharacterMovement(); M->bRunPhysicsWithNoController = true; M->bOrientRotationToMovement = true; M->RotationRate = FRotator(0.f, 260.f, 0.f); M->MaxAcceleration = 1500.f; M->BrakingDecelerationWalking = 1500.f; M->MaxStepHeight = 25.f; M->GravityScale = 2.f; M->bUseRVOAvoidance = false; bUseControllerRotationYaw = false;
	USkeletalMeshComponent* B = GetMesh(); B->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -101.f), FRotator(0.f, -90.f, 0.f)); B->SetCollisionEnabled(ECollisionEnabled::NoCollision); B->SetGenerateOverlapEvents(false); B->bReceivesDecals = false; B->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose; B->BoundsScale = 1.6f;
	Eye = CreateDefaultSubobject<UPointLightComponent>(TEXT("Eye")); Eye->SetupAttachment(B, TEXT("eye_r")); Eye->SetIntensityUnits(ELightUnits::Candelas); Eye->SetIntensity(.35f); Eye->SetAttenuationRadius(130.f); Eye->SetSourceRadius(2.f); Eye->SetLightColor(FLinearColor(1.f, .55f, .34f)); Eye->SetCastShadows(false);
}
void AMazeJanitor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const { Super::GetLifetimeReplicatedProps(OutLifetimeProps); DOREPLIFETIME(AMazeJanitor, State); DOREPLIFETIME(AMazeJanitor, Victim); DOREPLIFETIME(AMazeJanitor, Prey); }
AMazeGameState* AMazeJanitor::Maze() const { return GetWorld()->GetGameState<AMazeGameState>(); }
FVector AMazeJanitor::Face() const { return GetMesh()->GetBoneLocation(TEXT("eye_r")); }
void AMazeJanitor::BeginPlay()
{
	Super::BeginPlay(); USkeletalMeshComponent* B = GetMesh();
	if (USkeletalMesh* S = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Maze/Janitor/SK_Janitor.SK_Janitor"))) { B->SetSkeletalMesh(S); B->SetAnimInstanceClass(UJanitorAnim::StaticClass()); } else { UE_LOG(LogJanitor, Warning, TEXT("no janitor body")); }
	Eye->AttachToComponent(B, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("eye_r"));
	Learn(); if (HasAuthority()) { PutAway(); } else { OnRep_State(); }
}
void AMazeJanitor::PutAway()
{
	Edges.Reset(); 	Victim = nullptr; Prey = nullptr; Calm = SinceFun = SeenFor = Dawn = 0.f; Go(EJanitor::Away); GetCharacterMovement()->StopMovementImmediately(); SetActorLocation(FVector(0.f, 0.f, -3000.f), false, nullptr, ETeleportType::TeleportPhysics);
}
void AMazeJanitor::Go(EJanitor S)
{
	if (!HasAuthority() || State == S) { return; } const EJanitor Was = State; State = S; UE_LOG(LogJanitor, Display, TEXT("JAN %s -> %s at %s t=%.1f"), Named(Was), Named(S), *GetActorLocation().ToCompactString(), Maze() ? Maze()->RunTime : 0.f);
	const bool bAway = S == EJanitor::Away; SetActorHiddenInGame(bAway); SetActorEnableCollision(!bAway); GetCharacterMovement()->SetMovementMode(bAway ? MOVE_None : MOVE_Walking); OnRep_State(); ForceNetUpdate();
}
void AMazeJanitor::OnRep_State()
{
	Since = 0.f; AMazeGameState* G = Maze(); if (!G) { return; } G->Janitor = this; const FVector P = GetActorLocation(); const APlayerController* PC = GetWorld()->GetFirstPlayerController(); const APawn* Me = PC ? PC->GetPawn() : nullptr;
	if (State == EJanitor::Scream) { G->PlayAt(TEXT("SW_Jan_Scream"), P + FVector(0, 0, 130.f), 1.f, FMath::FRandRange(.94f, 1.04f), 1); if (Me && Prey == Me) { G->Play2D(TEXT("SW_Jan_Sting"), .85f); } }
	else if (State == EJanitor::Chase) { G->PlayAt(FMath::RandBool() ? TEXT("SW_Jan_Lunge_1") : TEXT("SW_Jan_Lunge_2"), P + FVector(0, 0, 100.f), .9f, FMath::FRandRange(.92f, 1.05f), 1); }
	else if (State == EJanitor::Check) { G->PlayAt(*FString::Printf(TEXT("SW_Jan_Growl_%d"), FMath::RandRange(1, 3)), P + FVector(0, 0, 130.f), .8f, FMath::FRandRange(.92f, 1.06f), 1); }
	else if (State == EJanitor::Search) { G->PlayAt(TEXT("SW_Jan_Lost"), P + FVector(0, 0, 130.f), .9f, 1.f, 1); }
	else if (State == EJanitor::Kill) { if (Me && Victim == Me) { G->Play2D(TEXT("SW_Jan_Kill"), 1.f); } else { G->PlayAt(TEXT("SW_Jan_Kill"), P + FVector(0, 0, 130.f), 1.f, 1.f, 1); } }
}

// ---------------------------------------------------------------- finding the way
void AMazeJanitor::Learn()
{
	if (Node.Num()) { return; } for (TActorIterator<AMazeExit> E(GetWorld()); E; ++E) { if (!E->Nodes.Num()) { continue; } for (const FVector2D& P : E->Nodes) { Bins.FindOrAdd(FIntPoint(FMath::FloorToInt(P.X / 1200.), FMath::FloorToInt(P.Y / 1200.))).Add(Node.Num()); Node.Add(AMazeFloor::On(this, FVector(P.X, P.Y, 0.))); } Near_.SetNum(Node.Num()); for (int32 I = 0; I + 1 < E->Links.Num(); I += 2) { const int32 A = E->Links[I], B = E->Links[I + 1]; if (Node.IsValidIndex(A) && Node.IsValidIndex(B)) { Near_[A].Add(B); Near_[B].Add(A); } } break; }
	if (!Node.Num()) { Node.Add(FVector::ZeroVector); Near_.SetNum(1); Bins.FindOrAdd(FIntPoint(0, 0)).Add(0); UE_LOG(LogJanitor, Warning, TEXT("no map of the maze")); }
}
int32 AMazeJanitor::CellAt(const FVector& P) const
{
	// Nearest place to stand, one he can see from here if there is one.
	const FIntPoint C(FMath::FloorToInt(P.X / 1200.), FMath::FloorToInt(P.Y / 1200.)); int32 Best = -1, Plain = 0; double D = 1.e18, Dp = 1.e18;
	for (int32 R = 2; R < 200 && Dp > 1.e17; R *= 3) { for (int32 I = -R; I <= R; ++I) { for (int32 J = -R; J <= R; ++J) { if (const TArray<int32>* B = Bins.Find(C + FIntPoint(I, J))) { for (const int32 K : *B) { const double Q = FVector::DistSquared2D(Node[K], P); if (Q < Dp) { Dp = Q; Plain = K; } if (Q < D && Q < 1500. * 1500. && Clear(P, Node[K], 20.f)) { D = Q; Best = K; } } } } } }
	return Best >= 0 ? Best : Plain;
}
FVector AMazeJanitor::Centre(int32 C) const { return Node.IsValidIndex(C) ? Node[C] : FVector::ZeroVector; }
bool AMazeJanitor::Clear(const FVector& A, const FVector& B, float R) const
{
	FCollisionQueryParams Q(NAME_None, false, this); return AMazeFloor::Way(GetWorld(), A, B, 105.f, R, Q);
}
bool AMazeJanitor::Open(int32 A, int32 B)
{
	if (A > B) { Swap(A, B); } const int64 K = int64(A) * 100000 + B; const float Now = GetWorld()->GetTimeSeconds(); if (const TPair<uint8, float>* E = Edges.Find(K)) { if (Now < E->Value) { return E->Key != 0; } }
	// Only the gaps a moving wall can reach are ever looked at twice.
	const FVector X = (Centre(A) + Centre(B)) * .5f; bool bMoves = X.SizeSquared2D() > FMath::Square(AMazePlates::R0 - 1400.f); if (const AMazeGameState* G = Maze()) { for (const AMazeMover* M : G->Movers) { if (M && (FVector::DistSquared2D(M->LocA, X) < 2000.f * 2000.f || FVector::DistSquared2D(M->LocB, X) < 2000.f * 2000.f || (M->Kind == EMazeMoverKind::Swing && FVector::DistSquared2D(M->Pivot, X) < 2000.f * 2000.f))) { bMoves = true; break; } } }
	const bool b = Clear(Centre(A), Centre(B), 50.f); Edges.Add(K, TPair<uint8, float>(b ? 1 : 0, bMoves ? Now + FMath::FRandRange(.7f, 1.3f) : 1.e9f)); return b;
}
AMazeJanitor::FWay AMazeJanitor::Flood(int32 Start, int32 Far, int32 Stop)
{
	FWay W; W.From.Init(-1, Node.Num()); W.Steps.Init(-1, Node.Num()); W.Steps[Start] = 0; TArray<int32> Q; Q.Add(Start);
	for (int32 K = 0; K < Q.Num(); ++K)
	{
		const int32 C = Q[K]; if (C == Stop) { break; } if (W.Steps[C] >= Far) { continue; }
		for (const int32 D : Near_[C]) { if (W.Steps[D] < 0 && Open(C, D)) { W.Steps[D] = W.Steps[C] + 1; W.From[D] = C; Q.Add(D); } }
	}
	return W;
}
void AMazeJanitor::Head(const FVector& Where, float Speed, float Dt)
{
	const AMazeHut* Hut = AMazeHut::Get(this); const FVector To = Hut ? Hut->Via(GetActorLocation(), Where) : AMazeTable::Reach(this, Where);	// the hut has one way in
	const FVector L = GetActorLocation(); UCharacterMovementComponent* M = GetCharacterMovement(); M->MaxWalkSpeed = Speed; NextPlan -= Dt;
	if (NextPlan <= 0.f)
	{
		NextPlan = Speed > 450.f ? .16f : .3f; Next = To;
		if (!Clear(L, To, 46.f))
		{
			// Nearest point he can actually get to, then cut every corner that has room.
			int32 T = CellAt(To); const FWay W = Flood(CellAt(L), 26, T); if (W.Steps[T] < 0) { float Best = 1.e9f; for (int32 C = 0; C < W.Steps.Num(); ++C) { if (W.Steps[C] >= 0) { const float D = FVector::Dist2D(Centre(C), To); if (D < Best) { Best = D; T = C; } } } }
			TArray<int32> Path; for (int32 C = T; C >= 0; C = W.From[C]) { Path.Insert(C, 0); }
			Next = Centre(Path[0]); for (int32 K = 0; K < FMath::Min(Path.Num(), 9); ++K) { if (Clear(L, Centre(Path[K]), 46.f)) { Next = Centre(Path[K]); } }
		}
	}
	const FVector D = (Next - L).GetSafeNormal2D(); AddMovementInput(D, 1.f);
	StuckFor = GetVelocity().Size2D() < Speed * .15f ? StuckFor + Dt : 0.f;
	if (StuckFor > 1.2f) { StuckFor = 0.f; NextPlan = .7f; Next = Centre(CellAt(L)) + FVector(FMath::FRandRange(-200.f, 200.f), FMath::FRandRange(-200.f, 200.f), 0.f); if (State == EJanitor::Roam) { PickRoam(false); } }
}
/** Somewhere to be. Mostly near somebody without knowing exactly where they are, sometimes anywhere at all. */
void AMazeJanitor::PickRoam(bool bAwayFrom)
{
	const FWay W = Flood(CellAt(GetActorLocation()), 14); TArray<AMazeCharacter*> In; for (TActorIterator<AMazeCharacter> It(GetWorld()); It; ++It) { if (!It->bGone && It->GetPlayerState()) { In.Add(*It); } }
	const AMazeCharacter* Who = In.Num() ? In[FMath::RandRange(0, In.Num() - 1)] : nullptr; const float Close = FMath::GetMappedRangeValueClamped(FVector2f(20.f, 90.f), FVector2f(4600.f, 1500.f), SinceFun); const bool bNear = Who && !bAwayFrom && FMath::FRand() < .75f;
	float Best = -1.e9f; int32 T = CellAt(GetActorLocation());
	for (int32 C = 0; C < W.Steps.Num(); ++C)
	{
		if (W.Steps[C] < 1 || (!bNear && !bAwayFrom && W.Steps[C] > 9)) { continue; } const float D = Who ? FVector::Dist2D(Centre(C), Who->GetActorLocation()) : 0.f;
		const float V = FMath::FRandRange(0.f, 900.f) - (Been.Contains(C) ? 700.f : 0.f) - W.Steps[C] * 40.f + (bAwayFrom ? FMath::Min(D, 6000.f) : bNear ? -FMath::Abs(D - Close) : 0.f); if (V > Best) { Best = V; T = C; }
	}
	Goal = Centre(T); Been.Add(T); if (Been.Num() > 8) { Been.RemoveAt(0); }
}

// ---------------------------------------------------------------- senses
bool AMazeJanitor::Sees(const AMazeCharacter* C, float& Dist) const
{
	const FVector Me = GetActorLocation() + FVector(0.f, 0.f, 80.f), P = C->GetActorLocation(); Dist = FVector::Dist2D(Me, P); const AMazeGameState* G = Maze(); const float Night = G && G->Sky ? G->Sky->Night : 0.f;
	// In the dark he is nearly blind, but a flashlight can be seen from the far end of a corridor.
	float R = FMath::Lerp(SightRange, C->bTorch ? SightRange * 1.25f : SightRange * .38f, Night); if (C->bIsCrouched) { R *= .6f; } if (State == EJanitor::Chase) { R = FMath::Max(R, 3200.f); } if (Dist > R) { return false; }
	if (Dist > 260.f && State != EJanitor::Chase && ((P - Me).GetSafeNormal2D() | GetActorForwardVector()) < .25f) { return false; }
	FHitResult H; FCollisionQueryParams Q(NAME_None, false, this); Q.AddIgnoredActor(C); for (const float Z : { 55.f, 0.f }) { if (!GetWorld()->LineTraceSingleByChannel(H, Me, P + FVector(0.f, 0.f, C->bIsCrouched ? Z * .5f : Z), ECC_Camera, Q)) { return true; } } return false;
}
void AMazeJanitor::Appear()
{
	// Comes in far from everyone, where nobody is looking.
	TArray<AMazeCharacter*> In; for (TActorIterator<AMazeCharacter> It(GetWorld()); It; ++It) { if (!It->bGone && It->GetPlayerState() && !(Maze() && Maze()->Safe(It->GetActorLocation()))) { In.Add(*It); } } if (!In.Num()) { return; }
	const FWay W = Flood(CellAt(In[FMath::RandRange(0, In.Num() - 1)]->GetActorLocation()), 13); TArray<int32> Can; int32 Far = -1, FarN = -1;
	for (int32 C = 0; C < W.Steps.Num(); ++C)
	{
		if (W.Steps[C] < 3 || (Maze() && Maze()->Safe(Centre(C)))) { continue; } float D = 1.e9f; bool bSeen = false; for (const AMazeCharacter* A : In) { D = FMath::Min(D, FVector::Dist2D(A->GetActorLocation(), Centre(C))); bSeen |= Clear(A->GetActorLocation(), Centre(C), 5.f); }
		if (bSeen || D < 3200.f) { continue; } if (W.Steps[C] >= 6) { Can.Add(C); } if (W.Steps[C] > FarN) { FarN = W.Steps[C]; Far = C; }
	}
	const int32 At = Can.Num() ? Can[FMath::RandRange(0, Can.Num() - 1)] : Far; if (At < 0) { return; }	// doors still shut: try again shortly
	SetActorLocationAndRotation(Centre(At) + FVector(0.f, 0.f, 102.f), FRotator(0.f, FMath::RandRange(0, 3) * 90.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics); const bool bFirst = State == EJanitor::Away; SeenFor = LostFor = Calm = 0.f; if (bFirst) { SinceFun = 0.f; } Been.Reset(); PickRoam(false); Go(EJanitor::Roam);
	Lonely = 0.f; if (AMazeGameState* G = Maze(); G && bFirst) { G->JanitorIn(); }
}
/** Is anybody close, or able to see him from where they stand? */
bool AMazeJanitor::Watched(float Near) const
{
	for (TActorIterator<AMazeCharacter> It(GetWorld()); It; ++It) { if (!It->bGone && It->GetPlayerState() && (FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) < Near || Clear(It->GetActorLocation(), GetActorLocation(), 5.f))) { return true; } } return false;
}
void AMazeJanitor::Think(float Dt)
{
	AMazeGameState* G = Maze(); AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>(); if (!G || !GM) { return; }
	if (!G->bRunning) { if (State != EJanitor::Away && State != EJanitor::Kill) { PutAway(); } return; }
	const float Dark = !bNightOnly || !G->Sky ? 1.f : G->Sky->Night;
	if (State == EJanitor::Away) { if (GM->bJanitor && Dark > .8f && G->RunTime > ArriveAfter && Since > 1.f) { Since = 0.f; Appear(); } return; }
	if (GetActorLocation().Z < -400.f) { PutAway(); return; }
	Calm = FMath::Max(0.f, Calm - Dt); SinceFun += Dt;
	// Daylight. He finishes what he is in the middle of, then wants nothing more to do with anybody and slips off when nobody is looking.
	Dawn = Dark < .45f ? Dawn + Dt : 0.f; const bool bHunting = State == EJanitor::Scream || State == EJanitor::Chase || State == EJanitor::Kill;
	if (Dawn > 0.f && !bHunting)
	{
		Calm = 2.f; if (Dawn - Dt <= 0.f || State != EJanitor::Roam) { Prey = nullptr; Pause = 0.f; PickRoam(true); Go(EJanitor::Roam); }
		if (!Watched(1500.f) || Dawn > 75.f) { UE_LOG(LogJanitor, Display, TEXT("JAN gone for the day after %.0f s"), Dawn); PutAway(); return; }
	}
	if (State == EJanitor::Kill)
	{
		GetCharacterMovement()->StopMovementImmediately(); if (!Victim || Victim->bGone) { Victim = nullptr; Calm = 14.f; PickRoam(true); Go(EJanitor::Roam); return; }
		// Face to face, at arm's length.
		const FVector V = Victim->GetActorLocation(); FVector D = (GetActorLocation() - V).GetSafeNormal2D(); if (D.IsNearlyZero()) { D = -Victim->GetActorForwardVector(); } const FVector To = V + D * 238.f; const FVector L = FMath::VInterpTo(GetActorLocation(), FVector(To.X, To.Y, GetActorLocation().Z), Dt, 16.f); SetActorLocationAndRotation(L, (-D).Rotation());
		if (Since > KillTime) { AMazeCharacter* Who = Victim; ++Grabs; Victim = nullptr; Prey = nullptr; Calm = 14.f; SinceFun = 0.f; PickRoam(true); Go(EJanitor::Roam); GM->PlayerOut(Who, true); }
		return;
	}
	// Who can he see, and who is closest?
	AMazeCharacter* Spot = nullptr; float Near = 1.e9f; for (TActorIterator<AMazeCharacter> It(GetWorld()); It; ++It) { float D; if (!It->bGone && It->GetPlayerState() && Sees(*It, D) && D < Near) { Near = D; Spot = *It; } }
	if (State != EJanitor::Scream && State != EJanitor::Chase)
	{
		if (Spot && Dawn <= 0.f && (Calm <= 0.f || Near < 700.f)) { SeenFor += Dt * FMath::GetMappedRangeValueClamped(FVector2f(400.f, 4000.f), FVector2f(4.f, .8f), Near); Prey = Spot; LastSeen = Spot->GetActorLocation(); if (SeenFor > .45f) { SeenFor = 0.f; const bool bAgain = State == EJanitor::Search; GetCharacterMovement()->StopMovementImmediately(); LostFor = 0.f; Go(bAgain ? EJanitor::Chase : EJanitor::Scream); return; } } else { SeenFor = FMath::Max(0.f, SeenFor - Dt); }
		// Boots carry. Sprinting is heard a corridor or two away, creeping almost not at all.
		NextEar -= Dt; if (NextEar < 0.f && Calm <= 0.f)
		{
			NextEar = .4f; AMazeCharacter* Loud = nullptr; float Best = 0.f;
			for (TActorIterator<AMazeCharacter> It(GetWorld()); It; ++It) { if (It->bGone || !It->GetPlayerState()) { continue; } const float V = It->GetVelocity().Size2D(), R = V > 560.f ? 2300.f : V > 260.f ? 1250.f : V > 60.f ? 380.f : 0.f, K = R - FVector::Dist2D(It->GetActorLocation(), GetActorLocation()); if (K > Best) { Best = K; Loud = *It; } }
			if (Loud) { Prey = Loud; Goal = Loud->GetActorLocation() + FVector(FMath::FRandRange(-250.f, 250.f), FMath::FRandRange(-250.f, 250.f), 0.f); Goal.Z = 0.f; if (State != EJanitor::Check) { Go(EJanitor::Check); } }
		}
	}
	const FVector L = GetActorLocation();
	// Everybody has moved on: slip out of sight and turn up nearer to them.
	if (State == EJanitor::Roam) { float D = 1.e9f; bool bWatched = false; for (TActorIterator<AMazeCharacter> It(GetWorld()); It; ++It) { if (!It->bGone && It->GetPlayerState()) { D = FMath::Min(D, FVector::Dist2D(It->GetActorLocation(), L)); bWatched |= Clear(It->GetActorLocation(), L, 5.f); } } Lonely = D > 6500.f && !bWatched ? Lonely + Dt : 0.f; if (Lonely > 12.f) { Lonely = 6.f; Appear(); return; } }
	switch (State)
	{
	case EJanitor::Roam:
		Prey = Spot; if (Pause > 0.f) { Pause -= Dt; break; }
		if (FVector::Dist2D(L, Goal) < 170.f) { Pause = Dawn <= 0.f && FMath::FRand() < .45f ? FMath::FRandRange(1.5f, 4.f) : 0.f; PickRoam(Dawn > 0.f); }
		Head(Goal, RoamSpeed * (Dawn > 0.f ? 1.6f : Near < 1.e8f ? 1.f : FMath::GetMappedRangeValueClamped(FVector2f(15.f, 70.f), FVector2f(1.f, 1.4f), SinceFun)), Dt); break;
	case EJanitor::Check: Head(Goal, CheckSpeed, Dt); if (FVector::Dist2D(L, Goal) < 170.f || Since > 16.f) { Looks = 1; Goal = L; Go(EJanitor::Search); } break;
	case EJanitor::Scream:
		if (Prey) { SetActorRotation(FMath::RInterpTo(GetActorRotation(), (Prey->GetActorLocation() - L).GetSafeNormal2D().Rotation(), Dt, 9.f)); LastSeen = Prey->GetActorLocation(); LastVel = Prey->GetVelocity(); }
		if (Since > 1.35f) { LostFor = 0.f; Go(EJanitor::Chase); } break;
	case EJanitor::Chase:
	{
		SinceFun = 0.f; if (!Prey || Prey->bGone) { Prey = Spot; if (!Spot) { Looks = 2; Goal = L; Go(EJanitor::Search); break; } }
		float D; if (Spot && Spot != Prey && Near < FVector::Dist2D(Prey->GetActorLocation(), L) * .6f) { Prey = Spot; }
		if (Sees(Prey, D)) { LostFor = 0.f; } else { LostFor += Dt; }
		// He keeps their trail for a couple of seconds after they duck round a corner.
		if (LostFor < 2.4f) { LastSeen = Prey->GetActorLocation(); LastVel = Prey->GetVelocity(); }
		Head(LastSeen, FMath::Min(ChaseSpeed + Since * 5.f, ChaseTop), Dt);
		if (D < 165.f && FMath::Abs(Prey->GetActorLocation().Z - L.Z) < 170.f && Clear(L, Prey->GetActorLocation(), 8.f)) { Victim = Prey; Victim->GetCharacterMovement()->StopMovementImmediately(); Go(EJanitor::Kill); break; }
		if ((Since > ChaseFor || Dawn > 12.f) && D > 550.f) { Calm = 26.f; Looks = 1; Goal = L; UE_LOG(LogJanitor, Display, TEXT("JAN worn out")); Go(EJanitor::Search); break; }
		if (LostFor > 2.4f && (FVector::Dist2D(L, LastSeen) < 170.f || LostFor > 9.f)) { Looks = 3; Goal = Centre(CellAt(LastSeen + LastVel.GetSafeNormal2D() * 900.f)); Go(EJanitor::Search); }
		break;
	}
	case EJanitor::Search:
		// Goes on a little the way they were running, stops, and looks both ways.
		if (FVector::Dist2D(L, Goal) > 170.f && Pause <= 0.f) { Head(Goal, CheckSpeed * 1.1f, Dt); if (Since > 22.f) { PickRoam(false); Go(EJanitor::Roam); } break; }
		if (Pause <= 0.f) { Pause = 3.3f; } Pause -= Dt; if (Pause <= 0.f) { Pause = 0.f; if (--Looks <= 0) { Calm = FMath::Max(Calm, 5.f); PickRoam(true); Go(EJanitor::Roam); } else { const FWay W = Flood(CellAt(L), 2); TArray<int32> C; for (int32 K = 0; K < W.Steps.Num(); ++K) { if (W.Steps[K] == 1 || W.Steps[K] == 2) { C.Add(K); } } if (C.Num()) { Goal = Centre(C[FMath::RandRange(0, C.Num() - 1)]); } } }
		break;
	default: break;
	}
}

// ---------------------------------------------------------------- on every machine
void AMazeJanitor::Steps(float Dt)
{
	const float V = GetVelocity().Size2D(); UJanitorAnim* I = Cast<UJanitorAnim>(GetMesh()->GetAnimInstance()); if (!I) { return; }
	I->RunA = FMath::FInterpTo(I->RunA, FMath::Clamp((V - 360.f) / 150.f, 0.f, 1.f), Dt, 7.f); const float Was = Phase; Phase = FMath::Frac(Phase + V * Dt / UJanitorAnim::Stride(I->RunA)); I->State = State; I->Speed = V; I->Phase = Phase; I->Since = Since;
	const AMazeCharacter* At = Victim ? Victim.Get() : Prey.Get(); const bool bTurn = At && State != EJanitor::Roam && State != EJanitor::Search && State != EJanitor::Kill; I->Look = FMath::FInterpTo(I->Look, bTurn ? FMath::Clamp(FRotator::NormalizeAxis((At->GetActorLocation() - GetActorLocation()).Rotation().Yaw - GetActorRotation().Yaw), -55.f, 55.f) : 0.f, Dt, 5.f);
	AMazeGameState* G = Maze(); if (!G || V < 40.f || State == EJanitor::Kill || State == EJanitor::Scream) { return; }
	// Every hand and boot is heard when it lands.
	const bool bRun = I->RunA > .5f; static const float RunAt[] = { .02f, .17f, .29f, .58f }, WalkAt[] = { .02f, .12f, .52f }; const TArrayView<const float> On = bRun ? TArrayView<const float>(RunAt) : TArrayView<const float>(WalkAt);
	for (const float T : On)
	{
		if (!((Was < T && Phase >= T) || (Phase < Was && (T > Was || T <= Phase)))) { continue; } LastHand = (LastHand + FMath::RandRange(1, 3)) % 4; const FVector P = GetActorLocation() + FVector(0.f, 0.f, -80.f);
		G->PlayAt(*FString::Printf(TEXT("SW_Jan_Hand_%d"), LastHand + 1), P, bRun ? 1.f : .7f, FMath::FRandRange(.88f, 1.1f), bRun ? 1 : 0); if (bRun) { G->Slam(P, .13f); }
	}
}
void AMazeJanitor::Tick(float Dt)
{
	Super::Tick(Dt); Since += Dt; AMazeGameState* G = Maze(); if (!G) { return; } if (G->Janitor != this) { G->Janitor = this; }
	if (HasAuthority() && Puppet < 0) { Think(Dt); }
	const APlayerController* PC = GetWorld()->GetFirstPlayerController(); FVector Ear(1.e7f); FRotator R; if (PC) { PC->GetPlayerViewPoint(Ear, R); } const APawn* Me = PC ? PC->GetPawn() : nullptr; const bool bOut = State != EJanitor::Away && G->bRunning; const float D = FVector::Dist(Ear, GetActorLocation());
	auto Make = [&](TObjectPtr<UAudioComponent>& A, const TCHAR* N, bool b3D) { if (!A) { if (USoundBase* S = G->Snd(N)) { A = b3D ? UGameplayStatics::SpawnSoundAttached(S, GetMesh(), TEXT("head"), FVector::ZeroVector, EAttachLocation::SnapToTarget, false, .001f, 1.f, 0.f, G->Atten(0), nullptr, false) : UGameplayStatics::CreateSound2D(this, S, 1.f, 1.f, 0.f, nullptr, false, false); if (A) { A->SetVolumeMultiplier(.001f); A->Play(); } } } };
	auto Vol = [&](TObjectPtr<UAudioComponent>& A, const TCHAR* N, float V, bool b3D) { if (V > .01f) { Make(A, N, b3D); } if (A) { if (V > .01f && !A->IsPlaying()) { A->Play(); } A->SetVolumeMultiplier(FMath::Max(.001f, V * G->FxVol())); if (V <= .01f && A->IsPlaying()) { A->Stop(); } } };
	Vol(Breath, TEXT("SW_Jan_Breath_Loop"), bOut && State != EJanitor::Kill && State != EJanitor::Scream ? 1.f : 0.f, true);
	// Your own heart: first when he is close, then as loud as it gets.
	const AMazeCharacter* C = Cast<AMazeCharacter>(Me); const bool bIn = bOut && C && !C->bGone, bMine = bIn && Prey == C && State == EJanitor::Chase; ChaseV = FMath::FInterpTo(ChaseV, bMine ? .75f : 0.f, Dt, bMine ? 5.f : .8f); HeartV = FMath::FInterpTo(HeartV, bIn && !bMine && State != EJanitor::Kill ? FMath::Square(FMath::Clamp(1.f - (D - 500.f) / 2300.f, 0.f, 1.f)) * .9f : 0.f, Dt, 2.f);
	Vol(Drums, TEXT("SW_Jan_Chase_Loop"), ChaseV, false); Vol(Heart, TEXT("SW_Heart_Loop"), HeartV, false); if (Heart) { Heart->SetPitchMultiplier(1.f + HeartV * .35f); }
	if (!bOut) { return; } Steps(Dt);
	Eye->SetIntensity(FMath::FInterpTo(Eye->Intensity, State == EJanitor::Kill ? .55f : State == EJanitor::Chase || State == EJanitor::Scream ? .7f : .3f, Dt, 6.f));
	if (State == EJanitor::Roam || State == EJanitor::Search || State == EJanitor::Check)
	{
		if ((NextMoan -= Dt) < 0.f) { NextMoan = FMath::FRandRange(11.f, 24.f); G->PlayAt(*FString::Printf(TEXT("SW_Jan_Moan_%d"), FMath::RandRange(1, 4)), GetActorLocation() + FVector(0, 0, 130.f), .85f, FMath::FRandRange(.88f, 1.08f), 1); }
		if ((NextCrack -= Dt) < 0.f) { NextCrack = FMath::FRandRange(2.5f, 7.f); G->PlayAt(*FString::Printf(TEXT("SW_Jan_Crack_%d"), FMath::RandRange(1, 3)), GetActorLocation() + FVector(0, 0, 90.f), .8f, FMath::FRandRange(.85f, 1.15f), 0); }
	}
}
