#include "MazeGame.h"
#include "MazeActors.h"
#include "MazeBuild.h"
#include "MazeAmbience.h"
#include "MazeBody.h"
#include "MazeHut.h"
#include "MazeJanitor.h"
#include "MazeNet.h"
#include "MazePlates.h"
#include "MazeSky.h"
#include "MazeTable.h"
#include "MazeVitals.h"
#include "Components/SpotLightComponent.h"
#include "Net/UnrealNetwork.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "MazeMenu.h"
#include "MazeSettings.h"
#include "MazeVoice.h"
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
void AMazeGameMode::BeginPlay()
{
	Super::BeginPlay();
#if !UE_BUILD_SHIPPING
	// The older automated checks are about the maze, not about surviving it.
	if (FString(FCommandLine::Get()).Contains(TEXT("-Maze")) && !FParse::Param(FCommandLine::Get(), TEXT("Janitor"))) { bJanitor = false; }
	FParse::Value(FCommandLine::Get(), TEXT("AtHour="), AMazeSky::ForceHour);
#endif
	if (AMazeHut* H = !AMazeTable::Planks() ? nullptr : GetWorld()->SpawnActor<AMazeHut>(FVector(-1060.f, -1060.f, 0.f), FRotator::ZeroRotator)) { if (GS()) { GS()->Hut = H; } }
	if (AMazeJanitor* J = GetWorld()->SpawnActor<AMazeJanitor>(FVector(0.f, 0.f, -3000.f), FRotator::ZeroRotator)) { if (GS()) { GS()->Janitor = J; } }
}
AMazeGameState* AMazeGameMode::GS() const { return GetGameState<AMazeGameState>(); }
void AMazeGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& Id, FString& Error)
{
	Super::PreLogin(Options, Address, Id, Error); int32 MaxNow = UMazeNet::MaxPlayers;
#if !UE_BUILD_SHIPPING
	FParse::Value(FCommandLine::Get(), TEXT("NetMax="), MaxNow);
#endif
	if (Error.IsEmpty() && GetNumPlayers() >= MaxNow) { Error = TEXT("The game is full"); }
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
		PS->Slot = FMath::Max(0, Used.Find(false)); PS->bFemale = PS->Slot % 2 == 1;	// one man, one woman, and so on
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
	StopRun(); AMazeGameState* G = GS(); NextShift = FirstShiftAt; NextAmbient = 14.f; ShiftState = 0.f; G->RunStart = G->Now(); G->RunTime = 0.f; G->Shifts = 0; ++G->RunId; G->bRunning = true; bAnyOut = bWarned = false; G->bSealed = false;
	for (APlayerState* P : G->PlayerArray) { if (AMazePlayerState* PS = Cast<AMazePlayerState>(P)) { PS->bOut = PS->bDead = false; PS->OutTime = 0.f; } }
	// Move everyone away from the exit before they become solid again, or they would escape on the spot.
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It) { if (APlayerController* PC = It->Get()) { PlaceAtStart(PC); if (AMazeCharacter* C = Cast<AMazeCharacter>(PC->GetPawn())) { C->SetGone(false); } } }
	for (AMazeMover* M : G->Movers) { if (M->Kind == EMazeMoverKind::Door && !(G->bSealed && M->Yard())) { M->Go(1.f, DoorOpenDelay + M->Delay); } }
	G->ForceNetUpdate();
}
void AMazeGameMode::StopRun() { ShiftState = 0.f; if (AMazeGameState* G = GS()) { G->bRunning = false; if (G->Janitor) { G->Janitor->PutAway(); } for (AMazeMover* M : G->Movers) { M->ResetMover(); } } }
bool AMazeGameMode::bTestDoors = false;
bool AMazeGameMode::DoorsNight() const { const AMazeGameState* G = GetGameState<AMazeGameState>(); if (!bDoorsShutAtNight || !G || !G->Sky || (AMazeSky::ForceHour >= 0.f && !bTestDoors)) { return false; } const float H = G->Sky->Hour; return H >= DoorsShut || H < DoorsOpen; }
/** Dusk shuts everybody in, or out. Nothing that hunts gets through until morning. */
void AMazeGameMode::NightDoors()
{
	AMazeGameState* G = GS(); if (!G->Sky || G->RunTime < 1.f) { return; } const bool bNight = DoorsNight(); const float H = G->Sky->Hour;
	if (!bNight && !bWarned && bDoorsShutAtNight && H >= DoorsWarn && H < DoorsShut && (AMazeSky::ForceHour < 0.f || bTestDoors)) { bWarned = true; G->DoorsSay(0); }
	if (bNight == G->bSealed) { return; } G->bSealed = bNight; if (!bNight) { bWarned = false; } G->DoorsSay(bNight ? 1 : 2); UE_LOG(LogMaze, Display, TEXT("field doors %s at %.1f o'clock, t=%.0f"), bNight ? TEXT("shut") : TEXT("open"), H, G->RunTime);
	for (AMazeMover* M : G->Movers) { if (M && M->Kind == EMazeMoverKind::Door && M->Yard()) { M->Go(bNight ? 0.f : 1.f, .6f); } }
}
void AMazeGameMode::ForceShift() { NextShift = GS()->RunTime; }
void AMazeGameMode::Tick(float Dt)
{
	Super::Tick(Dt); AMazeGameState* G = GS(); if (!G || !G->bRunning) { return; }
	const float RunTime = G->RunTime; NightDoors();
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
void AMazeGameMode::PlayerOut(AMazeCharacter* C, bool bDead)
{
	AMazeGameState* G = GS(); AMazePlayerState* PS = C ? C->GetPlayerState<AMazePlayerState>() : nullptr; if (!G || !G->bRunning || !PS || PS->bOut || (GetNetMode() != NM_Standalone && G->RunTime < 3.f) || (!bDead && C->Held())) { return; }
	PS->bOut = true; PS->bDead = bDead; PS->OutTime = G->RunTime; PS->ForceNetUpdate(); bAnyOut = true;
	if (GetNetMode() == NM_Standalone) { G->bRunning = false; }
	else { G->Say(FString::Printf(TEXT("%s %s  %d:%02d"), *PS->GetPlayerName(), bDead ? AMazePack::Fate(C->GetController()) : TEXT("got out"), int32(PS->OutTime) / 60, int32(PS->OutTime) % 60)); C->SetGone(true); }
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
	GetCapsuleComponent()->InitCapsuleSize(42.f, 90.f); GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore); GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);	// friends never block a corridor, a view, or the way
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
	Torch = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Torch")); Torch->SetupAttachment(B, TEXT("hand_r")); TorchOwn = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TorchOwn")); TorchOwn->SetupAttachment(Own, TEXT("hand_r")); TorchOwn->SetOnlyOwnerSee(true); TorchOwn->SetCastShadow(false);
	for (UStaticMeshComponent* C : { Torch.Get(), TorchOwn.Get() }) { C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetGenerateOverlapEvents(false); C->SetVisibility(false); C->bAffectDistanceFieldLighting = false; }
	Beam = CreateDefaultSubobject<USpotLightComponent>(TEXT("Beam")); Beam->SetupAttachment(GetCapsuleComponent()); Beam->SetIntensityUnits(ELightUnits::Candelas); Beam->SetIntensity(0.f); Beam->SetAttenuationRadius(4800.f); Beam->SetInnerConeAngle(2.f); Beam->SetOuterConeAngle(29.f); Beam->SetSourceRadius(1.8f); Beam->SetUseTemperature(true); Beam->SetTemperature(5600.f); Beam->SetVolumetricScatteringIntensity(.45f); Beam->SetVisibility(false);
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
	if (UMazeAnim* I = Anim())
	{
		I->SetBody(bF); UStaticMesh* T2 = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Maze/Props/SM_Flashlight.SM_Flashlight"));
		for (UStaticMeshComponent* C : { Torch.Get(), TorchOwn.Get() }) { C->SetStaticMesh(T2); C->SetRelativeTransform(I->Hand.Torch); }
	}
}
void AMazeCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const { Super::GetLifetimeReplicatedProps(OutLifetimeProps); DOREPLIFETIME(AMazeCharacter, bGone); DOREPLIFETIME_CONDITION(AMazeCharacter, bTorch, COND_SkipOwner); }
void AMazeCharacter::SetGone(bool b) { bGone = b; OnRep_Gone(); ForceNetUpdate(); }
void AMazeCharacter::OnRep_Gone() { SetActorHiddenInGame(bGone); SetActorEnableCollision(!bGone); if (bGone) { GetCharacterMovement()->DisableMovement(); GetCharacterMovement()->StopMovementImmediately(); } else { GetCharacterMovement()->SetMovementMode(MOVE_Walking); } }
void AMazeCharacter::ToggleTorch() { bTorch = !bTorch; OnRep_Torch(); if (!HasAuthority()) { ServerTorch(bTorch); } }
void AMazeCharacter::ServerTorch_Implementation(bool b) { if (bTorch != b) { bTorch = b; OnRep_Torch(); } }
void AMazeCharacter::OnRep_Torch() {}	// the thumb does the switching, in TickTorch
void AMazeCharacter::TickTorch(float Dt)
{
	// Bring the light up, press the button, and only then does it come on. Off is the same press, then the hand drops.
	if (bGone) { bTorchLit = false; TorchPress = 9.f; }
	const bool bLocal = IsLocallyControlled(), bOn = (bTorch || bTorchLit) && !bGone; TorchA = FMath::FInterpConstantTo(TorchA, bOn ? 1.f : 0.f, Dt, 5.5f);
	const float Pressed = TorchPress; if (TorchPress < .3f) { TorchPress += Dt; } else if (bTorch != bTorchLit && bOn && TorchA > .9f) { TorchPress = 0.f; }
	if (Pressed < .1f && TorchPress >= .1f && bTorch != bTorchLit) { bTorchLit = bTorch; Sound(bTorchLit ? TEXT("SW_Torch_On") : TEXT("SW_Torch_Off"), .5f, FMath::FRandRange(.97f, 1.03f)); }
	const float Button = TorchPress < .06f ? FMath::SmoothStep(0.f, .06f, TorchPress) : TorchPress < .1f ? FMath::Lerp(1.f, -1.f, FMath::SmoothStep(.06f, .1f, TorchPress)) : -1.f + FMath::SmoothStep(.15f, .3f, TorchPress);
	const float A = FMath::SmoothStep(0.f, 1.f, TorchA);
	const FRotator Look = bLocal ? FRotator(FRotator::NormalizeAxis(GetControlRotation().Pitch), GetControlRotation().Yaw, 0.f) : FRotator(FRotator::NormalizeAxis(GetBaseAimRotation().Pitch), GetActorRotation().Yaw, 0.f);
	if (!bLocal) { Eye = FMath::FInterpTo(Eye, bIsCrouched ? 44.f : EyeStand, Dt, 11.f); }
	const bool bInside = bLocal && ViewA < .4f; const FVector Head = bInside ? Camera->GetComponentLocation() : GetActorLocation() + FVector(0.f, 0.f, Eye) + GetActorForwardVector() * 11.f;
	// The fist is held up beside the head, at the right edge of the view, and turns with the eyes and follows them up and down, a little lazily.
	const FRotator Hold(Look.Pitch * .85f, Look.Yaw, 0.f); const FVector Rest = bInside ? (bFemaleNow ? FVector(23.f, 15.5f, -9.5f) : FVector(25.f, 17.f, -9.5f)) : FVector(8.f, 34.f, -15.f), Grip = Head + Hold.RotateVector(Rest);
	// A wall in front: the light comes back to the chest and turns across the body instead of going through the concrete.
	FHitResult Wall; FCollisionQueryParams WQ(NAME_None, false, this); const float Reach = Rest.X + 20.f; const FVector Side = Hold.RotateVector(FVector(0.f, Rest.Y * .6f, Rest.Z)); const bool bWall = GetWorld()->SweepSingleByChannel(Wall, Head + Side, Head + Side + Hold.RotateVector(FVector(Reach, 0.f, 0.f)), FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(5.f), WQ);
	TorchWall = FMath::FInterpTo(TorchWall, bWall ? FMath::Clamp((1.f - Wall.Time) * Reach / 26.f, 0.f, 1.f) : 0.f, Dt, bWall ? 16.f : 7.f);
	// Running, the fist rides with the stride: down as each boot lands, across to the side that carries the weight.
	const float Go = GetCharacterMovement()->IsMovingOnGround() && !bIsCrouched ? FMath::GetMappedRangeValueClamped(FVector2f(200.f, 720.f), FVector2f(0.f, 1.f), float(GetVelocity().Size2D())) : 0.f; TorchRun = FMath::FInterpTo(TorchRun, Go, Dt, 9.f);
	const float Cyc = 2.f * PI * (Phase - .02f), S1 = FMath::Sin(Cyc), C1 = FMath::Cos(Cyc), C2 = FMath::Cos(2.f * Cyc);
	const FVector Fist = Head + Hold.RotateVector(Rest + FVector(-2.f - 2.2f * C1, 1.1f * S1, -2.f - 1.5f * C2) * TorchRun + FVector(-12.f, 1.f, -2.f) * TorchWall);
	const FRotator Barrel(FMath::Clamp(Look.Pitch - 2.6f * C2 * TorchRun + 30.f * TorchWall, -88.f, 88.f), Look.Yaw + 2.f * S1 * TorchRun - 55.f * TorchWall, 0.f);
	if (UMazeAnim* I = Anim()) { const FTransform X = GetMesh()->GetComponentTransform(); I->M.Torch = A; I->M.Button = Button; I->M.Grip = X.InverseTransformPosition(Fist); I->M.Look = X.InverseTransformVectorNoScale(Barrel.Vector()); }
	const bool bShow = TorchA > .05f; if (Torch->IsVisible() != bShow) { Torch->SetVisibility(bShow); TorchOwn->SetVisibility(bShow); BeamRot = Look; } Torch->SetOwnerNoSee(bInside); TorchOwn->SetHiddenInGame(!bInside);
	const bool bLit = bTorchLit && TorchA > .6f; if (Beam->IsVisible() != bLit) { Beam->SetVisibility(bLit); } if (!bLit) { return; }
	BeamRot = FMath::RInterpTo(BeamRot, Look, Dt, bLocal ? 22.f : 12.f); FVector At = Fist + Barrel.Vector() * 19.4f; FHitResult H; FCollisionQueryParams Q(NAME_None, false, this); if (GetWorld()->LineTraceSingleByChannel(H, Head, At, ECC_Camera, Q)) { At = Head + (At - Head) * FMath::Max(H.Time - .25f, 0.f); }
	Beam->SetWorldLocationAndRotation(At, BeamRot);
	// Eyes adjust to a bright patch at arm's length. Ease the beam down as it closes on something so it never burns out to white.
	const float Gap = GetWorld()->LineTraceSingleByChannel(H, At, At + BeamRot.Vector() * 700.f, ECC_Visibility, Q) ? FMath::Max(H.Distance, 25.f) : 700.f; BeamPower = FMath::FInterpTo(BeamPower, 170.f * FMath::Clamp(FMath::Pow(Gap / 620.f, 1.45f), .02f, 1.f), Dt, 9.f); Beam->SetIntensity(BeamPower);
}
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
	Pull = FMath::FInterpTo(Pull, ViewA < .5f ? FMath::Clamp(-1.f - float(Neck.X), -48.f, 14.f) : 0.f, Dt, 16.f);
	GetMesh()->SetRelativeLocationAndRotation(FVector(Pull, 0.f, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 2.f + StepSmooth), FRotator(0.f, 90.f, 0.f));
}
bool AMazeCharacter::Held() const { const AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>(); return G && G->Janitor && G->Janitor->Holds(this); }
void AMazeCharacter::DoMove(const FVector2D& AxisIn, bool bSprint)
{
	const FVector2D Axis = Held() ? FVector2D::ZeroVector : AxisIn;
	bSprinting = bSprint && FMath::Abs(Axis.Y) > .1f && !bIsCrouched;
	if (UMazeMovement* M = Cast<UMazeMovement>(GetCharacterMovement())) { M->bSprint = bSprinting; M->bBack = Axis.Y < -.1f; M->bHold = bJumpHeld; M->Walk = WalkSpeed; M->Fast = SprintSpeed; M->Back = BackSpeed; M->FastBack = BackSprintSpeed; }
	const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
	const FVector2D A = Axis.SizeSquared() > 1.f ? Axis.GetSafeNormal() : Axis;
	AddMovementInput(Yaw.RotateVector(FVector::ForwardVector), A.Y); AddMovementInput(Yaw.RotateVector(FVector::RightVector), A.X);
	Roll = A.X;
}
void AMazeCharacter::OnStartCrouch(float H, float S) { Super::OnStartCrouch(H, S); Eye += S; }
void AMazeCharacter::OnEndCrouch(float H, float S) { Super::OnEndCrouch(H, S); Eye -= S; }
bool AMazeCharacter::OnGrass() const { const FVector L = GetActorLocation(); return FMath::Abs(L.X) < 25850.f && FMath::Abs(L.Y) < 25850.f && !(GetMovementBase() && (Cast<AMazeMover>(GetMovementBase()->GetOwner()) || Cast<AMazeHut>(GetMovementBase()->GetOwner()) || Cast<AMazeBuild>(GetMovementBase()->GetOwner()))); }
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
	TickTorch(Dt);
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
	// How far depends on how much of the view reaches past straight down, so a wide field of view gets the same treatment.
	const float Half = FMath::RadiansToDegrees(FMath::Atan(FMath::Tan(FMath::DegreesToRadians(FovNow * .5f)) * 9.f / 16.f)), Past = FMath::Clamp(-Pit + Half - 90.f, 0.f, 44.f), Bow = FMath::Clamp((-Pit - 20.f) / 40.f, 0.f, 1.f) * 2.f + FMath::Tan(FMath::DegreesToRadians(Past)) * 24.f;
	const FVector Head = FVector(FMath::Min((bFemaleNow ? 12.f : 14.f) + Bow * (1.f + .22f * FMath::Clamp(Speed / WalkSpeed, 0.f, 1.f)), 37.f), Across, Eye + Up + Dip + StepSmooth) + Quake;
	const FRotator Aim(Pit + (-FMath::Cos(2.f * Cy - .5f) * .16f) * BobAmt, FMath::Sin(Cy) * .10f * BobAmt, Lean + Across * .20f);
	// Third person: over the right shoulder, pulled in by whatever is behind.
	ViewA = FMath::FInterpConstantTo(ViewA, S->bThirdPerson && !Held() ? 1.f : 0.f, Dt, 4.5f); const float VA = FMath::SmoothStep(0.f, 1.f, ViewA); FVector At = Head;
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
	bSkyTest = FParse::Param(FCommandLine::Get(), TEXT("MazeSky")); if (bSkyTest) { bShouldPerformFullTickWhenPaused = true; }
	bNetTest = FParse::Value(FCommandLine::Get(), TEXT("MazeNet="), NetRole);
	bBodyTest = FParse::Param(FCommandLine::Get(), TEXT("MazeBody")); if (bBodyTest) { bShouldPerformFullTickWhenPaused = true; FApp::SetUseFixedTimeStep(true); FApp::SetFixedDeltaTime(1. / 60.); }
	bJanTest = FParse::Param(FCommandLine::Get(), TEXT("MazeJan")); bGripTest = FParse::Param(FCommandLine::Get(), TEXT("MazeGrip")); if (bJanTest || bGripTest) { bShouldPerformFullTickWhenPaused = true; }
	bHutTest = FParse::Param(FCommandLine::Get(), TEXT("MazeHut")); bVoiceTest = FParse::Param(FCommandLine::Get(), TEXT("MazeVoiceTest"));
	bSelfTest = FParse::Param(FCommandLine::Get(), TEXT("MazeSelfTest")); if (bSelfTest) { bShouldPerformFullTickWhenPaused = true; FApp::SetUnfocusedVolumeMultiplier(1.f); }
	UMazeSettings* S = UMazeSettings::Get();
	if (S)
	{
		if (!S->bFirstRunDone)
		{
			// First launch: measure this PC and pick sensible quality.
			S->RunHardwareBenchmark(); S->SetOverallScalabilityLevel(FMath::Clamp(S->GetViewDistanceQuality(), 0, 3)); S->bFirstRunDone = true; S->ApplySettings(false);
		}
		if (S->Tuned < 2 && !bSelfTest && !FParse::Param(FCommandLine::Get(), TEXT("MazeBig")))
		{
			// Epic costs about half what it used to. A card with this much memory was made for it, so an old low pick goes back up, once.
			FTextureMemoryStats Mem; RHIGetTextureMemoryStats(Mem); if (Mem.DedicatedVideoMemory > 11ll * 1024 * 1024 * 1024 && S->GetPreset() != 3) { S->SetOverallScalabilityLevel(3); S->RenderScale = 67.f; } S->Tuned = 2; S->ApplyNonResolutionSettings(); S->SaveSettings();	// what gets saved is what is in use, so apply first
		}
		S->ApplyNonResolutionSettings();	// includes the saved upscaling choice
	}
	for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It) { if (It->ActorHasTag(TEXT("MenuCam"))) { MenuCam = *It; MenuRot = It->GetActorRotation(); MenuLoc = It->GetActorLocation(); } }
	if (UGameViewportClient* V = GetWorld()->GetGameViewport())
	{
		V->AddViewportWidgetContent(SAssignNew(Hud, SMazeHUD).PC(this), 5);
	}
	if (bNetTest && S) { FParse::Value(FCommandLine::Get(), TEXT("NetName="), S->PlayerName); S->bFemale = FParse::Param(FCommandLine::Get(), TEXT("NetFemale")); }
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
	bMapping = bMapping && In == EMazeScreen::None; if (!bMapping) { if (AMazeHut* H = AMazeHut::Get(this)) { H->Ghost(-1, false); } } Screen = In; bWatching = false; bPicking = false; if (UMazeVoice* Vo = UMazeVoice::Get(this)) { Vo->bMenuKey = false; Vo->SetTest(false); } if (bFading && In != EMazeScreen::Won && PlayerCameraManager) { bFading = false; PlayerCameraManager->StopCameraFade(); } UGameViewportClient* V = GetWorld()->GetGameViewport(); if (!V) { return; }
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
	static const bool bPick = [] { const FString C = FCommandLine::Get(); return C.Contains(TEXT("-MazeBody")) || C.Contains(TEXT("-MazeGrip")) || C.Contains(TEXT("-NetFemale")); }(); if (bPick) { PS->bFemale = bF; }	// only the body tests choose, everybody else gets the next one
	FString N; for (const TCHAR C : In.TrimStartAndEnd().Left(16)) { if (C >= 32) { N.AppendChar(C); } } if (N.IsEmpty()) { N = TEXT("Runner"); }
	// Two people with the same name get a number.
	const FString Base = N; for (int32 K = 2; K < 20; ++K) { bool bTaken = false; for (const APlayerState* Q : GetWorld()->GetGameState()->PlayerArray) { bTaken |= Q && Q != PS && Q->GetPlayerName().Equals(N, ESearchCase::IgnoreCase); } if (!bTaken) { break; } N = FString::Printf(TEXT("%s %d"), *Base, K); }
	const bool bNew = !PS->bNamed; PS->bNamed = true; PS->SetPlayerName(N); PS->ForceNetUpdate();
	if (bNew && GetNetMode() != NM_Standalone) { if (AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>()) { G->Say(N + TEXT(" joined")); } }
}
/** The host passes a voice on to whoever could hear it. Everybody in the lobby, people nearby in the maze, and the ones who are out talk among themselves. */
void AMazePlayerController::ServerVoice_Implementation(const TArray<uint8>& Data)
{
	const AMazePlayerState* From = Me(); const AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>(); if (!From || !G || Data.Num() < 3 || Data.Num() > 700) { return; }
	const double Now = FPlatformTime::Seconds(); VoiceRoom = FMath::Min(50.f, VoiceRoom + float(Now - VoiceAt) * 32.f); VoiceAt = Now; if (VoiceRoom < 1.f) { return; } VoiceRoom -= 1.f;	// 25 a second is normal
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		AMazePlayerController* To = Cast<AMazePlayerController>(It->Get()); const AMazePlayerState* PS = To ? To->Me() : nullptr; if (!PS || To == this) { continue; }
		if (G->bRunning) { if (From->bOut && !PS->bOut) { continue; } if (!From->bOut && !PS->bOut && (!GetPawn() || !To->GetPawn() || FVector::DistSquared(GetPawn()->GetActorLocation(), To->GetPawn()->GetActorLocation()) > FMath::Square(UMazeVoice::Reach + 300.f))) { continue; } }
		To->ClientVoice(Me(), Data);
	}
}
void AMazePlayerController::ClientVoice_Implementation(AMazePlayerState* From, const TArray<uint8>& Data) { if (UMazeVoice* V = UMazeVoice::Get(this)) { V->Hear(From, Data); } }
/** Only the host decides when a run starts. */
void AMazePlayerController::Play() { if (AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>()) { SetPause(false); GM->StartRun(); EnterRun(); } }
void AMazePlayerController::EnterRun()
{
	const AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>(); if (!G) { return; }
	bMapping = false; const bool bFromMenu = (Screen == EMazeScreen::Main || Screen == EMazeScreen::Lobby) && MenuCam && G->RunTime < 1.5f; SeenRun = G->RunId; bSeenOut = false;
	bCrouchToggled = false; Falling = -1.f; ShowScreen(EMazeScreen::None);
	// From the menu: stay on the doors while the title splits, then drop into the player's eyes.
	if (bFromMenu) { Intro = 0.f; }
	else { Intro = -1.f; SetViewTarget(GetPawn()); if (PlayerCameraManager) { PlayerCameraManager->StartCameraFade(1.f, 0.f, 1.6f, FLinearColor::Black, false, false); } }
	HintLeft = bFromMenu ? 11.f : 7.f;
}
void AMazePlayerController::ShowOff()
{
	AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>(); if (GM && GM->GS() && !GM->GS()->bRunning) { GM->PlaceInLobby(this); }
	if (AMazeCharacter* C = Cast<AMazeCharacter>(GetPawn())) { C->SetBody(Me() && Me()->bFemale); }
}
void AMazePlayerController::ShowOut()
{
	const AMazePlayerState* PS = Me(); AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>(); if (!PS || !G || bSeenOut) { return; }
	bMapping = false; bSeenOut = true; WonTime = PS->OutTime; Intro = -1.f; if (!PS->bDead) { G->Play2D(TEXT("SW_Escaped"), 1.f); } ShowScreen(EMazeScreen::Won); BotDone();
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
		if (It->bGone || !It->GetPlayerState<AMazePlayerState>() || !It->GetPlayerState<AMazePlayerState>()->bNamed || (!bLobby && It->IsLocallyControlled())) { continue; }
		const FVector P = It->GetActorLocation() + FVector(0.f, 0.f, It->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 22.f); const float D = FVector::Dist(P, Eye); if (D > 4500.f) { continue; }
		FHitResult H; FCollisionQueryParams Q(NAME_None, false, *It); Q.AddIgnoredActor(GetPawn()); if (!bLobby && GetWorld()->LineTraceSingleByChannel(H, Eye, P, ECC_Camera, Q)) { continue; }
		FTag T; if (ProjectWorldLocationToScreen(P, T.P, true)) { T.Name = It->GetPlayerState()->GetPlayerName(); if (const UMazeVoice* Vo = UMazeVoice::Get(this)) { T.Talk = Vo->Talking(It->GetPlayerState<AMazePlayerState>()); } T.A = FMath::GetMappedRangeValueClamped(FVector2f(2500.f, 4500.f), FVector2f(1.f, 0.f), D); Tags.Add(T); }
	}
}
AMazeJanitor* AMazePlayerController::HeldBy() const { const AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>(); const AMazeCharacter* C = Cast<AMazeCharacter>(GetPawn()); return G && G->Janitor && C && G->Janitor->Holds(C) ? G->Janitor.Get() : nullptr; }
void AMazePlayerController::Resume() { ShowScreen(EMazeScreen::None); }
void AMazePlayerController::ToMainMenu()
{
	MsgLeft = HintLeft = 0.f; Intro = -1.f; if (GetNetMode() != NM_Standalone) { if (UMazeNet* N = UMazeNet::Get(this)) { N->Quit(); } return; }
	SetPause(false); if (AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>()) { GM->StopRun(); } ShowScreen(EMazeScreen::Main);
}
void AMazePlayerController::Leave() { if (UMazeSettings* S = UMazeSettings::Get()) { S->SaveSettings(); } UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false); }
void AMazePlayerController::Message(const FString& Text, float Seconds) { Msg = Text; MsgLeft = Seconds; MsgAge = 0.f; }
void AMazePlayerController::Respawn()
{
	ServerRespawn();
	if (PlayerCameraManager) { PlayerCameraManager->StartCameraFade(1.f, 0.f, 1.f, FLinearColor::Black, false, false); }
}
void AMazePlayerController::ServerRespawn_Implementation()
{
	AMazeCharacter* C = Cast<AMazeCharacter>(GetPawn()); if (!C || (C->GetActorLocation().Z > -700.f && GetNetMode() != NM_Standalone)) { return; }
	C->GetCharacterMovement()->StopMovementImmediately(); C->SetActorLocation(C->LastSafe + FVector(0.f, 0.f, 12.f), false, nullptr, ETeleportType::TeleportPhysics);
}
void AMazePlayerController::PlayerTick(float Dt)
{
	Super::PlayerTick(Dt);
	if (const AMazeGameState* G = GetWorld()->GetGameState<AMazeGameState>())
	{
		// The host's clock says when a run begins, including for somebody who turns up halfway through one.
		if (G->bRunning && G->RunId != SeenRun && GetPawn() && Me() && !Me()->bOut) { EnterRun(); }
		if (Me() && Me()->bOut && SeenRun == G->RunId && !bSeenOut) { ShowOut(); }
	}
	TickTags(); if (bNetTest) { NetTest(Dt); } if (bSkyTest) { SkyTest(Dt); }
	if ((Screen == EMazeScreen::Main || Screen == EMazeScreen::Lobby) && MenuCam && GetViewTarget() != MenuCam) { SetViewTarget(MenuCam); }
	if (bSelfTest) { SelfTest(Dt); }
	if (bBodyTest) { BodyTest(Dt); }
	if (bJanTest) { JanTest(Dt); }
	if (bGripTest) { GripTest(Dt); }
	if (bHutTest) { HutTest(Dt); }
	if (bVoiceTest) { VoiceTest(Dt); }
	MsgLeft = FMath::Max(0.f, MsgLeft - Dt); HintLeft = FMath::Max(0.f, HintLeft - Dt); MsgAge += Dt;
	if ((Screen == EMazeScreen::Main || Screen == EMazeScreen::Lobby) && MenuCam)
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
		const bool bFarOff = GetPawn() && FVector::Dist2D(GetPawn()->GetActorLocation(), MenuLoc) > 6000.f;	// too far to glide there: go through black
		if (bFarOff && Was < 2.3f && Intro >= 2.3f && PlayerCameraManager) { PlayerCameraManager->StartCameraFade(0.f, 1.f, .55f, FLinearColor::Black, false, true); }
		if (Was < 2.9f && Intro >= 2.9f && GetPawn()) { if (bFarOff) { SetViewTarget(GetPawn()); if (PlayerCameraManager) { PlayerCameraManager->StartCameraFade(1.f, 0.f, 1.6f, FLinearColor::Black); } } else { SetViewTargetWithBlend(GetPawn(), 1.7f, VTBlend_EaseInOut, 2.2f); } }
		if (Intro > 3.9f) { Intro = -1.f; } else { return; }
	}
	static const bool bStay = FParse::Param(FCommandLine::Get(), TEXT("NetMap")); if ((bBot || bNetTest) && !bStay) { Bot(Dt); }
	if (bPerf) { Perf(Dt); }
	if (Screen != EMazeScreen::None) { return; }
	if (bWatching) { TickWatch(Dt); return; }
	if (const AMazeJanitor* J = HeldBy())
	{
		// Nothing left to do but look at it.
		if (bMapping) { MapClose(); SetViewTarget(GetPawn()); }
		AMazeCharacter* V = Cast<AMazeCharacter>(GetPawn()); V->bJumpHeld = false; V->StopJumping(); V->DoMove(FVector2D::ZeroVector, false); Falling = -1.f; bCrouchToggled = false;
		const float N = GetWorld()->GetTimeSeconds() * 14.f, Q = .6f + 1.6f * FMath::Clamp((J->Since - .7f) * 2.f, 0.f, 1.f); FRotator To = (J->Face() - V->Camera->GetComponentLocation()).Rotation(); To.Pitch = FMath::Clamp(To.Pitch, -60.f, 60.f); FRotator Now2 = FMath::RInterpTo(GetControlRotation(), To, Dt, 15.f); Now2.Yaw += FMath::PerlinNoise1D(N) * Q; Now2.Pitch += FMath::PerlinNoise1D(N + 60.f) * Q; Now2.Roll = 0.f; SetControlRotation(Now2);
		if (J->Since > AMazeJanitor::KillTime - .42f && !bFading && PlayerCameraManager) { bFading = true; PlayerCameraManager->StartCameraFade(0.f, 1.f, .3f, FLinearColor(.02f, 0.f, 0.f), false, true); }
		return;
	}
	if (bMapping) { TickMap(Dt); return; }
	if (AMazeHand::Busy(this)) { return; }	// bent over the map in the twig hut, see MazeTable
	{ const AMazeHut* H = AMazeHut::Get(this); bNearMap = H && GetPawn() && H->Near(GetPawn()->GetActorLocation()); if (bNearMap && (WasInputKeyJustPressed(EKeys::E) || WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top))) { MapOpen(); return; } }
	if (WasInputKeyJustPressed(EKeys::F) || WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left)) { if (AMazeCharacter* T = Cast<AMazeCharacter>(GetPawn())) { T->ToggleTorch(); } }
	if (WasInputKeyJustPressed(EKeys::T) || WasInputKeyJustPressed(EKeys::Gamepad_RightThumbstick)) { UMazeSettings* W = UMazeSettings::Get(); W->bThirdPerson = !W->bThirdPerson; W->SaveSettings(); }
	if (WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::Gamepad_Special_Right)) { ShowScreen(EMazeScreen::Pause); return; }
	AMazeCharacter* C = Cast<AMazeCharacter>(GetPawn()); const UMazeSettings* S = UMazeSettings::Get(); if (!C || !S) { return; }

	// Look
	float MX = 0.f, MY = 0.f; GetInputMouseDelta(MX, MY); if (bSelfTest || bBot || bPerf || bBodyTest || bNetTest || bSkyTest || bJanTest || bGripTest || bHutTest) { MX = MY = 0.f; }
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
	C->bJumpHeld = bBotJump || bBot || bNetTest || IsInputKeyDown(EKeys::SpaceBar) || IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom);
	const bool bJump = WasInputKeyJustPressed(EKeys::SpaceBar) || WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom);
	if (bJump && S->bToggleCrouch && bCrouchToggled) { bCrouchToggled = false; }
	else if (bJump || bBotJump) { if (C->CanJump()) { if (AMazeGameState* GM = GetWorld()->GetGameState<AMazeGameState>()) { GM->Play2D(C->OnGrass() ? TEXT("SW_Push_Grass") : TEXT("SW_Push_Concrete"), .55f, FMath::FRandRange(.95f, 1.06f)); } } C->Jump(); }
	if (WasInputKeyJustReleased(EKeys::SpaceBar) || WasInputKeyJustReleased(EKeys::Gamepad_FaceButton_Bottom)) { C->StopJumping(); }
	const bool bWantCrouch = bNetCrouch || (S->bToggleCrouch ? bCrouchToggled : bCtrl);
	if (bWantCrouch) { C->Crouch(); } else { C->UnCrouch(); }
	const bool bAuto = bBot || bNetTest; C->DoMove(bAuto ? BotAxis : Axis, bShift || (bAuto && BotPhase == 0) || IsInputKeyDown(EKeys::Gamepad_LeftThumbstick));

	// Falling into a pit: fade out, put them back on the last solid ground.
	if (C->GetActorLocation().Z < -850.f && Falling < 0.f) { Falling = .35f; if (AMazeGameState* GM = GetWorld()->GetGameState<AMazeGameState>()) { GM->Play2D(TEXT("SW_PitImpact"), .9f); } if (PlayerCameraManager) { PlayerCameraManager->StartCameraFade(0.f, 1.f, .3f, FLinearColor::Black, false, true); } }
	if (Falling >= 0.f) { Falling -= Dt; if (Falling < 0.f) { Respawn(); } }
}

