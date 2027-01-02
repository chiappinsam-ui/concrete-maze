#include "MazeNet.h"
#include "MazeActors.h"
#include "MazeAmbience.h"
#include "MazeGame.h"
#include "MazeHut.h"
#include "MazeJanitor.h"
#include "MazeSettings.h"
#include "MazeSky.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Net/UnrealNetwork.h"
#include "Online/OnlineSessionNames.h"
#include "OnlineSessionSettings.h"
#include "OnlineSubsystem.h"
#include "SocketSubsystem.h"
#include "IPAddress.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"
#include "AudioMixerBlueprintLibrary.h"
#include "SubmixEffects/AudioMixerSubmixEffectDynamicsProcessor.h"
#include "MazeVoice.h"
#include "Sound/SoundBase.h"
DEFINE_LOG_CATEGORY_STATIC(LogMazeNet, Log, All);
static const TCHAR* MazeMap = TEXT("/Game/Maze/Maps/Maze"); static const FName HostKey(TEXT("MAZEHOST"));

// ---------------------------------------------------------------- hosting and joining
UMazeNet* UMazeNet::Get(const UObject* Ctx) { return Ctx ? Cast<UMazeNet>(UGameplayStatics::GetGameInstance(Ctx)) : nullptr; }
static IOnlineSessionPtr Sessions() { IOnlineSubsystem* O = IOnlineSubsystem::Get(); return O ? O->GetSessionInterface() : nullptr; }
void UMazeNet::Init()
{
	Super::Init();
	if (GEngine) { GEngine->OnNetworkFailure().AddUObject(this, &UMazeNet::OnNetFail); GEngine->OnTravelFailure().AddUObject(this, &UMazeNet::OnTravelFail); }
	if (IOnlineSessionPtr S = Sessions())
	{
		S->AddOnCreateSessionCompleteDelegate_Handle(FOnCreateSessionCompleteDelegate::CreateUObject(this, &UMazeNet::OnCreated)); S->AddOnFindSessionsCompleteDelegate_Handle(FOnFindSessionsCompleteDelegate::CreateUObject(this, &UMazeNet::OnFound));
		S->AddOnJoinSessionCompleteDelegate_Handle(FOnJoinSessionCompleteDelegate::CreateLambda([W = TWeakObjectPtr<UMazeNet>(this)](FName N, EOnJoinSessionCompleteResult::Type R) { if (W.IsValid()) { W->OnJoined(N, int32(R)); } }));
	}
}
void UMazeNet::Shutdown() { if (GEngine) { GEngine->OnNetworkFailure().RemoveAll(this); GEngine->OnTravelFailure().RemoveAll(this); } DropSession(); Super::Shutdown(); }
void UMazeNet::DropSession() { if (IOnlineSessionPtr S = Sessions()) { if (S->GetNamedSession(NAME_GameSession)) { S->DestroySession(NAME_GameSession); } } }
void UMazeNet::Host()
{
	if (bBusy) { return; }
	bBusy = true; bQuitting = false; Notice.Reset(); DropSession(); IOnlineSessionPtr S = Sessions(); if (!S) { OpenHost(); return; }
	FOnlineSessionSettings O; O.bIsLANMatch = true; O.bShouldAdvertise = true; O.bAllowJoinInProgress = true; O.bUsesPresence = false; O.NumPublicConnections = MaxPlayers;
	const UMazeSettings* U = UMazeSettings::Get(); O.Set(HostKey, U ? U->PlayerName : FString(TEXT("Maze")), EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	if (!S->CreateSession(0, NAME_GameSession, O)) { OpenHost(); }	// still playable by address
}
void UMazeNet::OnCreated(FName, bool bOk) { UE_LOG(LogMazeNet, Display, TEXT("session created %d"), bOk); if (bBusy) { OpenHost(); } }
void UMazeNet::OpenHost() { bBusy = false; UGameplayStatics::OpenLevel(this, FName(MazeMap), true, TEXT("listen")); }
void UMazeNet::Find()
{
	if (bSearching) { return; }
	IOnlineSessionPtr S = Sessions(); if (!S) { return; }
	Search = MakeShared<FOnlineSessionSearch>(); Search->bIsLanQuery = true; Search->MaxSearchResults = 20; Search->TimeoutInSeconds = 4.f; bSearching = S->FindSessions(0, Search.ToSharedRef());
}
void UMazeNet::OnFound(bool bOk)
{
	bSearching = false; Found.Reset(); ++FoundSerial; if (!Search) { return; }
	for (const FOnlineSessionSearchResult& R : Search->SearchResults) { FFound F; R.Session.SessionSettings.Get(HostKey, F.Name); F.Players = R.Session.SessionSettings.NumPublicConnections - R.Session.NumOpenPublicConnections; F.Ping = R.PingInMs; Found.Add(F); }
	UE_LOG(LogMazeNet, Display, TEXT("found %d games"), Found.Num());
}
void UMazeNet::JoinFound(int32 I)
{
	IOnlineSessionPtr S = Sessions(); if (bBusy || !S || !Search || !Search->SearchResults.IsValidIndex(I)) { return; }
	bBusy = true; bQuitting = false; Notice.Reset(); DropSession(); if (!S->JoinSession(0, NAME_GameSession, Search->SearchResults[I])) { bBusy = false; Notice = TEXT("Couldn't join that game"); }
}
void UMazeNet::OnJoined(FName Name, int32 Result)
{
	bBusy = false; IOnlineSessionPtr S = Sessions(); FString To;
	if (S && Result == EOnJoinSessionCompleteResult::Success && S->GetResolvedConnectString(NAME_GameSession, To)) { UE_LOG(LogMazeNet, Display, TEXT("joining found game at %s"), *To); JoinAddress(To); } else { Notice = TEXT("Couldn't join that game"); }
}
void UMazeNet::JoinAddress(const FString& In)
{
	FString A; for (const TCHAR C : In.TrimStartAndEnd()) { if (FChar::IsAlnum(C) || C == TEXT('.') || C == TEXT(':') || C == TEXT('-')) { A.AppendChar(C); } }
	if (A.IsEmpty()) { Notice = TEXT("Type the host's address first"); return; }
	APlayerController* PC = GetFirstLocalPlayerController(); if (!PC) { return; }
	bQuitting = false; bBusy = true; Notice = TEXT("Connecting..."); PC->ClientTravel(A, TRAVEL_Absolute);
}
void UMazeNet::Quit() { bQuitting = true; bBusy = false; Notice.Reset(); DropSession(); UGameplayStatics::OpenLevel(this, FName(MazeMap), true); }
FString UMazeNet::MyAddress() { bool bAll = false; ISocketSubsystem* S = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM); if (!S) { return FString(); } return S->GetLocalHostAddr(*GLog, bAll)->ToString(false); }
void UMazeNet::OnNetFail(UWorld* W, UNetDriver*, ENetworkFailure::Type T, const FString& Error)
{
	if (W && W->GetGameInstance() != this && W->GetGameInstance()) { return; }
	UE_LOG(LogMazeNet, Display, TEXT("network failure %s: %s"), ENetworkFailure::ToString(T), *Error);
	// Somebody else dropping out of a game this machine hosts is not a failure here.
	if (bQuitting || (W && W->GetNetMode() == NM_ListenServer && T != ENetworkFailure::NetDriverListenFailure)) { return; }
	const bool bNeverGotIn = bBusy; bBusy = false; DropSession(); if (bNeverGotIn && (T == ENetworkFailure::ConnectionTimeout || T == ENetworkFailure::ConnectionLost)) { T = ENetworkFailure::PendingConnectionFailure; }
	switch (T)
	{
	case ENetworkFailure::PendingConnectionFailure: Notice = Error.Contains(TEXT("full")) ? TEXT("That game is full") : TEXT("Couldn't connect. Check the address, and that the host's firewall allows Unreal"); break;
	case ENetworkFailure::NetDriverListenFailure: Notice = TEXT("Couldn't start hosting. Is another game already using the port?"); break;
	case ENetworkFailure::OutdatedClient: case ENetworkFailure::OutdatedServer: case ENetworkFailure::NetGuidMismatch: case ENetworkFailure::NetChecksumMismatch: Notice = TEXT("The host has a different version of the game"); break;
	default: Notice = TEXT("The host left the game"); break;
	}
}
void UMazeNet::OnTravelFail(UWorld*, ETravelFailure::Type T, const FString& Error) { UE_LOG(LogMazeNet, Display, TEXT("travel failure %s: %s"), ETravelFailure::ToString(T), *Error); bBusy = false; if (!bQuitting) { Notice = TEXT("Couldn't connect to that game"); } }

