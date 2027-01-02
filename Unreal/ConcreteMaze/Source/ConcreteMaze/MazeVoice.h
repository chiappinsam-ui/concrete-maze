#pragma once
#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MazeVoice.generated.h"
class AMazePlayerController; class AMazePlayerState; class UAudioComponent; class USoundAttenuation; class USoundWaveProcedural; class IVoiceDecoder; class IVoiceEncoder; struct FMazeMic;
namespace Audio { class FAudioCapture; }

/** Makes a voice easy to hear: a lift where the consonants are, loud and soft words brought together, hiss turned down between words, and a ceiling so nothing crackles. */
struct FMazePolish
{
	void Run(float* F, int32 N, bool bVoice);
private:
	float X1 = 0.f, X2 = 0.f, Y1 = 0.f, Y2 = 0.f, Env = 0.f, Lim = 1.f, Floor = 1.f, Hold = 0.f;
};

/** One other player's voice coming out of their head. */
USTRUCT()
struct FMazeSpeaker
{
	GENERATED_BODY()
	UPROPERTY() TObjectPtr<AMazePlayerState> Who;
	UPROPERTY() TObjectPtr<USoundWaveProcedural> Wave;
	UPROPERTY() TObjectPtr<UAudioComponent> Comp;
	TSharedPtr<IVoiceDecoder> Decoder; TArray<uint8> Wait; double Last = 0.; float Level = 0.f; uint8 Seq = 0; bool bFlat = false, bGoing = false, bSeq = false, bSkip = false; int64 Fed = 0; int32 Got = 0, Lost = 0, Dropped = 0, Dry = 0;
};

/** Proximity voice chat: microphone to Opus to the host, who passes it on to whoever is close enough to hear it. */
UCLASS()
class CONCRETEMAZE_API UMazeVoice : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	enum EMode { Off, Push, Open };
	static UMazeVoice* Get(const UObject* Ctx);
	virtual void Initialize(FSubsystemCollectionBase& C) override;
	virtual void Deinitialize() override;
	/** A packet from another player has arrived. */
	void Hear(AMazePlayerState* From, const TArray<uint8>& Data);
	/** How loudly this player is heard talking right now, 0 when they are not. */
	float Talking(const AMazePlayerState* Who) const;
	bool Sending() const { return bSending; }
	/** Microphone level for the meter, 0 to 1. The open mic line sits on the same scale. */
	float Meter() const { return MeterA; }
	static float ToMeter(float Rms) { return FMath::Clamp((20.f * FMath::LogX(10.f, FMath::Max(Rms, 1.e-6f)) + 60.f) / 60.f, 0.f, 1.f); }
	TArray<FString> Devices();
	/** Settings page: play the microphone back to its owner. */
	void SetTest(bool b); bool Testing() const { return bTest; }
	/** Push to talk held inside a menu, where the game itself gets no keys. */
	bool bMenuKey = false;
	/** Tests: how many packets have gone out, and what the microphone is called. */
	int32 SentSoFar() const { return Sent; } bool MicOpen() const { return Cap.IsValid(); } int32 MicRate() const;
	/** Nothing is coming from the microphone at all. */
	FString Trouble() const;
	static constexpr int32 Rate = 24000;
	static constexpr int32 Frame = 960;	// 40 ms
	static constexpr float Reach = 4000.f;	// cm, silent beyond this
private:
	bool Tick(float Dt); void OpenMic(); void CloseMic(); void TakeFrame(TArray<float>& F); void SendFrame(const TArray<int16>& Pcm); void Place(FMazeSpeaker& S); void Feed(FMazeSpeaker& S, const uint8* Pcm, int32 Bytes); void Clear(); void OnWorldGone(UWorld* W, bool, bool);
	bool WantKey() const; AMazePlayerController* PC() const; USoundAttenuation* Atten(); UAudioComponent* Make(USoundWaveProcedural*& Wave, bool bFlat);
	TSharedPtr<Audio::FAudioCapture> Cap; TSharedPtr<FMazeMic, ESPMode::ThreadSafe> Mic; FString OpenName; double OpenedAt = 0., RetryAt = 0.; TSharedPtr<IVoiceEncoder> Enc; bool bTone = false, bToneKey = false; double ToneAt = 0.; float TonePhase = 0.f;
	TArray<float> In; TArray<TArray<int16>> Before; bool bSending = false, bTest = false, bOpenFail = false; float MeterA = 0.f, Hold = 0.f, HpX = 0.f, HpY = 0.f, Gain = 0.f; uint8 Seq = 0; int32 Sent = 0; double NextLog = 0., RecAt = 0., NextPos = 0.; int32 RecStage = 0;
	UPROPERTY() TArray<FMazeSpeaker> Speakers; UPROPERTY() FMazeSpeaker Echo; UPROPERTY() TObjectPtr<USoundAttenuation> Att;
	/** Everybody is brought to the same loudness, whatever their microphone does. Decibels: the room's hum, how loud this person talks, what is being added, and the last gain used. */
	float Hum = -60.f, Talk = -38.f, Boost = 19.f, Last = 8.9f, RawDb = -90.f, OutDb = -90.f;
	FMazePolish Polish; TArray<uint8> Said; int32 SaidAt = 0;
	FTSTicker::FDelegateHandle Ticker;
};
