#include "MazeUpdate.h"
#include "Async/Async.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "GeneralProjectSettings.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#include <bcrypt.h>
#include "Windows/HideWindowsPlatformTypes.h"
DEFINE_LOG_CATEGORY_STATIC(LogMazeUpdate, Log, All);
static const TCHAR* Latest_ = TEXT("https://api.github.com/repos/chiappinsam-ui/concrete-maze/releases/latest");
static const TCHAR* Files_ = TEXT("https://github.com/chiappinsam-ui/concrete-maze/releases/download/");	// nothing from anywhere else is ever run
static const TCHAR* Setup_ = TEXT("ConcreteMaze-Setup.exe");

static FString Folder() { return FPaths::Combine(FPlatformProcess::UserTempDir(), TEXT("ConcreteMazeUpdate")); }
static bool Newer(const FString& A, const FString& B)
{
	TArray<FString> X, Y; A.ParseIntoArray(X, TEXT(".")); B.ParseIntoArray(Y, TEXT("."));
	for (int32 I = 0; I < 4; ++I) { const int32 P = X.IsValidIndex(I) ? FCString::Atoi(*X[I]) : 0, Q = Y.IsValidIndex(I) ? FCString::Atoi(*Y[I]) : 0; if (P != Q) { return P > Q; } }
	return false;
}
static FString Sha256(const FString& File)
{
	TUniquePtr<FArchive> In(IFileManager::Get().CreateFileReader(*File)); if (!In) { return FString(); }
	BCRYPT_ALG_HANDLE Alg = nullptr; BCRYPT_HASH_HANDLE H = nullptr; uint8 Out[32]; bool bOk = BCryptOpenAlgorithmProvider(&Alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0 && BCryptCreateHash(Alg, &H, nullptr, 0, nullptr, 0, 0) >= 0;
	TArray<uint8> Buf; Buf.SetNumUninitialized(4 << 20);
	for (int64 Left = In->TotalSize(); bOk && Left > 0;) { const int64 N = FMath::Min<int64>(Left, Buf.Num()); In->Serialize(Buf.GetData(), N); bOk = !In->IsError() && BCryptHashData(H, Buf.GetData(), ULONG(N), 0) >= 0; Left -= N; }
	bOk = bOk && BCryptFinishHash(H, Out, 32, 0) >= 0; if (H) { BCryptDestroyHash(H); } if (Alg) { BCryptCloseAlgorithmProvider(Alg, 0); }
	return bOk ? BytesToHex(Out, 32).ToLower() : FString();
}

UMazeUpdate* UMazeUpdate::Get(const UObject* Ctx) { const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr; UGameInstance* G = W ? W->GetGameInstance() : nullptr; return G ? G->GetSubsystem<UMazeUpdate>() : nullptr; }
FString UMazeUpdate::Version() { return GetDefault<UGeneralProjectSettings>()->ProjectVersion; }
void UMazeUpdate::Set(EState S, const FString& Why) { State = S; Error = Why; ++Serial; UE_LOG(LogMazeUpdate, Display, TEXT("state %d %s"), int32(S), *Why); }
void UMazeUpdate::Initialize(FSubsystemCollectionBase& C)
{
	Super::Initialize(C);
#if UE_BUILD_SHIPPING
	Check();
#else
	if (FParse::Param(FCommandLine::Get(), TEXT("MazeUpdate"))) { Check(); }
#endif
}
void UMazeUpdate::Deinitialize() { ++Try; if (Req) { Req->OnProcessRequestComplete().Unbind(); Req->CancelRequest(); Req.Reset(); } Super::Deinitialize(); }
void UMazeUpdate::Check()
{
	// Whatever the last update left behind. Files another copy of the game is using stay put.
	IFileManager& F = IFileManager::Get(); TArray<FString> Old; F.FindFiles(Old, *(Folder() / TEXT("*")), true, false); for (const FString& O : Old) { F.Delete(*(Folder() / O), false, false, true); }
	auto R = FHttpModule::Get().CreateRequest(); R->SetURL(Latest_); R->SetVerb(TEXT("GET")); R->SetHeader(TEXT("Accept"), TEXT("application/vnd.github+json")); R->SetHeader(TEXT("User-Agent"), TEXT("ConcreteMaze")); R->SetTimeout(20.f);
	R->OnProcessRequestComplete().BindWeakLambda(this, [this](FHttpRequestPtr, FHttpResponsePtr A, bool bOk)
	{
		// No internet or no answer just means no button.
		if (!bOk || !A || A->GetResponseCode() != 200) { UE_LOG(LogMazeUpdate, Display, TEXT("no answer %d"), A ? A->GetResponseCode() : 0); return; }
		TSharedPtr<FJsonObject> J; FString Tag; if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(A->GetContentAsString()), J) || !J || !J->TryGetStringField(TEXT("tag_name"), Tag)) { return; }
		Tag.RemoveFromStart(TEXT("v")); if (!Newer(Tag, Version())) { UE_LOG(LogMazeUpdate, Display, TEXT("up to date, %s"), *Version()); return; }
		const TArray<TSharedPtr<FJsonValue>>* Assets = nullptr; if (!J->TryGetArrayField(TEXT("assets"), Assets)) { return; }
		for (const TSharedPtr<FJsonValue>& V : *Assets)
		{
			const TSharedPtr<FJsonObject>* O = nullptr; FString Name, U, D; if (!V->TryGetObject(O) || !(*O)->TryGetStringField(TEXT("name"), Name) || Name != Setup_) { continue; }
			(*O)->TryGetStringField(TEXT("browser_download_url"), U); (*O)->TryGetStringField(TEXT("digest"), D); (*O)->TryGetNumberField(TEXT("size"), Size);
			if (U.StartsWith(Files_, ESearchCase::CaseSensitive) && D.RemoveFromStart(TEXT("sha256:")) && D.Len() == 64 && Size > 0) { Url = U; Hash = D.ToLower(); Latest = Tag; Set(EState::Ready); }
		}
	});
	R->ProcessRequest();
}
void UMazeUpdate::Start()
{
	if (State != EState::Ready && State != EState::Failed) { return; }
	const FString Dir = Folder(); IFileManager::Get().MakeDirectory(*Dir, true); uint64 Total = 0, Free = 0;
	// Room for the installer and for what it unpacks.
	if (FPlatformMisc::GetDiskTotalAndFreeSpace(Dir, Total, Free) && Free < uint64(Size) * 5 / 2) { Set(EState::Failed, FString::Printf(TEXT("Not enough free space. It needs about %.1f GB"), double(Size) * 2.5 / 1e9)); return; }
	const int32 T = ++Try; const FString Part = Dir / FString::Printf(TEXT("%s-%d-%d.part"), *Latest, FPlatformProcess::GetCurrentProcessId(), T); FArchive* Raw = IFileManager::Get().CreateFileWriter(*Part);
	if (!Raw) { Set(EState::Failed, TEXT("Couldn't save the download")); return; }
	TSharedRef<FArchive> Out = MakeShareable(Raw); Got = LastGot = 0; Rate = 0.f; LastAt = FPlatformTime::Seconds();
	Req = FHttpModule::Get().CreateRequest(); Req->SetURL(Url); Req->SetVerb(TEXT("GET")); Req->SetHeader(TEXT("User-Agent"), TEXT("ConcreteMaze")); Req->SetTimeout(4.f * 3600.f); Req->SetActivityTimeout(45.f); Req->SetResponseBodyReceiveStream(Out);
	Req->OnRequestProgress64().BindWeakLambda(this, [this, T](FHttpRequestPtr, uint64, uint64 In)
	{
		if (T != Try) { return; } Got = int64(In); const double Now = FPlatformTime::Seconds(); if (Now - LastAt > .5) { const float R = float((Got - LastGot) / (Now - LastAt)); Rate = Rate > 0.f ? FMath::Lerp(Rate, R, .3f) : R; LastAt = Now; LastGot = Got; }
	});
	Req->OnProcessRequestComplete().BindWeakLambda(this, [this, T, Part, Out](FHttpRequestPtr, FHttpResponsePtr A, bool bOk)
	{
		const bool bSaved = Out->Close() && !Out->IsError(); const int32 Code = A ? A->GetResponseCode() : 0;
		if (T != Try) { IFileManager::Get().Delete(*Part, false, false, true); return; }
		Req.Reset(); if (bOk && Code == 200 && bSaved) { Verify(Part); return; }
		UE_LOG(LogMazeUpdate, Display, TEXT("download failed ok %d code %d saved %d"), bOk, Code, bSaved); IFileManager::Get().Delete(*Part, false, false, true); Set(EState::Failed, bSaved ? TEXT("The download stopped. Check your internet and try again") : TEXT("Couldn't save the download"));
	});
	Set(EState::Downloading); Req->ProcessRequest();
}
void UMazeUpdate::Cancel()
{
	if (State == EState::Downloading || State == EState::Checking || State == EState::Failed) { ++Try; auto R = Req; Req.Reset(); Set(EState::Ready); if (R) { R->CancelRequest(); } }
}
void UMazeUpdate::Verify(const FString& Part)
{
	Set(EState::Checking); const int32 T = Try;
	Async(EAsyncExecution::Thread, [W = TWeakObjectPtr<UMazeUpdate>(this), Part, T, Want = Hash, Bytes = Size]()
	{
		const bool bGood = IFileManager::Get().FileSize(*Part) == Bytes && Sha256(Part) == Want; const FString Exe = FPaths::Combine(FPaths::GetPath(Part), Setup_);
		const bool bMoved = bGood && IFileManager::Get().Move(*Exe, *Part, true, true, false, true); if (!bMoved) { IFileManager::Get().Delete(*Part, false, false, true); }
		AsyncTask(ENamedThreads::GameThread, [W, T, Exe, bGood, bMoved]() { UMazeUpdate* U = W.Get(); if (!U || U->Try != T) { return; } if (bMoved) { U->Launch(Exe); } else { U->Set(EState::Failed, bGood ? TEXT("Couldn't save the download") : TEXT("The download was damaged. Try again")); } });
	});
}
void UMazeUpdate::Launch(const FString& Exe)
{
	Set(EState::Starting); FString App = FPaths::ConvertRelativePathToFull(FPaths::RootDir()); FPaths::MakePlatformFilename(App); while (App.EndsWith(TEXT("\\"))) { App.LeftChopInline(1); }
	FString File = FPaths::ConvertRelativePathToFull(Exe), Dir = FPaths::GetPath(File); FPaths::MakePlatformFilename(File); FPaths::MakePlatformFilename(Dir);
	// The installer waits for this program to close, replaces it and opens it again.
	const FString Args = FString::Printf(TEXT("/SILENT /SUPPRESSMSGBOXES /NORESTART /UPDATE=1 /WAITPID=%u /DIR=\"%s\""), FPlatformProcess::GetCurrentProcessId(), *App);
	FProcHandle H = FPlatformProcess::CreateProc(*File, *Args, true, false, false, nullptr, 0, *Dir, nullptr); if (!H.IsValid()) { Set(EState::Failed, TEXT("Couldn't start the installer")); return; }
	FPlatformProcess::CloseProc(H); FPlatformMisc::RequestExit(false);
}
