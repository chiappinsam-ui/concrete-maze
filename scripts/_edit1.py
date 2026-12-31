#include "MazeGame.h"
#include "MazeActors.h"
#include "MazeAmbience.h"
#include "MazeBody.h"
#include "MazeNet.h"
#include "Net/UnrealNetwork.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "MazeMenu.h"
#include "MazeSettings.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "AudioDevice.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerStart.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "DynamicRHI.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Widgets/SWindow.h"
DEFINE_LOG_CATEGORY_STATIC(LogMaze, Log, All);

// ---------------------------------------------------------------- game mode
AMazeGameMode::AMazeGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = AMazeCharacter::StaticClass(); PlayerControllerClass = AMazePlayerController::StaticClass(); GameStateClass = AMazeGameState::StaticClass(); PlayerStateClass = AMazePlayerState::StaticClass();
}
AMazeGameState* AMazeGameMode::GS() const { return GetGameState<AMazeGameState>(); }
void AMazeGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& Id, FString& Error)
{
	Super::PreLogin(Options, Address, Id, Error); if (Error.IsEmpty() && GetNumPlayers() >= UMazeNet::MaxPlayers) { Error = TEXT("The game is full"); }
}
void AMazeGameMode::HandleStartingNewPlayer_Implementation(APlayerController* PC)
{
	Super::HandleStartingNewPlayer_Implementation(PC); PlaceForNow(PC);
}
void AMazeGameMode::Logout(AController* Exiting)
{
	if (const AMazePlayerState* PS = Exiting ? Exiting->GetPlayerState<AMazePlayerState>() : nullptr) { if (PS->bNamed && GetNetMode() != NM_Standalone && GS()) { GS()->Say(PS->GetPlayerName() + TEXT(" left")); } }
	Super::Logout(Exiting); GetWorldTimerManager().SetTimerForNextTick(this, &AMazeGameMode::CheckAllOut);
}
int32 AMazeGameMode::SlotOf(AMazePlayerState* PS)
{
	if (PS->Slot < 0)
	{
		TArray<bool> Used; Used.Init(false, 64); for (APlayerState* Q : GameState->PlayerArray) { const AMazePlayerState* M = Cast<AMazePlayerState>(Q); if (M && M != PS && Used.IsValidIndex(M->Slot)) { Used[M->Slot] = true; } }
		PS->Slot = FMath::Max(0, Used.Find(false));
	}
	return PS->Slot;
}
/** At the doors if a run is on, otherwise lined up in front of the menu camera. */
void AMazeGameMode::PlaceForNow(AController* Who) { if (GS() && GS()->bRunning) { PlaceAtStart(Who); } else { PlaceInLobby(Who); } }
void AMazeGameMode::Put(AController* Who, const FVector& Where, const FRotator& Look)
{
	AMazeCharacter* C = Who ? Cast<AMazeCharacter>(Who->GetPawn()) : nullptr; if (!C) { return; }
	C->UnCrouch(); C->GetCharacterMovement()->StopMovementImmediately(); Who->SetControlRotation(Look); C->SetActorLocationAndRotation(Where, FRotator(0.f, Look.Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics); C->FaceNow(); C->LastSafe = Where;
	APlayerController* PC = Cast<APlayerController>(Who); if (PC && !PC->IsLocalController()) { PC->ClientSetRotation(Look, true); }
	C->ForceNetUpdate();
}
void AMazeGameMode::PlaceAtStart(AController* Who)
{
	AMazePlayerState* PS = Who ? Who->GetPlayerState<AMazePlayerState>() : nullptr; const AActor* Start = UGameplayStatics::GetActorOfClass(this, APlayerStart::StaticClass()); if (!PS || !Start) { return; }
	static const float Side[] = { 0.f, 105.f, -105.f, 210.f, -210.f, 315.f, -315.f, 420.f }; const FRotator R = Start->GetActorRotation();
	Put(Who, Start->GetActorLocation() + FRotator(0.f, R.Yaw + 90.f, 0.f).Vector() * Side[SlotOf(PS) % 8], R);
}
void AMazeGameMode::PlaceInLobby(AController* Who)
{
	AMazePlayerState* PS = Who ? Who->GetPlayerState<AMazePlayerState>() : nullptr; if (!PS) { return; }
	if (!bHaveCam) { for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It) { if (It->ActorHasTag(TEXT("MenuCam"))) { bHaveCam = true; CamAt = It->GetActorLocation(); CamYaw = It->GetActorRotation().Yaw; } } }
	static const FVector2D Row[] = { { 620, 200 }, { 640, 70 }, { 640, 330 }, { 660, -60 }, { 790, 135 }, { 790, 270 }, { 800, 0 }, { 800, 410 } }; const FVector2D Q = Row[SlotOf(PS) % 8];
	const FVector P = CamAt + FRotator(0.f, CamYaw, 0.f).RotateVector(FVector(Q.X, Q.Y, 0.f)); Put(Who, FVector(P.X, P.Y, 95.f), FRotator(0.f, CamYaw + 180.f + 14.f, 0.f));
}
void AMazeGameMode::StartRun()
{
	StopRun(); AMazeGameState* G = GS(); NextShift = FirstShiftAt; NextAmbient = 14.f; ShiftState = 0.f; G->RunStart = G->Now(); G->RunTime = 0.f; G->Shifts = 0; ++G->RunId; G->bRunning = true; bAnyOut = false;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get(); if (!PC) { continue; }
		if (AMazePlayerState* PS = PC->GetPlayerState<AMazePlayerState>()) { PS->bOut = false; PS->OutTime = 0.f; }
		if (AMazeCharacter* C = Cast<AMazeCharacter>(PC->GetPawn())) { C->SetGone(false); }
		PlaceAtStart(PC);
	}
	for (AMazeMover* M : G->Movers) { if (M->Kind == EMazeMoverKind::Door) { M->Go(1.f, DoorOpenDelay + M->Delay); } }
	G->ForceNetUpdate();
}
void AMazeGameMode::StopRun() { ShiftState = 0.f; if (AMazeGameState* G = GS()) { G->bRunning = false; for (AMazeMover* M : G->Movers) { M->ResetMover(); } } }
void AMazeGameMode::ForceShift() { NextShift = GS()->RunTime; }
void AMazeGameMode::Tick(float Dt)
{
	Super::Tick(Dt); AMazeGameState* G = GS(); if (!G || !G->bRunning) { return; }
	const float RunTime = G->RunTime;
	if (RunTime >= NextShift)
	{
		ShiftState = 1.f - ShiftState; NextShift = RunTime + ShiftInterval; NextAmbient = FMath::Max(NextAmbient, RunTime + 20.f); ++G->Shifts; G->OnRep_Shifts(); G->ForceNetUpdate();
		for (AMazeMover* M : G->Movers) { if (M->Kind != EMazeMoverKind::Door && !M->bAmbient) { M->Go(ShiftState, 1.6f + M->Delay); } }
	}
	if (RunTime < NextAmbient) { return; }
	// Between the big shifts the maze keeps fidgeting around somebody, picked at random.
	NextAmbient = RunTime + AmbientEvery * FMath::FRandRange(.55f, 1.45f); TArray<const APawn*> Inside;
	for (TActorIterator<AMazeCharacter> It(GetWorld()); It; ++It) { if (!It->bGone) { Inside.Add(*It); } }
	if (!Inside.Num()) { return; }
	const FVector Near2 = Inside[FMath::RandRange(0, Inside.Num() - 1)]->GetActorLocation(); TArray<AMazeMover*> Close;
	for (AMazeMover* M : G->Movers) { if (M->bAmbient && !M->IsMoving()) { const float D = FVector::Dist2D(M->Kind == EMazeMoverKind::Sink ? M->LocA : M->GetActorLocation(), Near2); if (D > 500.f && D < 4200.f) { Close.Add(M); } } }
	for (int32 K = FMath::Min(Close.Num(), FMath::RandRange(1, 2)); K > 0; --K) { const int32 I = FMath::RandRange(0, Close.Num() - 1); Close[I]->Go(1.f - Close[I]->Target, K * .8f); Close.RemoveAtSwap(I); }
}
void AMazeGameMode::PlayerOut(AMazeCharacter* C)
{
	AMazeGameState* G = GS(); AMazePlayerState* PS = C ? C->GetPlayerState<AMazePlayerState>() : nullptr; if (!G || !G->bRunning || !PS || PS->bOut) { return; }
	PS->bOut = true; PS->OutTime = G->RunTime; PS->ForceNetUpdate(); bAnyOut = true;
	if (GetNetMode() == NM_Standalone) { G->bRunning = false; }
	else { G->Say(FString::Printf(TEXT("%s got out  %d:%02d"), *PS->GetPlayerName(), int32(PS->OutTime) / 60, int32(PS->OutTime) % 60)); C->SetGone(true); }
	if (AMazePlayerController* PC = Cast<AMazePlayerController>(C->GetController())) { if (PC->IsLocalController()) { PC->ShowOut(); } }
	CheckAllOut();
}
/** The run is over once nobody is left inside. */
void AMazeGameMode::CheckAllOut()
{
	AMazeGameState* G = GS(); if (!G || !G->bRunning || !bAnyOut) { return; }
	for (APlayerState* P : G->PlayerArray) { const AMazePlayerState* M = Cast<AMazePlayerState>(P); if (M && !M->IsInactive() && !M->bOut) { return; } }
	G->bRunning = false; G->ForceNetUpdate(); UE_LOG(LogMaze, Display, TEXT("everyone is out"));
}