// ---------------------------------------------------------------- player state
AMazePlayerState::AMazePlayerState() { SetNetUpdateFrequency(10.f); }
void AMazePlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const { Super::GetLifetimeReplicatedProps(OutLifetimeProps); DOREPLIFETIME(AMazePlayerState, bFemale); DOREPLIFETIME(AMazePlayerState, bNamed); DOREPLIFETIME(AMazePlayerState, bOut); DOREPLIFETIME(AMazePlayerState, bDead); DOREPLIFETIME(AMazePlayerState, OutTime); }

// ---------------------------------------------------------------- the maze, on every machine
AMazeGameState::AMazeGameState() { PrimaryActorTick.bCanEverTick = true; PrimaryActorTick.bStartWithTickEnabled = true; SetNetUpdateFrequency(20.f); }
void AMazeGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const { Super::GetLifetimeReplicatedProps(OutLifetimeProps); DOREPLIFETIME(AMazeGameState, bRunning); DOREPLIFETIME(AMazeGameState, RunId); DOREPLIFETIME(AMazeGameState, RunStart); DOREPLIFETIME(AMazeGameState, Shifts); }
void AMazeGameState::OnRep_Shifts() { if (Shifts > 0 && RunTime > 1.f) { Play2D(TEXT("SW_Shift_Warning"), .95f); } }
void AMazeGameState::Say_Implementation(const FString& Text) { UE_LOG(LogMazeNet, Display, TEXT("say: %s"), *Text); if (AMazePlayerController* PC = Cast<AMazePlayerController>(GetWorld()->GetFirstPlayerController())) { PC->Message(Text, 5.f); } }
void AMazeGameState::DoorsSay_Implementation(uint8 What)
{
	static const TCHAR* T[] = { TEXT("The doors shut at dark"), TEXT("The doors are closing"), TEXT("Morning. The doors are opening") }; if (AMazePlayerController* PC = Cast<AMazePlayerController>(GetWorld()->GetFirstPlayerController())) { PC->Message(T[FMath::Min<int32>(What, 2)], 6.f); } Play2D(TEXT("SW_Shift_Warning"), What == 1 ? .95f : .7f, What == 2 ? 1.12f : .86f);
}
void AMazeGameState::JanitorIn_Implementation() { Play2D(TEXT("SW_Jan_Scream"), .16f, .74f); }
TArray<AMazePlayerState*> AMazeGameState::Ranking() const
{
	TArray<AMazePlayerState*> R; for (APlayerState* P : PlayerArray) { if (AMazePlayerState* M = Cast<AMazePlayerState>(P)) { R.Add(M); } }
	R.Sort([](const AMazePlayerState& A, const AMazePlayerState& B) { const int32 X = A.bDead ? 2 : A.bOut ? 0 : 1, Y = B.bDead ? 2 : B.bOut ? 0 : 1; return X != Y ? X < Y : X == 0 ? A.OutTime < B.OutTime : X == 2 ? A.OutTime > B.OutTime : A.GetPlayerId() < B.GetPlayerId(); }); return R;
}
static void Ceiling(const UObject* Ctx);
void AMazeGameState::BeginPlay()
{
	Super::BeginPlay();
	if (UMazeNet* N = UMazeNet::Get(this)) { N->bBusy = false; if (GetNetMode() != NM_Standalone) { N->Notice.Reset(); } }	// arrived
	Ambience = GetWorld()->SpawnActor<AMazeAmbience>(); Sky = GetWorld()->SpawnActor<AMazeSky>();
	Ceiling(this);
	auto Loop = [this](const TCHAR* N) { UAudioComponent* C = UGameplayStatics::CreateSound2D(this, Snd(N), 1.f, 1.f, 0.f, nullptr, false, false); if (C) { C->bIsUISound = true; C->SetVolumeMultiplier(.001f); C->Play(FMath::FRand() * 4.f); } return C; };
	Wind = Loop(TEXT("SW_Wind_Loop")); Drone = Loop(TEXT("SW_Drone_Loop")); Rattle = Loop(TEXT("SW_Rattle_Loop"));
	ShakeMPC = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Maze/Materials/MPC_Shake.MPC_Shake"));
	for (TActorIterator<AMazeMover> It(GetWorld()); It; ++It) { Movers.Add(*It); }
}
/** How far each recording is turned down, in dB. They were all made as loud as they would go; this is the mix. Measured with scripts/loud.py against a voice at talking distance, which sits about 10 dB over everything but a scream. First match wins. */
static float Trim(const FString& N)
{
	static const TPair<const TCHAR*, float> Mix[] = {
		{ TEXT("SW_Wind"), -14.5f }, { TEXT("SW_Drone"), -9.f }, { TEXT("SW_Distant"), -10.f }, { TEXT("SW_Rattle"), -2.f }, { TEXT("SW_FallRush"), -5.f },
		{ TEXT("SW_Step_Concrete"), -6.5f }, { TEXT("SW_Step_Grass"), -4.5f }, { TEXT("SW_Touch_Concrete"), -7.f }, { TEXT("SW_Touch_Grass"), -5.f }, { TEXT("SW_Land"), -12.f }, { TEXT("SW_PitImpact"), -8.f },
		{ TEXT("SW_DoorGrind"), -9.f }, { TEXT("SW_WallGrind"), -8.f }, { TEXT("SW_DoorUnlock"), -13.f }, { TEXT("SW_WallStop"), -8.5f }, { TEXT("SW_Platform_Loop"), -6.5f }, { TEXT("SW_Platform_Stop"), -5.5f }, { TEXT("SW_Shift_Warning"), -12.f }, { TEXT("SW_Escaped"), -9.f },
		{ TEXT("SW_Jan_Scream"), -5.f }, { TEXT("SW_Jan_Sting"), -6.f }, { TEXT("SW_Jan_Lunge"), -6.5f }, { TEXT("SW_Jan_Growl"), -7.f }, { TEXT("SW_Jan_Moan"), -8.f }, { TEXT("SW_Jan_Lost"), -8.f }, { TEXT("SW_Jan_Kill"), -6.f }, { TEXT("SW_Jan_Crack"), -5.f }, { TEXT("SW_Jan_Hand"), -7.f }, { TEXT("SW_Jan_Breath"), -12.f }, { TEXT("SW_Jan_Chase"), -11.f }, { TEXT("SW_Heart"), -10.f },
		{ TEXT("SW_Spi_Screech"), -7.f }, { TEXT("SW_Spi_Lunge"), -7.f }, { TEXT("SW_Spi_Step"), -7.f }, { TEXT("SW_Spi_Ram"), -6.f }, { TEXT("SW_Spi_Hiss"), -3.f }, { TEXT("SW_Spi_Rage"), -8.f }, { TEXT("SW_Spi_Scrape"), -8.f }, { TEXT("SW_Spi_Kill"), -7.f }, { TEXT("SW_Spi_"), -6.5f },
		{ TEXT("SW_UI_Select"), -17.f }, { TEXT("SW_UI_Back"), -6.f }, { TEXT("SW_It_"), -7.f }, { TEXT("SW_Clack"), -4.f }, { TEXT("SW_Stone"), -3.f },
	};
	for (const TPair<const TCHAR*, float>& M : Mix) { if (N.StartsWith(M.Key)) { return M.Value; } } return 0.f;
}
/** Nothing that happens all at once may crackle or hurt: the loudest peaks are caught on the way to the speakers. */
static void Ceiling(const UObject* Ctx)
{
	static TWeakObjectPtr<USubmixEffectDynamicsProcessorPreset> Was; if (!GEngine || !GEngine->GetMainAudioDevice()) { return; } UAudioMixerBlueprintLibrary::ClearMasterSubmixEffects(Ctx); USubmixEffectDynamicsProcessorPreset* P = Was.Get(); if (!P) { P = NewObject<USubmixEffectDynamicsProcessorPreset>(GetTransientPackage()); P->AddToRoot(); Was = P; }
	FSubmixEffectDynamicsProcessorSettings S; S.DynamicsProcessorType = ESubmixEffectDynamicsProcessorType::Limiter; S.PeakMode = ESubmixEffectDynamicsPeakMode::Peak; S.LinkMode = ESubmixEffectDynamicsChannelLinkMode::Peak; S.ThresholdDb = -3.f; S.KneeBandwidthDb = 4.f; S.LookAheadMsec = 4.f; S.AttackTimeMsec = 2.f; S.ReleaseTimeMsec = 140.f; S.bAnalogMode = 0; S.bBypass = 0; S.bKeyAudition = 0;
	P->SetSettings(S); UAudioMixerBlueprintLibrary::AddMasterSubmixEffect(Ctx, P);
}
USoundBase* AMazeGameState::Snd(const TCHAR* Name)
{
	if (TObjectPtr<USoundBase>* F = Bank.Find(Name)) { return *F; }
	USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Maze/Audio/%s.%s"), Name, Name)); if (!S) { UE_LOG(LogMazeNet, Warning, TEXT("missing sound %s"), Name); }
	if (USoundWave* Wv = Cast<USoundWave>(S)) { Wv->Volume = FMath::Pow(10.f, Trim(Name) / 20.f); } Bank.Add(Name, S); return S;
}
USoundAttenuation* AMazeGameState::Atten(int32 Range)
{
	TObjectPtr<USoundAttenuation>& A = Range ? FarA : NearA;
	if (!A)
	{
		A = NewObject<USoundAttenuation>(this); FSoundAttenuationSettings& S = A->Attenuation; S.bAttenuate = true; S.bSpatialize = true; S.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound; S.dBAttenuationAtMax = -48.f;
		S.AttenuationShapeExtents = FVector(Range ? 700.f : 300.f); S.FalloffDistance = Range ? 6500.f : 2200.f; S.bAttenuateWithLPF = true; S.LPFRadiusMin = Range ? 1200.f : 600.f; S.LPFRadiusMax = Range ? 6500.f : 2400.f; S.LPFFrequencyAtMax = 900.f;
	}
	return A;
}
float AMazeGameState::FxVol() const { const UMazeSettings* S = UMazeSettings::Get(); return (S ? S->VolEffects : 1.f) * Duck; }
float AMazeGameState::AmbVol() const { const UMazeSettings* S = UMazeSettings::Get(); return (S ? S->VolAmbience : 1.f) * Duck; }
void AMazeGameState::Play2D(const TCHAR* Name, float Vol, float Pitch) { if (USoundBase* S = Snd(Name)) { UGameplayStatics::PlaySound2D(this, S, FMath::Max(.001f, Vol * FxVol()), Pitch); } }
void AMazeGameState::PlayAt(const TCHAR* Name, const FVector& Where, float Vol, float Pitch, int32 Range) { if (USoundBase* S = Snd(Name)) { UGameplayStatics::PlaySoundAtLocation(this, S, Where, FMath::Max(.001f, Vol * FxVol()), Pitch, 0.f, Atten(Range)); } }
void AMazeGameState::AddShake(const FVector& Where, float Strength) { FShake K; K.P = Where; K.S = Strength; Pulses.Add(K); }
void AMazeGameState::Slam(const FVector& Where, float Strength)
{
	FShake K; K.P = Where; K.S = Strength * 1.5f; Slams.Add(K);
	APlayerController* PC = GetWorld()->GetFirstPlayerController(); const APawn* P = PC ? PC->GetPawn() : nullptr; if (!P || !bRunning) { return; }
	const float F = Strength * FMath::Square(FMath::Clamp(1.f - FVector::Dist2D(P->GetActorLocation(), Where) / 3000.f, 0.f, 1.f)); if (F < .02f) { return; }
	if (AMazeCharacter* C = Cast<AMazeCharacter>(PC->GetPawn())) { C->Thud(F); }
	PC->PlayDynamicForceFeedback(FMath::Min(F * 1.4f, 1.f), .28f, true, true, true, true);
}
float AMazeGameState::ShakeAt(const FVector& P) const { float A = 0.f; for (const FShake& K : Live) { A += K.S * FMath::Square(FMath::Clamp(1.f - FVector::Dist2D(P, K.P) / 3000.f, 0.f, 1.f)); } return FMath::Min(A, 1.6f); }
void AMazeGameState::UpdateShake(float Dt)
{
	for (FShake& K : Slams) { K.S *= FMath::Exp(-3.6f * Dt); Pulses.Add(K); } Slams.RemoveAll([](const FShake& K) { return K.S < .02f; });
	const APlayerController* PC = GetWorld()->GetFirstPlayerController(); FVector Eye = FVector::ZeroVector; FRotator R; if (PC) { PC->GetPlayerViewPoint(Eye, R); }
	auto Weight = [&](const FShake& K) { return K.S * FMath::Square(FMath::Clamp(1.f - FVector::Dist2D(Eye, K.P) / 4500.f, 0.f, 1.f)); };
	Pulses.Sort([&](const FShake& A, const FShake& B) { return Weight(A) > Weight(B); });
	for (int32 I = 0; I < 3; ++I) { if (Pulses.IsValidIndex(I) && Weight(Pulses[I]) > 0.f) { Live[I] = Pulses[I]; } else { Live[I].S = FMath::FInterpTo(Live[I].S, 0.f, Dt, 9.f); } }
	Pulses.Reset(); Rumble = FMath::FInterpTo(Rumble, ShakeAt(Eye), Dt, 10.f);
	if (ShakeMPC) { if (UMaterialParameterCollectionInstance* M = GetWorld()->GetParameterCollectionInstance(ShakeMPC)) { static const FName N[3] = { TEXT("Shake0"), TEXT("Shake1"), TEXT("Shake2") }; for (int32 I = 0; I < 3; ++I) { M->SetVectorParameterValue(N[I], FLinearColor(Live[I].P.X, Live[I].P.Y, Live[I].P.Z, Live[I].S < .004f ? 0.f : Live[I].S)); } } }
	if (Rattle) { Rattle->SetVolumeMultiplier(FMath::Max(.001f, FxVol() * FMath::Min(Rumble, 1.f) * 1.1f)); }
}
void AMazeGameState::Tick(float Dt)
{
	Super::Tick(Dt); UpdateShake(Dt); if (bRunning) { RunTime = FMath::Max(0.f, float(Now() - RunStart)); }
	const APlayerController* PC = GetWorld()->GetFirstPlayerController(); FVector Eye = FVector::ZeroVector; FRotator R; if (PC) { PC->GetPlayerViewPoint(Eye, R); } const float T = GetWorld()->GetTimeSeconds();
	// Out on the grass it is still. The wind lives between the walls and comes up as you walk in.
	const float Deep = FMath::SmoothStep(25600.f, 27600.f, float(FMath::Max(FMath::Abs(Eye.X), FMath::Abs(Eye.Y)))); Inside = FMath::FInterpTo(Inside, Deep, Dt, 1.2f);
	{
		float Talk = 0.f; const UMazeVoice* Vo = UMazeVoice::Get(this); const AMazePlayerController* Mine = Cast<AMazePlayerController>(PC); const APlayerState* Me = Mine ? Mine->PlayerState.Get() : nullptr;
		for (const APlayerState* Ps : PlayerArray) { const AMazePlayerState* M = Cast<AMazePlayerState>(Ps); if (!Vo || !M || M == Me || Vo->Talking(M) <= 0.f) { continue; } const APawn* Pw = M->GetPawn(); const float D = bRunning && Pw ? float(FVector::Dist(Eye, Pw->GetActorLocation())) : 0.f; Talk = FMath::Max(Talk, 1.f - FMath::SmoothStep(2200.f, 4000.f, D)); }
		Duck = FMath::FInterpTo(Duck, 1.f - .5f * Talk, Dt, Talk > 0.f ? 10.f : 1.8f);
	}
	if (Wind) { Wind->SetVolumeMultiplier(FMath::Max(.001f, AmbVol() * (.05f + .95f * Inside) * (.42f + .16f * FMath::Sin(T * .23f) + .08f * FMath::Sin(T * .61f)))); }
	if (Drone) { Drone->SetVolumeMultiplier(FMath::Max(.001f, AmbVol() * (.15f + .85f * Inside) * (bRunning ? .30f : .22f))); }
	NextDistant -= Dt;
	if (NextDistant < 0.f && PC) { NextDistant = FMath::FRandRange(13.f, 32.f); const FVector2D D = FVector2D(FMath::VRand()).GetSafeNormal() * 2600.f; if (USoundBase* S = Snd(*FString::Printf(TEXT("SW_Distant_%d"), FMath::RandRange(1, 5)))) { UGameplayStatics::PlaySoundAtLocation(this, S, Eye + FVector(D, 600.f), FMath::Max(.001f, AmbVol() * (.35f + .45f * Inside)), FMath::FRandRange(.8f, 1.1f), 0.f, Atten(1)); } }
	if (bRunning) { return; }
	// Waiting at the doors: they heave against their locks now and then.
	NextStrain -= Dt; StrainClock += Dt; if (NextStrain < 0.f) { NextStrain = FMath::FRandRange(8.f, 14.f); StrainClock = 0.f; Play2D(TEXT("SW_DoorUnlock"), .4f, .8f); }
	const float Was = Strain; Strain = StrainClock < 1.4f ? FMath::Sin(StrainClock / 1.4f * PI) : 0.f;
	if (Strain > 0.f || Was > 0.f) { for (AMazeMover* M : Movers) { if (M && M->Kind == EMazeMoverKind::Door) { M->Strain(Strain); } } }
}