// ---------------------------------------------------------------- the map table
void AMazePlayerController::ServerMap_Implementation(int16 Edge, bool bOn) { AMazeHut* H = AMazeHut::Get(this); if (H && GetPawn() && H->Near(GetPawn()->GetActorLocation())) { H->Set(Edge, bOn); } }
void AMazePlayerController::ServerMapWipe_Implementation() { AMazeHut* H = AMazeHut::Get(this); if (H && GetPawn() && H->Near(GetPawn()->GetActorLocation())) { H->Wipe(); } }
void AMazePlayerController::MapOpen()
{
	if (bMapping || !AMazeHut::Get(this)) { return; } bMapping = true; MapZoom = MapZoomTo = 0.f; MapAt = MapTo = FVector2D::ZeroVector; MapLast = -1; MapBrush = -1; MapWipe = 0.f; bWiped = false; HintLeft = 0.f; if (AMazeCharacter* C = Cast<AMazeCharacter>(GetPawn())) { C->bJumpHeld = false; C->StopJumping(); C->DoMove(FVector2D::ZeroVector, false); }
	if (!SpecCam) { SpecCam = GetWorld()->SpawnActor<ACameraActor>(); if (ACameraActor* A = Cast<ACameraActor>(SpecCam)) { A->GetCameraComponent()->bConstrainAspectRatio = false; } }
	SetShowMouseCursor(true); FInputModeGameAndUI M; M.SetHideCursorDuringCapture(false); M.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock); SetInputMode(M); int32 W = 0, H = 0; GetViewportSize(W, H); SetMouseLocation(W / 2, H / 2); TickMap(0.f); SetViewTargetWithBlend(SpecCam, .45f, VTBlend_EaseInOut, 2.f);
}
void AMazePlayerController::MapClose()
{
	if (!bMapping) { return; } bMapping = false; if (AMazeHut* H = AMazeHut::Get(this)) { H->Ghost(-1, false); } if (Screen != EMazeScreen::None) { return; }
	SetShowMouseCursor(false); SetInputMode(FInputModeGameOnly()); FlushPressedKeys(); if (GetPawn()) { SetViewTargetWithBlend(GetPawn(), .35f, VTBlend_EaseInOut, 2.f); }
}
/** Where the mouse touches the board. */
bool AMazePlayerController::MapPoint(FVector& P) const
{
	const AMazeHut* H = AMazeHut::Get(this); FVector O, D; const bool b = MapCursor.X >= 0. ? DeprojectScreenPositionToWorld(float(MapCursor.X), float(MapCursor.Y), O, D) : DeprojectMousePositionToWorld(O, D); if (!H || !b || D.Z > -.01) { return false; }
	P = O + D * ((H->Board().Z + 1.5f - O.Z) / D.Z); return true;
}
void AMazePlayerController::MapStroke(int32 E, bool bOn) { AMazeHut* H = AMazeHut::Get(this); if (!H || E < 0 || H->Fixed(E) || H->Has(E) == bOn) { return; } H->Predict(E, bOn); ServerMap(int16(E), bOn); }
void AMazePlayerController::TickMap(float Dt)
{
	AMazeHut* H = AMazeHut::Get(this); AMazeCharacter* C = Cast<AMazeCharacter>(GetPawn()); if (!H || !C || !H->Near(C->GetActorLocation())) { MapClose(); return; } C->DoMove(FVector2D::ZeroVector, false);
	if (Dt > 0.f && (WasInputKeyJustPressed(EKeys::E) || WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right))) { MapClose(); return; }
	// The far end of the table is west, right is north, the way it looks to somebody coming in at the door.
	int32 VW = 16, VH = 9; GetViewportSize(VW, VH); const float Asp = FMath::Max(float(VW) / FMath::Max(VH, 1), .5f), TanV = FMath::Tan(FMath::DegreesToRadians(26.f)); const float Tall = 242.f; auto High = [Tall](float Z) { return Tall * FMath::Pow(.27f, Z); };
	FVector P; const bool bOver = MapPoint(P); const FVector B = H->Board();
	const float Wheel = (WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 1.f : 0.f) - (WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1.f : 0.f);
	if (Wheel != 0.f) { const float Was = High(MapZoomTo); MapZoomTo = FMath::Clamp(MapZoomTo + Wheel * .2f, 0.f, 1.f); if (bOver) { const FVector2D Q(P.X - B.X, P.Y - B.Y); MapTo = Q + (MapTo - Q) * (High(MapZoomTo) / Was); } }	// towards the mouse
	auto Down = [this](const FKey& K) { return IsInputKeyDown(K) ? 1.f : 0.f; }; MapTo += FVector2D(Down(EKeys::S) + Down(EKeys::Down) - Down(EKeys::W) - Down(EKeys::Up), Down(EKeys::A) + Down(EKeys::Left) - Down(EKeys::D) - Down(EKeys::Right)) * High(MapZoomTo) * .8f * Dt;
	const float Room = AMazeHut::Half * 1.09f, SeeX = High(MapZoomTo) * TanV, SeeY = SeeX * Asp; MapTo.X = FMath::Clamp(MapTo.X, -FMath::Max(0.f, Room - SeeX), FMath::Max(0.f, Room - SeeX)); MapTo.Y = FMath::Clamp(MapTo.Y, -FMath::Max(0.f, Room - SeeY), FMath::Max(0.f, Room - SeeY));
	MapZoom = Dt > 0.f ? FMath::FInterpTo(MapZoom, MapZoomTo, Dt, 11.f) : MapZoomTo; MapAt = Dt > 0.f ? FMath::Vector2DInterpTo(MapAt, MapTo, Dt, 11.f) : MapTo;
	SpecCam->SetActorLocationAndRotation(B + FVector(MapAt.X + 7.f * (1.f - MapZoom), MapAt.Y, High(MapZoom)), FRotationMatrix::MakeFromXZ(FVector(0.f, 0.f, -1.f), FVector(-1.f, 0.f, 0.f)).Rotator()); if (ACameraActor* A = Cast<ACameraActor>(SpecCam)) { A->GetCameraComponent()->SetFieldOfView(FMath::RadiansToDegrees(2.f * FMath::Atan(TanV * Asp))); }
	// Left puts a wall up, right takes it down, and either can be dragged along.
	float Clear = 0.f; const int32 E = bOver ? H->Nearest(P, Clear) : -1; const bool bL = IsInputKeyDown(EKeys::LeftMouseButton), bR = IsInputKeyDown(EKeys::RightMouseButton);
	if (!bL && !bR) { MapBrush = -1; MapLast = -1; } else if (MapBrush < 0) { MapBrush = bL ? 1 : 0; MapStroke(E, MapBrush > 0); MapLast = E; } else if (E != MapLast && Clear > .35f) { MapStroke(E, MapBrush > 0); MapLast = E; }
	H->Ghost(E, MapBrush < 0 && E >= 0 && !H->Has(E));
	if (IsInputKeyDown(EKeys::R)) { MapWipe += Dt; if (MapWipe > 1.f && !bWiped) { bWiped = true; ServerMapWipe(); } } else { MapWipe = 0.f; bWiped = false; }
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
	else if (STEP(15)) { if (GS->RunTime > 17.f) { int32 Open = 0, N = 0; for (TActorIterator<AMazeMover> It(GetWorld()); It; ++It) { if (It->Kind == EMazeMoverKind::Door) { ++N; Open += It->Alpha > .99f; } } Log(TEXT("doors_open"), Open == N && N > 0, FString::Printf(TEXT("%d/%d"), Open, N)); if (const AMazeExit* E = AMazeExit::Main(this)) { if (E->Spots.Num() > 1) { At(E->Spots[1].X, E->Spots[1].Y, 95.f, E->Spots[1].Z, 6.f); } } Next(); } }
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
static FVector Stand(const UObject* Ctx, double X, double Y, float Up) { const FVector P(X, Y, 0.); return FVector(X, Y, AMazeFloor::At(Ctx, P) + Up); }
void AMazePlayerController::BotDone() { if (bBot) { UE_LOG(LogMaze, Display, TEXT("BOT %s route %s in %.1f s"), Me() && Me()->bDead ? TEXT("CAUGHT") : TEXT("ESCAPED"), bBotB ? TEXT("B") : TEXT("A"), WonTime); Leave(); } }
void AMazePlayerController::Bot(float Dt)
{
#if !UE_BUILD_SHIPPING
	TestClock += Dt; AMazeCharacter* C = Cast<AMazeCharacter>(GetPawn()); AMazeGameState* GS = GetWorld()->GetGameState<AMazeGameState>(); AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>(); AMazeExit* E = AMazeExit::Main(this); if (!C || !GS || !E) { return; }
	BotAxis = FVector2D::ZeroVector; bBotJump = false; static const bool bHills = FParse::Param(FCommandLine::Get(), TEXT("Hills")); static TArray<FVector> Hills; static int32 HillBad = 0; static double HillT = 0., HillAir = 0., HillFar = 0.;
	if (bHills && !Hills.Num()) { bool bBack = false; for (float Y = 24000.f; Y > -24100.f; Y -= 4000.f, bBack = !bBack) { for (float X = -24000.f; X < 24100.f; X += 2400.f) { Hills.Add(FVector(bBack ? -X : X, -Y, 0.f)); } } }
	const TArray<FVector>& Way = bHills ? Hills : bBotB || bNetTest ? E->RouteB : E->Route;
	if (bNetTest && (Screen != EMazeScreen::None || bWatching)) { return; }
	if (Screen == EMazeScreen::Main) { if (TestClock > 6.f) { GM->FirstShiftAt = bBotB ? .5f : 1.e6f; GM->ShiftInterval = 1.e6f; Play(); } return; }
	if (bHills && !Way.IsValidIndex(BotIdx)) { UE_LOG(LogMaze, Display, TEXT("HILLS DONE %d bad spots, %.0f s, %.0f m, in the air %.1f%%"), HillBad, HillT, HillFar / 100., 100. * HillAir / FMath::Max(HillT, 1.)); Leave(); BotIdx = 0; BotStuck = -1.e6f; return; }
	if (!Way.IsValidIndex(BotIdx) && BotIdx < 900) { BotIdx = 900; }
	const FVector L = C->GetActorLocation(); static float LastZ = 0.f; if (LastZ > -500.f && L.Z <= -500.f) { ++BotFalls; UE_LOG(LogMaze, Display, TEXT("BOT fell at waypoint %d phase %d"), BotIdx, BotPhase); BotPhase = 0; } LastZ = L.Z;
	auto Go = [&](const FVector& T, float Near) { const FVector D = (T - L).GetSafeNormal2D(); SetControlRotation(FMath::RInterpTo(GetControlRotation(), D.Rotation(), Dt, 14.f)); BotAxis.Y = 1.f; return FVector::Dist2D(T, L) < Near; };
	BotStuck += Dt; if (BotStuck > 45.f) { UE_LOG(LogMaze, Display, TEXT("BOT STUCK route %s waypoint %d at %s"), bBotB ? TEXT("B") : TEXT("A"), BotIdx, *L.ToString()); Leave(); BotStuck = -999.f; return; }
	static float NetDelay = 0.f; if (bNetTest) { FParse::Value(FCommandLine::Get(), TEXT("NetDelay="), NetDelay); const float Q = FMath::Fmod(GS->RunTime, 9.f); bNetCrouch = Q > 6.f && Q < 7.f; bBotJump = Q > 2.f && Q < 2.05f; }
	const float Hold = bNetTest ? 28.f + NetDelay : bBotB ? 26.f : 11.f; if (bNetTest && NetSeen != GS->RunId) { NetSeen = GS->RunId; BotIdx = 1; BotStuck = 0.f; }
	if (GS->RunTime < Hold) { BotStuck = 0.f; return; }
	if (bHills)
	{
		// Up hill and down dale: run at the next post, step round what is in the way, and say where that did not work.
		static FVector Old = L; static float Slow = 0.f, Side = 0.f, Way2 = 1.f; const float Sp = FVector::Dist2D(L, Old) / FMath::Max(Dt, .001f); HillFar += FMath::Min(FVector::Dist2D(L, Old), 200.); Old = L; HillT += Dt; HillAir += C->GetCharacterMovement()->IsFalling() ? Dt : 0.f;
		const float G = AMazeFloor::At(this, L), Feet = L.Z - C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); if (Feet < G - 60.f) { ++HillBad; UE_LOG(LogMaze, Display, TEXT("HILLS FAIL under the ground at %s ground %.0f"), *L.ToString(), G); C->SetActorLocation(FVector(L.X, L.Y, G + 200.f), false, nullptr, ETeleportType::TeleportPhysics); }
		if (Go(FVector(Way[BotIdx].X, Way[BotIdx].Y, 0.f), 260.f)) { ++BotIdx; BotStuck = 0.f; if (!Way.IsValidIndex(BotIdx)) { return; } }
		Slow = Sp < 120.f ? Slow + Dt : 0.f; if (Slow > .35f && Side <= 0.f) { Side = 1.3f; Way2 = -Way2; } if (Side > 0.f) { Side -= Dt; BotAxis = FVector2D(Way2, Side > .65f ? -.5f : .7f); bBotJump = Side > .9f; }
		if (BotStuck > 20.f) { ++HillBad; UE_LOG(LogMaze, Display, TEXT("HILLS FAIL stuck at %s on the way to %.0f %.0f"), *L.ToString(), Way[BotIdx].X, Way[BotIdx].Y); BotStuck = 0.f; const FVector N = Way[BotIdx]; C->SetActorLocation(FVector(N.X, N.Y, AMazeFloor::At(this, N) + 200.f), false, nullptr, ETeleportType::TeleportPhysics); ++BotIdx; }
		return;
	}
	if (BotIdx >= 900) { Go(E->GetActorLocation(), 10.f); return; }
	const FVector W = Way[BotIdx], P(W.X, W.Y, 0.f);
	// Never walk in between plates that are about to shut.
	if (const AMazePlates* Pl = AMazePlates::Get(this)) { int32 A, B; if (!AMazePlates::Between(L, A, B)) { const FVector Q = Way.IsValidIndex(BotIdx + 1) ? FVector(Way[BotIdx + 1].X, Way[BotIdx + 1].Y, 0.f) : P; if ((AMazePlates::Between(P, A, B) && !Pl->Good(P, 9.f)) || (FVector::Dist2D(P, L) < 300.f && !Pl->Good(Q, 9.f))) { BotStuck = 0.f; return; } } }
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
	TestClock += Dt; AMazeGameState* GS = GetWorld()->GetGameState<AMazeGameState>(); AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>(); const AMazeExit* E = AMazeExit::Main(this); ACharacter* C = Cast<ACharacter>(GetPawn()); if (!GS || !E || !C || !E->Spots.Num()) { return; }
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
		{ TEXT("strafe_right"), { EKeys::D }, true, 150.f, 0.f, 480.f }, { TEXT("diagonal"), { EKeys::W, EKeys::A }, true, 150.f, 0.f, 480.f }, { TEXT("back"), { EKeys::S }, true, 90.f, 0.f, 260.f }, { TEXT("back_sprint"), { EKeys::S, EKeys::LeftShift }, true, 90.f, 0.f, 380.f },
		{ TEXT("fp_idle_down"), {}, false, 0.f, -62.f, 0.f }, { TEXT("fp_jog_down"), { EKeys::W }, false, 0.f, -55.f, 480.f }, { TEXT("fp_sprint"), { EKeys::W, EKeys::LeftShift }, false, 0.f, -12.f, 760.f }, { TEXT("fp_sprint_level"), { EKeys::W, EKeys::LeftShift }, false, 0.f, 0.f, 760.f }, { TEXT("fp_torch_sprint"), { EKeys::W, EKeys::LeftShift }, false, 0.f, -4.f, 760.f }, { TEXT("fp_run35"), { EKeys::W, EKeys::LeftShift }, false, 0.f, -35.f, 760.f }, { TEXT("fp_torch_press"), {}, false, 0.f, -4.f, 0.f }, { TEXT("fp_torch_wall"), { EKeys::W }, false, 0.f, -4.f, 0.f }, { TEXT("fp_straight_down"), {}, false, 0.f, -88.f, 0.f }, { TEXT("fp_sprint_down"), { EKeys::W, EKeys::LeftShift }, false, 0.f, -88.f, 760.f }, { TEXT("fp_run70"), { EKeys::W, EKeys::LeftShift }, false, 0.f, -70.f, 760.f }, { TEXT("fp_jog88"), { EKeys::W }, false, 0.f, -88.f, 480.f }, { TEXT("fp_back88"), { EKeys::S }, false, 0.f, -88.f, 480.f }, { TEXT("fp_crouch_down"), { EKeys::W, EKeys::LeftControl }, false, 0.f, -86.f, 230.f }, { TEXT("tp_play"), { EKeys::W, EKeys::LeftShift }, true, 0.f, -6.f, 760.f }, { TEXT("jump"), { EKeys::W, EKeys::SpaceBar }, true, 90.f, 0.f, 480.f }, { TEXT("turn"), {}, true, 90.f, 0.f, 0.f } };
	static int32 Case = -1, Who = 0, Shots = 0; static AActor* Spy = nullptr; static double Fps = 0; static int32 FpsC = 0; static float Yaw0 = 0.f, YawSlide = 0.f; static FVector From; TestClock += Dt; AMazeCharacter* C = Cast<AMazeCharacter>(GetPawn()); AMazeGameState* GS = GetWorld()->GetGameState<AMazeGameState>(); AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>(); UMazeSettings* S = UMazeSettings::Get(); if (!C || !GS) { return; }
	auto Shot = [&](const FString& N) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("SelfTest/body_") + N + TEXT(".png"), true, false); };
	const TCHAR* W = Who ? TEXT("female") : TEXT("male");
	auto Begin = [&]() { static const FVector Lane(-1150.f, 700.f, 95.f); const FCase& K = Cases[Case]; From = Lane; if (FCString::Strncmp(K.Name, TEXT("back"), 4) == 0) { From.X = 1000.f; } if (FCString::Strcmp(K.Name, TEXT("fp_torch_wall")) == 0) { From.X = 1400.f; } if (K.Keys.Num() && K.Keys[0] == EKeys::D) { From = FVector(0.f, -900.f, 95.f); } C->GetCharacterMovement()->StopMovementImmediately(); C->SetActorLocation(From, false, nullptr, ETeleportType::TeleportPhysics); SetControlRotation(FRotator(K.Pitch, 0.f, 0.f)); C->SetActorRotation(FRotator::ZeroRotator); C->FaceNow(); C->LastSafe = From; if (C->bTorch != (FCString::Strstr(K.Name, TEXT("torch")) != nullptr)) { C->ToggleTorch(); } S->bThirdPerson = K.bThird; C->ViewA = K.bThird; for (const FKey& Q : K.Keys) { TestKey(Q, true); } TestClock = 0.f; Shots = 0; Plant.Reset(); SlideSum = 0; SlideN = 0; SlideMax = 0.f; HandMin = 1.e6f; HandMax = -1.e6f; };
	if (Case < 0)
	{
		if (Screen == EMazeScreen::Main) { if (TestClock > 7.f && Shots == 0) { Shots = 1; Shot(TEXT("menu_male")); } if (TestClock > 7.6f && Shots == 1) { Shots = 2; S->bFemale = true; Hello(); bPicking = true; } if (TestClock > 10.f && Shots == 2) { Shots = 3; Shot(TEXT("menu_female")); } if (TestClock > 10.6f) { S->bFemale = false; Hello(); bPicking = false; GM->FirstShiftAt = 1.e6f; GM->AmbientEvery = 1.e6f; Play(); TestClock = 0.f; } return; }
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
	static float ArmNear = 999.f; if (!K.bThird && TestClock > .75f) { const FVector E = C->Camera->GetComponentLocation(); for (const TCHAR* S2 : { TEXT("l"), TEXT("r") }) { const FVector H = C->Own->GetBoneLocation(*FString::Printf(TEXT("hand_%s"), S2)), F = C->Own->GetBoneLocation(*FString::Printf(TEXT("fingers_02_%s"), S2)), A = C->Own->GetBoneLocation(*FString::Printf(TEXT("lowerarm_%s"), S2)); ArmNear = FMath::Min3(ArmNear, float(FMath::PointDistToSegment(E, A, H)), float(FMath::PointDistToSegment(E, H, F + (F - H) * .5f))); } }
	const float Wait = K.Keys.Num() > 1 && K.Keys[1] == EKeys::SpaceBar ? .16f : FCString::Strcmp(K.Name, TEXT("fp_torch_press")) == 0 ? .14f : .95f; if (Shots < 4 && TestClock > Wait + Shots * (Wait < .15f ? .07f : .13f)) { Shot(FString::Printf(TEXT("%s_%s_%d"), W, K.Name, Shots)); ++Shots; }
	if (TestClock > 1.75f)
	{
		UE_LOG(LogMaze, Display, TEXT("BODY %s %-15s speed %.0f stride %.0f slide avg %.0f max %.0f cm/s over %d hand travel %.0f cm fps %.0f arm to eye %.0f cm"), W, K.Name, C->GetVelocity().Size2D(), C->Anim() ? C->Anim()->Stride() : 0.f, SlideN ? SlideSum / SlideN : 0., SlideMax, SlideN, HandMax - HandMin, FpsC / Fps, ArmNear); ArmNear = 999.f; Fps = 0; FpsC = 0;
		for (const FKey& Q : K.Keys) { TestKey(Q, false); } if (++Case >= Cases.Num()) { Case = 0; if (++Who > 1) { UE_LOG(LogMaze, Display, TEXT("BODY DONE")); bBodyTest = false; S->LoadSettings(true); Leave(); return; } S->bFemale = true; Hello(); } Begin();
	}
#endif
}