// ---------------------------------------------------------------- character
AMazeCharacter::AMazeCharacter(const FObjectInitializer& Init) : Super(Init.SetDefaultSubobjectClass<UMazeMovement>(ACharacter::CharacterMovementComponentName))
{
	bAlwaysRelevant = true; SetNetUpdateFrequency(60.f); SetMinNetUpdateFrequency(20.f);
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(42.f, 90.f); GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);	// friends never block a corridor
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera")); Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(8.f, 0.f, Eye)); Camera->bUsePawnControlRotation = false;
	bUseControllerRotationYaw = true; bUseControllerRotationPitch = false;
	UCharacterMovementComponent* M = GetCharacterMovement();
	M->GetNavAgentPropertiesRef().bCanCrouch = true; M->SetCrouchedHalfHeight(60.f); M->bCanWalkOffLedgesWhenCrouching = true;
	M->MaxWalkSpeed = WalkSpeed; M->MaxWalkSpeedCrouched = CrouchSpeed; M->MaxAcceleration = 2600.f; M->BrakingDecelerationWalking = 2200.f; M->GroundFriction = 7.f;
	M->JumpZVelocity = 560.f; M->GravityScale = 1.f; SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; M->AirControl = .3f; M->MaxStepHeight = 20.f; M->SetWalkableFloorAngle(50.f);
	USkeletalMeshComponent* B = GetMesh(); Own = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Own")); Own->SetupAttachment(B);
	for (USkeletalMeshComponent* C : { B, Own.Get() }) { C->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones; C->SetGenerateOverlapEvents(false); C->bReceivesDecals = false; }
	// Limbs are solid to traces. The capsule does the walking.
	B->SetCollisionProfileName(TEXT("CharacterMesh")); B->SetCollisionEnabled(ECollisionEnabled::QueryOnly); B->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block); B->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	B->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -92.f), FRotator(0.f, 90.f, 0.f)); B->SetOwnerNoSee(true); B->bCastHiddenShadow = true; B->SetAnimInstanceClass(UMazeAnim::StaticClass());
	Own->SetOnlyOwnerSee(true); Own->SetCastShadow(false); Own->SetCollisionEnabled(ECollisionEnabled::NoCollision); Own->bUseBoundsFromLeaderPoseComponent = true;
}
UMazeAnim* AMazeCharacter::Anim() const { return Cast<UMazeAnim>(GetMesh()->GetAnimInstance()); }
void AMazeCharacter::SetBody(bool bF)
{
	if (bBodySet && bF == bFemaleNow) { return; }
	const TCHAR* T = bF ? TEXT("Female") : TEXT("Male"); auto Get = [T](const TCHAR* X) { return LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/Maze/Characters/%s/SK_Hazmat_%s%s.SK_Hazmat_%s%s"), T, T, X, T, X)); };
	USkeletalMesh* A = Get(TEXT("")); USkeletalMesh* F = Get(TEXT("_FP")); if (!A || !F) { UE_LOG(LogMaze, Warning, TEXT("missing hazmat body %s"), T); return; }
	bBodySet = true; bFemaleNow = bF; EyeStand = bF ? 70.f : 78.f; Own->SetLeaderPoseComponent(nullptr);
	GetMesh()->SetSkeletalMesh(A); GetMesh()->SetAnimInstanceClass(nullptr); GetMesh()->SetAnimInstanceClass(UMazeAnim::StaticClass()); Own->SetSkeletalMesh(F); Own->SetLeaderPoseComponent(GetMesh());
	if (UMazeAnim* I = Anim()) { I->SetBody(bF); }
}
void AMazeCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const { Super::GetLifetimeReplicatedProps(Out); DOREPLIFETIME(AMazeCharacter, bGone); }
void AMazeCharacter::SetGone(bool b) { bGone = b; OnRep_Gone(); ForceNetUpdate(); }
void AMazeCharacter::OnRep_Gone() { SetActorHiddenInGame(bGone); SetActorEnableCollision(!bGone); if (bGone) { GetCharacterMovement()->DisableMovement(); GetCharacterMovement()->StopMovementImmediately(); } else { GetCharacterMovement()->SetMovementMode(MOVE_Walking); } }
/** Your own body is heard up close, everybody else's from where they stand. */
void AMazeCharacter::Sound(const TCHAR* Name, float Vol, float Pitch)
{
	if (AMazeGameState* GM = GetWorld()->GetGameState<AMazeGameState>()) { if (IsLocallyControlled()) { GM->Play2D(Name, Vol, Pitch); } else if (!bGone) { GM->PlayAt(Name, GetActorLocation() - FVector(0.f, 0.f, 80.f), FMath::Min(Vol * 1.5f, 1.f), Pitch, 0); } }
}
void AMazeCharacter::TickBody(float Dt, bool bGround, float Speed)
{
	UMazeAnim* I = Anim(); if (!I) { return; }
	const bool bLocal = IsLocallyControlled(); if (FVector::DistSquared(GetActorLocation(), LastAt) > 400.f * 400.f) { FaceNow(); } LastAt = GetActorLocation();
	// Other players' jumps and landings.
	if (!bLocal) { const float Vz = GetVelocity().Z; if (!bGround) { FallVz = FMath::Min(FallVz, Vz); if (!bWasAir && Vz > 150.f) { Sound(OnGrass() ? TEXT("SW_Push_Grass") : TEXT("SW_Push_Concrete"), .5f, 1.f); } } else if (bWasAir) { const float Hard = FMath::GetMappedRangeValueClamped(FVector2f(250.f, 1100.f), FVector2f(.25f, 1.f), -FallVz); I->Land(Hard); if (FallVz < -120.f) { Sound(*FString::Printf(TEXT("SW_Touch_%s_%d"), OnGrass() ? TEXT("Grass") : TEXT("Concrete"), FMath::RandRange(1, 3)), .3f + .45f * Hard, 1.f); } FallVz = 0.f; } bWasAir = !bGround; }
	const float Yaw = GetActorRotation().Yaw; float Off = FMath::FindDeltaAngleDegrees(Yaw, BodyYaw);	// hips relative to where the player looks
	// Standing still the feet stay where they are until the hips have to follow, then step round.
	const bool bMove = Speed > 25.f || !bGround;
	if (bMove) { Off = FMath::FInterpTo(Off, 0.f, Dt, 11.f); bTurning = false; }
	else { if (FMath::Abs(Off) > 58.f) { bTurning = true; } if (bTurning) { Off = FMath::FInterpConstantTo(Off, 0.f, Dt, FMath::Max(150.f, FMath::Abs(Off) * 4.5f)); if (FMath::Abs(Off) < 2.f) { bTurning = false; } } Off = FMath::Clamp(Off, -85.f, 85.f); }
	BodyYaw = FRotator::NormalizeAxis(Yaw + Off); TurnA = FMath::FInterpTo(TurnA, bTurning ? 1.f : 0.f, Dt, 14.f);
	if (TurnA > .2f) { const float Was = TurnPhase; TurnPhase = FMath::Frac(TurnPhase + Dt * 1.75f); if ((Was < .5f && TurnPhase >= .5f) || TurnPhase < Was) { Footstep(.13f, 1.05f); } }
	// Feet: the cycle advances by ground covered, and each sound lands with its boot.
	if (bGround && Speed > 12.f)
	{
		const float Was = Phase; Phase = FMath::Frac(Phase + Speed * Dt / I->Stride()); const bool bFast = Speed > WalkSpeed + 40.f;
		if (Speed > 60.f && ((Was < .5f && Phase >= .5f) || Phase < Was)) { Footstep(bIsCrouched ? .16f : bFast ? .75f : FMath::GetMappedRangeValueClamped(FVector2f(80.f, 480.f), FVector2f(.18f, .45f), Speed), bFast ? 1.05f : 1.f); }
	}
	// A wall right beside a shoulder pulls that arm in.
	auto Side = [&](float S) { FHitResult H; FCollisionQueryParams Q(NAME_None, false, this); const FVector A = GetActorLocation() + FVector(0.f, 0.f, bIsCrouched ? -5.f : 25.f), R = GetActorRightVector() * S; return GetWorld()->LineTraceSingleByChannel(H, A, A + R * 72.f, ECC_Camera, Q) ? FMath::Clamp((72.f - H.Distance) / 26.f, 0.f, 1.f) : 0.f; };
	TuckR = FMath::FInterpTo(TuckR, Side(1.f), Dt, 9.f); TuckL = FMath::FInterpTo(TuckL, Side(-1.f), Dt, 9.f);
	const FVector V = FRotator(0.f, -Yaw, 0.f).RotateVector(GetVelocity()); FMazeMotion& M = I->M;
	M.Vel = FVector2D(V.X, V.Y); M.Phase = Phase; M.Turn = TurnA; M.TurnPhase = TurnPhase; M.Twist = -Off; M.Hips = Off; M.bGround = bGround; M.bCrouch = bIsCrouched; M.TuckL = TuckL; M.TuckR = TuckR; M.Inside = bLocal ? 1.f - ViewA : 0.f; Own->SetHiddenInGame(!bLocal || ViewA >= .4f); GetMesh()->SetOwnerNoSee(bLocal && ViewA < .4f);
	M.Pitch = FMath::FInterpTo(M.Pitch, bLocal ? (GetWorld()->GetFirstPlayerController()->GetViewTarget() == this ? FRotator::NormalizeAxis(GetControlRotation().Pitch) : 0.f) : FRotator::NormalizeAxis(GetBaseAimRotation().Pitch), Dt, 16.f);
	if (!bLocal) { return; }	// the engine places and smooths everyone else
	// Seen from inside, the neck sits just behind the camera however far the body leans.
	const FVector Neck = GetActorTransform().InverseTransformPosition(GetMesh()->GetBoneLocation(TEXT("neck_01"))) - FVector(Pull, 0.f, 0.f);
	Pull = FMath::FInterpTo(Pull, ViewA < .5f ? FMath::Clamp(1.f - float(Neck.X), -46.f, 14.f) : 0.f, Dt, 9.f);
	GetMesh()->SetRelativeLocationAndRotation(FVector(Pull, 0.f, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 2.f + StepSmooth), FRotator(0.f, 90.f, 0.f));
}
void AMazeCharacter::DoMove(const FVector2D& Axis, bool bSprint)
{
	bSprinting = bSprint && Axis.Y > .1f && !bIsCrouched;
	if (UMazeMovement* M = Cast<UMazeMovement>(GetCharacterMovement())) { M->bSprint = bSprinting; M->bHold = bJumpHeld; M->Walk = WalkSpeed; M->Fast = SprintSpeed; }
	const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
	const FVector2D A = Axis.SizeSquared() > 1.f ? Axis.GetSafeNormal() : Axis;
	AddMovementInput(Yaw.RotateVector(FVector::ForwardVector), A.Y); AddMovementInput(Yaw.RotateVector(FVector::RightVector), A.X);
	Roll = A.X;
}
void AMazeCharacter::OnStartCrouch(float H, float S) { Super::OnStartCrouch(H, S); Eye += S; }
void AMazeCharacter::OnEndCrouch(float H, float S) { Super::OnEndCrouch(H, S); Eye -= S; }
bool AMazeCharacter::OnGrass() const { const FVector L = GetActorLocation(); return FMath::Abs(L.X) < 1640.f && FMath::Abs(L.Y) < 1640.f && !(GetMovementBase() && Cast<AMazeMover>(GetMovementBase()->GetOwner())); }
void AMazeCharacter::Footstep(float Vol, float Pitch)
{
	StepIdx = (StepIdx + FMath::RandRange(1, 5)) % 6;	// never the same step twice running
	Sound(*FString::Printf(TEXT("SW_Step_%s_%d"), OnGrass() ? TEXT("Grass") : TEXT("Concrete"), StepIdx + 1), Vol * FMath::FRandRange(.8f, 1.f), Pitch * FMath::FRandRange(.94f, 1.06f));
}
void AMazeCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit); if (!IsLocallyControlled()) { return; }	// others are heard in TickBody
	const float Hard = FMath::GetMappedRangeValueClamped(FVector2f(250.f, 1100.f), FVector2f(.25f, 1.f), float(-GetVelocity().Z));
	DipVel -= 210.f * Hard; if (UMazeAnim* I = Anim()) { I->Land(Hard); }
	if (AMazeGameState* GM = GetWorld()->GetGameState<AMazeGameState>())
	{
		// Two boots on the ground, nothing more.
		GM->Play2D(*FString::Printf(TEXT("SW_Touch_%s_%d"), OnGrass() ? TEXT("Grass") : TEXT("Concrete"), FMath::RandRange(1, 3)), .3f + .45f * Hard, FMath::FRandRange(.95f, 1.05f));
		if (GM->Ambience && !OnGrass() && Hard > .5f) { for (int32 I = 0; I < 2; ++I) { GM->Ambience->Puff(GetActorLocation() - FVector(0, 0, 82), FVector(FMath::FRandRange(-90.f, 90.f), FMath::FRandRange(-90.f, 90.f), 10.f), 55.f, .22f * Hard); } }
	}
}
void AMazeCharacter::Tick(float Dt)
{
	Super::Tick(Dt);
	const UMazeSettings* S = UMazeSettings::Get(); if (!S) { return; }
	if (const AMazePlayerState* PS = GetPlayerState<AMazePlayerState>()) { SetBody(PS->bFemale); }
	const bool bGround = GetCharacterMovement()->IsMovingOnGround(); const float Speed = GetVelocity().Size2D();
	SafeTimer += Dt;
	if (HasAuthority() && SafeTimer > .3f && bGround && GetMovementBase() && !Cast<AMazeMover>(GetMovementBase()->GetOwner()) && GetActorLocation().Z > 20.f)
	{
		SafeTimer = 0.f; LastSafe = LastSafe.IsZero() ? GetActorLocation() : (FVector::Dist2D(LastSafe, GetActorLocation()) > 260.f ? GetActorLocation() - GetVelocity().GetSafeNormal2D() * 160.f : LastSafe);
	}
	if (!IsLocallyControlled()) { TickBody(Dt, bGround, Speed); return; }
	Eye = FMath::FInterpTo(Eye, bIsCrouched ? 44.f : EyeStand, Dt, 11.f);
	BobAmt = FMath::FInterpTo(BobAmt, bGround && S->bHeadBob ? FMath::Clamp(Speed / WalkSpeed, 0.f, 1.4f) : 0.f, Dt, 7.f);
	for (float Left = FMath::Min(Dt, .1f); Left > 0.f; Left -= .008f) { const float H = FMath::Min(Left, .008f); DipVel += (-Dip * 190.f - DipVel * 17.f) * H; Dip += DipVel * H; }	// small steps: one long frame must not fling the camera
	float Shake = 0.f; if (const AMazeGameState* GM = GetWorld()->GetGameState<AMazeGameState>()) { Shake = GM->Rumble; }
	// The world does the shaking. The camera only gets a hum through the feet.
	const float T = GetWorld()->GetTimeSeconds() * 23.f; const FVector Quake(0.f, 0.f, FMath::PerlinNoise1D(T) * .45f * Shake);
	// Glide over small height changes instead of popping up and down.
	const float FeetZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); if (bGround && bWasGround) { StepSmooth = FMath::Clamp(StepSmooth - (FeetZ - LastZ), -45.f, 45.f); } LastZ = FeetZ; bWasGround = bGround; StepSmooth = FMath::FInterpTo(StepSmooth, 0.f, Dt, 9.f);
	TickBody(Dt, bGround, Speed);
	// Head bob comes from the stride itself: lowest as the weight goes onto a boot, over to the side that carries it.
	const float Run = FMath::Clamp((Speed - WalkSpeed) / (SprintSpeed - WalkSpeed), 0.f, 1.f), Mid = FMath::Lerp(.107f, .084f, Run), Cy = 2.f * PI * (Phase - Mid);
	const float Up = -FMath::Cos(2.f * Cy) * (bIsCrouched ? .9f : FMath::Lerp(1.5f, 1.75f, Run)) * BobAmt, Across = FMath::Cos(Cy) * 1.05f * BobAmt;
	const FRotator R = GetControlRotation(); const float Pit = FRotator::NormalizeAxis(R.Pitch);
	// Bending the neck carries the eyes forward over the chest, so looking down shows the body and never the collar.
	const float Bow = FMath::SmoothStep(0.f, 1.f, FMath::Clamp((-Pit - 12.f) / 63.f, 0.f, 1.f)); const FVector Head = FVector(11.f + 18.f * Bow, Across, Eye + Up + Dip + StepSmooth - 2.f * Bow) + Quake; Lean = FMath::FInterpTo(Lean, Roll * .7f, Dt, 6.f);
	const FRotator Aim(Pit + (-FMath::Cos(2.f * Cy - .5f) * .16f) * BobAmt, FMath::Sin(Cy) * .10f * BobAmt, Lean + Across * .20f);
	// Third person: over the right shoulder, pulled in by whatever is behind.
	ViewA = FMath::FInterpConstantTo(ViewA, S->bThirdPerson ? 1.f : 0.f, Dt, 4.5f); const float VA = FMath::SmoothStep(0.f, 1.f, ViewA); FVector At = Head;
	if (VA > 0.f)
	{
		const FTransform Cap = GetCapsuleComponent()->GetComponentTransform(); const FVector Pivot(0.f, 0.f, Eye + 6.f + StepSmooth), Dir = FRotator(Pit, 0.f, 0.f).Vector(); FCollisionQueryParams Q(NAME_None, false, this); FHitResult H; const FCollisionShape Ball = FCollisionShape::MakeSphere(13.f);
		float Out = 44.f; if (GetWorld()->SweepSingleByChannel(H, Cap.TransformPosition(Pivot), Cap.TransformPosition(Pivot + FVector(0.f, Out, 0.f)), FQuat::Identity, ECC_Camera, Ball, Q)) { Out *= H.Time; }
		const FVector Sh = Pivot + FVector(0.f, Out, 0.f); const float Want = 310.f; const bool bHit = GetWorld()->SweepSingleByChannel(H, Cap.TransformPosition(Sh), Cap.TransformPosition(Sh - Dir * Want), FQuat::Identity, ECC_Camera, Ball, Q); const float Free = bHit ? Want * H.Time : Want;
		Arm = Free < Arm ? Free : FMath::FInterpTo(Arm, Free, Dt, 5.f); At = FMath::Lerp(Head, Sh - Dir * Arm + FVector(0.f, 0.f, Up * .5f), VA);
	}
	else { Arm = 0.f; }
	Camera->SetRelativeLocation(At); Camera->SetRelativeRotation(FMath::Lerp(Aim, FRotator(Pit, 0.f, Lean * .4f), VA));
	FovNow = FMath::FInterpTo(FovNow, S->FieldOfView + (bSprinting && Speed > WalkSpeed ? 6.f : 0.f), Dt, 7.f); Camera->SetFieldOfView(FovNow);
}

