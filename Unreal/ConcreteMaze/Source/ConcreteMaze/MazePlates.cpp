#include "MazePlates.h"
#include "MazeGame.h"
#include "MazeNet.h"
#include "MazeVitals.h"
#include "MazeActors.h"
#include "MazeSky.h"
#include "MazeJanitor.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "RenderTimer.h"
#include "RenderCore.h"
#include "DynamicRHI.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
DEFINE_LOG_CATEGORY_STATIC(LogMazePlates, Log, All);

AMazePlates::AMazePlates() { PrimaryActorTick.bCanEverTick = true; SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root"))); }
AMazePlates* AMazePlates::Get(const UObject* Ctx) { const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr; if (W) { for (TActorIterator<AMazePlates> It(W); It; ++It) { return *It; } } return nullptr; }
bool AMazePlates::Between(const FVector& P, int32& Pair, int32& Sector)
{
	const float R = P.Size2D(), U = (R - R0) / Step; Pair = FMath::FloorToInt(U / 2.f); Sector = FMath::Clamp(FMath::FloorToInt(FMath::Fmod(FMath::Atan2(P.Y, P.X) + UE_TWO_PI, UE_TWO_PI) / UE_TWO_PI * Sectors), 0, Sectors - 1); const float In = U - Pair * 2.f; return Pair >= 0 && Pair < Rows / 2 && In > .02f && In < .98f;
}
float AMazePlates::Clock(int32 Pair, int32 Sector) const { const AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>(); const double C = Cycle(); return float(FMath::Fmod((G ? G->Now() : 0.) + C * ((Hash(Pair, Sector, 5) % 997) / 997.), C)); }
bool AMazePlates::Good(const FVector& P, float Need) const { int32 A, B; if (!Between(P, A, B)) { return true; } const float T = Clock(A, B); return T > 1.f && T < OpenFor - Need; }
/** 0 standing open, 1 hooked shut. */
float AMazePlates::Shut(int32 Row, int32 Sector, int32 I, float T) const
{
	const uint32 H = Hash(Row / 2, Sector, 9); int32 Slow = int32((H >> 3) % uint32(Count(Row))); if (!Straight(Row, Slow)) { Slow = (Slow + 2) % Count(Row); } const bool bLate = int32(H & 1) == (Row & 1) && I == Slow; const float Wait = bLate ? TurnFor + LateBy : .9f * ((Hash(Row, Sector, I) % 101) / 101.f), Dur = bLate ? 4.f : TurnFor - 1.f;
	auto Ease = [](float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }; const float End = SealedAt() + ShutFor; return Ease((T - OpenFor - Wait) / Dur) * (1.f - Ease((T - End - (bLate ? 0.f : .5f)) / 3.4f));
}
void AMazePlates::Pose(int32 Row, int32 Sector, float T, TArray<FTransform>& Out) const
{
	const int32 N = Count(Row); const float R = R0 + Step * Row, DA = UE_TWO_PI / (Sectors * N), Sx = 2.f * R * FMath::Tan(DA * .5f) / 600.f;
	for (int32 I = 0; I < N; ++I)
	{
		const float A = (Sector * N + I + .5f) * DA, S = Shut(Row, Sector, I, T); const uint32 H = Hash(Row + 100, Sector, I); const float Lean = ((H % 1000) / 1000.f - .5f) * 26.f, Way = Row & 1 ? -1.f : 1.f, Yaw = FMath::RadiansToDegrees(A) + 90.f + (1.f - S) * (Straight(Row, I) ? Way * (90.f + Lean) : Way * -180.f);
		Out.Add(FTransform(FRotator(0.f, Yaw, 0.f), FVector(R * FMath::Cos(A), R * FMath::Sin(A), 0.f), FVector(Sx, 1.f, .82f + .36f * ((H >> 10) % 1000) / 1000.f)));
	}
}
void AMazePlates::Build(bool bSolid)
{
	for (UInstancedStaticMeshComponent* C : Cells) { if (C) { C->DestroyComponent(); } } Cells.Reset(); TInlineComponentArray<UInstancedStaticMeshComponent*> Old(this); for (UInstancedStaticMeshComponent* C : Old) { C->DestroyComponent(); }
	UStaticMesh* B[4]; for (int32 I = 0; I < 4; ++I) { B[I] = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Maze/Meshes/SM_Blade_%d.SM_Blade_%d"), I, I)); } UStaticMesh* Base = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Maze/Meshes/SM_BladeBase.SM_BladeBase")); if (!B[0] || !Base) { return; }
	auto Make = [&](UStaticMesh* M, bool bMoves, bool bHit) { UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this, NAME_None, RF_Transient); C->SetStaticMesh(M); C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(GetRootComponent()); C->SetCollisionProfileName(bHit ? TEXT("BlockAllDynamic") : TEXT("NoCollision")); C->SetCanEverAffectNavigation(false); C->bAffectDistanceFieldLighting = false; C->bAffectDynamicIndirectLighting = false; C->bVisibleInRayTracing = false; C->SetGenerateOverlapEvents(false); C->RegisterComponent(); return C; };
	TArray<FTransform> X, Feet, Fins; for (int32 R = 0; R < Rows; ++R) { for (int32 S = 0; S < Sectors; ++S) { X.Reset(); Pose(R, S, 0.f, X); UInstancedStaticMeshComponent* C = Make(B[Hash(R, S, 3) % 4], true, bSolid); C->AddInstances(X, false, true); Cells.Add(C); Pose(R, S, SealedAt() + 1.f, Feet); } }
	for (FTransform& T : Feet) { T.SetScale3D(FVector(T.GetScale3D().X, 1.f, 1.f)); } UInstancedStaticMeshComponent* F = Make(Base, false, false); F->SetCastShadow(false); F->SetCullDistances(9000, 12000); F->AddInstances(Feet, false, true);
	// Fixed fins across each pair, so a cell has four sides.
	for (int32 P = 0; P < Rows / 2; ++P) { for (int32 S = 0; S < Sectors; ++S) { const float A = UE_TWO_PI * S / Sectors; for (int32 K = 0; K < 3; ++K) { const float R = R0 + Step * (P * 2) + Step * (K + .5f) / 3.f; Fins.Add(FTransform(FRotator(0.f, FMath::RadiansToDegrees(A), 0.f), FVector(R * FMath::Cos(A), R * FMath::Sin(A), 0.f), FVector(Step / 3.f / 600.f, 1.f, .9f + .2f * ((Hash(P, S, K) % 100) / 100.f)))); } } }
	UInstancedStaticMeshComponent* Fn = Make(B[2], false, bSolid); Fn->AddInstances(Fins, false, true); Last.Init(-1.f, Cells.Num());
}
void AMazePlates::OnConstruction(const FTransform& T) { Super::OnConstruction(T); if (!GetWorld() || !GetWorld()->IsGameWorld()) { Build(false); } }
void AMazePlates::BeginPlay() { Super::BeginPlay(); Build(true); UE_LOG(LogMazePlates, Display, TEXT("plates: %d cells"), Cells.Num()); }
void AMazePlates::Push(ACharacter* C, float Dt) const
{
	// A plate coming round shoves you aside. It never crushes.
	const FVector P = C->GetActorLocation(); const float R = P.Size2D(), U = (R - R0) / Step; const int32 Row = FMath::RoundToInt(U); if (Row < 0 || Row >= Rows || FMath::Abs(U - Row) * Step > 420.f) { return; }
	const int32 N = Count(Row), All = Sectors * N; const float A = FMath::Fmod(FMath::Atan2(P.Y, P.X) + UE_TWO_PI, UE_TWO_PI); const int32 K = FMath::FloorToInt(A / UE_TWO_PI * All); const float Rad = C->GetCapsuleComponent()->GetScaledCapsuleRadius() + 2.f;
	for (int32 D = -1; D <= 1; ++D)
	{
		const int32 Q = (K + D + All) % All, S = Q / N, I = Q % N; const float T = Clock(Row / 2, S), W = Shut(Row, S, I, T); if (W <= .002f || FMath::Abs(W - Shut(Row, S, I, T - .1f)) < 1.e-4f) { continue; }
		const UInstancedStaticMeshComponent* M = Cells.IsValidIndex(Row * Sectors + S) ? Cells[Row * Sectors + S].Get() : nullptr; FTransform X; if (!M || !M->GetInstanceTransform(I, X, true)) { continue; } const float Sx = X.GetScale3D().X; X.SetScale3D(FVector::OneVector);
		const FVector L = X.InverseTransformPosition(P); if (FMath::Abs(L.X) > 300.f * Sx + Rad || FMath::Abs(L.Y) > 36.f + Rad) { continue; } const float Sd = L.Y >= 0.f ? 1.f : -1.f, Go = FMath::Clamp(Sd * (37.f + Rad) - L.Y, -520.f * Dt, 520.f * Dt); C->AddActorWorldOffset(X.TransformVectorNoScale(FVector(0.f, Go, 0.f)), false);
	}
}
void AMazePlates::Tick(float Dt)
{
	Super::Tick(Dt); AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>(); if (!G || !Cells.Num()) { return; }
	const APlayerController* PC = GetWorld()->GetFirstPlayerController(); FVector Eye(0.f); FRotator Er; if (PC) { PC->GetPlayerViewPoint(Eye, Er); }
#if !UE_BUILD_SHIPPING
	static const bool bStill = FParse::Param(FCommandLine::Get(), TEXT("PlatesStill")); if (bStill) { return; }
#endif
	// Everybody out here counts, not only whoever is looking: the host moves the steel that other people bump into.
	TArray<FVector, TInlineAllocator<12>> Who; for (TActorIterator<ACharacter> It(GetWorld()); It; ++It) { const FVector L = It->GetActorLocation(); if (L.Z > -1000.f && L.Size2D() > R0 - 20000.f) { Who.Add(L); } }
	TArray<FTransform> X; FVector Loud(0.f); float LoudD = 1.e9f; bool bMoving = false;
	for (int32 P = 0; P < Rows / 2; ++P)
	{
		for (int32 S = 0; S < Sectors; ++S)
		{
			const float T = Clock(P, S), E = SealedAt(), End = E + ShutFor; const bool bTurn = (T > OpenFor && T < E + .1f) || T > End; const float A = UE_TWO_PI * (S + .5f) / Sectors, R = R0 + Step * (P * 2 + .5f); const FVector Mid(R * FMath::Cos(A), R * FMath::Sin(A), 100.f); const float D = FVector::Dist2D(Mid, Eye);
			// Near ones turn smoothly. Far ones, mostly out of sight, just catch up now and then.
			float Dn = D; for (const FVector& W : Who) { Dn = FMath::Min(Dn, float(FVector::Dist2D(W, Mid))); }
			const float Key = bTurn && Dn < 16000.f ? T : bTurn && Dn < 30000.f ? FMath::FloorToFloat(T * 12.f) / 12.f : T < OpenFor + TurnFor * .5f || T > End + 2.f ? 0.f : E + 1.f;
			for (int32 K = 0; K < 2; ++K) { const int32 C = (P * 2 + K) * Sectors + S; if (Last[C] == Key) { continue; } Last[C] = Key; X.Reset(); Pose(P * 2 + K, S, Key, X); Cells[C]->BatchUpdateInstancesTransforms(0, X, false, false, false); /* never as a teleport: the engine keeps a record of every one for network physics nobody reads, and eats memory until it dies */ }
			if (bTurn && D < LoudD) { LoudD = D; Loud = Mid; bMoving = true; }
			if (D < 9000.f) { static TMap<int32, int32> Was; const int32 Id = P * 100 + S, Ph = T < OpenFor ? 0 : T < OpenFor + TurnFor ? 1 : T < E ? 2 : T < End ? 3 : 4; int32& W = Was.FindOrAdd(Id, -1); if (W != Ph) { if (W >= 0 && Ph == 1) { G->PlayAt(TEXT("SW_DoorUnlock"), Mid, .9f, .8f, 1); } else if (W >= 0 && (Ph == 2 || Ph == 3)) { G->PlayAt(TEXT("SW_Platform_Stop"), Mid, 1.f, Ph == 2 ? .7f : .55f, 1); G->Slam(Mid, .8f); } W = Ph; } }
		}
	}
	if (bMoving && LoudD < 12000.f) { if (!Groan) { if (USoundBase* Sd = G->Snd(TEXT("SW_Platform_Loop"))) { Groan = UGameplayStatics::SpawnSoundAtLocation(this, Sd, Loud, FRotator::ZeroRotator, .001f, .7f, 0.f, G->Atten(1), nullptr, false); } } if (Groan) { if (!Groan->IsPlaying()) { Groan->Play(); } Groan->SetWorldLocation(Loud); Groan->SetVolumeMultiplier(FMath::Max(.001f, G->FxVol())); } } else if (Groan && Groan->IsPlaying()) { Groan->FadeOut(.5f, 0.f); }
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		ACharacter* C = *It; AMazeCharacter* Pl = Cast<AMazeCharacter>(C); if ((Pl && Pl->bGone) || (!HasAuthority() && (!Pl || !Pl->IsLocallyControlled()))) { continue; } if (C->GetActorLocation().Size2D() < R0 - 900.f) { continue; } Push(C, Dt);
		if (!Pl || !G->bRunning) { continue; } int32 A, B; const bool bIn = Between(C->GetActorLocation(), A, B); const float T = bIn ? Clock(A, B) : 0.f;
		if (Pl->IsLocallyControlled())
		{
			// Told once as it starts, then it gets darker.
			const int32 Id = bIn && T > OpenFor && T < SealedAt() + ShutFor ? A * 100 + B : -1; if (Id != Warned) { Warned = Id; if (Id >= 0 && T < SealedAt()) { if (AMazePlayerController* Mp = Cast<AMazePlayerController>(Pl->GetController())) { Mp->Message(TEXT("The plates are closing. Find the last gap"), 5.f); } } }
			if (APlayerCameraManager* Cm = PC ? PC->PlayerCameraManager.Get() : nullptr) { const float Seal = bIn && T < SealedAt() + ShutFor ? FMath::Clamp((T - SealedAt()) / DieAfter, 0.f, 1.f) : 0.f; if (Seal > 0.f) { Cm->SetManualCameraFade(FMath::Square(Seal) * .93f, FLinearColor(.004f, .003f, .003f), false); Rumble = Seal; } else if (Rumble > 0.f) { Rumble = 0.f; Cm->StopCameraFade(); } }
		}
		if (HasAuthority())
		{
			const bool bSealed = bIn && T > SealedAt() && T < SealedAt() + ShutFor; float& F = Stuck.FindOrAdd(Pl); F = bSealed ? F + Dt : 0.f;
			if (F > DieAfter) { F = 0.f; UE_LOG(LogMazePlates, Display, TEXT("trapped: %s"), *GetNameSafe(Pl)); if (AMazePack* Pk = AMazePack::Of(Pl->GetController())) { Pk->Harm(1000.f, AMazePack::Trapped, true); } }
		}
	}
}