// ---------------------------------------------------------------- one scripted player per copy of the game: run with -MazeNet=host / join / find / late
void AMazePlayerController::NetTest(float Dt)
{
#if !UE_BUILD_SHIPPING
	static float Age = 0.f; static int32 Stage = 0; static double NextLog = 0.; static int32 Runs = 0, ShotN = 0; Age += Dt; UMazeNet* N = UMazeNet::Get(this); AMazeGameState* GS = GetWorld()->GetGameState<AMazeGameState>(); if (!N || !GS) { return; }
	auto Shot = [&](const TCHAR* X) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("SelfTest/net_") + NetRole + TEXT("_") + X + TEXT(".png"), true, false); };
	auto Say = [&](const FString& X) { UE_LOG(LogMaze, Display, TEXT("NETTEST %s %s"), *NetRole, *X); };
	int32 Want = 2, WantRuns = 1; float QuitAt = 0.f; FString Lag; FParse::Value(FCommandLine::Get(), TEXT("NetWant="), Want); FParse::Value(FCommandLine::Get(), TEXT("NetRuns="), WantRuns); FParse::Value(FCommandLine::Get(), TEXT("NetQuitAt="), QuitAt); FParse::Value(FCommandLine::Get(), TEXT("NetLag="), Lag);
	const ENetMode NM = GetNetMode(); if (GS->bRunning && GS->RunTime > 9.f) { if (AMazeCharacter* T = Cast<AMazeCharacter>(GetPawn())) { if (!T->bTorch) { T->ToggleTorch(); } } }
	if (NM == NM_Standalone)
	{
		if (Stage >= 2) { if (Stage == 2) { Stage = 3; Age = 0.f; } if (Age > 3.f) { Say(FString::Printf(TEXT("back at main menu, notice '%s'"), *N->Notice)); Shot(TEXT("after")); Stage = 9; Age = 0.f; } if (Stage == 9 && Age > 2.f) { ConsoleCommand(TEXT("quit")); } return; }
		if (Stage == 0 && Age > 6.f)
		{
			if (NetRole == TEXT("host")) { Stage = 1; N->Host(); } else if (NetRole == TEXT("find")) { if (N->Found.Num()) { Say(FString::Printf(TEXT("found '%s' with %d players"), *N->Found[0].Name, N->Found[0].Players)); Stage = 1; N->JoinFound(0); } else { N->Find(); } }
			else { FString To = TEXT("127.0.0.1"); FParse::Value(FCommandLine::Get(), TEXT("NetTo="), To); Stage = 1; N->JoinAddress(To); }
		}
		if (Age > 90.f) { Say(TEXT("GAVE UP connecting: ") + N->Notice); ConsoleCommand(TEXT("quit")); } return;
	}
	if (Stage < 2) { Stage = 2; Age = 0.f; Say(FString::Printf(TEXT("connected, screen %d running %d"), int32(Screen), GS->bRunning)); if (!Lag.IsEmpty()) { ConsoleCommand(TEXT("NetEmulation.PktLag ") + Lag); ConsoleCommand(TEXT("NetEmulation.PktLagVariance 20")); ConsoleCommand(TEXT("NetEmulation.PktLoss 2")); } }
	if (Screen == EMazeScreen::Lobby && Age > 6.f && ShotN == 0) { ShotN = 1; Shot(TEXT("lobby")); }
	if (HasAuthority() && Screen == EMazeScreen::Lobby && GS->PlayerArray.Num() >= Want && Age > 14.f) { AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>(); GM->FirstShiftAt = .5f; GM->ShiftInterval = 1.e6f; GM->AmbientEvery = 6.f; Say(FString::Printf(TEXT("starting with %d"), GS->PlayerArray.Num())); ++Runs; Play(); }
	if (GS->bRunning && ShotN == 1 && GS->RunTime > 12.f) { ShotN = 2; Shot(TEXT("start")); } if (ShotN == 2 && GS->RunTime > 40.f) { ShotN = 3; Shot(TEXT("run")); } if (ShotN == 3 && GS->RunTime > 70.f) { ShotN = 4; Shot(TEXT("run2")); }
	if (Screen == EMazeScreen::Won && ShotN < 6 && MsgAge > 1.f) { ShotN = 6; Shot(TEXT("won")); }
	static float WonFor = 0.f; WonFor = Screen == EMazeScreen::Won ? WonFor + Dt : 0.f; if (WonFor > 4.f && GS->bRunning && !bWatching && ShotN == 6) { ShotN = 7; Say(TEXT("watching")); Watch(); } if (bWatching && ShotN == 7) { static float W = 0.f; W += Dt; if (W > 3.f) { ShotN = 8; Shot(TEXT("watch")); } }
	if (QuitAt > 0.f && GS->bRunning && GS->RunTime > QuitAt) { Say(TEXT("dropping out")); QuitAt = 0.f; if (NetRole == TEXT("host")) { ToMainMenu(); } else { ConsoleCommand(TEXT("quit")); } return; }
	if (!GS->bRunning && WonFor > 8.f) { FString R; for (const AMazePlayerState* P : GS->Ranking()) { R += FString::Printf(TEXT("%s=%s%.1f "), *P->GetPlayerName(), P->bOut ? TEXT("") : TEXT("IN "), P->OutTime); } Say(TEXT("result ") + R); if (HasAuthority()) { if (Runs < WantRuns) { ++Runs; ShotN = 1; Play(); } else { Say(TEXT("host leaving")); ToMainMenu(); } } WonFor = -1.e6f; }
	if (FParse::Param(FCommandLine::Get(), TEXT("NetMap")) && GS->bRunning && GS->Hut)
	{
		// Everybody round the table: each puts up their own wall, one takes the other's down, and both must end up seeing the same.
		static int32 K = 0; AMazeHut* H = GS->Hut; const int32 A = AMazeHut::EdgeAt(false, 5, 5), B = AMazeHut::EdgeAt(true, 20, 9), C2 = AMazeHut::EdgeAt(true, 21, 9); const bool bHost = HasAuthority(); const float RT = GS->RunTime;
		if (K == 0 && RT > 6.f) { ++K; if (bHost) { float Y = -60.f; for (TActorIterator<AMazeCharacter> It(GetWorld()); It; ++It) { It->SetActorLocation(H->GetActorLocation() + FVector(75.f, Y, 137.f), false, nullptr, ETeleportType::TeleportPhysics); Y += 120.f; } } }
		if (K == 1 && RT > 9.f) { ++K; MapOpen(); MapStroke(bHost ? A : B, true); MapStroke(bHost ? C2 : AMazeHut::EdgeAt(false, 6, 5), true); }
		if (K == 2 && RT > 11.f) { ++K; Say(FString::Printf(TEXT("MAP near %d both walls %d %d, %d in all"), H->Near(GetPawn()->GetActorLocation()), H->Has(A), H->Has(B), H->Count())); if (!bHost) { MapStroke(A, false); } }
		if (K == 3 && RT > 13.f) { ++K; Say(FString::Printf(TEXT("MAP after the guest took one down: %d %d, %d in all"), H->Has(A), H->Has(B), H->Count())); if (!bHost) { ServerMapWipe(); } }
		if (K == 4 && RT > 15.f) { ++K; Say(FString::Printf(TEXT("MAP after the guest cleared it: %d left"), H->Count())); MapClose(); }
	}
	// Same instant, every machine: where everybody and every wall is.
	const double Now = GS->Now(); if (Now >= NextLog) { NextLog = FMath::FloorToDouble(Now * 2.) / 2. + .5; FString P; for (TActorIterator<AMazeCharacter> It(GetWorld()); It; ++It) { if (It->GetPlayerState() && !It->bGone) { const FVector L = It->GetActorLocation(); P += FString::Printf(TEXT(" %s:%.0f:%.0f:%.0f:%.0f:%d:%d"), *It->GetPlayerState()->GetPlayerName().Replace(TEXT(" "), TEXT("_")), L.X, L.Y, L.Z, It->GetVelocity().Size2D(), It->bFemaleNow, int32(It->bIsCrouched)); } }
		if (GS->Janitor && GS->Janitor->State != EJanitor::Away) { const FVector J = GS->Janitor->GetActorLocation(); UE_LOG(LogMaze, Display, TEXT("NETJAN %s t=%.3f %.0f %.0f state %d"), *NetRole, Now, J.X, J.Y, int32(GS->Janitor->State)); }
		double Sum = 0.; int32 Moving = 0; for (const AMazeMover* M : GS->Movers) { Sum += M->Alpha; Moving += M->IsMoving(); } UE_LOG(LogMaze, Display, TEXT("NETPOS %s t=%.3f run=%d walls=%.4f moving=%d%s"), *NetRole, Now, GS->bRunning, Sum, Moving, *P);
		static int32 LastFix = 0; if (const AMazeCharacter* C = Cast<AMazeCharacter>(GetPawn())) { const UMazeMovement* M = Cast<UMazeMovement>(C->GetCharacterMovement()); if (M && M->Fixes < LastFix) { LastFix = 0; } if (M && M->Fixes > LastFix) { Say(FString::Printf(TEXT("corrected x%d, biggest %.0f cm at t=%.1f %s"), M->Fixes - LastFix, M->FixMax, GS->RunTime, *C->GetActorLocation().ToString())); LastFix = M->Fixes; M->FixMax = 0.f; } } }
