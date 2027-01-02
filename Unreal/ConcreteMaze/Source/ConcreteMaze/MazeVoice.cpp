#include "MazeVoice.h"
#include "MazeGame.h"
#include "MazeNet.h"
#include "MazeSettings.h"
#include "AudioCaptureCore.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "InputKeyEventArgs.h"
#include "Interfaces/VoiceCodec.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/DefaultValueHelper.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWaveProcedural.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "VoiceModule.h"
DEFINE_LOG_CATEGORY_STATIC(LogMazeVoice, Log, All);

/** Filled by the sound card's own thread, emptied by the game. Brings any microphone down to 24 kHz mono. */
struct FMazeMic
{
	FCriticalSection Lock; TArray<float> Out; double LastAt = 0.; int64 Count = 0; bool bSignal = false; int32 SrcRate = 0; float Z[4] = {}; float B0 = 0, B1 = 0, B2 = 0, A1 = 0, A2 = 0, Prev = 0.f; double Pos = 0.; double Heard[8] = {}; int32 Use = 0;
	void Push(const float* X, int32 N, int32 Ch, int32 R)
	{
		if (!X || N <= 0 || Ch <= 0 || R <= 0) { return; } FScopeLock L(&Lock); LastAt = FPlatformTime::Seconds(); Count += N;
		if (R != SrcRate)
		{
			// Everything above what 24 kHz can hold has to go first, or it comes back as hiss.
			SrcRate = R; Pos = 0.; FMemory::Memzero(Z); const double W = 2. * PI * FMath::Min(9500., R * .45) / R, Al = FMath::Sin(W) / 1.4142, C = FMath::Cos(W), A0 = 1. + Al; B0 = B2 = float((1. - C) * .5 / A0); B1 = float((1. - C) / A0); A1 = float(-2. * C / A0); A2 = float((1. - Al) / A0);
		}
		// Plenty of microphones turn up as two or more channels with a voice on only one. Listen to the loudest: averaging in the silent ones loses half the voice or more.
		const int32 Chs = FMath::Min(Ch, 8); for (int32 K = 0; K < Chs; ++K) { double E = 0.; for (int32 I = 0; I < N; ++I) { const float V = X[I * Ch + K]; if (FMath::IsFinite(V)) { E += V * V; } } Heard[K] = Heard[K] * .98 + E / N; }
		if (Use >= Chs) { Use = 0; } for (int32 K = 0; K < Chs; ++K) { if (Heard[K] > Heard[Use] * 2.) { Use = K; } }
		const double Step = double(R) / UMazeVoice::Rate;
		for (int32 I = 0; I < N; ++I)
		{
			float V = X[I * Ch + Use]; if (!FMath::IsFinite(V)) { V = 0.f; } bSignal |= FMath::Abs(V) > 1.e-4f;
			for (int32 K = 0; K < 2; ++K) { const float Y = B0 * V + Z[K * 2]; Z[K * 2] = B1 * V - A1 * Y + Z[K * 2 + 1]; Z[K * 2 + 1] = B2 * V - A2 * Y; V = Y; }
			for (; Pos <= 1.; Pos += Step) { Out.Add(FMath::Lerp(Prev, V, float(Pos))); } Pos -= 1.; Prev = V;
		}
		if (Out.Num() > UMazeVoice::Rate) { Out.RemoveAt(0, Out.Num() - UMazeVoice::Rate / 4); }	// the game stalled: skip ahead
	}
};