// ---------------------------------------------------------------- automated check
bool UMazeBigTest::ShouldCreateSubsystem(UObject* Outer) const
{
#if !UE_BUILD_SHIPPING
	return FParse::Param(FCommandLine::Get(), TEXT("MazeBig")) || FParse::Param(FCommandLine::Get(), TEXT("MazeHunt"));
#else
	return false;
#endif
}
void UMazeBigTest::Nav(const TCHAR* Name)
{
#if !UE_BUILD_SHIPPING
	// Body sized sweeps along every link there is, then see what can be reached from the yard.
	const AMazeExit* E = AMazeExit::Main(this); UWorld* W = GetWorld(); if (!E) { return; } TArray<TArray<int32>> Near; Near.SetNum(E->Nodes.Num()); FCollisionQueryParams Q; if (APlayerController* P = W->GetFirstPlayerController()) { Q.AddIgnoredActor(P->GetPawn()); } int32 Open = 0;
	auto Free = [&](const FVector2D& A, const FVector2D& B, FHitResult& H) { if (FMath::Max(A.GetAbsMax(), B.GetAbsMax()) < 26500.) { return AMazeFloor::Way(W, FVector(A, 0.), FVector(B, 0.), 115.f, 44.f, Q); } return !W->SweepSingleByChannel(H, FVector(A, 115.f), FVector(B, 115.f), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(44.f, 90.f), Q); };
	for (int32 I = 0; I + 1 < E->Links.Num(); I += 2) { const int32 A = E->Links[I], B = E->Links[I + 1]; FHitResult H; if (Free(E->Nodes[A], E->Nodes[B], H)) { Near[A].Add(B); Near[B].Add(A); ++Open; } }
	TArray<int32> Go; TSet<int32> Seen; int32 St = 0; for (int32 I = 0; I < E->Nodes.Num(); ++I) { if (E->Nodes[I].SizeSquared() < E->Nodes[St].SizeSquared()) { St = I; } } Go.Add(St); Seen.Add(St); for (int32 I = 0; I < Go.Num(); ++I) { for (const int32 D : Near[Go[I]]) { if (!Seen.Contains(D)) { Seen.Add(D); Go.Add(D); } } }
	int32 Lost = 0, Rim = 0; FString Where; for (int32 I = 0; I < E->Nodes.Num(); ++I) { const double R = E->Nodes[I].Size(); if (Seen.Contains(I)) { Rim += R > AMazePlates::R0 + 11600.; } else if (R < AMazePlates::R0 - 1400.) { if (++Lost <= 60) { Where += FString::Printf(TEXT(" (%.0f,%.0f)"), E->Nodes[I].X, E->Nodes[I].Y); } } }
	UE_LOG(LogMazePlates, Display, TEXT("BIG nav %s: %d of %d links open, %d of %d places reached, %d out of reach before the plates%s, rim places %d"), Name, Open, E->Links.Num() / 2, Seen.Num(), E->Nodes.Num(), Lost, *Where, Rim);
	int32 Told = 0; for (int32 I = 0; I + 1 < E->Links.Num() && Told < 40; I += 2) { const int32 A = E->Links[I], B = E->Links[I + 1]; if (Seen.Contains(A) == Seen.Contains(B) || E->Nodes[A].Size() > AMazePlates::R0 - 1400.) { continue; } FHitResult H; if (Free(E->Nodes[A], E->Nodes[B], H)) { continue; } const UStaticMeshComponent* Cm = Cast<UStaticMeshComponent>(H.GetComponent()); const FString Ms = Cm ? GetNameSafe(Cm->GetStaticMesh()) : GetNameSafe(H.GetActor()); if (Ms.StartsWith(TEXT("SM_Wall"))) { continue; } ++Told; UE_LOG(LogMazePlates, Display, TEXT("BIG edge %s (%.0f,%.0f)-(%.0f,%.0f) %s at %.0f,%.0f"), Name, E->Nodes[A].X, E->Nodes[A].Y, E->Nodes[B].X, E->Nodes[B].Y, *Ms, H.ImpactPoint.X, H.ImpactPoint.Y); }
	int32 R = 0; for (const TArray<FVector>* L : { &E->Route, &E->RouteB }) { int32 Bad = 0; FString Wh; for (int32 I = 0; I + 1 < L->Num(); ++I) { if ((*L)[I + 1].Size2D() > AMazePlates::R0 - 600.) { break; } FHitResult H; if (!Free(FVector2D((*L)[I]), FVector2D((*L)[I + 1]), H)) { ++Bad; Wh += FString::Printf(TEXT(" %d:%s@(%.0f,%.0f)"), I, *GetNameSafe(H.GetActor()), H.ImpactPoint.X, H.ImpactPoint.Y); } } UE_LOG(LogMazePlates, Display, TEXT("BIG route %s %s: %d blocked%s"), R++ ? TEXT("B") : TEXT("A"), Name, Bad, *Wh.Left(700)); }
#endif
}
/** -MazeHunt: can the Janitor find somebody standing out in the rings, by the plates, and at the far rim? */
void UMazeBigTest::Hunt(float Dt)
{
#if !UE_BUILD_SHIPPING
	UWorld* W = GetWorld(); AMazePlayerController* P = Cast<AMazePlayerController>(W->GetFirstPlayerController()); AMazeCharacter* C = P ? Cast<AMazeCharacter>(P->GetPawn()) : nullptr; AMazeGameState* G = W->GetGameState<AMazeGameState>(); AMazeGameMode* GM = W->GetAuthGameMode<AMazeGameMode>(); const AMazeExit* E = AMazeExit::Main(W); if (!C || !G || !GM || !E || !G->Janitor) { return; } T += FApp::GetDeltaTime(); AMazeJanitor* J = G->Janitor; static float Say = 0.f;
	struct FH { const TCHAR* Name; float Me, Him; }; static const FH L[] = { { TEXT("field"), 15000.f, 0.f }, { TEXT("square"), 60000.f, 0.f }, { TEXT("rings"), 110000.f, 0.f }, { TEXT("outer_ring"), 122700.f, 0.f }, { TEXT("rim"), 138000.f, 0.f } }; static const bool bField = FParse::Param(FCommandLine::Get(), TEXT("FieldOnly")); const int32 Num = bField ? 10 : int32(UE_ARRAY_COUNT(L)); const FH At = bField ? FH{ TEXT("field"), 4000.f + K * 2200.f, 0.f } : L[FMath::Min(K, int32(UE_ARRAY_COUNT(L)) - 1)];
	if (S == 0) { if (T > 6.f && K < Num) { AMazeSky::ForceHour = 23.f; GM->AmbientEvery = 6.f; GM->FirstShiftAt = 30.f; P->Play(); S = 1; T = 0.f; } return; }
	if (S == 1)
	{
		if (T < 12.f) { return; } FRandomStream R(K * 31 + 5); int32 A = -1, B = -1; for (int32 I = 0; I < 200000 && A < 0; ++I) { const int32 Q = R.RandRange(0, E->Nodes.Num() - 1); if (FMath::Abs(E->Nodes[Q].Size() - At.Me) < 700.) { A = Q; } } TMap<int32, int32> D; TArray<int32> Go; Go.Add(A); D.Add(A, 0);
		for (int32 I = 0; I < 400000 && B < 0; ++I) { const int32 Q = R.RandRange(0, E->Nodes.Num() - 1); const double X = FVector2D::Distance(E->Nodes[Q], E->Nodes[A]); if (X > 3500. && X < 5000. && FMath::Abs(E->Nodes[Q].Size() - At.Me) < 2500.) { B = Q; } } if (A < 0 || B < 0) { ++K; return; }
		C->SetActorLocation(FVector(E->Nodes[A], 110. + AMazeFloor::At(W, FVector(E->Nodes[A], 0.))), false, nullptr, ETeleportType::TeleportPhysics); J->SetActorLocation(FVector(E->Nodes[B], 120. + AMazeFloor::At(W, FVector(E->Nodes[B], 0.))), false, nullptr, ETeleportType::TeleportPhysics); J->Prey = C; J->Go(EJanitor::Chase); S = 2; T = 0.f; Say = 0.f; return;
	}
	if (S == 2)
	{
		if (T > Say) { Say += 8.f; UE_LOG(LogMazePlates, Display, TEXT("HUNT %s t %.0f state %d dist %.0f speed %.0f fps %.0f"), At.Name, T, int32(J->State), FVector::Dist2D(J->GetActorLocation(), C->GetActorLocation()), J->GetVelocity().Size2D(), 1. / FMath::Max(FApp::GetDeltaTime(), .001));
			FHitResult Hf; const FVector Jl = J->GetActorLocation(), Cl = C->GetActorLocation(); FCollisionQueryParams Qj(NAME_None, false, J); Qj.AddIgnoredActor(C); const FVector Nd = (J->Next - Jl).GetSafeNormal2D(); W->SweepSingleByChannel(Hf, Jl, Jl + Nd * 60.f, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(52.f, 99.f), Qj); const UStaticMeshComponent* Hc = Cast<UStaticMeshComponent>(Hf.GetComponent()); float Sd = 0.f;
			UE_LOG(LogMazePlates, Display, TEXT("HUNT   he %s you %s next %s floor %s walk %d ahead %s %s n %s sees %d clear %d"), *Jl.ToCompactString(), *Cl.ToCompactString(), *J->Next.ToCompactString(), *J->GetCharacterMovement()->CurrentFloor.HitResult.ImpactNormal.ToCompactString(), int32(J->GetCharacterMovement()->MovementMode), *GetNameSafe(Hf.GetActor()), Hc ? *GetNameSafe(Hc->GetStaticMesh()) : TEXT("-"), *Hf.ImpactNormal.ToCompactString(), J->Sees(C, Sd), J->Clear(Jl, Cl, 46.f)); }
		if (J->State != EJanitor::Kill && J->State != EJanitor::Scream && J->State != EJanitor::Chase && P->Screen != EMazeScreen::Won) { J->Prey = C; J->Go(EJanitor::Chase); }
		if (P->Screen == EMazeScreen::Won || T > 100.f) { UE_LOG(LogMazePlates, Display, TEXT("HUNT %s %s after %.0f s, title '%s'"), P->Screen == EMazeScreen::Won ? TEXT("PASS") : TEXT("FAIL"), At.Name, T, *AMazePack::Title(P).ToString()); ++K; S = 0; T = 3.f; if (K >= Num) { UE_LOG(LogMazePlates, Display, TEXT("HUNT DONE")); P->ConsoleCommand(TEXT("quit")); } }
	}
#endif
}
void UMazeBigTest::Tick(float Dt)
{
#if !UE_BUILD_SHIPPING
	static const bool bHunt = FParse::Param(FCommandLine::Get(), TEXT("MazeHunt")); if (bHunt) { Hunt(Dt); return; }
	UWorld* W = GetWorld(); AMazePlayerController* P = Cast<AMazePlayerController>(W->GetFirstPlayerController()); AMazeCharacter* C = P ? Cast<AMazeCharacter>(P->GetPawn()) : nullptr; AMazeGameState* G = W->GetGameState<AMazeGameState>(); AMazeGameMode* GM = W->GetAuthGameMode<AMazeGameMode>(); AMazePlates* Pl = AMazePlates::Get(W); if (!C || !G || !GM || !Pl) { return; } Dt = FApp::GetDeltaTime(); T += Dt; Sum += Dt; ++N;
	auto Next = [&] { ++S; T = 0.f; Sum = 0.; N = 0; }; auto Shot = [&](const FString& X) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("SelfTest/big_") + X + TEXT(".png"), true, false); UE_LOG(LogMazePlates, Display, TEXT("BIG shot %s fps %.0f  game %.1f render %.1f gpu %.1f ms"), *X, N / FMath::Max(Sum, .001), FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles())); };
	static AActor* Spy = nullptr; auto Look = [&](const FVector& From, const FVector& To, float Fov = 82.f) { if (!Spy) { Spy = W->SpawnActor<ACameraActor>(); } ACameraActor* A = Cast<ACameraActor>(Spy); A->GetCameraComponent()->SetFieldOfView(Fov); A->GetCameraComponent()->bConstrainAspectRatio = false; const float Gz = From.Z < 400.f ? AMazeFloor::At(W, From) : 0.f; A->SetActorLocationAndRotation(From + FVector(0.f, 0.f, Gz), (To - From).Rotation()); P->SetViewTarget(A); C->SetActorLocation(FVector(From.X, From.Y, 95.f + AMazeFloor::At(W, From)), false, nullptr, ETeleportType::TeleportPhysics); C->SetActorHiddenInGame(true); TArray<AActor*> Kids; C->GetAttachedActors(Kids, true, true); for (AActor* H : Kids) { H->SetActorHiddenInGame(true); } };
	struct FV { const TCHAR* Name; EMazeMoverKind Kind; float Far; }; static const FV V[] = { { TEXT("slide_sq"), EMazeMoverKind::Slide, 30000.f }, { TEXT("sink_sq"), EMazeMoverKind::Sink, 30000.f }, { TEXT("swing_sq"), EMazeMoverKind::Swing, 30000.f }, { TEXT("slide_ring"), EMazeMoverKind::Slide, 90000.f }, { TEXT("sink_ring"), EMazeMoverKind::Sink, 90000.f }, { TEXT("swing_ring"), EMazeMoverKind::Swing, 90000.f }, { TEXT("door_yard"), EMazeMoverKind::Door, 1000.f }, { TEXT("door_exit"), EMazeMoverKind::Door, 130000.f } };
	static AMazeMover* M = nullptr; static FVector Eye, At;
	if (S == 0) { if (T > 6.f) { AMazeSky::ForceHour = 13.f; GM->FirstShiftAt = 1.e6f; GM->AmbientEvery = 1.e6f; GM->bJanitor = false; P->Play(); Next(); } return; }
	static const bool bViews = FParse::Param(FCommandLine::Get(), TEXT("ViewsOnly")); if (S == 1 && T > 14.f && bViews) { S = 5; K = 0; T = 0.f; return; } if (S == 6 && bViews) { S = 7; }
	if (S == 1 && T > 14.f && FParse::Param(FCommandLine::Get(), TEXT("TrapOnly"))) { S = 6; K = 0; T = 0.f; return; }
	if (S == 1) { if (T > 14.f) { Nav(TEXT("before")); Next(); } return; }
	if (S == 2) { int32 A = 0; for (AMazeMover* X : G->Movers) { if (X && !X->bAmbient && X->Kind != EMazeMoverKind::Door) { X->Go(1.f, 0.f); ++A; } } UE_LOG(LogMazePlates, Display, TEXT("BIG shifting %d walls"), A); Next(); return; }
	if (S == 3) { if (T > 13.f) { int32 Bad = 0; for (AMazeMover* X : G->Movers) { Bad += X && !X->bAmbient && X->Kind != EMazeMoverKind::Door && X->Alpha < .999f; } UE_LOG(LogMazePlates, Display, TEXT("BIG shift left %d unfinished"), Bad); Nav(TEXT("after")); for (AMazeMover* X : G->Movers) { if (X && !X->bAmbient && X->Kind != EMazeMoverKind::Door) { X->Go(0.f, 0.f); } } Next(); K = -1; } return; }
	if (S == 4)
	{
		// each kind: before, halfway, after
		if (T < (K < 0 ? 13.f : 0.f)) { return; } if (K < 0) { K = 0; T = 0.f; M = nullptr; } if (K >= int32(UE_ARRAY_COUNT(V))) { Next(); K = 0; return; } const FV& X = V[K]; static int32 Sub = 0;
		if (!M)
		{
			for (AMazeMover* Y : G->Movers) { if (Y && Y->Kind == X.Kind && (X.Kind == EMazeMoverKind::Door ? Y->bLead : true) && Y->LocA.Size2D() > (X.Far > 40000.f ? X.Far : 0.f) && Y->LocA.Size2D() < (X.Far > 40000.f ? 150000.f : 73000.f)) { if (X.Far < 2000.f && Y->LocA.Size2D() > 26700.f) { continue; } const FVector Md = (Y->LocA + Y->LocB) * .5f; FVector Dir = FRotator(0.f, Y->YawA + 90.f, 0.f).Vector(); if (Md.Size2D() > 130000.f && (Dir | Md) > 0.f) { Dir = -Dir; } FHitResult H; const FVector A0(Md.X, Md.Y, 260.f); FVector Sd = FRotator(0.f, Y->YawA, 0.f).Vector(); bool bOk = false; for (float Sg : { 1.f, -1.f }) { for (float Sl : { .45f, -.45f }) { const FVector Ey = A0 + (Dir * Sg + Sd * Sl).GetSafeNormal() * 1050.f; FCollisionQueryParams Q; Q.AddIgnoredActor(Y); if (!W->SweepSingleByChannel(H, Ey, A0 + (Dir * Sg + Sd * Sl).GetSafeNormal() * 300.f, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(40.f), Q)) { Eye = Ey; Eye.Z = 190.f; At = A0 + FVector(0, 0, 120.f); bOk = true; break; } } if (bOk || Md.Size2D() > 130000.f) { break; } } if (bOk) { M = Y; break; } } }
			if (!M) { UE_LOG(LogMazePlates, Display, TEXT("BIG no view of %s"), X.Name); ++K; return; } Look(Eye, At, 90.f); M->Go(0.f, 0.f); T = 0.f; Sub = 0; Sum = 0.; N = 0; return;
		}
		if (Sub == 0 && T > (X.Kind == EMazeMoverKind::Door ? 11.f : 3.f)) { Shot(FString(X.Name) + TEXT("_a")); Sub = 1; } else if (Sub == 1 && N && T > (X.Kind == EMazeMoverKind::Door ? 11.5f : 3.5f)) { M->Go(1.f, 0.f); Sub = 2; T = 0.f; Sum = 0.; N = 0; } else if (Sub == 2 && T > 6.f) { Shot(FString(X.Name) + TEXT("_b")); Sub = 3; } else if (Sub == 3 && T > 11.f) { Shot(FString(X.Name) + TEXT("_c")); Sub = 4; } else if (Sub == 4 && T > 11.5f) { Look(FMath::Lerp(Eye, At, .45f) + FVector(0, 0, -60.f), M->LocB * .6f + M->LocA * .4f + FVector(0, 0, 140.f - M->LocB.Z * .6f), 75.f); Sub = 5; } else if (Sub == 5 && T > 13.f) { Shot(FString(X.Name) + TEXT("_d")); Sub = 6; } else if (Sub == 6 && T > 13.5f) { M = nullptr; ++K; }
		return;
	}
	if (S == 5)
	{
		struct FP { const TCHAR* Name; FVector E, A; }; static const float Q = UE_TWO_PI / AMazePlates::Sectors * .5f; auto Pol = [](float R, float An, float Z) { return FVector(R * FMath::Cos(An), R * FMath::Sin(An), Z); };
		const FP L[] = { { TEXT("wide_yard"), FVector(230, 250, 165), FVector(235, 25800, 1500) }, { TEXT("air_all"), FVector(-100000, -150000, 103000), FVector(0, 0, 0) }, { TEXT("air_square"), FVector(-30000, 52000, 22000), FVector(2000, 0, 0) }, { TEXT("air_edge"), FVector(60000, 40000, 9000), FVector(100000, 60000, 0) }, { TEXT("air_plates"), Pol(119000, .1f, 9000), Pol(133000, .15f, 0) }, { TEXT("plates_in"), Pol(124600, Q, 175), Pol(131000, Q, 900) }, { TEXT("ring_lane"), Pol(104700, 1.02f, 175), Pol(104700, 1.04f, 300) }, { TEXT("ring_lane2"), Pol(115500, 4.2f, 175), Pol(115500, 4.22f, 400) }, { TEXT("square_edge"), FVector(73800 + 1300, 300, 175), FVector(73800 + 1300, 4000, 500) }, { TEXT("rim"), Pol(138000, 2.f, 175), Pol(138000, 2.03f, 500) }, { TEXT("field_hut"), FVector(2900, -11650, 190), FVector(3650, -13300, 150) }, { TEXT("field_woods_in"), FVector(900, -15200, 175), FVector(300, -19200, 500) }, { TEXT("field_edge"), FVector(-4500, -8200, 175), FVector(-1500, -15700, 900) }, { TEXT("field_north"), FVector(0, 1000, 190), FVector(0, -20000, 1500) }, { TEXT("field_air"), FVector(-22500, 23300, 8000), FVector(1500, -6500, 0) }, { TEXT("field_corner"), FVector(-23300, 20000, 300), FVector(-25800, 25200, 1600) }, { TEXT("field_gate"), FVector(600, 22200, 190), FVector(0, 25800, 1300) }, { TEXT("field_behind_gate"), FVector(300, 24600, 190), FVector(0, 27800, 300) }, { TEXT("field_ground"), FVector(800, 900, 120), FVector(1300, 1500, 0) } };
		if (K >= int32(UE_ARRAY_COUNT(L))) { K = 0; Next(); return; } static int32 Done = -1; if (Done < K && T < .2f) { Look(L[K].E, L[K].A, 85.f); return; } static const bool bProf = FParse::Param(FCommandLine::Get(), TEXT("Prof")); static int32 Pf = -1; const FString Nm = L[K].Name; if (bProf && Nm != TEXT("ring_lane2") && Nm != TEXT("field_woods_in") && Nm != TEXT("wide_yard")) { ++K; T = 0.f; Done = K - 1; return; }
		// What does each thing cost here? One console line at a time, from a file.
		static TArray<FString> Lines; static int32 Li = -1; static float Lt = 0.f; static double Ls = 0.; static int32 Ln = 0; static FString CmdAt; if (CmdAt.IsEmpty() && !FParse::Value(FCommandLine::Get(), TEXT("CmdAt="), CmdAt)) { CmdAt = TEXT("field_woods_in"); } if (FParse::Param(FCommandLine::Get(), TEXT("Cmds")) && Nm != CmdAt) { ++K; T = 0.f; Done = K - 1; return; } static double Lf = 0., Lr = 0.; if (FParse::Param(FCommandLine::Get(), TEXT("Cmds")))
		{
			if (Li < 0) { FFileHelper::LoadFileToStringArray(Lines, TEXT("C:/Users/Sam/Documents/ConcreteMaze/scripts/cmds.txt")); Li = 0; Lt = -3.f; Ls = 0.; Ln = 0; }
			if (Li < Lines.Num()) { Lt += Dt; if (Lt > 1.2f) { Ls += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()); Lf += Dt * 1000.; Lr += FPlatformTime::ToMilliseconds(GRenderThreadTime); ++Ln; } if (Lt > 3.f) { UE_LOG(LogMazePlates, Display, TEXT("BIG cost frame %5.2f gpu %5.2f render %5.2f with: %s"), Lf / FMath::Max(Ln, 1), Ls / FMath::Max(Ln, 1), Lr / FMath::Max(Ln, 1), Li ? *Lines[Li - 1] : TEXT("nothing")); FString Lc, Lw; if (Lines[Li].Split(TEXT(" "), &Lc, &Lw) && Lc.StartsWith(TEXT("@"))) { for (TActorIterator<AMazeInstances> It(W); It; ++It) { const FString Mn = GetNameSafe(It->Instances->GetStaticMesh()); if (Lw != TEXT("all") && !Mn.Contains(Lw)) { continue; } if (Lc == TEXT("@wpo")) { It->Instances->SetEvaluateWorldPositionOffset(false); } if (Lc == TEXT("@hide")) { It->Instances->SetVisibility(false); } if (Lc == TEXT("@show")) { It->Instances->SetVisibility(true); } if (Lc == TEXT("@lit")) { It->Instances->SetCastShadow(true); } if (Lc == TEXT("@shadow")) { It->Instances->SetCastShadow(false); } } } else { P->ConsoleCommand(Lines[Li]); } ++Li; Lt = 0.f; Ls = Lf = Lr = 0.; Ln = 0; } T = 1.f; return; }
		}
		if (bProf && Pf < K && T > 3.5f) { Pf = K; UE_LOG(LogMazePlates, Display, TEXT("BIG PROFILE %s"), *Nm); P->ConsoleCommand(TEXT("r.ProfileGPU.ShowUI 0")); P->ConsoleCommand(TEXT("ProfileGPU")); }
		if (Done < K && T > 4.5f) { Done = K; Shot(L[K].Name); } if (T > 5.f) { ++K; T = 0.f; Sum = 0.; N = 0; } return;
	}
	if (S == 6)
	{
		// Stand between two rows and wait for it.
		static int32 Sh = 0; static float Was = 0.f; const float A = UE_TWO_PI / AMazePlates::Sectors * 5.5f, R = AMazePlates::R0 + AMazePlates::Step * 2.5f; const float Ck = Pl->Clock(1, 5);
		if (K == 0) { if (Ck > 16.f && Ck < 21.f) { P->SetViewTarget(C); C->SetActorHiddenInGame(false); C->SetActorLocation(FVector(R * FMath::Cos(A), R * FMath::Sin(A), 95.f), false, nullptr, ETeleportType::TeleportPhysics); P->SetControlRotation(FRotator(12.f, FMath::RadiansToDegrees(A) + 25.f, 0.f)); K = 1; T = 0.f; Sum = 0.; N = 0; } return; }
		if (Sh == 0 && Ck > 24.f) { Shot(TEXT("trap_0_open")); Sh = 1; } else if (Sh == 1 && Ck > 28.5f) { Shot(TEXT("trap_1_closing")); Sh = 2; } else if (Sh == 2 && Ck > 34.f) { Shot(TEXT("trap_2_gap")); Sh = 3; } else if (Sh == 3 && Ck > 42.f) { Shot(TEXT("trap_3_sealed")); Sh = 4; }
		else if (Sh == 4 && Ck > 44.f)
		{
			// Is there really no way out? Push a body at it in every direction.
			int32 Out = 0; FCollisionQueryParams Q; Q.AddIgnoredActor(C); const FVector O(R * FMath::Cos(A), R * FMath::Sin(A), 115.f); for (int32 I = 0; I < 720; ++I) { FHitResult H; const FVector D = FRotator(0.f, I * .5f, 0.f).Vector(); if (!W->SweepSingleByChannel(H, O, O + D * 7000.f, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(42.f, 90.f), Q)) { ++Out; } } UE_LOG(LogMazePlates, Display, TEXT("BIG sealed: %d of 720 ways out, moved %.0f"), Out, FVector::Dist2D(C->GetActorLocation(), O)); Sh = 5;
		}
		if (P->Screen == EMazeScreen::Won) { if (Was <= 0.f) { Was = T; } if (T > Was + 2.f && Sh == 5) { Shot(TEXT("trap_4_dead")); UE_LOG(LogMazePlates, Display, TEXT("BIG dead at %.1f, screen '%s'"), Ck, *AMazePack::Title(P).ToString()); Sh = 6; } if (T > Was + 3.5f) { Next(); } } else if (T > 75.f) { UE_LOG(LogMazePlates, Display, TEXT("BIG FAIL never died")); Next(); }
		return;
	}
	if (S == 7) { S = 8; UE_LOG(LogMazePlates, Display, TEXT("BIG DONE")); P->ConsoleCommand(TEXT("quit")); }
#endif
}