#endif
}

// ---------------------------------------------------------------- the sky through the day, and the flashlight: run with -MazeSky
void AMazePlayerController::SkyTest(float Dt)
{
#if !UE_BUILD_SHIPPING
	struct FLook { const TCHAR* Name; float Hour; bool bTorch; int32 Spot; float Pitch; bool bThird; bool bRun; };
	static const FLook L[] = { { TEXT("0600"), 6.2f, false, 1, 8.f, false, false }, { TEXT("1200"), 12.f, false, 1, 8.f, false, false }, { TEXT("1730"), 17.4f, false, 1, 8.f, false, false }, { TEXT("1815"), 18.3f, false, 1, 8.f, false, false }, { TEXT("0000"), 0.f, false, 1, 8.f, false, false }, { TEXT("0000_torch"), 0.f, true, 1, -2.f, false, false }, { TEXT("0000_torch_run"), 0.f, true, 1, -4.f, false, true },
		{ TEXT("0000_torch_down"), 0.f, true, 1, -45.f, false, false }, { TEXT("0000_third"), 0.f, true, 1, -4.f, true, false }, { TEXT("0000_side"), 0.f, true, 1, 0.f, true, false }, { TEXT("1200_side"), 12.f, true, 0, 0.f, true, false }, { TEXT("1200_torch"), 12.f, true, 0, -6.f, false, false }, { TEXT("0000_yard"), 0.f, false, 0, 52.f, false, false }, { TEXT("1815_yard"), 18.3f, false, 0, 20.f, false, false } };
	static int32 I = -1; static float T = 0.f; static double Sum = 0; static int32 N = 0; static AActor* Spy = nullptr; T += Dt; AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>(); AMazeCharacter* C = Cast<AMazeCharacter>(GetPawn()); const AMazeExit* E = AMazeExit::Main(this); UMazeSettings* S = UMazeSettings::Get(); if (!GM || !C || !E || E->Spots.Num() < 2) { return; }
	auto Set = [&]() { const FLook& K = L[I]; AMazeSky::ForceHour = K.Hour; const FVector P = E->Spots[K.Spot]; const float Yaw = K.Spot ? P.Z : 95.f; C->SetActorLocation(Stand(this, P.X, P.Y, 95.f), false, nullptr, ETeleportType::TeleportPhysics); SetControlRotation(FRotator(K.Pitch, Yaw, 0.f)); C->SetActorRotation(FRotator(0.f, Yaw, 0.f)); C->FaceNow(); S->bThirdPerson = K.bThird; if (C->bTorch != K.bTorch) { C->ToggleTorch(); } if (K.bRun) { TestKey(EKeys::W, true); TestKey(EKeys::LeftShift, true); } const bool bSide = FString(K.Name).EndsWith(TEXT("side"));
		if (bSide) { if (!Spy) { Spy = GetWorld()->SpawnActor<ACameraActor>(); if (ACameraActor* A = Cast<ACameraActor>(Spy)) { A->GetCameraComponent()->SetFieldOfView(42.f); A->GetCameraComponent()->bConstrainAspectRatio = false; } } const FVector D = FRotator(0.f, Yaw + 140.f, 0.f).Vector(); Spy->SetActorLocationAndRotation(Stand(this, P.X, P.Y, 110.f) - D * 330.f, D.Rotation()); SetViewTarget(Spy); } else { SetViewTarget(C); } T = 0.f; Sum = 0; N = 0; };
	if (I < 0) { if (Screen == EMazeScreen::Main) { if (T > 7.f) { GM->FirstShiftAt = 1.e6f; GM->AmbientEvery = 1.e6f; Play(); T = 0.f; } return; } if (T > 13.f) { I = 0; Set(); } return; }
	if (T > 3.f) { Sum += Dt; ++N; } const float Len = L[I].bRun ? 1.2f : 5.f; if (T < Len) { return; }
	if (T < Len + .5f) { static int32 Done = -1; if (Done != I) { Done = I; UE_LOG(LogMaze, Display, TEXT("SKY %s fps %.0f"), L[I].Name, N ? N / Sum : 0.); FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("SelfTest/sky_") + L[I].Name + TEXT(".png"), true, false); } return; }
	if (L[I].bRun) { TestKey(EKeys::W, false); TestKey(EKeys::LeftShift, false); }
	if (++I >= int32(UE_ARRAY_COUNT(L))) { UE_LOG(LogMaze, Display, TEXT("SKY DONE")); bSkyTest = false; ConsoleCommand(TEXT("quit")); return; } Set();
