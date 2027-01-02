#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "MazeSettings.generated.h"

/** Everything on the settings screen. Saved to GameUserSettings.ini automatically. */
UCLASS(config = GameUserSettings, configdonotcheckdefaults)
class CONCRETEMAZE_API UMazeSettings : public UGameUserSettings
{
	GENERATED_BODY()
public:
	UMazeSettings();
	static UMazeSettings* Get();
	virtual void SetToDefaults() override;
	virtual void ApplyNonResolutionSettings() override;
	void ApplyExtras();
	/** 0-4 when every detail row matches, -1 when mixed. */
	int32 GetPreset() const;

	UPROPERTY(config) float MouseSensitivity;
	UPROPERTY(config) float FieldOfView;
	UPROPERTY(config) float Brightness;
	UPROPERTY(config) float RenderScale;
	UPROPERTY(config) float VolMaster;
	UPROPERTY(config) float VolEffects;
	UPROPERTY(config) float VolAmbience;
	/** 0 off, 1 push to talk, 2 open mic. */
	UPROPERTY(config) int32 VoiceMode;
	/** Empty for whatever Windows uses. */
	UPROPERTY(config) FString MicDevice;
	UPROPERTY(config) float MicVolume;
	UPROPERTY(config) float MicGate;
	UPROPERTY(config) float VolVoice;
	UPROPERTY(config) bool bInvertY;
	UPROPERTY(config) bool bToggleCrouch;
	UPROPERTY(config) bool bHeadBob;
	UPROPERTY(config) bool bMotionBlur;
	UPROPERTY(config) bool bVolumetricFog;
	UPROPERTY(config) bool bRayTracing;
	UPROPERTY(config) bool bShowFPS;
	UPROPERTY(config) FString PlayerName;
	UPROPERTY(config) FString LastAddress;
	UPROPERTY(config) bool bFemale;
	UPROPERTY(config) bool bThirdPerson;
	UPROPERTY(config) bool bFirstRunDone;
	/** Goes up when the quality levels are tuned again, so old picks are looked at once more. */
	UPROPERTY(config) int32 Tuned = 0;
private:
	void SetExtraDefaults();
};
