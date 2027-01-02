#include "MazeSettings.h"
#include "Engine/Engine.h"
#include "AudioDevice.h"
#include "HAL/IConsoleManager.h"

static void SetCVar(const TCHAR* Name, float Value)
{
	if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name)) { Var->Set(Value, ECVF_SetByGameSetting); }
}
UMazeSettings::UMazeSettings() { SetExtraDefaults(); }
UMazeSettings* UMazeSettings::Get() { return Cast<UMazeSettings>(GEngine->GetGameUserSettings()); }
void UMazeSettings::SetExtraDefaults()
{
	MouseSensitivity = 1.f; FieldOfView = 90.f; Brightness = 1.f; RenderScale = 67.f; VolMaster = .8f; VolEffects = 1.f; VolAmbience = .8f;
	VoiceMode = 1; MicDevice.Reset(); MicVolume = 1.f; MicGate = .35f; VolVoice = 1.f;
	bInvertY = false; bToggleCrouch = false; bHeadBob = true; bFemale = false; bThirdPerson = false; PlayerName = TEXT("Runner"); LastAddress.Reset();
	bMotionBlur = true; bVolumetricFog = true; bRayTracing = false; bShowFPS = false; bFirstRunDone = false;
}
void UMazeSettings::SetToDefaults() { Super::SetToDefaults(); SetExtraDefaults(); }
void UMazeSettings::ApplyNonResolutionSettings()
{
	SetResolutionScaleValueEx(RenderScale);
	Super::ApplyNonResolutionSettings();
	ApplyExtras();
}
int32 UMazeSettings::GetPreset() const
{
	const int32 L = GetViewDistanceQuality();
	for (int32 Q : { GetShadowQuality(), GetGlobalIlluminationQuality(), GetReflectionQuality(), GetAntiAliasingQuality(), GetTextureQuality(), GetVisualEffectQuality(), GetPostProcessingQuality(), GetFoliageQuality(), GetShadingQuality() }) { if (Q != L) { return -1; } }
	return L;
}
void UMazeSettings::ApplyExtras()
{
	SetCVar(TEXT("r.MotionBlur.Amount"), bMotionBlur ? -1.f : 0.f);
	SetCVar(TEXT("r.VolumetricFog"), bVolumetricFog ? 1.f : 0.f);
	// With ray tracing off, nothing is kept ready for it either. Keeping it ready cost a seventh of the frame.
	SetCVar(TEXT("r.RayTracing.Enable"), bRayTracing ? 1.f : 0.f); SetCVar(TEXT("r.Lumen.HardwareRayTracing"), bRayTracing ? 1.f : 0.f);
	if (GEngine) { if (FAudioDeviceHandle Dev = GEngine->GetMainAudioDevice()) { Dev->SetTransientPrimaryVolume(VolMaster); } }
	if (GEngine) { GEngine->DisplayGamma = 2.2f * Brightness; }
}