// ---------------------------------------------------------------- controller
AMazePlayerController::AMazePlayerController() { bAutoManageActiveCameraTarget = false; }
void AMazePlayerController::BeginPlay()
{
	Super::BeginPlay(); if (!IsLocalController()) { return; }
	bBot = FParse::Param(FCommandLine::Get(), TEXT("MazeBot"));
	bBotB = FParse::Param(FCommandLine::Get(), TEXT("MazeBotB")); bBot |= bBotB; bPerf = FParse::Param(FCommandLine::Get(), TEXT("MazePerf"));
	bBodyTest = FParse::Param(FCommandLine::Get(), TEXT("MazeBody")); if (bBodyTest) { bShouldPerformFullTickWhenPaused = true; FApp::SetUseFixedTimeStep(true); FApp::SetFixedDeltaTime(1. / 60.); }
	bSelfTest = FParse::Param(FCommandLine::Get(), TEXT("MazeSelfTest")); if (bSelfTest) { bShouldPerformFullTickWhenPaused = true; FApp::SetUnfocusedVolumeMultiplier(1.f); }
	UMazeSettings* S = UMazeSettings::Get();
	if (S)
	{
		if (!S->bFirstRunDone)
		{
			// First launch: measure this PC and pick sensible quality.
			S->RunHardwareBenchmark(); S->SetOverallScalabilityLevel(FMath::Clamp(S->GetViewDistanceQuality(), 0, 3)); S->bFirstRunDone = true; S->ApplySettings(false);
		}
		S->ApplyNonResolutionSettings();	// includes the saved upscaling choice
	}
	for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It) { if (It->ActorHasTag(TEXT("MenuCam"))) { MenuCam = *It; MenuRot = It->GetActorRotation(); MenuLoc = It->GetActorLocation(); } }
	if (UGameViewportClient* V = GetWorld()->GetGameViewport())
	{
		V->AddViewportWidgetContent(SAssignNew(Hud, SMazeHUD).PC(this), 5);
	}
	Hello(); ShowScreen(Lounge());
	if (PlayerCameraManager) { PlayerCameraManager->StartCameraFade(1.f, 0.f, 2.5f, FLinearColor::Black, false, false); }
}
void AMazePlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UGameViewportClient* V = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
	{
		if (Hud) { V->RemoveViewportWidgetContent(Hud.ToSharedRef()); } if (Menu) { V->RemoveViewportWidgetContent(Menu.ToSharedRef()); }
	}
	Hud.Reset(); Menu.Reset(); Super::EndPlay(Reason);
}
void AMazePlayerController::ShowScreen(EMazeScreen In)
{
	if (!IsLocalController()) { return; }
	Screen = In; bWatching = false; bPicking = false; UGameViewportClient* V = GetWorld()->GetGameViewport(); if (!V) { return; }
	if (Menu) { V->RemoveViewportWidgetContent(Menu.ToSharedRef()); Menu.Reset(); }
	if ((In == EMazeScreen::Main || In == EMazeScreen::Lobby) && MenuCam) { SetViewTarget(MenuCam); ShowOff(); }
	if (GetNetMode() == NM_Standalone) { SetPause(In == EMazeScreen::Pause || In == EMazeScreen::Won); }
	if (In == EMazeScreen::None) { SetShowMouseCursor(false); SetInputMode(FInputModeGameOnly()); FlushPressedKeys(); return; }
	V->AddViewportWidgetContent(SAssignNew(Menu, SMazeMenu).PC(this), 10);
	SetShowMouseCursor(true); FInputModeUIOnly Mode; Mode.SetWidgetToFocus(Menu); Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock); SetInputMode(Mode);
}
EMazeScreen AMazePlayerController::Lounge() const { return GetNetMode() == NM_Standalone ? EMazeScreen::Main : EMazeScreen::Lobby; }
AMazePlayerState* AMazePlayerController::Me() const { return GetPlayerState<AMazePlayerState>(); }
void AMazePlayerController::Hello() { if (const UMazeSettings* S = UMazeSettings::Get()) { ServerHello(S->PlayerName, S->bFemale); } }
bool AMazePlayerController::ServerHello_Validate(const FString& Name, bool bF) { return Name.Len() <= 64; }
void AMazePlayerController::ServerHello_Implementation(const FString& In, bool bF)
{
	AMazePlayerState* PS = Me(); if (!PS) { return; }
	PS->bFemale = bF; FString N; for (const TCHAR C : In.TrimStartAndEnd().Left(16)) { if (C >= 32) { N.AppendChar(C); } } if (N.IsEmpty()) { N = TEXT("Runner"); }
	// Two people with the same name get a number.
	const FString Base = N; for (int32 K = 2; K < 20; ++K) { bool bTaken = false; for (const APlayerState* Q : GetWorld()->GetGameState()->PlayerArray) { bTaken |= Q && Q != PS && Q->GetPlayerName().Equals(N, ESearchCase::IgnoreCase); } if (!bTaken) { break; } N = FString::Printf(TEXT("%s %d"), *Base, K); }
	const bool bNew = !PS->bNamed; PS->bNamed = true; PS->SetPlayerName(N); PS->ForceNetUpdate();
	if (bNew && GetNetMode() != NM_Standalone) { if (AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>()) { G->Say(N + TEXT(" joined")); } }
}
/** Only the host decides when a run starts. */
void AMazePlayerController::Play() { if (AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>()) { SetPause(false); GM->StartRun(); EnterRun(); } }
void AMazePlayerController::EnterRun()
{
	const AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>(); if (!G) { return; }
	const bool bFromMenu = (Screen == EMazeScreen::Main || Screen == EMazeScreen::Lobby) && MenuCam && G->RunTime < 1.5f; SeenRun = G->RunId; bSeenOut = false;
	bCrouchToggled = false; Falling = -1.f; ShowScreen(EMazeScreen::None);
	// From the menu: stay on the doors while the title splits, then drop into the player's eyes.
	if (bFromMenu) { Intro = 0.f; }
	else { Intro = -1.f; SetViewTarget(GetPawn()); if (PlayerCameraManager) { PlayerCameraManager->StartCameraFade(1.f, 0.f, 1.6f, FLinearColor::Black, false, false); } }
	HintLeft = bFromMenu ? 11.f : 7.f;
}
void AMazePlayerController::ShowOff()
{
	AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>(); if (GM && GM->GS() && !GM->GS()->bRunning) { GM->PlaceInLobby(this); }
	if (AMazeCharacter* C = Cast<AMazeCharacter>(GetPawn())) { C->SetBody(UMazeSettings::Get()->bFemale); }
}
void AMazePlayerController::ShowOut()
{
	const AMazePlayerState* PS = Me(); AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>(); if (!PS || !G || bSeenOut) { return; }
	bSeenOut = true; WonTime = PS->OutTime; Intro = -1.f; G->Play2D(TEXT("SW_Escaped"), 1.f); ShowScreen(EMazeScreen::Won); BotDone();
}
void AMazePlayerController::Watch() { ShowScreen(EMazeScreen::None); bWatching = true; WatchIdx = 0; }
/** Follow whoever is still inside. */
void AMazePlayerController::TickWatch(float Dt)
{
	TArray<AMazeCharacter*> In; for (TActorIterator<AMazeCharacter> It(GetWorld()); It; ++It) { if (!It->bGone && *It != GetPawn() && It->GetPlayerState()) { In.Add(*It); } } In.Sort([](const AMazeCharacter& A, const AMazeCharacter& B) { return A.GetPlayerState()->GetPlayerId() < B.GetPlayerState()->GetPlayerId(); });
	if (WasInputKeyJustPressed(EKeys::Escape) || !In.Num()) { ShowScreen(EMazeScreen::Won); return; }
	if (WasInputKeyJustPressed(EKeys::LeftMouseButton) || WasInputKeyJustPressed(EKeys::SpaceBar)) { ++WatchIdx; } AMazeCharacter* T = In[WatchIdx % In.Num()]; Watched = T->GetPlayerState()->GetPlayerName();
	if (!SpecCam) { SpecCam = GetWorld()->SpawnActor<ACameraActor>(); if (ACameraActor* A = Cast<ACameraActor>(SpecCam)) { A->GetCameraComponent()->bConstrainAspectRatio = false; } }
	float MX = 0.f, MY = 0.f; GetInputMouseDelta(MX, MY); const float K = 2.5f * UMazeSettings::Get()->MouseSensitivity; WatchRot.Yaw += MX * K; WatchRot.Pitch = FMath::Clamp(WatchRot.Pitch + MY * K, -70.f, 35.f);
	const FVector Eye = T->GetActorLocation() + FVector(0.f, 0.f, 65.f), Back = Eye - WatchRot.Vector() * 330.f; FHitResult H; FCollisionQueryParams Q(NAME_None, false, T); const bool bHit = GetWorld()->SweepSingleByChannel(H, Eye, Back, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(13.f), Q);
	SpecCam->SetActorLocationAndRotation(bHit ? H.Location : Back, WatchRot); if (GetViewTarget() != SpecCam) { SetViewTarget(SpecCam); }
}
/** Names over the heads of players you can actually see. */
void AMazePlayerController::TickTags()
{
	Tags.Reset(); if (GetNetMode() == NM_Standalone || (Screen != EMazeScreen::None && Screen != EMazeScreen::Lobby)) { return; }
	FVector Eye; FRotator R; GetPlayerViewPoint(Eye, R); const bool bLobby = Screen == EMazeScreen::Lobby;
	for (TActorIterator<AMazeCharacter> It(GetWorld()); It; ++It)
	{
		if (It->bGone || !It->GetPlayerState() || (!bLobby && It->IsLocallyControlled())) { continue; }
		const FVector P = It->GetActorLocation() + FVector(0.f, 0.f, It->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 22.f); const float D = FVector::Dist(P, Eye); if (D > 4500.f) { continue; }
		FHitResult H; FCollisionQueryParams Q(NAME_None, false, *It); Q.AddIgnoredActor(GetPawn()); if (!bLobby && GetWorld()->LineTraceSingleByChannel(H, Eye, P, ECC_Camera, Q)) { continue; }
		FTag T; if (ProjectWorldLocationToScreen(P, T.P, true)) { T.Name = It->GetPlayerState()->GetPlayerName(); T.A = FMath::GetMappedRangeValueClamped(FVector2f(2500.f, 4500.f), FVector2f(1.f, 0.f), D); Tags.Add(T); }
	}
}
void AMazePlayerController::Resume() { ShowScreen(EMazeScreen::None); }
void AMazePlayerController::ToMainMenu() { SetPause(false); if (AMazeGameState* GM = GetWorld()->GetGameState<AMazeGameState>()) { GM->StopRun(); } MsgLeft = HintLeft = 0.f; Intro = -1.f; ShowScreen(EMazeScreen::Main); }
void AMazePlayerController::Leave() { if (UMazeSettings* S = UMazeSettings::Get()) { S->SaveSettings(); } UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false); }
void AMazePlayerController::Message(const FString& Text, float Seconds) { Msg = Text; MsgLeft = Seconds; MsgAge = 0.f; }
void AMazePlayerController::Respawn()
{
	if (AMazeCharacter* C = Cast<AMazeCharacter>(GetPawn()))
	{
		C->GetCharacterMovement()->StopMovementImmediately(); C->SetActorLocation(C->LastSafe + FVector(0.f, 0.f, 12.f), false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (PlayerCameraManager) { PlayerCameraManager->StartCameraFade(1.f, 0.f, 1.f, FLinearColor::Black, false, false); }
}
void AMazePlayerController::PlayerTick(float Dt)
{
	Super::PlayerTick(Dt);
	if (bSelfTest) { SelfTest(Dt); }
	if (bBodyTest) { BodyTest(Dt); }
	MsgLeft = FMath::Max(0.f, MsgLeft - Dt); HintLeft = FMath::Max(0.f, HintLeft - Dt); MsgAge += Dt;
	if (Screen == EMazeScreen::Main && MenuCam)
	{
		if (const AMazeCharacter* Me = Cast<AMazeCharacter>(GetPawn())) { if (!Me->GetMesh()->GetSkeletalMeshAsset()) { ShowOff(); } }
		// Handheld drift, plus a lean toward the cursor so the scene has depth.
		MenuClock += Dt; float SX = .5f, SY = .5f; int32 VW = 1, VH = 1; GetViewportSize(VW, VH); FVector2D Cur;
		if (GEngine->GameViewport && GEngine->GameViewport->GetMousePosition(Cur)) { SX = FMath::Clamp(Cur.X / FMath::Max(VW, 1), 0., 1.); SY = FMath::Clamp(Cur.Y / FMath::Max(VH, 1), 0., 1.); }
		Look = FMath::Vector2DInterpTo(Look, FVector2D(SX - .5f, SY - .5f), Dt, 2.2f); const AMazeGameState* GM = GetWorld()->GetGameState<AMazeGameState>(); const float Q = GM ? GM->Rumble : 0.f, N = MenuClock * 17.f;
		// Choosing a character: step in and bring the head level with theirs.
		PickA = FMath::FInterpTo(PickA, bPicking ? 1.f : 0.f, Dt, 3.2f); const FRotator Face(-5.f, MenuRot.Yaw, 0.f); const FVector Close = MenuLoc + FRotator(0.f, MenuRot.Yaw, 0.f).RotateVector(FVector(300.f, 95.f, -28.f));
		MenuCam->SetActorLocationAndRotation(FMath::Lerp(MenuLoc, Close, PickA) + FVector(-Look.X * 70.f + FMath::Sin(MenuClock * .23f) * 14.f, 0.f, -Look.Y * 34.f + FMath::Sin(MenuClock * .31f) * 7.f) + FVector(FMath::PerlinNoise1D(N), 0.f, FMath::PerlinNoise1D(N + 50.f)) * 5.f * Q,
			FMath::Lerp(MenuRot, Face, PickA) + FRotator(-Look.Y * 4.f + FMath::Sin(MenuClock * .19f) * .5f + FMath::PerlinNoise1D(N + 9.f) * .5f * Q, Look.X * 7.f + FMath::Sin(MenuClock * .13f) * .9f, FMath::Sin(MenuClock * .11f) * .35f));
	}
	if (Intro >= 0.f)
	{
		const float Was = Intro; Intro += Dt;
		if (MenuCam) { const float P = FMath::InterpEaseIn(0.f, 1.f, FMath::Clamp(Intro / 4.6f, 0.f, 1.f), 2.f); const AMazeGameState* GM = GetWorld()->GetGameState<AMazeGameState>(); const float Q = GM ? GM->Rumble : 0.f, N = Intro * 17.f; MenuCam->SetActorLocation(FMath::Lerp(MenuCam->GetActorLocation(), MenuLoc + FVector(-60.f, 160.f, 0.f), P * Dt * 1.5f) + FVector(FMath::PerlinNoise1D(N), 0.f, FMath::PerlinNoise1D(N + 50.f)) * 1.6f * Q); }
		if (Was < 2.9f && Intro >= 2.9f) { SetViewTargetWithBlend(GetPawn(), 1.7f, VTBlend_EaseInOut, 2.2f); }
		if (Intro > 3.9f) { Intro = -1.f; } else { return; }
	}
	if (bBot) { Bot(Dt); }
	if (bPerf) { Perf(Dt); }
	if (Screen != EMazeScreen::None) { return; }
	if (WasInputKeyJustPressed(EKeys::V) || WasInputKeyJustPressed(EKeys::Gamepad_RightThumbstick)) { UMazeSettings* W = UMazeSettings::Get(); W->bThirdPerson = !W->bThirdPerson; W->SaveSettings(); }
	if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::Gamepad_Special_Right)) { ShowScreen(EMazeScreen::Pause); return; }
	AMazeCharacter* C = Cast<AMazeCharacter>(GetPawn()); const UMazeSettings* S = UMazeSettings::Get(); if (!C || !S) { return; }

	// Look
	float MX = 0.f, MY = 0.f; GetInputMouseDelta(MX, MY); if (bSelfTest || bBot || bPerf || bBodyTest) { MX = MY = 0.f; }
	auto Stick = [](float V) { return FMath::Abs(V) < .18f ? 0.f : V; };
	const float LX = MX * 2.5f + Stick(GetInputAnalogKeyState(EKeys::Gamepad_RightX)) * 170.f * Dt, LY = MY * 2.5f + Stick(GetInputAnalogKeyState(EKeys::Gamepad_RightY)) * 120.f * Dt;
	FRotator R = GetControlRotation(); R.Yaw += LX * S->MouseSensitivity; R.Pitch = FMath::Clamp(FRotator::NormalizeAxis(R.Pitch) + LY * S->MouseSensitivity * (S->bInvertY ? -1.f : 1.f), -88.f, 88.f); R.Roll = 0.f; SetControlRotation(R);

	// Walk, jump, crouch
	auto Down = [this](const FKey& K) { return IsInputKeyDown(K) ? 1.f : 0.f; };
	const FVector2D Axis(Down(EKeys::D) - Down(EKeys::A) + Stick(GetInputAnalogKeyState(EKeys::Gamepad_LeftX)), Down(EKeys::W) - Down(EKeys::S) + Stick(GetInputAnalogKeyState(EKeys::Gamepad_LeftY)));
	const bool bCtrl = IsInputKeyDown(EKeys::LeftControl) || IsInputKeyDown(EKeys::RightControl) || IsInputKeyDown(EKeys::Gamepad_FaceButton_Right);
	const bool bShift = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
	const bool bCtrlHit = WasInputKeyJustPressed(EKeys::LeftControl) || WasInputKeyJustPressed(EKeys::RightControl) || WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right);
	if (bCtrlHit) { bCrouchToggled = !bCrouchToggled; }
	C->bJumpHeld = bBotJump || bBot || IsInputKeyDown(EKeys::SpaceBar) || IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom);
	const bool bJump = WasInputKeyJustPressed(EKeys::SpaceBar) || WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom);
	if (bJump && S->bToggleCrouch && bCrouchToggled) { bCrouchToggled = false; }
	else if (bJump || bBotJump) { if (C->CanJump()) { if (AMazeGameState* GM = GetWorld()->GetGameState<AMazeGameState>()) { GM->Play2D(C->OnGrass() ? TEXT("SW_Push_Grass") : TEXT("SW_Push_Concrete"), .55f, FMath::FRandRange(.95f, 1.06f)); } } C->Jump(); }
	if (WasInputKeyJustReleased(EKeys::SpaceBar) || WasInputKeyJustReleased(EKeys::Gamepad_FaceButton_Bottom)) { C->StopJumping(); }
	const bool bWantCrouch = S->bToggleCrouch ? bCrouchToggled : bCtrl;
	if (bWantCrouch) { C->Crouch(); } else { C->UnCrouch(); }
	C->DoMove(bBot ? BotAxis : Axis, bShift || (bBot && BotPhase == 0) || IsInputKeyDown(EKeys::Gamepad_LeftThumbstick));

	// Falling into a pit: fade out, put them back on the last solid ground.
	if (C->GetActorLocation().Z < -850.f && Falling < 0.f) { Falling = .35f; if (AMazeGameState* GM = GetWorld()->GetGameState<AMazeGameState>()) { GM->Play2D(TEXT("SW_PitImpact"), .9f); } if (PlayerCameraManager) { PlayerCameraManager->StartCameraFade(0.f, 1.f, .3f, FLinearColor::Black, false, true); } }
	if (Falling >= 0.f) { Falling -= Dt; if (Falling < 0.f) { Respawn(); } }
}