#endif
}

/** -MazeJan: poses from outside, being caught, then a real hunt of somebody standing still. */
void AMazePlayerController::JanTest(float Dt)
{
#if !UE_BUILD_SHIPPING
	static int32 Stage = 0, Pose = 0, Shots = 0; static float T = 0.f; static AActor* Spy = nullptr; static double Sum = 0; static int32 N = 0; T += Dt; AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>(); AMazeGameState* GS = GetWorld()->GetGameState<AMazeGameState>(); AMazeCharacter* C = Cast<AMazeCharacter>(GetPawn()); if (!GM || !GS || !C || !GS->Janitor) { return; } AMazeJanitor* J = GS->Janitor;
	const AMazeExit* E = AMazeExit::Main(this); auto Shot = [&](const FString& X) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("SelfTest/jan_") + X + TEXT(".png"), true, false); }; auto Log = [](const FString& X) { UE_LOG(LogMaze, Display, TEXT("JANTEST %s"), *X); };
	auto Next = [&]() { ++Stage; T = 0.f; Shots = 0; Sum = 0; N = 0; };
	struct FP { const TCHAR* Name; EJanitor S; float V; }; static const FP Ps[] = { { TEXT("idle"), EJanitor::Roam, 0.f }, { TEXT("walk"), EJanitor::Roam, 210.f }, { TEXT("run"), EJanitor::Chase, 700.f }, { TEXT("scream"), EJanitor::Scream, 0.f }, { TEXT("search"), EJanitor::Search, 0.f } };
	if (Stage == 0) { if (Screen == EMazeScreen::Main && T > 7.f) { GM->FirstShiftAt = 1.e6f; GM->AmbientEvery = 1.e6f; GM->bJanitor = false; Play(); Next(); } return; }
	if (Stage == 1) { if (T > 14.f) { J->Puppet = 1; Spy = GetWorld()->SpawnActor<ACameraActor>(); if (ACameraActor* A = Cast<ACameraActor>(Spy)) { A->GetCameraComponent()->SetFieldOfView(46.f); A->GetCameraComponent()->bConstrainAspectRatio = false; } C->SetActorLocation(Stand(this, -1500.f, -1500.f, 95.f), false, nullptr, ETeleportType::TeleportPhysics); Next(); Pose = -1; } return; }
	if (Stage == 2)
	{
		if (Pose < 0 || T > 3.f) { if (Pose >= 0) { Log(FString::Printf(TEXT("%s fps %.0f speed %.0f"), Ps[Pose].Name, N / FMath::Max(Sum, .001), J->GetVelocity().Size2D())); } if (++Pose >= int32(UE_ARRAY_COUNT(Ps))) { Next(); return; } T = 0.f; Shots = 0; Sum = 0; N = 0; J->SetActorLocationAndRotation(Stand(this, -1300.f, 500.f, 102.f), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics); if (Pose == 0) { J->Go(EJanitor::Away); } J->Go(EJanitor::Away); J->SetActorLocation(Stand(this, -1300.f, 500.f, 102.f), false, nullptr, ETeleportType::TeleportPhysics); J->Go(Ps[Pose].S); }
		Sum += Dt; ++N; const FP& K = Ps[Pose]; J->GetCharacterMovement()->MaxWalkSpeed = FMath::Max(K.V, 1.f); if (K.V > 0.f) { J->AddMovementInput(FVector::ForwardVector, 1.f); }
		const FVector D = FRotator(0.f, 135.f, 0.f).Vector(), A = FVector(J->GetActorLocation().X, J->GetActorLocation().Y, 140.f) + J->GetActorForwardVector() * 50.f; Spy->SetActorLocationAndRotation(A - D * 560.f + FVector(0.f, 0.f, 40.f), D.Rotation() + FRotator(-4.f, 0.f, 0.f)); if (GetViewTarget() != Spy) { SetViewTarget(Spy); }
		if (Shots < 4 && T > (K.S == EJanitor::Scream ? .3f : 1.2f) + Shots * (K.V > 400.f ? .16f : .32f)) { Shot(FString::Printf(TEXT("%s_%d"), K.Name, Shots)); ++Shots; } return;
	}
	if (Stage == 3)
	{
		if (Shots == 0) { SetViewTarget(C); const FVector P = E->Spots[1]; C->SetActorLocation(Stand(this, P.X, P.Y, 95.f), false, nullptr, ETeleportType::TeleportPhysics); SetControlRotation(FRotator(0.f, P.Z + 60.f, 0.f)); J->SetActorLocation(Stand(this, P.X, P.Y, 102.f) + FRotator(0.f, P.Z, 0.f).Vector() * 170.f, false, nullptr, ETeleportType::TeleportPhysics); J->Victim = C; J->Puppet = -1; J->Go(EJanitor::Kill); Shots = 1; T = 0.f; }
		static const float At[] = { .22f, .5f, .9f, 1.3f }; if (Shots >= 1 && Shots < 5 && T > At[Shots - 1]) { Shot(FString::Printf(TEXT("kill_%d"), Shots - 1)); ++Shots; }
		if (Screen == EMazeScreen::Won && Shots == 5) { Shots = 6; T = 0.f; } if (Shots == 6 && T > 1.5f) { Shot(TEXT("dead")); Shots = 7; Log(FString::Printf(TEXT("dead screen ok, bDead %d"), Me()->bDead)); } if (Shots == 7 && T > 2.5f) { GM->bJanitor = true; J->ArriveAfter = 3.f; AMazeSky::ForceHour = 12.f; Play(); Next(); } if (T > 12.f) { Log(TEXT("FAIL no dead screen")); Leave(); } return;
	}
	if (Stage == 4)
	{
		if (Shots == 0 && GS->RunTime > 1.f) { const FVector P = E->Spots[2]; C->SetActorLocation(Stand(this, P.X, P.Y, 95.f), false, nullptr, ETeleportType::TeleportPhysics); SetControlRotation(FRotator(0.f, P.Z, 0.f)); Shots = 1; }
		if (AMazeSky::ForceHour == 12.f && GS->RunTime > 25.f) { Log(FString::Printf(TEXT("%s stayed away all day, state %d"), J->State == EJanitor::Away ? TEXT("ok") : TEXT("FAIL"), int32(J->State))); AMazeSky::ForceHour = 0.f; if (!C->bTorch) { C->ToggleTorch(); } }
		static float NextLog = 0.f; if (GS->RunTime > NextLog) { NextLog = GS->RunTime + 5.f; Log(FString::Printf(TEXT("t %.0f state %d at %s dist %.0f fps %.0f"), GS->RunTime, int32(J->State), *J->GetActorLocation().ToCompactString(), FVector::Dist2D(J->GetActorLocation(), C->GetActorLocation()), 1.f / FMath::Max(Dt, .001f))); }
		if (J->State == EJanitor::Scream && Shots == 1) { SetControlRotation((J->GetActorLocation() - C->GetActorLocation()).Rotation()); if (J->Since > .7f) { Shot(TEXT("hunt_scream")); Shots = 2; } } if (J->State == EJanitor::Chase && Shots == 2) { SetControlRotation((J->GetActorLocation() - C->GetActorLocation()).Rotation()); if (FVector::Dist2D(J->GetActorLocation(), C->GetActorLocation()) < 750.f) { Shot(TEXT("hunt_chase")); Shots = 3; } }
		if (Screen == EMazeScreen::Won) { Log(FString::Printf(TEXT("caught after %.1f s, dead %d"), Me()->OutTime, Me()->bDead)); AMazeSky::ForceHour = 0.f; Play(); Next(); return; } else if (GS->RunTime > 285.f) { Log(TEXT("FAIL never caught")); bJanTest = false; Leave(); }
	}
	if (Stage == 5)
	{
		// In the hut at the table when he turns up, then the sun rises on him.
		const AMazeHut* H = AMazeHut::Get(this); if (!H) { Log(TEXT("FAIL no hut")); Leave(); return; }
		if (Shots == 0 && GS->RunTime > 5.f) { const FVector O = H->GetActorLocation(); C->SetActorLocation(O + FVector(60.f, 60.f, 137.f), false, nullptr, ETeleportType::TeleportPhysics); SetControlRotation(FRotator::ZeroRotator); if (J->State == EJanitor::Away) { J->Go(EJanitor::Roam); } J->SetActorLocation(Stand(this, 700.f, 200.f, 102.f), false, nullptr, ETeleportType::TeleportPhysics); J->Prey = C; J->Go(EJanitor::Scream); Shots = 1; T = 0.f; }
		if (Shots == 1 && T > 1.f && J->State == EJanitor::Kill) { Log(FString::Printf(TEXT("ok came into the hut after %.1f s, at %s"), T, *J->GetActorLocation().ToCompactString())); Shot(TEXT("hut_kill")); Shots = 2; }
		if (Shots == 1 && T > 25.f) { Log(FString::Printf(TEXT("FAIL never reached the hut, at %s state %d"), *J->GetActorLocation().ToCompactString(), int32(J->State))); Shots = 2; }
		if (Shots == 2 && (Screen == EMazeScreen::Won || T > 30.f)) { AMazeSky::ForceHour = 0.f; Play(); Shots = 3; T = 0.f; return; }
		if (Shots == 3 && GS->RunTime > 4.f && J->State != EJanitor::Away && T > 6.f) { AMazeSky::ForceHour = 8.f; Log(FString::Printf(TEXT("morning, state %d"), int32(J->State))); Shots = 4; T = 0.f; }
		if (Shots == 4 && T > .5f && (J->State == EJanitor::Away || T > 90.f)) { Log(FString::Printf(TEXT("%s left after sunrise in %.1f s"), J->State == EJanitor::Away ? TEXT("ok") : TEXT("FAIL"), T)); Log(TEXT("DONE")); bJanTest = false; Leave(); }
	}
