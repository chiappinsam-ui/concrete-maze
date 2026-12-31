#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MazeUpdate.generated.h"

/** Looks for a newer version on the game's GitHub page, downloads its installer and hands over to it. */
UCLASS()
class CONCRETEMAZE_API UMazeUpdate : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	enum class EState : uint8 { None, Ready, Downloading, Checking, Starting, Failed };
	virtual void Initialize(FSubsystemCollectionBase& C) override;
	virtual void Deinitialize() override;
	static UMazeUpdate* Get(const UObject* Ctx);
	static FString Version();
	void Check();
	void Start();
	void Cancel();
	EState State = EState::None; int32 Serial = 0;	// goes up every time the state changes
	FString Latest, Error; int64 Size = 0, Got = 0; float Rate = 0.f;
private:
	FString Url, Hash; int32 Try = 0; double LastAt = 0.; int64 LastGot = 0; TSharedPtr<class IHttpRequest, ESPMode::ThreadSafe> Req;
	void Set(EState S, const FString& Why = FString()); void Verify(const FString& Part); void Launch(const FString& Exe);
};