void FMazePolish::Run(float* F, int32 N, bool bVoice)
{
	constexpr float R = UMazeVoice::Rate; const float A = FMath::Pow(10.f, 5.f / 40.f), W = 2.f * PI * 2900.f / R, Al = FMath::Sin(W) / 1.4f, C = FMath::Cos(W), A0 = 1.f + Al / A;
	const float B0 = (1.f + Al * A) / A0, B1 = -2.f * C / A0, B2 = (1.f - Al * A) / A0, D2 = (1.f - Al / A) / A0; auto Per = [](float Sec) { return 1.f - FMath::Exp(-1.f / (Sec * UMazeVoice::Rate)); };
	const float Up = Per(.003f), Down = Per(.12f), Free = Per(.05f), Shut = Per(.06f), Open = Per(.008f); Hold = bVoice ? .28f : Hold - N / R; const float Want = Hold > 0.f ? 1.f : .06f;
	for (int32 I = 0; I < N; ++I)
	{
		const float X = F[I]; float Y = B0 * X + B1 * X1 + B2 * X2 - B1 * Y1 - D2 * Y2; X2 = X1; X1 = X; Y2 = Y1; Y1 = Y; Floor += (Want - Floor) * (Want > Floor ? Open : Shut);
		const float E = Y * Y; Env += (E - Env) * (E > Env ? Up : Down); const float Over = FMath::Max(0.f, 10.f * FMath::LogX(10.f, FMath::Max(Env, 1.e-9f)) + 27.f);
		Y *= FMath::Pow(10.f, (16.5f - Over * .68f) / 20.f) * Floor; const float P = FMath::Abs(Y), T = P > .9f ? .9f / P : 1.f; Lim = T < Lim ? T : Lim + (T - Lim) * Free; F[I] = Y * Lim;
	}
}

UMazeVoice* UMazeVoice::Get(const UObject* Ctx) { const UGameInstance* G = Ctx ? UGameplayStatics::GetGameInstance(Ctx) : nullptr; return G ? G->GetSubsystem<UMazeVoice>() : nullptr; }
void UMazeVoice::Initialize(FSubsystemCollectionBase& C)
{
	Super::Initialize(C); Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UMazeVoice::Tick)); FWorldDelegates::OnWorldCleanup.AddUObject(this, &UMazeVoice::OnWorldGone);
#if !UE_BUILD_SHIPPING
	bTone = FParse::Param(FCommandLine::Get(), TEXT("VoiceTone")); bToneKey = FParse::Param(FCommandLine::Get(), TEXT("VoiceKey"));
	FString Say; if (FParse::Value(FCommandLine::Get(), TEXT("VoiceSay="), Say)) { FFileHelper::LoadFileToArray(Said, *Say); UE_LOG(LogMazeVoice, Display, TEXT("VOICESAY %.1f s of speech"), Said.Num() / (2.f * Rate)); }
#endif
}
void UMazeVoice::Deinitialize() { FTSTicker::GetCoreTicker().RemoveTicker(Ticker); FWorldDelegates::OnWorldCleanup.RemoveAll(this); CloseMic(); Clear(); Super::Deinitialize(); }
void UMazeVoice::OnWorldGone(UWorld* W, bool, bool) { if (W && W->GetGameInstance() == GetGameInstance()) { Clear(); bTest = bMenuKey = false; } }
void UMazeVoice::Clear() { for (FMazeSpeaker& S : Speakers) { if (S.Comp) { S.Comp->Stop(); S.Comp->DestroyComponent(); } } Speakers.Reset(); if (Echo.Comp) { Echo.Comp->Stop(); Echo.Comp->DestroyComponent(); } Echo = FMazeSpeaker(); }
AMazePlayerController* UMazeVoice::PC() const { const UWorld* W = GetGameInstance()->GetWorld(); return W ? Cast<AMazePlayerController>(W->GetFirstPlayerController()) : nullptr; }