#endif
}
/** -MazeHut: walks in, uses the map table with the mouse and keys, and takes pictures by day and night. */
void AMazePlayerController::HutTest(float Dt)
{
#if !UE_BUILD_SHIPPING
	static int32 S = 0; static float T = 0.f; static AActor* Spy = nullptr; static int32 Err = 0; T += Dt; AMazeCharacter* C = Cast<AMazeCharacter>(GetPawn()); AMazeHut* H = AMazeHut::Get(this); AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>(); if (!C || !H || !GM) { return; }
	auto Shot = [&](const TCHAR* N) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("SelfTest/hut_") + N + TEXT(".png"), true, false); }; auto Log = [&](bool b, const FString& X) { Err += !b; UE_LOG(LogMaze, Display, TEXT("HUTTEST %s %s"), b ? TEXT("ok") : TEXT("FAIL"), *X); }; auto Go = [&]() { ++S; T = 0.f; };
	auto Stand = [&](const FVector& Off, float Yaw, float Pitch) { C->SetActorLocation(H->GetActorLocation() + Off, false, nullptr, ETeleportType::TeleportPhysics); SetControlRotation(FRotator(Pitch, Yaw, 0.f)); C->SetActorRotation(FRotator(0.f, Yaw, 0.f)); C->FaceNow(); };
	auto View = [&](const FVector& Off, const FVector& At, float Fov) { if (!Spy) { Spy = GetWorld()->SpawnActor<ACameraActor>(); } if (ACameraActor* A = Cast<ACameraActor>(Spy)) { A->GetCameraComponent()->SetFieldOfView(Fov); A->GetCameraComponent()->bConstrainAspectRatio = false; } const FVector O = H->GetActorLocation(); Spy->SetActorLocationAndRotation(O + Off, (At - Off).Rotation()); SetViewTarget(Spy); };
	auto Aim = [&](int32 E) { FVector2D Q; const bool b = ProjectWorldLocationToScreen(H->EdgeAtWorld(E).GetLocation() + FVector(0.f, 0.f, 1.5f), Q, false); MapCursor = Q; return b; };
	auto Tap = [&](const FKey& K) { TestKey(K, true); TestKey(K, false); };
	static const int32 Picked[] = { AMazeHut::EdgeAt(false, 14, 12), AMazeHut::EdgeAt(true, 14, 13), AMazeHut::EdgeAt(true, 2, 0), AMazeHut::EdgeAt(false, 0, 30), AMazeHut::EdgeAt(false, 31, 30) };
	switch (S)
	{
	case 0: if (Screen == EMazeScreen::Main && T > 7.f) { GM->FirstShiftAt = 1.e6f; GM->AmbientEvery = 1.e6f; AMazeSky::ForceHour = 14.67f; Play(); Go(); } break;
	case 1: if (T > 13.f) { View(FVector(760.f, 520.f, 170.f), FVector(0.f, 0.f, 190.f), 62.f); Go(); } break;
	case 2: if (T > 4.f) { Shot(TEXT("out_day")); Go(); } break;
	case 3: if (T > .5f) { SetViewTarget(C); Stand(FVector(520.f, 0.f, 95.f), 180.f, -4.f); TestKey(EKeys::W, true); Go(); } break;
	case 4: if (T > 2.2f) { TestKey(EKeys::W, false); const FVector L = C->GetActorLocation() - H->GetActorLocation(); Log(H->Inside(C->GetActorLocation()) && L.Z > 125.f && L.Z < 140.f, TEXT("walked up the steps and in: ") + L.ToCompactString()); Log(!C->OnGrass(), TEXT("floor isn't grass")); Go(); } break;
	case 5: if (T > 1.f) { Log(bNearMap, TEXT("table in reach")); Shot(TEXT("in_day")); Go(); } break;
	case 6: if (T > .5f) { Stand(FVector(195.f, 175.f, 137.f), 208.f, -8.f); Go(); } break;
	case 7: if (T > 2.f) { Shot(TEXT("in_day2")); Go(); } break;
	case 8: if (T > .5f) { Stand(FVector(60.f, 30.f, 137.f), 180.f, -30.f); Go(); } break;
	case 9: if (T > .5f) { Tap(EKeys::E); Go(); } break;
	case 10: if (T > 1.f) { Log(bMapping && GetViewTarget() == SpecCam, TEXT("E opens the map")); Shot(TEXT("map_empty")); Go(); } break;
	default: break;
	}
	if (S >= 11 && S < 16)
	{
		const int32 E = Picked[S - 11]; static int32 Sub = 0; Aim(E); if (Sub == 0 && T > .15f) { TestKey(EKeys::LeftMouseButton, true); Sub = 1; } else if (Sub == 1 && T > .3f) { TestKey(EKeys::LeftMouseButton, false); Log(H->Has(E), FString::Printf(TEXT("click puts wall %d where it points"), E)); Sub = 0; Go(); }
	}
	else if (S == 16)
	{
		// Drag a long wall, then draw a good part of the real maze the same way the mouse does.
		static int32 I = 16; static bool bHeld = false; Aim(AMazeHut::EdgeAt(true, I, 20)); if (!bHeld) { if (T > .1f) { TestKey(EKeys::LeftMouseButton, true); bHeld = true; } } else if (T > .06f) { T = 0.f; if (++I > 25) { TestKey(EKeys::LeftMouseButton, false); int32 Num = 0; for (int32 K = 16; K <= 25; ++K) { Num += H->Has(AMazeHut::EdgeAt(true, K, 20)); } Log(Num == 10, FString::Printf(TEXT("dragged a wall, %d of 10"), Num)); Go(); } }
	}
	else if (S == 17)
	{
		int32 Num = 0; const double A = FPlatformTime::Seconds(); for (int32 E = 0; E < AMazeHut::Edges; ++E) { const FVector P = (H->EdgeAtWorld(E).GetLocation() - H->Board()) * (1200.f / AMazeHut::Cell); if (FMath::Max(FMath::Abs(P.X), FMath::Abs(P.Y)) > 9600.f) { continue; } const bool bY = E >= 32 * 31; const FVector D = bY ? FVector(0.f, 420.f, 0.f) : FVector(420.f, 0.f, 0.f); FHitResult Hit; const FVector Q(P.X, P.Y, 160.f); if (GetWorld()->LineTraceSingleByChannel(Hit, Q - D, Q + D, ECC_Camera)) { MapStroke(E, true); ++Num; } }
		UE_LOG(LogMaze, Display, TEXT("HUTTEST drew %d real walls in %.1f ms, %d on the board"), Num, (FPlatformTime::Seconds() - A) * 1000., H->Count()); MapCursor = FVector2D(200., 200.); Go();
	}
	else if (S == 18) { if (T > 2.f) { Shot(TEXT("map_full")); Go(); } }
	else if (S == 19) { if (T > .5f) { Aim(AMazeHut::EdgeAt(false, 16, 11)); static int32 K = 0; if (T > .5f + K * .1f && K < 4) { ++K; Tap(EKeys::MouseScrollUp); } if (T > 2.5f) { Log(MapZoom > .7f, TEXT("wheel zooms")); Shot(TEXT("map_zoom")); Go(); } } }
	else if (S == 20) { const int32 E = Picked[0]; Aim(E); static bool b = false; if (T > .5f && !b) { b = true; TestKey(EKeys::RightMouseButton, true); } if (T > .8f) { TestKey(EKeys::RightMouseButton, false); Log(!H->Has(E), TEXT("right click takes it off")); Aim(AMazeHut::EdgeAt(false, 14, 14)); const bool bWas = H->Has(AMazeHut::EdgeAt(false, 14, 14)); MapStroke(AMazeHut::EdgeAt(false, 14, 14), false); Log(bWas && H->Has(AMazeHut::EdgeAt(false, 14, 14)), TEXT("glade walls stay put")); Tap(EKeys::E); Go(); } }
	else if (S == 21) { if (T > 1.f) { Log(!bMapping && GetViewTarget() == C && !bShowMouseCursor, TEXT("E closes it")); AMazeSky::ForceHour = 0.f; Stand(FVector(195.f, 175.f, 137.f), 208.f, -8.f); Go(); } }
	else if (S == 22) { if (T > 6.f) { Shot(TEXT("in_night")); Go(); } }
	else if (S == 23) { if (T > .5f) { Stand(FVector(60.f, 30.f, 137.f), 180.f, -30.f); if (T > 1.f) { MapOpen(); Go(); } } }
	else if (S == 24) { if (T > 2.5f) { Shot(TEXT("map_night")); Go(); } }
	else if (S == 25) { if (T > .5f) { MapClose(); View(FVector(760.f, 520.f, 170.f), FVector(0.f, 0.f, 190.f), 62.f); Go(); } }
	else if (S == 26) { if (T > 4.f) { Shot(TEXT("out_night")); Go(); } }
	else if (S == 27) { if (T > .5f) { SetViewTarget(C); Stand(FVector(60.f, 30.f, 137.f), 180.f, -30.f); if (T > 1.f) { MapOpen(); TestKey(EKeys::R, true); Go(); } } }
	else if (S == 28) { if (T > 1.6f) { TestKey(EKeys::R, false); Log(H->Count() == 0, FString::Printf(TEXT("holding R clears it, %d left"), H->Count())); Tap(EKeys::Escape); Go(); } }
	else if (S == 29) { if (T > .6f) { Log(!bMapping && Screen == EMazeScreen::None, TEXT("Esc leaves the table, not the game")); UE_LOG(LogMaze, Display, TEXT("HUTTEST DONE, %d failed"), Err); bHutTest = false; Leave(); } }