// ---------------------------------------------------------------- movement, predicted by the player and checked by the host
float UMazeMovement::GetMaxSpeed() const { return MovementMode == MOVE_Walking || MovementMode == MOVE_NavWalking || MovementMode == MOVE_Falling ? (IsCrouching() ? MaxWalkSpeedCrouched : bBack ? (bSprint ? FastBack : Back) : bSprint ? Fast : Walk) : Super::GetMaxSpeed(); }
// Quick up, quicker down. Letting go of Space early cuts the jump short.
float UMazeMovement::GetGravityZ() const { const float Vz = Velocity.Z; return Super::GetGravityZ() * (MovementMode != MOVE_Falling ? 2.1f : Vz < 0.f ? 2.9f : bHold || Vz < 200.f ? 2.1f : 3.6f); }
void UMazeMovement::UpdateFromCompressedFlags(uint8 Flags) { Super::UpdateFromCompressedFlags(Flags); bSprint = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0; bHold = (Flags & FSavedMove_Character::FLAG_Custom_1) != 0; bBack = (Flags & FSavedMove_Character::FLAG_Custom_2) != 0; }
void UMazeMovement::OnClientCorrectionReceived(FNetworkPredictionData_Client_Character& Data, float Stamp, FVector Loc, FVector Vel, FMovementBaseInterfaceData* Base, FName Bone, bool bHasBase, bool bRelative, uint8 Mode, FVector Gravity)
{
	const FVector Was = UpdatedComponent ? UpdatedComponent->GetComponentLocation() : Loc; ++Fixes; if (!bRelative) { FixMax = FMath::Max(FixMax, float(FVector::Dist(Was, Loc))); }
	Super::OnClientCorrectionReceived(Data, Stamp, Loc, Vel, Base, Bone, bHasBase, bRelative, Mode, Gravity);
}
class FMazeMove : public FSavedMove_Character
{
public:
	typedef FSavedMove_Character Super; bool bSprint = false, bHold = false, bBack = false;
	virtual void Clear() override { Super::Clear(); bSprint = bHold = bBack = false; }
	virtual uint8 GetCompressedFlags() const override { return Super::GetCompressedFlags() | (bSprint ? FLAG_Custom_0 : 0) | (bHold ? FLAG_Custom_1 : 0) | (bBack ? FLAG_Custom_2 : 0); }
	virtual bool CanCombineWith(const FSavedMovePtr& N, ACharacter* C, float MaxDelta) const override { const FMazeMove* M = static_cast<const FMazeMove*>(N.Get()); return M->bSprint == bSprint && M->bHold == bHold && M->bBack == bBack && Super::CanCombineWith(N, C, MaxDelta); }
	virtual void SetMoveFor(ACharacter* C, float Dt, FVector const& Accel, FNetworkPredictionData_Client_Character& D) override { Super::SetMoveFor(C, Dt, Accel, D); if (const UMazeMovement* M = Cast<UMazeMovement>(C->GetCharacterMovement())) { bSprint = M->bSprint; bHold = M->bHold; bBack = M->bBack; } }
	virtual void PrepMoveFor(ACharacter* C) override { Super::PrepMoveFor(C); if (UMazeMovement* M = Cast<UMazeMovement>(C->GetCharacterMovement())) { M->bSprint = bSprint; M->bHold = bHold; M->bBack = bBack; } }
};
class FMazePrediction : public FNetworkPredictionData_Client_Character { public: FMazePrediction(const UCharacterMovementComponent& M) : FNetworkPredictionData_Client_Character(M) {} virtual FSavedMovePtr AllocateNewMove() override { return FSavedMovePtr(new FMazeMove()); } };
FNetworkPredictionData_Client* UMazeMovement::GetPredictionData_Client() const { if (!ClientPredictionData) { UMazeMovement* M = const_cast<UMazeMovement*>(this); M->ClientPredictionData = new FMazePrediction(*this); } return ClientPredictionData; }