// ---------------------------------------------------------------- microphone
TArray<FString> UMazeVoice::Devices() { TArray<FString> R; TArray<Audio::FCaptureDeviceInfo> D; Audio::FAudioCapture C; C.GetCaptureDevicesAvailable(D); for (const Audio::FCaptureDeviceInfo& I : D) { if (I.InputChannels > 0) { R.AddUnique(I.DeviceName); } } return R; }
void UMazeVoice::OpenMic()
{
	const UMazeSettings* S = UMazeSettings::Get(); CloseMic(); OpenName = S->MicDevice; OpenedAt = FPlatformTime::Seconds(); bOpenFail = true; RetryAt = OpenedAt + 5.;
	Cap = MakeShared<Audio::FAudioCapture>(); Mic = MakeShared<FMazeMic, ESPMode::ThreadSafe>(); Audio::FAudioCaptureDeviceParams P; FString Got = TEXT("default");
	if (!S->MicDevice.IsEmpty()) { TArray<Audio::FCaptureDeviceInfo> D; Cap->GetCaptureDevicesAvailable(D); for (int32 I = 0; I < D.Num(); ++I) { if (D[I].DeviceName == S->MicDevice) { P.DeviceIndex = I; Got = D[I].DeviceName; break; } } }	// unplugged: use the default one
	TSharedPtr<FMazeMic, ESPMode::ThreadSafe> M = Mic;
	Audio::FOnAudioCaptureFunction Fn = [M](const void* X, int32 N, int32 Ch, int32 R, double, bool) { M->Push(static_cast<const float*>(X), N, Ch, R); };
	if (Cap->OpenAudioCaptureStream(P, MoveTemp(Fn), 480) && Cap->StartStream()) { bOpenFail = false; UE_LOG(LogMazeVoice, Display, TEXT("microphone open: %s, %d Hz"), *Got, Cap->GetSampleRate()); Hum = -60.f; }
	else { UE_LOG(LogMazeVoice, Warning, TEXT("couldn't open microphone: %s"), *Got); Cap.Reset(); Mic.Reset(); }
}
void UMazeVoice::CloseMic() { if (Cap) { if (Cap->IsStreamOpen()) { Cap->AbortStream(); } Cap.Reset(); UE_LOG(LogMazeVoice, Display, TEXT("microphone closed")); } Mic.Reset(); In.Reset(); Before.Reset(); bSending = false; Hold = MeterA = Gain = 0.f; }
FString UMazeVoice::Trouble() const
{
	const double Now = FPlatformTime::Seconds(); if (!bTest) { return FString(); } if (bOpenFail) { return TEXT("Can't open that microphone. Check Windows Settings, Privacy, Microphone"); } if (!Mic || Now - OpenedAt < 2.) { return FString(); }
	FScopeLock L(&Mic->Lock); return Mic->LastAt <= 0. || Now - Mic->LastAt > 2. || !Mic->bSignal ? TEXT("The microphone is silent. Check it isn't muted, on the microphone itself or in Windows") : FString();
}
int32 UMazeVoice::MicRate() const { if (!Mic) { return 0; } FScopeLock L(&Mic->Lock); return Mic->LastAt > OpenedAt + .5 ? int32(Mic->Count / (Mic->LastAt - OpenedAt)) : 0; }
void UMazeVoice::SetTest(bool b) { if (bTest == b) { return; } bTest = b; if (Echo.Comp) { Echo.Comp->Stop(); Echo.Comp->DestroyComponent(); } Echo = FMazeSpeaker(); }
bool UMazeVoice::WantKey() const
{
	const AMazePlayerController* P = PC(); if (!P || (!FApp::HasFocus() && !bTone)) { return false; } return bMenuKey || (P->Screen == EMazeScreen::None && (P->IsInputKeyDown(EKeys::V) || P->IsInputKeyDown(EKeys::Gamepad_DPad_Up)));
}
bool UMazeVoice::Tick(float Dt)
{
	const UMazeSettings* S = UMazeSettings::Get(); const AMazePlayerController* P = PC(); const UWorld* W = GetGameInstance()->GetWorld(); if (!S || !W) { return true; }
	const double Now = FPlatformTime::Seconds(); const bool bNet = P && P->GetNetMode() != NM_Standalone && !W->bIsTearingDown, bWant = (bNet && S->VoiceMode != Off) || bTest;
	if (bWant && !bTone) { if (!Cap ? Now > RetryAt || OpenName != S->MicDevice : OpenName != S->MicDevice || (Mic && Now - OpenedAt > 4. && Now - FMath::Max(Mic->LastAt, OpenedAt) > 4.)) { OpenMic(); } } else if (Cap) { CloseMic(); }
	if (!bWant) { bSending = false; MeterA = 0.f; bOpenFail = false; RetryAt = 0.; }
	if (Mic) { FScopeLock L(&Mic->Lock); In.Append(Mic->Out); Mic->Out.Reset(); }
#if !UE_BUILD_SHIPPING
	// Tests: something voice-like of a known loudness instead of a microphone.
	if (bTone && bWant) { static const bool bFaint = FParse::Param(FCommandLine::Get(), TEXT("VoiceFaint")); if (ToneAt <= 0.) { ToneAt = Now; } while (Said.Num() > 1 && ToneAt < Now) { for (int32 I = 0; I < Frame; ++I) { In.Add(reinterpret_cast<const int16*>(Said.GetData())[SaidAt] / 32768.f); SaidAt = (SaidAt + 1) % (Said.Num() / 2); } ToneAt += double(Frame) / Rate; } while (ToneAt < Now) { for (int32 I = 0; I < Frame; ++I) { TonePhase += 1.f / Rate; In.Add(.3f * FMath::Sin(2.f * PI * 220.f * TonePhase) * (.6f + .4f * FMath::Sin(2.f * PI * 3.f * TonePhase)) + .08f * FMath::Sin(2.f * PI * 1400.f * TonePhase)); if (bFaint) { In.Last() = FMath::Fmod(ToneAt, 1.4) < .9 ? In.Last() * .0125f : .0001f * FMath::FRandRange(-1.f, 1.f); } } if (TonePhase > 1.f) { TonePhase -= 1.f; } ToneAt += double(Frame) / Rate; } }
#endif
#if !UE_BUILD_SHIPPING
	if (bTest && Now > NextLog) { NextLog = Now + .5; UE_LOG(LogMazeVoice, Display, TEXT("VOICEMIC in %.1f dB out %.1f dB boost %.1f hum %.1f meter %.2f"), RawDb, OutDb, Boost, Hum, MeterA); }
#endif
	MeterA = FMath::Max(0.f, MeterA - Dt * .9f); if (In.Num() < Frame && Mic && Now - Mic->LastAt > .3) { bSending = false; }
	while (In.Num() >= Frame) { TArray<float> F(In.GetData(), Frame); In.RemoveAt(0, Frame, EAllowShrinking::No); TakeFrame(F); }
	for (int32 I = Speakers.Num() - 1; I >= 0; --I)
	{
		FMazeSpeaker& X = Speakers[I]; X.Level = Now - X.Last > .25 ? 0.f : X.Level;
		if (!IsValid(X.Who) || Now - X.Last > 20.) { if (X.Comp) { X.Comp->Stop(); X.Comp->DestroyComponent(); } Speakers.RemoveAt(I); continue; }
		// The last word can be shorter than the cushion: let it out anyway.
		if (!X.bGoing && X.Wait.Num() && Now - X.Last > .15 && X.Wave) { X.Wave->QueueAudio(X.Wait.GetData(), X.Wait.Num()); X.Wait.Reset(); X.bGoing = true; }
		if (X.bGoing && X.Wave && X.Wave->GetAvailableAudioByteCount() <= 0) { X.bGoing = false; if (Now - X.Last < .15) { ++X.Dry; } }
		Place(X);
	}
#if !UE_BUILD_SHIPPING
	if (bTone && bToneKey && bNet && P->Screen == EMazeScreen::None)
	{
		// Two seconds on the key, two off it, and nothing may go out in between.
		static double Flip = 0.; static bool bDown = false; static int32 At = 0; if (Now > Flip) { UE_LOG(LogMazeVoice, Display, TEXT("VOICEKEY %s: %d packets went out"), bDown ? TEXT("held") : TEXT("let go"), Sent - At); At = Sent; Flip = Now + 2.; bDown = !bDown; const_cast<AMazePlayerController*>(P)->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::V, bDown ? IE_Pressed : IE_Released, bDown ? 1.f : 0.f)); }
	}
	if (bTone && bNet && Now > NextLog)
	{
		NextLog = Now + 2.; const APawn* Me = P->GetPawn(); FVector Ear; FRotator R; P->GetPlayerViewPoint(Ear, R); UE_LOG(LogMazeVoice, Display, TEXT("VOICE sent %d sending %d mic %.1f dB sent at %.1f dB boost %.1f"), Sent, bSending, RawDb, OutDb, Boost);
		for (const FMazeSpeaker& X : Speakers) { const APawn* T = X.Who->GetPawn(); UE_LOG(LogMazeVoice, Display, TEXT("VOICE from %s got %d lost %d dropped %d dry %d played %.1f s level %.3f queued %d ms playing %d flat %d apart %.0f ear %.0f"), *X.Who->GetPlayerName(), X.Got, X.Lost, X.Dropped, X.Dry, X.Wave ? (X.Fed - X.Wave->GetAvailableAudioByteCount()) / (2. * Rate) : 0., X.Level, X.Wave ? X.Wave->GetAvailableAudioByteCount() * 500 / Rate : 0, X.Comp && X.Comp->IsPlaying(), X.bFlat, T && Me ? FVector::Dist(T->GetActorLocation(), Me->GetActorLocation()) : -1.f, X.Comp ? FVector::Dist(X.Comp->GetComponentLocation(), Ear) : -1.f); }
	}