// ---------------------------------------------------------------- automated check: run with -MazeSelfTest
void AMazePlayerController::TestKey(const FKey& Key, bool bDown)
{
	InputKey(FInputKeyEventArgs::CreateSimulated(Key, bDown ? IE_Pressed : IE_Released, bDown ? 1.f : 0.f));
}
void AMazePlayerController::SelfTest(float Dt)
{
#if !UE_BUILD_SHIPPING
	static const TCHAR* Dir = TEXT("SelfTest"); TestClock += Dt;
	AMazeCharacter* C = Cast<AMazeCharacter>(GetPawn()); AMazeGameState* GS = GetWorld()->GetGameState<AMazeGameState>(); AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>(); if (!C || !GS) { return; }
	auto Shot = [&](const TCHAR* N) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / Dir / FString(N) + TEXT(".png"), true, false); };
	auto Log = [&](const TCHAR* N, bool bOk, const FString& X) { UE_LOG(LogMaze, Display, TEXT("SELFTEST %s %s %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), N, *X); };
	auto Next = [&]() { ++TestStep; TestClock = 0.f; FpsSum = 0; FpsN = 0; };
	auto At = [&](float X, float Y, float Z, float Yaw, float Pitch) { C->GetCharacterMovement()->StopMovementImmediately(); C->SetActorLocation(FVector(X, Y, Z), false, nullptr, ETeleportType::TeleportPhysics); SetControlRotation(FRotator(Pitch, Yaw, 0.f)); };
	auto Click = [&](int32 Index)
	{
		TSharedPtr<SWindow> W = GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr; if (!W) { return; }
		if (!Menu) { return; } const FVector2D P = Menu->ButtonCentre(Index); FSlateApplication& App = FSlateApplication::Get();
		TSet<FKey> Held; App.ProcessMouseMoveEvent(FPointerEvent(0, P, P - FVector2D(2, 0), Held, EKeys::Invalid, 0, FModifierKeysState()));
		Held.Add(EKeys::LeftMouseButton); App.ProcessMouseButtonDownEvent(W->GetNativeWindow(), FPointerEvent(0, P, P, Held, EKeys::LeftMouseButton, 0, FModifierKeysState()));
		App.ProcessMouseButtonUpEvent(FPointerEvent(0, P, P, TSet<FKey>(), EKeys::LeftMouseButton, 0, FModifierKeysState()));
	};
	auto Quality = [&](int32 Q, bool bRT) { UMazeSettings* S = UMazeSettings::Get(); S->SetOverallScalabilityLevel(Q); S->bRayTracing = bRT; S->ApplyNonResolutionSettings(); };
	FpsSum += Dt; ++FpsN; const FVector L = C->GetActorLocation();
	#define STEP(N) (TestStep == N)
	if (STEP(-1)) { if (TestClock > 9.f) { UAudioMixerBlueprintLibrary::StartRecordingOutput(this, 150.f); UE_LOG(LogMaze, Display, TEXT("SELFTEST RECORDING focus=%d device=%d sounds=%d"), FApp::HasFocus(), GEngine->GetMainAudioDevice().IsValid(), GS->Snd(TEXT("SW_Wind_Loop")) != nullptr); Next(); TestStep = 90; } }
	else if (STEP(90)) { if (TestClock > 6.f) { TestStep = 0; TestClock = 0.f; FpsN = 0; } }
	else if (STEP(0)) { if (FpsN == 1) { Shot(TEXT("01_menu")); } if (TestClock > 1.5f) { Click(2); Next(); } }
	else if (STEP(1)) { if (TestClock > .7f) { Shot(TEXT("02_settings_graphics")); Next(); } }
	else if (STEP(2)) { if (TestClock > .7f) { if (Menu) { Menu->OpenSettings(2); } Next(); } }
	else if (STEP(3)) { if (TestClock > .7f) { Shot(TEXT("03_settings_controls")); Next(); } }
	else if (STEP(4)) { if (TestClock > .7f) { FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(EKeys::Escape, FModifierKeysState(), 0, false, 0, 0)); TestStep = 40; TestClock = 0.f; } }
	else if (STEP(40)) { if (TestClock > .5f) { Click(0); TestStep = 41; TestClock = 0.f; } }
	else if (STEP(41)) { if (TestClock > .3f) { Log(TEXT("click_play"), Screen == EMazeScreen::None && GS->bRunning, TEXT("")); if (Screen != EMazeScreen::None) { Play(); } TestStep = 5; TestClock = 0.f; } }
	else if (STEP(5)) { static bool bMid = false; if (!bMid && TestClock > 2.1f) { bMid = true; Shot(TEXT("04a_title_split")); } if (TestClock > 6.f) { Shot(TEXT("04_spawn")); Log(TEXT("spawn"), C->GetCharacterMovement()->IsMovingOnGround(), L.ToString()); TestA = L; TestKey(EKeys::W, true); Next(); } }
	else if (STEP(6)) { if (TestClock > 1.f) { TestKey(EKeys::W, false); Log(TEXT("walk"), FVector::Dist2D(L, TestA) > 300.f, FString::SanitizeFloat(FVector::Dist2D(L, TestA))); Next(); } }
	else if (STEP(7)) { if (TestClock > .6f) { TestA = C->GetActorLocation(); TestKey(EKeys::SpaceBar, true); Next(); } }
	else if (STEP(8)) { if (TestClock > .35f) { TestKey(EKeys::SpaceBar, false); Log(TEXT("jump"), L.Z - TestA.Z > 50.f, FString::SanitizeFloat(L.Z - TestA.Z)); Next(); } }
	else if (STEP(9)) { if (TestClock > 1.2f) { TestKey(EKeys::LeftControl, true); Next(); } }
	else if (STEP(10)) { if (TestClock > .5f) { Log(TEXT("crouch_ctrl"), C->bIsCrouched, TEXT("")); TestKey(EKeys::LeftControl, false); Next(); } }
	else if (STEP(11)) { if (TestClock > .5f) { Log(TEXT("stand"), !C->bIsCrouched, TEXT("")); TestKey(EKeys::LeftShift, true); Next(); } }
	else if (STEP(12)) { if (TestClock > .5f) { Log(TEXT("shift_not_crouch"), !C->bIsCrouched, TEXT("")); At(-1200.f, 700.f, 95.f, 0.f, 0.f); TestKey(EKeys::W, true); TestStep = 70; TestClock = 0.f; } }
	else if (STEP(70)) { if (TestClock > 1.f) { Log(TEXT("sprint_shift"), C->GetVelocity().Size2D() > 700.f, FString::SanitizeFloat(C->GetVelocity().Size2D())); TestKey(EKeys::W, false); TestKey(EKeys::LeftShift, false); TestStep = 13; TestClock = 0.f; } }
	else if (STEP(13)) { if (GS->RunTime > 9.f) { At(-340.f, -1420.f, 95.f, 83.f, 10.f); Next(); } }
	else if (STEP(14)) { if (TestClock > .8f) { Shot(TEXT("05_doors_opening")); Next(); } }
	else if (STEP(15)) { if (GS->RunTime > 17.f) { int32 Open = 0, N = 0; for (TActorIterator<AMazeMover> It(GetWorld()); It; ++It) { if (It->Kind == EMazeMoverKind::Door) { ++N; Open += It->Alpha > .99f; } } Log(TEXT("doors_open"), Open == N && N > 0, FString::Printf(TEXT("%d/%d"), Open, N)); if (const AMazeExit* E = Cast<AMazeExit>(UGameplayStatics::GetActorOfClass(this, AMazeExit::StaticClass()))) { if (E->Spots.Num() > 1) { At(E->Spots[1].X, E->Spots[1].Y, 95.f, E->Spots[1].Z, 6.f); } } Next(); } }
	else if (STEP(16)) { if (TestClock > 4.f) { Shot(TEXT("06_corridor")); Log(TEXT("fps_corridor"), true, FString::SanitizeFloat(FpsN / FpsSum)); Next(); } }
	else if (STEP(17)) { if (TestClock > .5f) { Quality(3, true); TestStep = 50; TestClock = 0.f; } }
	else if (TestStep >= 50 && TestStep < 58)
	{
		// Even steps settle, odd steps measure.
		static const TCHAR* Names[] = { TEXT("epic_raytraced"), TEXT("high"), TEXT("medium"), TEXT("low") };
		if (TestStep % 2 == 0) { if (TestClock > 4.f) { ++TestStep; TestClock = 0.f; FpsSum = 0; FpsN = 0; } }
		else if (TestClock > 3.f)
		{
			const int32 I = (TestStep - 50) / 2; Log(TEXT("fps"), true, FString::Printf(TEXT("%s %.0f"), Names[I], FpsN / FpsSum)); Shot(*FString::Printf(TEXT("q%d_%s"), I, Names[I]));
			TestStep = I < 3 ? TestStep + 1 : 58; TestClock = 0.f; FpsN = 0; if (I < 3) { TestStep = 60 + I; }
		}
	}
	else if (TestStep >= 60 && TestStep < 63) { if (FpsN > 5) { const int32 I = TestStep - 60; Quality(2 - I, false); TestStep = 52 + I * 2; TestClock = 0.f; } }
	else if (STEP(58)) { if (FpsN > 5) { Quality(3, false); GM->ForceShift(); TestStep = 18; TestClock = 0.f; FpsSum = 0; FpsN = 0; } }
	else if (STEP(18))
	{
		// Stand next to a swinging wall and watch it come round.
		static AMazeMover* Sw = nullptr; if (!Sw) { float Best = 1.e9f; for (TActorIterator<AMazeMover> It(GetWorld()); It; ++It) { if (It->Kind == EMazeMoverKind::Swing && !It->bAmbient && It->Delay < 3.f) { const float D = It->Pivot.Size2D(); if (D < Best) { Best = D; Sw = *It; } } } if (Sw) { const float Mid = (Sw->YawA + Sw->YawB) * .5f; const FVector P = Sw->Pivot + FRotator(0.f, Mid, 0.f).Vector() * 1230.f; At(P.X, P.Y, 95.f, Mid + 180.f, 9.f); } }
		static bool b1 = false, b2 = false; if (Sw && !b1 && Sw->Alpha > .3f) { b1 = true; Shot(TEXT("07a_swing")); UE_LOG(LogMaze, Display, TEXT("SELFTEST shake at player %.2f"), GS->Rumble); } static float Done = 0.f; static bool b4 = false; if (Sw && Sw->Alpha > .999f) { Done += Dt; } if (!b4 && Done > .3f) { b4 = true; Shot(TEXT("07d_slam")); } if (Sw && !b2 && Sw->Alpha > .8f) { b2 = true; Shot(TEXT("07b_swing")); }
		if (TestClock > 24.f)
		{
			int32 Ok = 0, N = 0; for (TActorIterator<AMazeMover> It(GetWorld()); It; ++It) { if (It->Kind != EMazeMoverKind::Door && !It->bAmbient) { ++N; Ok += It->Alpha > .99f; } }
			Log(TEXT("shift"), Ok == N && N > 0, FString::Printf(TEXT("%d/%d fps %.0f"), Ok, N, FpsN / FpsSum)); const FBox Bx = Sw->Body->Bounds.GetBox(); Log(TEXT("not_crushed"), !Bx.IsInside(L), L.ToString());
			// Stand right on a sunken wall and make it rise.
			AMazeMover* Sk = nullptr; for (TActorIterator<AMazeMover> It(GetWorld()); It; ++It) { if (It->Kind == EMazeMoverKind::Sink && It->GetActorLocation().Z < -100.f) { Sk = *It; break; } }
			if (Sk) { TestA = Sk->GetActorLocation(); At(TestA.X, TestA.Y, 95.f, Sk->GetActorRotation().Yaw, 0.f); Sk->Go(1.f - Sk->Target, 0.f); } TestStep = 21; TestClock = 0.f; FpsN = 0; FpsSum = 0;
		}
	}
	else if (STEP(21)) { static bool b3 = false; if (!b3 && TestClock > 6.f) { b3 = true; Shot(TEXT("07c_rise")); } if (TestClock > 11.f) { Log(TEXT("not_lifted"), L.Z < 120.f, L.ToString()); if (AActor* E = UGameplayStatics::GetActorOfClass(this, AMazeExit::StaticClass())) { const FVector P = E->GetActorLocation(); At(P.X, P.Y, 95.f, 0.f, 0.f); } Next(); } }
	else if (STEP(22)) { if (TestClock > .7f || Screen == EMazeScreen::Won) { Log(TEXT("exit"), Screen == EMazeScreen::Won, TEXT("")); Shot(TEXT("08_escaped")); Next(); } }
	else if (STEP(23)) { if (FpsN > 40) { ShowScreen(EMazeScreen::Pause); Next(); } }
	else if (STEP(24)) { if (FpsN > 30) { Shot(TEXT("09_pause")); Next(); } }
	else if (STEP(25)) { if (FpsN > 40) { Resume(); TestA = L; Log(TEXT("resume"), !IsPaused(), TEXT("")); Next(); } }
	else if (STEP(26)) { if (TestClock > .5f) { ToMainMenu(); Log(TEXT("main_menu"), Screen == EMazeScreen::Main && !GS->bRunning, TEXT("")); Next(); } }
	else if (STEP(27)) { if (TestClock > .6f) { Click(3); Next(); } }
	else if (STEP(28)) { if (TestClock > .6f) { Shot(TEXT("10_leave")); Next(); } }
	else if (STEP(29)) { if (TestClock > .6f) { UE_LOG(LogMaze, Display, TEXT("SELFTEST CLICKING LEAVE")); UAudioMixerBlueprintLibrary::StopRecordingOutputToAnyPath(this, EAudioRecordingExportType::WavFile, TEXT("mix"), FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SelfTest")) + TEXT("/")); TestStep = 91; TestClock = 0.f; } }
	else if (STEP(91)) { if (TestClock > 3.f) { Click(0); TestStep = 30; TestClock = 0.f; } }
	else if (STEP(30)) { if (TestClock > 2.f) { Log(TEXT("leave_click"), false, TEXT("still running")); Leave(); Next(); } }
	#undef STEP
#endif
}

// ---------------------------------------------------------------- bot: run with -MazeBot, plays the real route to the gate
void AMazePlayerController::BotDone() { if (bBot) { UE_LOG(LogMaze, Display, TEXT("BOT ESCAPED route %s in %.1f s"), bBotB ? TEXT("B") : TEXT("A"), WonTime); Leave(); } }
void AMazePlayerController::Bot(float Dt)
{
#if !UE_BUILD_SHIPPING
	TestClock += Dt; AMazeCharacter* C = Cast<AMazeCharacter>(GetPawn()); AMazeGameState* GS = GetWorld()->GetGameState<AMazeGameState>(); AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>(); AMazeExit* E = Cast<AMazeExit>(UGameplayStatics::GetActorOfClass(this, AMazeExit::StaticClass())); if (!C || !GS || !E) { return; }
	BotAxis = FVector2D::ZeroVector; bBotJump = false; const TArray<FVector>& Way = bBotB ? E->RouteB : E->Route;
	if (Screen == EMazeScreen::Main) { if (TestClock > 6.f) { GM->FirstShiftAt = bBotB ? .5f : 1.e6f; GM->ShiftInterval = 1.e6f; Play(); } return; }
	if (!Way.IsValidIndex(BotIdx) && BotIdx < 900) { BotIdx = 900; }
	const FVector L = C->GetActorLocation(); static float LastZ = 0.f; if (LastZ > -500.f && L.Z <= -500.f) { ++BotFalls; UE_LOG(LogMaze, Display, TEXT("BOT fell at waypoint %d phase %d"), BotIdx, BotPhase); BotPhase = 0; } LastZ = L.Z;
	auto Go = [&](const FVector& T, float Near) { const FVector D = (T - L).GetSafeNormal2D(); SetControlRotation(FMath::RInterpTo(GetControlRotation(), D.Rotation(), Dt, 14.f)); BotAxis.Y = 1.f; return FVector::Dist2D(T, L) < Near; };
	BotStuck += Dt; if (BotStuck > 45.f) { UE_LOG(LogMaze, Display, TEXT("BOT STUCK route %s waypoint %d at %s"), bBotB ? TEXT("B") : TEXT("A"), BotIdx, *L.ToString()); Leave(); BotStuck = -999.f; return; }
	if (GS->RunTime < (bBotB ? 26.f : 11.f)) { BotStuck = 0.f; return; }
	if (BotIdx >= 900) { Go(E->GetActorLocation(), 10.f); return; }
	const FVector W = Way[BotIdx], P(W.X, W.Y, 0.f);
	if (Go(P, 130.f)) { ++BotIdx; BotStuck = 0.f; }
#endif
}

// ---------------------------------------------------------------- frame time per place and per feature: run with -MazePerf
void AMazePlayerController::Perf(float Dt)
{
#if !UE_BUILD_SHIPPING
	struct FTry { const TCHAR* Name; const TCHAR* Off; const TCHAR* On; };
	static const FTry Tries[] = {
		{ TEXT("tsr 200 vs 100 history"), TEXT("r.TSR.History.ScreenPercentage 100"), TEXT("r.TSR.History.ScreenPercentage 200") }, { TEXT("tsr update quality"), TEXT("r.TSR.History.UpdateQuality 2"), TEXT("r.TSR.History.UpdateQuality 3") },
		{ TEXT("nanite 1 vs 1.5 px"), TEXT("r.Nanite.MaxPixelsPerEdge 1.5"), TEXT("r.Nanite.MaxPixelsPerEdge 1") }, { TEXT("shadow rays 8 vs 4"), TEXT("r.Shadow.Virtual.SMRT.RayCountDirectional 4"), TEXT("r.Shadow.Virtual.SMRT.RayCountDirectional 8") },
		{ TEXT("gi probes 16 vs 24"), TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor 24"), TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor 16") }, { TEXT("gi full integrate"), TEXT("r.Lumen.ScreenProbeGather.IntegrateDownsampleFactor 2"), TEXT("r.Lumen.ScreenProbeGather.IntegrateDownsampleFactor 1") },
		{ TEXT("fog grid 8 vs 12"), TEXT("r.VolumetricFog.GridPixelSize 12"), TEXT("r.VolumetricFog.GridPixelSize 8") }, { TEXT("bloom"), TEXT("r.BloomQuality 0"), TEXT("r.BloomQuality 5") }, { TEXT("motion blur"), TEXT("r.MotionBlurQuality 0"), TEXT("r.MotionBlurQuality 4") }, { TEXT("local exposure"), TEXT("r.LocalExposure 0"), TEXT("r.LocalExposure 1") },
		{ TEXT("77 to 100 res"), TEXT("r.ScreenPercentage 100"), TEXT("r.ScreenPercentage 77") }, { TEXT("77 to 67 res"), TEXT("r.ScreenPercentage 67"), TEXT("r.ScreenPercentage 77") } };
	auto Run = [this](const TCHAR* Cmd)
	{
		if (Cmd[0] != TEXT('@')) { ConsoleCommand(Cmd); return; }
		for (TActorIterator<AMazeInstances> It(GetWorld()); It; ++It) { const FString N = It->Instances->GetStaticMesh() ? It->Instances->GetStaticMesh()->GetName() : FString(); if (N.Contains(Cmd + 1) || (FString(Cmd + 1) == TEXT("Grass") && N.Contains(TEXT("Rubble")))) { It->Instances->SetVisibility(!It->Instances->IsVisible()); } }
	};
	TestClock += Dt; AMazeGameState* GS = GetWorld()->GetGameState<AMazeGameState>(); AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>(); const AMazeExit* E = Cast<AMazeExit>(UGameplayStatics::GetActorOfClass(this, AMazeExit::StaticClass())); ACharacter* C = Cast<ACharacter>(GetPawn()); if (!GS || !E || !C || !E->Spots.Num()) { return; }
	const double Gpu = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
	if (PerfStep == 0) { if (TestClock > 8.f) { GM->FirstShiftAt = 1.e6f; GM->AmbientEvery = 1.e6f; Play(); PerfStep = 1; TestClock = 0.f; } return; }
	if (PerfStep == 1) { if (TestClock > 13.f) { PerfStep = 2; TestClock = 0.f; PerfSpot = 0; const FVector S = E->Spots[0]; C->SetActorLocation(FVector(S.X, S.Y, 95.f), false, nullptr, ETeleportType::TeleportPhysics); SetControlRotation(FRotator(4.f, S.Z, 0.f)); } return; }
	const bool bPlaces = PerfStep == 2; const float Settle = 1.4f, Total = 3.2f;
	if (TestClock > Settle) { FpsSum += Dt; PerfGpu += Gpu; ++FpsN; PerfWorst = FMath::Max(PerfWorst, Dt * 1000.f); }
	if (TestClock < Total) { return; }
	const double Ms = FpsSum / FMath::Max(FpsN, 1) * 1000., GMs = PerfGpu / FMath::Max(FpsN, 1); FpsSum = 0; PerfGpu = 0; FpsN = 0; TestClock = 0.f;
	if (bPlaces)
	{
		UE_LOG(LogMaze, Display, TEXT("PERF place %d: %.1f fps  frame %.2f ms  gpu %.2f ms  worst %.1f ms"), PerfSpot, 1000. / Ms, Ms, GMs, PerfWorst); PerfWorst = 0.f;
		if (++PerfSpot < E->Spots.Num()) { const FVector S = E->Spots[PerfSpot]; C->SetActorLocation(FVector(S.X, S.Y, 95.f), false, nullptr, ETeleportType::TeleportPhysics); SetControlRotation(FRotator(4.f, S.Z, 0.f)); return; }
		PerfStep = 100; PerfSpot = 0; const FVector S = E->Spots[0]; C->SetActorLocation(FVector(S.X, S.Y, 95.f), false, nullptr, ETeleportType::TeleportPhysics); SetControlRotation(FRotator(4.f, S.Z, 0.f)); return;
	}
	const int32 I = (PerfStep - 101) / 2, NT = UE_ARRAY_COUNT(Tries);
	if (PerfStep == 100) { PerfBase = GMs; UE_LOG(LogMaze, Display, TEXT("PERF base at place %d: gpu %.2f ms"), PerfSpot, GMs); Run(Tries[0].Off); PerfStep = 101; return; }
	UE_LOG(LogMaze, Display, TEXT("PERF   %-20s costs %.2f ms"), Tries[I].Name, PerfBase - GMs); Run(Tries[I].On);
	if (I + 1 < NT) { Run(Tries[I + 1].Off); PerfStep += 2; return; }
	if (PerfSpot == 0 && E->Spots.Num() > 1) { PerfSpot = 1; PerfStep = 100; const FVector S = E->Spots[1]; C->SetActorLocation(FVector(S.X, S.Y, 95.f), false, nullptr, ETeleportType::TeleportPhysics); SetControlRotation(FRotator(4.f, S.Z, 0.f)); return; }
	UE_LOG(LogMaze, Display, TEXT("PERF DONE")); bPerf = false; Leave();
#endif
}

// ---------------------------------------------------------------- looks at both bodies from every side and measures the feet: run with -MazeBody
void AMazePlayerController::BodyTest(float Dt)
{
#if !UE_BUILD_SHIPPING
	struct FCase { const TCHAR* Name; TArray<FKey> Keys; bool bThird; float CamYaw; float Pitch; float Speed; };
	static const TArray<FCase> Cases = {
		{ TEXT("jog"), { EKeys::W }, true, 90.f, 0.f, 480.f }, { TEXT("sprint"), { EKeys::W, EKeys::LeftShift }, true, 90.f, 0.f, 760.f }, { TEXT("sprint_front"), { EKeys::W, EKeys::LeftShift }, true, 158.f, 0.f, 760.f }, { TEXT("crouch"), { EKeys::W, EKeys::LeftControl }, true, 90.f, 0.f, 230.f },
		{ TEXT("strafe_right"), { EKeys::D }, true, 150.f, 0.f, 480.f }, { TEXT("diagonal"), { EKeys::W, EKeys::A }, true, 150.f, 0.f, 480.f }, { TEXT("back"), { EKeys::S }, true, 90.f, 0.f, 480.f },
		{ TEXT("fp_idle_down"), {}, false, 0.f, -62.f, 0.f }, { TEXT("fp_jog_down"), { EKeys::W }, false, 0.f, -55.f, 480.f }, { TEXT("fp_sprint"), { EKeys::W, EKeys::LeftShift }, false, 0.f, -12.f, 760.f }, { TEXT("fp_crouch_down"), { EKeys::LeftControl }, false, 0.f, -50.f, 0.f }, { TEXT("tp_play"), { EKeys::W, EKeys::LeftShift }, true, 0.f, -6.f, 760.f }, { TEXT("jump"), { EKeys::W, EKeys::SpaceBar }, true, 90.f, 0.f, 480.f }, { TEXT("turn"), {}, true, 90.f, 0.f, 0.f } };
	static int32 Case = -1, Who = 0, Shots = 0; static AActor* Spy = nullptr; static double Fps = 0; static int32 FpsC = 0; static float Yaw0 = 0.f, YawSlide = 0.f; static FVector From; TestClock += Dt; AMazeCharacter* C = Cast<AMazeCharacter>(GetPawn()); AMazeGameState* GS = GetWorld()->GetGameState<AMazeGameState>(); AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>(); UMazeSettings* S = UMazeSettings::Get(); if (!C || !GS) { return; }
	auto Shot = [&](const FString& N) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("SelfTest/body_") + N + TEXT(".png"), true, false); };
	const TCHAR* W = Who ? TEXT("female") : TEXT("male");
	auto Begin = [&]() { static const FVector Lane(-1150.f, 700.f, 95.f); const FCase& K = Cases[Case]; From = Lane; if (FCString::Strcmp(K.Name, TEXT("back")) == 0) { From.X = 1000.f; } if (K.Keys.Num() && K.Keys[0] == EKeys::D) { From = FVector(0.f, -900.f, 95.f); } C->GetCharacterMovement()->StopMovementImmediately(); C->SetActorLocation(From, false, nullptr, ETeleportType::TeleportPhysics); SetControlRotation(FRotator(K.Pitch, 0.f, 0.f)); C->SetActorRotation(FRotator::ZeroRotator); C->FaceNow(); C->LastSafe = From; S->bThirdPerson = K.bThird; C->ViewA = K.bThird; for (const FKey& Q : K.Keys) { TestKey(Q, true); } TestClock = 0.f; Shots = 0; Plant.Reset(); SlideSum = 0; SlideN = 0; SlideMax = 0.f; HandMin = 1.e6f; HandMax = -1.e6f; };
	if (Case < 0)
	{
		if (Screen == EMazeScreen::Main) { if (TestClock > 7.f && Shots == 0) { Shots = 1; Shot(TEXT("menu_male")); } if (TestClock > 7.6f && Shots == 1) { Shots = 2; S->bFemale = true; ShowOff(); bPicking = true; } if (TestClock > 10.f && Shots == 2) { Shots = 3; Shot(TEXT("menu_female")); } if (TestClock > 10.6f) { S->bFemale = false; bPicking = false; GM->FirstShiftAt = 1.e6f; GM->AmbientEvery = 1.e6f; Play(); TestClock = 0.f; } return; }
		if (TestClock < 14.f) { return; }
		Spy = GetWorld()->SpawnActor<ACameraActor>(); if (ACameraActor* A = Cast<ACameraActor>(Spy)) { A->GetCameraComponent()->SetFieldOfView(50.f); A->GetCameraComponent()->bConstrainAspectRatio = false; } Case = 0; Begin();
		int32 Bodies = 0; if (const UPhysicsAsset* PA = C->GetMesh()->GetPhysicsAsset()) { Bodies = PA->SkeletalBodySetups.Num(); } UE_LOG(LogMaze, Display, TEXT("BODY %s collision bodies %d capsule %.0f x %.0f"), W, Bodies, C->GetCapsuleComponent()->GetScaledCapsuleRadius(), C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); return;
	}
	const FCase& K = Cases[Case]; const FVector L = C->GetActorLocation(); USkeletalMeshComponent* B = C->GetMesh(); Fps += Dt; ++FpsC;
	const bool bSpy = K.bThird && FCString::Strcmp(K.Name, TEXT("tp_play")) != 0; if (GetViewTarget() != (bSpy ? Spy : (AActor*)C)) { SetViewTarget(bSpy ? Spy : (AActor*)C); }
	if (bSpy) { const FVector D = FRotator(0.f, K.CamYaw, 0.f).Vector(), Aim = FVector(L.X, L.Y, 90.f) + C->GetVelocity() * FVector(Dt, Dt, 0.f); Spy->SetActorLocationAndRotation(Aim - D * 430.f + FVector(0.f, 0.f, 25.f), D.Rotation() + FRotator(-4.f, 0.f, 0.f)); }
	if (FCString::Strcmp(K.Name, TEXT("turn")) == 0) { SetControlRotation(FRotator(0.f, FMath::Min(TestClock * 120.f, 170.f), 0.f)); }
	// A sole within 1.5 cm of the ground is planted; it should not travel.
	if (TestClock > .75f && Dt > 0.f) { for (const TCHAR* F : { TEXT("ball_l"), TEXT("ball_r") }) { const FVector P = B->GetBoneLocation(F); const FVector G(P.X, P.Y, P.Z - (L.Z - C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 2.f)); FVector* O = Plant.Find(F); const float Rest = Who ? 3.6f : 3.9f; if (O && G.Z < Rest && O->Z < Rest && C->GetVelocity().Size2D() > 50.f) { const float V = FVector::Dist2D(*O, G) / Dt; SlideSum += V; ++SlideN; SlideMax = FMath::Max(SlideMax, V); } Plant.Add(F, G); } const float H = C->GetActorTransform().InverseTransformPosition(B->GetBoneLocation(TEXT("hand_r"))).X; HandMin = FMath::Min(HandMin, H); HandMax = FMath::Max(HandMax, H); }
	const float Wait = K.Keys.Num() > 1 && K.Keys[1] == EKeys::SpaceBar ? .16f : .95f; if (Shots < 4 && TestClock > Wait + Shots * .13f) { Shot(FString::Printf(TEXT("%s_%s_%d"), W, K.Name, Shots)); ++Shots; }
	if (TestClock > 1.75f)
	{
		UE_LOG(LogMaze, Display, TEXT("BODY %s %-15s speed %.0f stride %.0f slide avg %.0f max %.0f cm/s over %d hand travel %.0f cm fps %.0f"), W, K.Name, C->GetVelocity().Size2D(), C->Anim() ? C->Anim()->Stride() : 0.f, SlideN ? SlideSum / SlideN : 0., SlideMax, SlideN, HandMax - HandMin, FpsC / Fps); Fps = 0; FpsC = 0;
		for (const FKey& Q : K.Keys) { TestKey(Q, false); } if (++Case >= Cases.Num()) { Case = 0; if (++Who > 1) { UE_LOG(LogMaze, Display, TEXT("BODY DONE")); bBodyTest = false; S->LoadSettings(true); Leave(); return; } S->bFemale = true; C->SetBody(true); } Begin();
	}
#endif
}