#endif
}
/** -MazeVoiceTest: the settings page, and whether a real microphone opens. Looks at its level only, nothing is kept. */
void AMazePlayerController::VoiceTest(float Dt)
{
#if !UE_BUILD_SHIPPING
	static int32 S = 0; static float T = 0.f, Top = 0.f; T += Dt; UMazeVoice* V = UMazeVoice::Get(this); UMazeSettings* G = UMazeSettings::Get(); if (!V || !Menu) { return; } auto Log = [](bool b, const FString& X) { UE_LOG(LogMaze, Display, TEXT("VOICETEST %s %s"), b ? TEXT("ok") : TEXT("FAIL"), *X); }; auto Go = [&]() { ++S; T = 0.f; };
	auto Key = [](bool b) { const FKeyEvent K(EKeys::V, FModifierKeysState(), 0, false, 'V', 'V'); if (b) { FSlateApplication::Get().ProcessKeyDownEvent(K); } else { FSlateApplication::Get().ProcessKeyUpEvent(K); } };
	static int32 Mode = 0; static float Vol = 1.f; if (V->Testing()) { Top = FMath::Max(Top, V->Meter()); }
	if (S == 0 && T > 6.f) { Log(!V->MicOpen(), TEXT("microphone stays shut on the main menu")); Mode = G->VoiceMode; Vol = G->VolVoice; G->VolVoice = 0.f; FSlateApplication::Get().SetKeyboardFocus(Menu); Key(true); Log(V->bMenuKey, TEXT("V talks from a menu")); Key(false); Log(!V->bMenuKey, TEXT("and stops when let go")); G->VoiceMode = UMazeVoice::Open; Menu->OpenSettings(1); Go(); }
	else if (S == 1 && T > 1.f) { const TArray<FString> D = V->Devices(); Log(D.Num() > 0, FString::Printf(TEXT("%d microphones listed: %s"), D.Num(), *FString::Join(D, TEXT(", ")))); V->SetTest(true); Go(); }
	else if (S == 2 && T > 4.f) { Log(V->MicOpen() && V->MicRate() > 30000, FString::Printf(TEXT("microphone open, %d samples a second arriving, loudest %.2f, page says '%s'"), V->MicRate(), Top, *V->Trouble())); FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("SelfTest/voice_settings.png"), true, false); Go(); }
	else if (S == 3 && T > .5f) { V->SetTest(false); G->VoiceMode = Mode; G->VolVoice = Vol; Menu->OpenSettings(2); Go(); }
	else if (S == 4 && T > 1.f) { Log(!V->MicOpen(), TEXT("microphone shut again after the test")); FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("SelfTest/voice_keys.png"), true, false); Go(); }
	else if (S == 5 && T > .5f) { UE_LOG(LogMaze, Display, TEXT("VOICETEST DONE")); bVoiceTest = false; ConsoleCommand(TEXT("quit")); }