#endif
#if !UE_BUILD_SHIPPING
	// -VoiceRec=40,60: record what comes out of the speakers between these seconds of a run, and note who was where, to hear distance and walls working.
	float RecFrom = 0.f, RecTo = 0.f; FString RecArg; const AMazeGameState* RG = W->GetGameState<AMazeGameState>();
	if (bTone && bNet && RG && FParse::Value(FCommandLine::Get(), TEXT("VoiceRec="), RecArg, false) && FDefaultValueHelper::ParseFloat(RecArg.Left(RecArg.Find(TEXT(","))), RecFrom) && FDefaultValueHelper::ParseFloat(RecArg.RightChop(RecArg.Find(TEXT(",")) + 1), RecTo))
	{
		FApp::SetUnfocusedVolumeMultiplier(1.f); const float T = RecFrom < 0.f ? (Speakers.Num() ? -RecFrom + 1.f : -1.f) : RG->bRunning ? RG->RunTime : -1.f;
		if (RecStage == 0 && T > FMath::Abs(RecFrom)) { RecStage = 1; RecAt = Now; UAudioMixerBlueprintLibrary::StartRecordingOutput(P, RecTo - RecFrom); }
		if (RecStage == 1 && Now > NextPos) { NextPos = Now + .1; for (const FMazeSpeaker& X : Speakers) { FVector Ear; FRotator R; P->GetPlayerViewPoint(Ear, R); FHitResult H; const FVector Src = X.Comp ? X.Comp->GetComponentLocation() : Ear; const bool bWall = W->LineTraceSingleByChannel(H, Ear, Src, ECC_Camera, FCollisionQueryParams(NAME_None, false, P->GetPawn())); UE_LOG(LogMazeVoice, Display, TEXT("VOICEPOS %.2f dist %.0f wall %d level %.3f flat %d"), Now - RecAt, FVector::Dist(Ear, Src), bWall, X.Level, X.bFlat); } }
		if (RecStage == 1 && Now - RecAt > RecTo - FMath::Abs(RecFrom)) { RecStage = 2; UAudioMixerBlueprintLibrary::StopRecordingOutputToAnyPath(P, EAudioRecordingExportType::WavFile, TEXT("voice_rec"), FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SelfTest")) + TEXT("/")); UE_LOG(LogMazeVoice, Display, TEXT("VOICEREC done")); }
	}
#endif
	return true;
}
/** 40 ms of microphone: level, gate, then out. */
void UMazeVoice::TakeFrame(TArray<float>& F)
{
	const UMazeSettings* S = UMazeSettings::Get(); const AMazePlayerController* P = PC(); float Sum = 0.f; const float K = FMath::Exp(-2.f * PI * 90.f / Rate);
	// Desk thumps and mains hum out first.
	for (float& V : F) { const float Y = V - HpX + K * HpY; HpX = V; HpY = Y; V = Y; Sum += V * V; }
	// Then level it. Microphones differ by a factor of a hundred, so the gain follows how loud this person actually talks, only learns while they are talking, and leaves the hum of the room alone.
	auto Db = [](float X) { return 20.f * FMath::LogX(10.f, FMath::Max(X, 1.e-6f)); }; const float Lvl = RawDb = Db(FMath::Sqrt(Sum / F.Num())); Hum = FMath::Min(-30.f, Hum + (Lvl < Hum ? (Lvl - Hum) * .3f : FMath::Min(Lvl - Hum, .04f)));
	const bool bVoice = Lvl > Hum + 9.f && Lvl > -62.f; if (bVoice) { Talk += (Lvl - Talk) * (Lvl > Talk ? .35f : .06f); }
	const float Aim = -19.f + FMath::Clamp(Db(FMath::Max(S->MicVolume, .01f)), -40.f, 4.f); Boost += FMath::Clamp(FMath::Clamp(Aim - Talk, -40.f, 34.f) - Boost, -3.f, .5f);
	const float Now2 = FMath::Pow(10.f, Boost / 20.f), Was = Last; Last = Now2; Sum = 0.f; for (int32 I = 0; I < F.Num(); ++I) { F[I] *= FMath::Lerp(Was, Now2, float(I) / F.Num()); Sum += FMath::Square(FMath::Min(1.f, FMath::Abs(F[I]))); }
	const float Rms = FMath::Sqrt(Sum / F.Num()), M = ToMeter(Rms), Len = float(Frame) / Rate; Polish.Run(F.GetData(), F.Num(), bVoice); float Sent2 = 0.f; for (const float V : F) { Sent2 += V * V; } OutDb = Db(FMath::Sqrt(Sent2 / F.Num())); MeterA = FMath::Max(MeterA, bVoice || S->VoiceMode != Open ? M : FMath::Min(M, S->MicGate * .95f));
	bool bTalk = false; if (S->VoiceMode == Open) { if (bVoice && M > S->MicGate) { Hold = .45f; } else { Hold -= Len; } bTalk = Hold > .001f; } else if (S->VoiceMode == Push) { Hold = WantKey() ? .16f : Hold - Len; bTalk = Hold > .001f; } else { Hold = 0.f; } if (bTone && !bToneKey) { bTalk = true; }
	const float To = bTalk ? 1.f : 0.f, From = Gain; TArray<int16> Raw; Raw.SetNumUninitialized(Frame); for (int32 I = 0; I < Frame; ++I) { Raw[I] = int16(FMath::Clamp(F[I], -1.f, 1.f) * 32767.f); }
	if (bTest)
	{
		// Exactly what the others would get. Push to talk is left open here so it can be heard at all.
		if (!Echo.Comp) { USoundWaveProcedural* Wv = nullptr; Echo.Comp = Make(Wv, true); Echo.Wave = Wv; } const float G = S->VoiceMode == Open && !bTalk ? 0.f : 1.f; TArray<int16> E = Raw; for (int16& V : E) { V = int16(V * G); } if (Echo.Comp) { Echo.Comp->SetVolumeMultiplier(FMath::Max(.001f, S->VolVoice * 1.3f)); } Feed(Echo, reinterpret_cast<const uint8*>(E.GetData()), E.Num() * 2); bSending = false; return;
	}
	if (!P || P->GetNetMode() == NM_Standalone) { bSending = false; return; }
	if (bTalk)
	{
		// The gate opens a moment late, so the start of the word comes from what was kept back.
		if (!bSending) { if (Enc) { Enc->Reset(); } if (S->VoiceMode == Open) { for (const TArray<int16>& B : Before) { SendFrame(B); } } else if (From < 1.f) { for (int32 I = 0; I < 240; ++I) { Raw[I] = int16(Raw[I] * (I / 240.f)); } } }
		if (Hold - Len <= .001f && (!bTone || bToneKey)) { for (int32 I = 0; I < Frame; ++I) { Raw[I] = int16(Raw[I] * (1.f - float(I) / Frame)); } }
		SendFrame(Raw); Before.Reset();
	}
	else { Before.Add(MoveTemp(Raw)); if (Before.Num() > 2) { Before.RemoveAt(0); } }
	bSending = bTalk; Gain = To;
}
void UMazeVoice::SendFrame(const TArray<int16>& Pcm)
{
	AMazePlayerController* P = PC(); if (!P) { return; }
	if (!Enc) { Enc = FVoiceModule::Get().CreateVoiceEncoder(Rate, 1, EAudioEncodeHint::VoiceEncode_Voice); if (!Enc) { static bool bSaid = false; if (!bSaid) { bSaid = true; UE_LOG(LogMazeVoice, Error, TEXT("no voice encoder")); } return; } Enc->SetBitrate(48000); Enc->SetComplexity(10); }	// left alone, the engine encodes at nearly its lowest quality
	uint8 Buf[1024]; uint32 N = sizeof(Buf) - 1; Enc->Encode(reinterpret_cast<const uint8*>(Pcm.GetData()), Pcm.Num() * 2, Buf + 1, N); if (!N || N > 600) { return; } Buf[0] = Seq++; ++Sent; P->ServerVoice(TArray<uint8>(Buf, N + 1));
}

// ---------------------------------------------------------------- hearing the others
USoundAttenuation* UMazeVoice::Atten()
{
	if (!Att)
	{
		Att = NewObject<USoundAttenuation>(this); FSoundAttenuationSettings& A = Att->Attenuation; A.bAttenuate = true; A.bSpatialize = true; A.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound; A.dBAttenuationAtMax = -19.f; A.AttenuationShapeExtents = FVector(900.f); A.FalloffDistance = Reach - 900.f; A.NonSpatializedRadiusStart = 90.f; A.NonSpatializedRadiusEnd = 30.f;
		// Far away and round corners a voice goes dull before it goes quiet.
		A.bAttenuateWithLPF = true; A.LPFRadiusMin = 2000.f; A.LPFRadiusMax = Reach; A.LPFFrequencyAtMin = 20000.f; A.LPFFrequencyAtMax = 4000.f; A.bEnableOcclusion = true; A.OcclusionTraceChannel = ECC_Camera; A.OcclusionLowPassFilterFrequency = 2800.f; A.OcclusionVolumeAttenuation = .7f; A.OcclusionInterpolationTime = .2f; A.bUseComplexCollisionForOcclusion = false;
	}
	return Att;
}
UAudioComponent* UMazeVoice::Make(USoundWaveProcedural*& Wave, bool bFlat)
{
	UWorld* W = GetGameInstance()->GetWorld(); if (!W) { return nullptr; }
	Wave = NewObject<USoundWaveProcedural>(this); Wave->SetSampleRate(Rate); Wave->NumChannels = 1; Wave->Duration = INDEFINITELY_LOOPING_DURATION; Wave->SoundGroup = SOUNDGROUP_Voice; Wave->bLooping = false; Wave->VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
	UAudioComponent* C = UGameplayStatics::CreateSound2D(W, Wave, 1.f, 1.f, 0.f, nullptr, false, false); if (!C) { return nullptr; }
	C->bIsUISound = bFlat; C->bAllowSpatialization = !bFlat; if (!bFlat) { C->AttenuationSettings = Atten(); } C->Priority = 5.f; return C;
}
void UMazeVoice::Place(FMazeSpeaker& S)
{
	const AMazePlayerController* P = PC(); const UMazeSettings* G = UMazeSettings::Get(); const AMazePlayerState* Me = P ? P->Me() : nullptr; const UWorld* W = GetGameInstance()->GetWorld(); const AMazeGameState* GS = W ? W->GetGameState<AMazeGameState>() : nullptr; if (!Me || !GS || !IsValid(S.Who)) { return; }
	// In the lobby, or once out of the maze, there is no distance between people.
	const bool bFlat = !GS->bRunning || (S.Who->bOut && Me->bOut); if (S.Comp && S.bFlat != bFlat) { S.Comp->Stop(); S.Comp->DestroyComponent(); S.Comp = nullptr; S.Wave = nullptr; S.bGoing = false; S.Wait.Reset(); }
	if (!S.Comp) { USoundWaveProcedural* Wv = nullptr; S.bFlat = bFlat; S.Comp = Make(Wv, bFlat); S.Wave = Wv; if (!S.Comp) { return; } }
	const APawn* T = S.Who->GetPawn(); if (!bFlat && T) { S.Comp->SetWorldLocation(T->GetPawnViewLocation()); }
	S.Comp->SetVolumeMultiplier(FMath::Max(.001f, G->VolVoice * 1.3f)); if (!S.Comp->IsPlaying()) { S.Comp->Play(); }
}
void UMazeVoice::Feed(FMazeSpeaker& S, const uint8* Pcm, int32 Bytes)
{
	if (!S.Wave || Bytes <= 0) { return; } if (S.Comp && !S.Comp->IsPlaying()) { S.Comp->Play(); }
	const int32 Queued = S.Wave->GetAvailableAudioByteCount(), Ms = Rate * 2 / 1000; if (S.bGoing && Queued <= 0) { S.bGoing = false; }
	// Never let a voice fall behind the person: after a hiccup, jump forward once instead of staying late.
	if (S.bGoing) { if (Queued > 360 * Ms) { S.bSkip = true; } if (S.bSkip && Queued > 120 * Ms) { ++S.Dropped; return; } S.bSkip = false; S.Wave->QueueAudio(Pcm, Bytes); S.Fed += Bytes; return; }
	// A short cushion first, so an uneven connection doesn't chop words up.
	S.Wait.Append(Pcm, Bytes); if (S.Wait.Num() >= 100 * Ms) { S.Wave->QueueAudio(S.Wait.GetData(), S.Wait.Num()); S.Fed += S.Wait.Num(); S.Wait.Reset(); S.bGoing = true; S.bSkip = false; }
}
void UMazeVoice::Hear(AMazePlayerState* From, const TArray<uint8>& Data)
{
	const UMazeSettings* G = UMazeSettings::Get(); const AMazePlayerController* P = PC(); if (!G || G->VoiceMode == Off || !P || !IsValid(From) || From == P->Me() || Data.Num() < 3 || Data.Num() > 700 || !GetGameInstance()->GetWorld() || GetGameInstance()->GetWorld()->bIsTearingDown) { return; }
	FMazeSpeaker* S = Speakers.FindByPredicate([From](const FMazeSpeaker& X) { return X.Who == From; });
	if (!S) { S = &Speakers.AddDefaulted_GetRef(); S->Who = From; S->Decoder = FVoiceModule::Get().CreateVoiceDecoder(Rate, 1); } if (!S->Decoder) { return; }
	const double Now = FPlatformTime::Seconds(); const uint8 Q = Data[0]; int32 Gap = 0;
	if (S->bSeq && Now - S->Last < 1.) { const uint8 D = uint8(Q - S->Seq); if (D == 0 || D > 128) { return; } Gap = D - 1; S->Lost += Gap; } S->Seq = Q; S->bSeq = true; S->Last = Now; ++S->Got; Place(*S);
	static TArray<uint8> Out; Out.SetNumUninitialized(48 * 1024, EAllowShrinking::No); uint32 N = Out.Num(); S->Decoder->Decode(Data.GetData() + 1, Data.Num() - 1, Out.GetData(), N); if (!N || N > uint32(Frame * 8)) { return; }
	const int16* V = reinterpret_cast<const int16*>(Out.GetData()); double Sum = 0.; for (uint32 I = 0; I < N / 2; ++I) { Sum += FMath::Square(V[I] / 32768.); } S->Level = float(FMath::Sqrt(Sum / (N / 2)));
	// One lost packet is covered with a fading copy of the next one rather than a hole.
	if (Gap == 1 && S->bGoing) { TArray<int16> Fill(V, N / 2); for (int32 I = 0; I < Fill.Num(); ++I) { Fill[I] = int16(Fill[I] * .4f * FMath::Sin(PI * I / Fill.Num())); } Feed(*S, reinterpret_cast<const uint8*>(Fill.GetData()), Fill.Num() * 2); }
	Feed(*S, Out.GetData(), N);
}
float UMazeVoice::Talking(const AMazePlayerState* Who) const
{
	const AMazePlayerController* P = PC(); if (P && Who == P->Me()) { return bSending ? FMath::Max(.15f, MeterA) : 0.f; }
	const FMazeSpeaker* S = Speakers.FindByPredicate([Who](const FMazeSpeaker& X) { return X.Who == Who; }); return S && FPlatformTime::Seconds() - S->Last < .25 ? FMath::Max(.15f, ToMeter(S->Level)) : 0.f;
}