#endif
}
/** -MazeGrip: close-ups of the hand round the flashlight for each candidate grip. */
void AMazePlayerController::GripTest(float Dt)
{
#if !UE_BUILD_SHIPPING
	static int32 Stage = -2, V = 0, Cam = 0; static float T = 0.f; static AActor* Spy = nullptr; T += Dt; AMazeGameMode* GM = GetWorld()->GetAuthGameMode<AMazeGameMode>(); AMazeCharacter* C = Cast<AMazeCharacter>(GetPawn()); if (!GM || !C) { return; }
	if (Stage == -2) { if (Screen == EMazeScreen::Main && T > 7.f) { GM->FirstShiftAt = 1.e6f; GM->AmbientEvery = 1.e6f; AMazeSky::ForceHour = 12.f; Play(); Stage = -1; T = 0.f; } return; }
	if (Stage == -1) { if (T > 13.f) { Spy = GetWorld()->SpawnActor<ACameraActor>(); if (ACameraActor* A = Cast<ACameraActor>(Spy)) { A->GetCameraComponent()->SetFieldOfView(30.f); A->GetCameraComponent()->bConstrainAspectRatio = false; } C->SetActorLocation(Stand(this, 0.f, -500.f, 95.f), false, nullptr, ETeleportType::TeleportPhysics); SetControlRotation(FRotator(-4.f, 95.f, 0.f)); C->ToggleTorch(); Stage = 0; T = 0.f; } return; }
	FMazeGrip::Force = C->bFemaleNow ? &FMazeGrip::Try[V] : nullptr; if (UMazeAnim* A = C->Anim()) { A->SetBody(C->bFemaleNow); C->Torch->SetRelativeTransform(A->Hand.Torch); C->TorchOwn->SetRelativeTransform(A->Hand.Torch); } UMazeSettings::Get()->bThirdPerson = Cam > 0; const FVector H = C->GetMesh()->GetBoneLocation(TEXT("hand_r")), F = GetControlRotation().Vector(), R = FRotationMatrix(GetControlRotation()).GetUnitAxis(EAxis::Y);
	if (Cam > 0) { const FVector D = Cam == 1 ? -R : Cam == 2 ? (F * .8f + R * .6f + FVector(0, 0, .1f)).GetSafeNormal() : (-F * .75f - R * .5f + FVector(0, 0, .45f)).GetSafeNormal(); Spy->SetActorLocationAndRotation(H + FVector(0, 0, 4.f) + D * 75.f, (-D).Rotation()); if (GetViewTarget() != Spy) { SetViewTarget(Spy); } } else if (GetViewTarget() != C) { SetViewTarget(C); }
	static bool bShot = false; if (T > 1.4f && !bShot) { bShot = true; FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("SelfTest/grip_%s_%d_%d.png"), C->bFemaleNow ? TEXT("f") : TEXT("m"), V, Cam), true, false); }
	if (T > 1.7f) { bShot = false; T = 0.f; if (++Cam > 3) { Cam = 0; if (++V >= (C->bFemaleNow ? FMazeGrip::N : 1)) { V = 0; UMazeSettings* S = UMazeSettings::Get(); if (!C->bFemaleNow) { S->bFemale = true; Hello(); } else { FMazeGrip::Force = nullptr; S->LoadSettings(true); UE_LOG(LogMaze, Display, TEXT("GRIP DONE")); bGripTest = false; Leave(); } } } }
#endif
}
