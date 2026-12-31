#include "MazeMenu.h"
#include "MazeGame.h"
#include "MazeSettings.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Fonts/CompositeFont.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Colors/SComplexGradient.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBar.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
extern ENGINE_API float GAverageFPS;
extern ENGINE_API float GAverageMS;

enum class EFace : uint8 { Stencil, Bold, Text };
static FSlateFontInfo Font(EFace Face, int32 Size, int32 Spacing = 0)
{
	static const TSharedPtr<const FCompositeFont> Fonts[3] = {
		MakeShared<FStandaloneCompositeFont>(NAME_None, FPaths::ProjectContentDir() / TEXT("Maze/UI/MazeStencil-Black.ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad),
		MakeShared<FStandaloneCompositeFont>(NAME_None, FPaths::ProjectContentDir() / TEXT("Maze/UI/MazeSans-Bold.ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad),
		MakeShared<FStandaloneCompositeFont>(NAME_None, FPaths::ProjectContentDir() / TEXT("Maze/UI/MazeSans-Medium.ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad) };
	FSlateFontInfo F(Fonts[int32(Face)], Size); F.LetterSpacing = Spacing; return F;
}
static const FLinearColor Ink(.90f, .89f, .85f), Dim(.52f, .52f, .49f), Oxide(.76f, .135f, .022f), Soot(.012f, .011f, .010f);
static const FSlateBrush* White() { static const FSlateColorBrush B(FLinearColor::White); return &B; }
static TSharedRef<STextBlock> Label(const FString& T, const FSlateFontInfo& F, const FLinearColor& C) { return SNew(STextBlock).Text(FText::FromString(T)).Font(F).ColorAndOpacity(C); }

// ---------------------------------------------------------------- button
void SMazeButton::Construct(const FArguments& A)
{
	PC = A._PC; Do = A._Do; Delay = A._Delay; bActive = A._bActive; Sound = A._Sound; const float Pad = A._Size * .34f;
	ChildSlot.HAlign(HAlign_Left)
	[
		SNew(SOverlay)
		+ SOverlay::Slot().Padding(0, 2)[ SAssignNew(Slab, SImage).Image(White()).ColorAndOpacity(Oxide) ]
		+ SOverlay::Slot().Padding(Pad, A._Size * .05f, Pad * 1.6f + 16.f, A._Size * .09f)[ SAssignNew(Text, STextBlock).Text(FText::FromString(A._Label)).Font(Font(A._Size > 30 ? EFace::Stencil : EFace::Bold, A._Size, A._Size > 30 ? 30 : 50)) ]
	];
	Slab->SetRenderTransformPivot(FVector2D(0.f, .5f)); SetRenderOpacity(0.f);
}
void SMazeButton::Tick(const FGeometry& Geo, const double Now, const float Dt)
{
	SCompoundWidget::Tick(Geo, Now, Dt); Age += FMath::Min(Dt, .05f);
	const bool bHot = IsHovered() || HasKeyboardFocus() || bActive; Hot = FMath::FInterpTo(Hot, bHot ? 1.f : 0.f, Dt, bHot ? 22.f : 12.f);
	const float In = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp((Age - Delay) / .38f, 0.f, 1.f), 3.f);
	SetRenderOpacity(In); SetRenderTransform(FSlateRenderTransform(FVector2D((1.f - In) * -70.f, 0.f)));
	Slab->SetRenderOpacity(Hot > .02f ? 1.f : 0.f); Slab->SetRenderTransform(FSlateRenderTransform(Concatenate(FScale2D(FMath::Max(Hot, .001f), 1.f), FShear2D(-.16f, 0.f))));
	Text->SetRenderTransform(FSlateRenderTransform(FVector2D(Hot * 12.f, 0.f))); Text->SetColorAndOpacity(FLinearColor::LerpUsingHSV(Ink, Soot, FMath::Clamp(Hot * 1.3f - .2f, 0.f, 1.f)));
}
static void PlayUI(const TWeakObjectPtr<AMazePlayerController>& PC, const TCHAR* Name, float Pitch) { if (PC.IsValid()) { if (AMazeGameMode* GM = PC->GetWorld()->GetAuthGameMode<AMazeGameMode>()) { GM->Play2D(Name, 1.f, Pitch); } } }
void SMazeButton::OnMouseEnter(const FGeometry& Geo, const FPointerEvent& E) { SCompoundWidget::OnMouseEnter(Geo, E); if (!HasKeyboardFocus()) { FSlateApplication::Get().SetKeyboardFocus(AsShared(), EFocusCause::Mouse); } }
FReply SMazeButton::OnFocusReceived(const FGeometry& Geo, const FFocusEvent& E) { if (Age > .1f) { PlayUI(PC, TEXT("SW_UI_Hover"), FMath::FRandRange(.92f, 1.08f)); } return FReply::Handled(); }
FReply SMazeButton::Fire() { PlayUI(PC, *Sound.ToString(), 1.f); const TFunction<void()> F = Do; F(); return FReply::Handled(); }
FReply SMazeButton::OnMouseButtonDown(const FGeometry& Geo, const FPointerEvent& E) { return E.GetEffectingButton() == EKeys::LeftMouseButton ? Fire() : FReply::Unhandled(); }
FReply SMazeButton::OnKeyDown(const FGeometry& Geo, const FKeyEvent& Key) { const FKey K = Key.GetKey(); return K == EKeys::Enter || K == EKeys::SpaceBar || K == EKeys::Gamepad_FaceButton_Bottom ? Fire() : SCompoundWidget::OnKeyDown(Geo, Key); }

// ---------------------------------------------------------------- menu
void SMazeMenu::Construct(const FArguments& Args)
{
	PC = Args._PC; const EMazeScreen Scr = PC.IsValid() ? PC->Screen : EMazeScreen::Main;
	Bare = FButtonStyle().SetNormal(FSlateNoResource()).SetHovered(FSlateNoResource()).SetPressed(FSlateNoResource()).SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
	const FSlateColorBrush Thumb(Ink); FSlateBrush T1 = Thumb; T1.ImageSize = FVector2D(7, 24);
	Sld = FSliderStyle().SetNormalBarImage(FSlateColorBrush(FLinearColor(1, 1, 1, .16f))).SetHoveredBarImage(FSlateColorBrush(FLinearColor(1, 1, 1, .26f))).SetNormalThumbImage(T1).SetHoveredThumbImage(T1).SetBarThickness(6.f);
	Bar = FCoreStyle::Get().GetWidgetStyle<FScrollBarStyle>("ScrollBar"); const FSlateColorBrush Th(FLinearColor(1, 1, 1, .28f)); Bar.SetNormalThumbImage(Th).SetHoveredThumbImage(Th).SetDraggedThumbImage(Th).SetThickness(4.f);
	const float Blur = Scr == EMazeScreen::Main ? 0.f : 7.f;
	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()[ SNew(SBackgroundBlur).BlurStrength(Blur) ]
		+ SOverlay::Slot()[ SNew(SImage).Image(White()).ColorAndOpacity_Lambda([this, Scr]() { return FSlateColor(FLinearColor(.004f, .004f, .005f, bInSettings && !bPicking ? .74f : Scr == EMazeScreen::Main ? 0.f : .42f)); }) ]
		// Shade only the side the words sit on, so the maze stays visible behind them.
		+ SOverlay::Slot()[ SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(.52f)[ SNew(SComplexGradient).Orientation(Orient_Vertical).HasAlphaBackground(false).GradientColors(TArray<FLinearColor>{ FLinearColor(.003f, .003f, .004f, .93f), FLinearColor(.003f, .003f, .004f, .80f), FLinearColor(.003f, .003f, .004f, .34f), FLinearColor(.003f, .003f, .004f, 0.f) }) ] + SHorizontalBox::Slot().FillWidth(.48f) ]
		+ SOverlay::Slot().HAlign(HAlign_Left).Padding(FMargin(84, 60, 0, 54))[ SAssignNew(Holder, SBox) ]
	];
	Home();
}
void SMazeMenu::Sfx(const TCHAR* Name, float Pitch) const { PlayUI(PC, Name, Pitch); }
FVector2D SMazeMenu::ButtonCentre(int32 I) const { if (!Buttons.IsValidIndex(I)) { return FVector2D::ZeroVector; } const FGeometry G = Buttons[I]->GetCachedGeometry(); return FVector2D(G.LocalToAbsolute(FVector2D(40.f, G.GetLocalSize().Y * .5f))); }
FReply SMazeMenu::OnKeyDown(const FGeometry& Geo, const FKeyEvent& Key)
{
	if (Key.GetKey() == EKeys::Escape || Key.GetKey() == EKeys::Gamepad_FaceButton_Right)
	{
		if (bInSettings) { Sfx(TEXT("SW_UI_Back")); if (UMazeSettings* S = UMazeSettings::Get()) { S->SaveSettings(); } Home(); }
		else if (PC.IsValid() && PC->Screen == EMazeScreen::Pause) { PC->Resume(); }
		return FReply::Handled();
	}
	return SCompoundWidget::OnKeyDown(Geo, Key);
}
TSharedRef<SWidget> SMazeMenu::Button(const FString& L, TFunction<void()> Do, int32 Size, FName Sound, bool bActive)
{
	TSharedPtr<SMazeButton> B; SAssignNew(B, SMazeButton).PC(PC).Label(L).Size(Size).Sound(Sound).bActive(bActive).Do(Do).Delay(.05f + Buttons.Num() * .07f); Buttons.Add(B); return B.ToSharedRef();
}
void SMazeMenu::Show(TSharedRef<SWidget> Page)
{
	Holder->SetContent(Page);
	// Swapping pages destroys the focused button, so take focus back or Esc stops working.
	if (FSlateApplication::IsInitialized()) { FSlateApplication::Get().SetKeyboardFocus(AsShared(), EFocusCause::SetDirectly); }
}
void SMazeMenu::Home()
{
	bInSettings = bPicking = false; if (PC.IsValid()) { PC->bPicking = false; } Buttons.Reset(); if (!PC.IsValid()) { return; }
	TWeakObjectPtr<AMazePlayerController> P = PC; TSharedRef<SVerticalBox> V = SNew(SVerticalBox); const EMazeScreen Scr = PC->Screen;
	V->AddSlot().FillHeight(1.f)[ SNullWidget::NullWidget ];
	// On the main menu the title is painted on the doors themselves.
	if (Scr == EMazeScreen::Pause) { V->AddSlot().AutoHeight().Padding(0, 0, 0, 26)[ Label(TEXT("PAUSED"), Font(EFace::Stencil, 112), Ink) ]; }
	if (Scr == EMazeScreen::Won)
	{
		V->AddSlot().AutoHeight()[ Label(TEXT("YOU GOT OUT"), Font(EFace::Stencil, 112), Ink) ];
		V->AddSlot().AutoHeight().Padding(4, 0, 0, 30)[ Label(FString::Printf(TEXT("%d:%02d"), int32(PC->WonTime) / 60, int32(PC->WonTime) % 60), Font(EFace::Bold, 54), Oxide) ];
	}
	auto Add = [&](const FString& L, TFunction<void()> F, FName S = TEXT("SW_UI_Select")) { V->AddSlot().AutoHeight().Padding(-16, 1)[ Button(L, F, Scr == EMazeScreen::Main ? 64 : 48, S) ]; };
	if (Scr == EMazeScreen::Pause) { Add(TEXT("RESUME"), [P]() { if (P.IsValid()) { P->Resume(); } }); }
	Add(Scr == EMazeScreen::Main ? TEXT("PLAY") : Scr == EMazeScreen::Pause ? TEXT("RESTART") : TEXT("PLAY AGAIN"), [P]() { if (P.IsValid()) { P->Play(); } });
	if (Scr == EMazeScreen::Main) { Add(TEXT("CHARACTER"), [this]() { PickCharacter(); }); }
	Add(TEXT("SETTINGS"), [this]() { OpenSettings(0); });
	if (Scr != EMazeScreen::Main) { Add(TEXT("MAIN MENU"), [P]() { if (P.IsValid()) { P->ToMainMenu(); } }, TEXT("SW_UI_Back")); }
	Add(TEXT("LEAVE"), [this]() { ConfirmLeave(); }, TEXT("SW_UI_Back"));
	V->AddSlot().FillHeight(Scr == EMazeScreen::Main ? .45f : 1.f)[ SNullWidget::NullWidget ];
	Show(V);
}
void SMazeMenu::PickCharacter()
{
	// The body itself stands on the right, so picking one shows it straight away.
	bInSettings = bPicking = true; if (PC.IsValid()) { PC->bPicking = true; } Buttons.Reset(); TWeakObjectPtr<AMazePlayerController> P = PC; TSharedRef<SVerticalBox> V = SNew(SVerticalBox); UMazeSettings* S = UMazeSettings::Get();
	auto Pick = [this, P, S](bool bF) { S->bFemale = bF; S->SaveSettings(); if (P.IsValid()) { P->ShowOff(); } PickCharacter(); };
	V->AddSlot().FillHeight(1.f)[ SNullWidget::NullWidget ];
	V->AddSlot().AutoHeight().Padding(0, 0, 0, 18)[ Label(TEXT("WHO GOES IN?"), Font(EFace::Stencil, 72), Ink) ];
	V->AddSlot().AutoHeight().Padding(-16, 1)[ Button(TEXT("MALE"), [Pick]() { Pick(false); }, 48, TEXT("SW_UI_Tick"), !S->bFemale) ];
	V->AddSlot().AutoHeight().Padding(-16, 1)[ Button(TEXT("FEMALE"), [Pick]() { Pick(true); }, 48, TEXT("SW_UI_Tick"), S->bFemale) ];
	V->AddSlot().AutoHeight().Padding(-16, 22, 0, 0)[ Button(TEXT("BACK"), [this]() { Home(); }, 40, TEXT("SW_UI_Back")) ];
	V->AddSlot().FillHeight(.45f)[ SNullWidget::NullWidget ];
	Show(V);
}
void SMazeMenu::ConfirmLeave()
{
	bInSettings = true; Buttons.Reset(); TWeakObjectPtr<AMazePlayerController> P = PC; TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().FillHeight(1.f)[ SNullWidget::NullWidget ];
	V->AddSlot().AutoHeight().Padding(0, 0, 0, 22)[ Label(TEXT("LEAVE THE MAZE?"), Font(EFace::Stencil, 72), Ink) ];
	V->AddSlot().AutoHeight().Padding(-16, 1)[ Button(TEXT("LEAVE"), [P]() { if (P.IsValid()) { P->Leave(); } }, 48) ];
	V->AddSlot().AutoHeight().Padding(-16, 1)[ Button(TEXT("STAY"), [this]() { Home(); }, 48, TEXT("SW_UI_Back")) ];
	V->AddSlot().FillHeight(.8f)[ SNullWidget::NullWidget ];
	Show(V);
}
void SMazeMenu::Heading(TSharedRef<SVerticalBox> Box, const FString& Text) { Box->AddSlot().AutoHeight().Padding(12, 26, 0, 6)[ Label(Text, Font(EFace::Stencil, 25, 20), Oxide) ]; }
TSharedRef<SWidget> SMazeMenu::Row(const FString& Name, TSharedRef<SWidget> Control)
{
	TSharedPtr<SBorder> R;
	SAssignNew(R, SBorder).BorderImage(White()).Padding(FMargin(12, 5, 12, 5))
	[ SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[ Label(Name, Font(EFace::Text, 20, 15), Ink) ] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(330.f).HeightOverride(30.f).VAlign(VAlign_Center)[ Control ] ] ];
	TWeakPtr<SBorder> W = R; R->SetBorderBackgroundColor(TAttribute<FSlateColor>::CreateLambda([W]() { const TSharedPtr<SBorder> B = W.Pin(); return FSlateColor(FLinearColor(1, 1, 1, B && B->IsHovered() ? .075f : 0.f)); }));
	return R.ToSharedRef();
}
void SMazeMenu::Option(TSharedRef<SVerticalBox> Box, const FString& Name, TArray<FString> Names, TFunction<int32()> Get, TFunction<void(int32)> Set)
{
	const int32 N = Names.Num(); auto Step = [this, Get, Set, N](int32 D) { const int32 I = Get(); Sfx(TEXT("SW_UI_Tick"), D > 0 ? 1.1f : .95f); Set(I < 0 ? 0 : N == 2 ? 1 - I : FMath::Clamp(I + D, 0, N - 1)); return FReply::Handled(); };
	auto Arrow = [&](const TCHAR* T, int32 D)
	{
		TSharedPtr<SButton> B; TSharedPtr<STextBlock> X; SAssignNew(B, SButton).ButtonStyle(&Bare).ClickMethod(EButtonClickMethod::MouseDown).OnClicked_Lambda([Step, D]() { return Step(D); })[ SNew(SBox).WidthOverride(38.f).HeightOverride(30.f).HAlign(HAlign_Center).VAlign(VAlign_Center)[ SAssignNew(X, STextBlock).Text(FText::FromString(T)).Font(FCoreStyle::GetDefaultFontStyle("Black", 14)) ] ];
		TWeakPtr<SButton> W = B; X->SetColorAndOpacity(TAttribute<FSlateColor>::CreateLambda([W]() { const TSharedPtr<SButton> P = W.Pin(); return FSlateColor(P && (P->IsHovered() || P->HasKeyboardFocus()) ? Oxide : Dim); })); return B.ToSharedRef();
	};
	Box->AddSlot().AutoHeight()[ Row(Name, SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()[ Arrow(TEXT("<"), -1) ]
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[ SNew(STextBlock).Justification(ETextJustify::Center).Font(Font(EFace::Bold, 20, 15)).ColorAndOpacity(Ink).Text_Lambda([Names, Get]() { const int32 I = Get(); return FText::FromString(Names.IsValidIndex(I) ? Names[I] : TEXT("Custom")); }) ]
		+ SHorizontalBox::Slot().AutoWidth()[ Arrow(TEXT(">"), 1) ]) ];
}
void SMazeMenu::Level(TSharedRef<SVerticalBox> Box, const FString& Name, TFunction<int32()> Get, TFunction<void(int32)> Set)
{
	static const TArray<FString> Q = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic"), TEXT("Cinematic") };
	TSharedRef<SHorizontalBox> Pips = SNew(SHorizontalBox);
	for (int32 I = 0; I < 5; ++I)
	{
		TSharedPtr<SImage> Img; TSharedPtr<SButton> B;
		SAssignNew(B, SButton).ButtonStyle(&Bare).ClickMethod(EButtonClickMethod::MouseDown).OnClicked_Lambda([this, Set, I]() { Sfx(TEXT("SW_UI_Tick"), .9f + I * .09f); Set(I); return FReply::Handled(); })[ SNew(SBox).WidthOverride(40.f).HeightOverride(28.f).Padding(FMargin(3, 6))[ SAssignNew(Img, SImage).Image(White()) ] ];
		TWeakPtr<SButton> W = B; Img->SetRenderTransform(FSlateRenderTransform(FShear2D(-.35f, 0.f)));
		Img->SetColorAndOpacity(TAttribute<FSlateColor>::CreateLambda([Get, I, W]() { const TSharedPtr<SButton> P = W.Pin(); const bool bOver = P && (P->IsHovered() || P->HasKeyboardFocus()); return FSlateColor(I <= Get() ? (bOver ? Oxide * 1.35f : Oxide) : FLinearColor(1, 1, 1, bOver ? .36f : .13f)); }));
		Pips->AddSlot().AutoWidth()[ B.ToSharedRef() ];
	}
	Pips->AddSlot().FillWidth(1.f).VAlign(VAlign_Center)[ SNew(STextBlock).Justification(ETextJustify::Right).Font(Font(EFace::Bold, 20, 15)).ColorAndOpacity(Ink).Text_Lambda([Get]() { const int32 I = Get(); return FText::FromString(Q.IsValidIndex(I) ? Q[I] : TEXT("Custom")); }) ];
	Box->AddSlot().AutoHeight()[ Row(Name, Pips) ];
}
void SMazeMenu::Slider(TSharedRef<SVerticalBox> Box, const FString& Name, float Min, float Max, TFunction<float()> Get, TFunction<void(float)> Set, TFunction<FString(float)> Show)
{
	TSharedPtr<SImage> Fill;
	TSharedRef<SWidget> Track = SNew(SOverlay)
		+ SOverlay::Slot()[ SNew(SSlider).Style(&Sld).IndentHandle(false).Value_Lambda([=]() { return (Get() - Min) / (Max - Min); }).OnValueChanged_Lambda([=](float A) { Set(Min + A * (Max - Min)); }).OnMouseCaptureEnd_Lambda([this]() { Sfx(TEXT("SW_UI_Tick")); }) ]
		+ SOverlay::Slot().VAlign(VAlign_Center)[ SNew(SBox).HeightOverride(6.f).Visibility(EVisibility::HitTestInvisible)[ SAssignNew(Fill, SImage).Image(White()).ColorAndOpacity(Oxide) ] ];
	Fill->SetRenderTransformPivot(FVector2D(0.f, .5f)); Fill->SetRenderTransform(TAttribute<TOptional<FSlateRenderTransform>>::CreateLambda([=]() { return TOptional<FSlateRenderTransform>(FSlateRenderTransform(FScale2D(FMath::Clamp((Get() - Min) / (Max - Min), .001f, 1.f), 1.f))); }));
	Box->AddSlot().AutoHeight()[ Row(Name, SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[ Track ] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(78.f)[ SNew(STextBlock).Justification(ETextJustify::Right).Font(Font(EFace::Bold, 20, 15)).ColorAndOpacity(Ink).Text_Lambda([=]() { return FText::FromString(Show(Get())); }) ] ]) ];
}
void SMazeMenu::OpenSettings(int32 Tab)
{
	bInSettings = true; Buttons.Reset(); UMazeSettings* S = UMazeSettings::Get(); if (!S) { return; }
	TSharedRef<SVerticalBox> L = SNew(SVerticalBox); const TArray<FString> OnOff = { TEXT("Off"), TEXT("On") };
	auto Apply = [S]() { S->ApplyNonResolutionSettings(); };
	auto Flag = [&](const FString& Name, bool* B) { Option(L, Name, OnOff, [B]() { return *B ? 1 : 0; }, [B, Apply](int32 I) { *B = I > 0; Apply(); }); };
	auto Percent = [](float V) { return FString::Printf(TEXT("%.0f%%"), V * 100.f); };
	if (Tab == 0)
	{
		Heading(L, TEXT("QUALITY"));
		Level(L, TEXT("Overall"), [S]() { return S->GetPreset(); }, [S, Apply](int32 I) { S->SetOverallScalabilityLevel(I); Apply(); });
		static const TArray<float> Scales = { 50.f, 58.f, 67.f, 77.f, 100.f };
		Option(L, TEXT("Upscaling"), { TEXT("Performance"), TEXT("Balanced"), TEXT("Quality"), TEXT("Ultra quality"), TEXT("Native") }, [S]() { return Scales.IndexOfByPredicate([S](float F) { return FMath::IsNearlyEqual(F, S->RenderScale, .6f); }); }, [S, Apply](int32 I) { S->RenderScale = Scales[I]; Apply(); });
		Flag(TEXT("Ray-traced lighting"), &S->bRayTracing);
		L->AddSlot().AutoHeight().Padding(4, 8, 0, 0)[ Button(TEXT("PICK THE BEST FOR THIS PC"), [S]() { S->RunHardwareBenchmark(); S->ApplyHardwareBenchmarkResults(); S->ApplyNonResolutionSettings(); }, 20) ];
		Heading(L, TEXT("DISPLAY"));
		Option(L, TEXT("Window"), { TEXT("Fullscreen"), TEXT("Borderless"), TEXT("Windowed") }, [S]() { return int32(S->GetFullscreenMode()); }, [S](int32 I) { S->SetFullscreenMode(EWindowMode::Type(I)); S->ApplyResolutionSettings(false); });
		TArray<FIntPoint> Res; UKismetSystemLibrary::GetSupportedFullscreenResolutions(Res); Res.RemoveAll([](const FIntPoint& R) { return R.Y < 720; }); if (!Res.Num()) { Res = { { 1280, 720 }, { 1920, 1080 }, { 2560, 1440 }, { 3840, 2160 } }; }
		TArray<FString> RN; for (const FIntPoint& R : Res) { RN.Add(FString::Printf(TEXT("%d x %d"), R.X, R.Y)); }
		Option(L, TEXT("Resolution"), RN, [S, Res]() { return Res.IndexOfByKey(S->GetScreenResolution()); }, [S, Res](int32 I) { S->SetScreenResolution(Res[I]); S->ApplyResolutionSettings(false); });
		static const TArray<float> Caps = { 30.f, 60.f, 90.f, 120.f, 144.f, 165.f, 240.f, 0.f };
		Option(L, TEXT("Frame rate limit"), { TEXT("30"), TEXT("60"), TEXT("90"), TEXT("120"), TEXT("144"), TEXT("165"), TEXT("240"), TEXT("Unlimited") }, [S]() { return Caps.IndexOfByKey(S->GetFrameRateLimit()); }, [S, Apply](int32 I) { S->SetFrameRateLimit(Caps[I]); Apply(); });
		Option(L, TEXT("VSync"), OnOff, [S]() { return S->IsVSyncEnabled() ? 1 : 0; }, [S, Apply](int32 I) { S->SetVSyncEnabled(I > 0); Apply(); });
		Slider(L, TEXT("Brightness"), .6f, 1.5f, [S]() { return S->Brightness; }, [S](float V) { S->Brightness = V; S->ApplyExtras(); }, Percent);
		Flag(TEXT("Show frame rate"), &S->bShowFPS);
		Heading(L, TEXT("DETAIL"));
		#define MAZE_Q(Name, Fn) Level(L, TEXT(Name), [S]() { return S->Get##Fn(); }, [S, Apply](int32 I) { S->Set##Fn(I); Apply(); })
		MAZE_Q("Bounced light", GlobalIlluminationQuality); MAZE_Q("Shadows", ShadowQuality); MAZE_Q("Reflections", ReflectionQuality); MAZE_Q("Textures", TextureQuality); MAZE_Q("Grass and ivy", FoliageQuality);
		MAZE_Q("View distance", ViewDistanceQuality); MAZE_Q("Effects", VisualEffectQuality); MAZE_Q("Post processing", PostProcessingQuality); MAZE_Q("Anti-aliasing", AntiAliasingQuality);
		#undef MAZE_Q
		Flag(TEXT("Fog light shafts"), &S->bVolumetricFog); Flag(TEXT("Motion blur"), &S->bMotionBlur);
	}
	else if (Tab == 1)
	{
		Heading(L, TEXT("VOLUME"));
		Slider(L, TEXT("Master"), 0.f, 1.f, [S]() { return S->VolMaster; }, [S](float V) { S->VolMaster = V; S->ApplyExtras(); }, Percent);
		Slider(L, TEXT("Effects"), 0.f, 1.f, [S]() { return S->VolEffects; }, [S](float V) { S->VolEffects = V; }, Percent);
		Slider(L, TEXT("Wind and ambience"), 0.f, 1.f, [S]() { return S->VolAmbience; }, [S](float V) { S->VolAmbience = V; }, Percent);
	}
	else
	{
		Heading(L, TEXT("MOUSE AND VIEW"));
		Slider(L, TEXT("Mouse sensitivity"), .1f, 3.f, [S]() { return S->MouseSensitivity; }, [S](float V) { S->MouseSensitivity = V; }, [](float V) { return FString::Printf(TEXT("%.2f"), V); });
		Slider(L, TEXT("Field of view"), 70.f, 115.f, [S]() { return S->FieldOfView; }, [S](float V) { S->FieldOfView = FMath::RoundToFloat(V); }, [](float V) { return FString::Printf(TEXT("%.0f"), V); });
		Flag(TEXT("Invert look"), &S->bInvertY); Flag(TEXT("Head bob"), &S->bHeadBob);
		Option(L, TEXT("View"), { TEXT("First person"), TEXT("Third person") }, [S]() { return S->bThirdPerson ? 1 : 0; }, [S](int32 I) { S->bThirdPerson = I > 0; });
		Option(L, TEXT("Crouch"), { TEXT("Hold"), TEXT("Toggle") }, [S]() { return S->bToggleCrouch ? 1 : 0; }, [S](int32 I) { S->bToggleCrouch = I > 0; });
		Heading(L, TEXT("KEYS"));
		for (const auto& K : TArray<TPair<FString, FString>>{ { TEXT("Move"), TEXT("W  A  S  D") }, { TEXT("Sprint"), TEXT("Shift") }, { TEXT("Jump"), TEXT("Space") }, { TEXT("Crouch"), TEXT("Ctrl") }, { TEXT("First / third person"), TEXT("V") }, { TEXT("Menu"), TEXT("Esc") } })
		{
			L->AddSlot().AutoHeight()[ Row(K.Key, SNew(STextBlock).Justification(ETextJustify::Right).Text(FText::FromString(K.Value)).Font(Font(EFace::Bold, 20, 15)).ColorAndOpacity(Dim)) ];
		}
	}
	TSharedRef<SHorizontalBox> Tabs = SNew(SHorizontalBox); const TCHAR* Names[] = { TEXT("GRAPHICS"), TEXT("SOUND"), TEXT("CONTROLS") };
	for (int32 I = 0; I < 3; ++I) { Tabs->AddSlot().AutoWidth().Padding(0, 0, 10, 0)[ Button(Names[I], [this, I]() { OpenSettings(I); }, 25, TEXT("SW_UI_Tick"), I == Tab) ]; }
	Show(SNew(SBox).WidthOverride(760.f)
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(10, 0, 0, 6)[ Label(TEXT("SETTINGS"), Font(EFace::Stencil, 72), Ink) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(4, 0, 0, 4)[ Tabs ]
		+ SVerticalBox::Slot().FillHeight(1.f)[ SNew(SScrollBox).ScrollBarStyle(&Bar).ScrollBarThickness(FVector2D(4, 4)) + SScrollBox::Slot().Padding(0, 0, 16, 0)[ L ] ]
		+ SVerticalBox::Slot().AutoHeight().Padding(-2, 14, 0, 0)[ Button(TEXT("BACK"), [this, S]() { S->SaveSettings(); Home(); }, 40, TEXT("SW_UI_Back")) ]
	]);
}

// ---------------------------------------------------------------- hud
void SMazeHUD::Construct(const FArguments& Args)
{
	PC = Args._PC; TWeakObjectPtr<AMazePlayerController> P = PC; SetVisibility(EVisibility::HitTestInvisible);
	auto Live = [P]() { return P.IsValid() && P->Screen == EMazeScreen::None; };
	TSharedRef<SHorizontalBox> Keys = SNew(SHorizontalBox); static const FSlateRoundedBoxBrush Cap(FLinearColor(0, 0, 0, .55f), 4.f, FLinearColor(1, 1, 1, .5f), 1.5f);
	for (const auto& K : TArray<TPair<FString, FString>>{ { TEXT("WASD"), TEXT("Move") }, { TEXT("SHIFT"), TEXT("Sprint") }, { TEXT("SPACE"), TEXT("Jump") }, { TEXT("CTRL"), TEXT("Crouch") }, { TEXT("V"), TEXT("View") }, { TEXT("ESC"), TEXT("Menu") } })
	{
		Keys->AddSlot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBorder).BorderImage(&Cap).Padding(FMargin(12, 3, 12, 5))[ Label(K.Key, Font(EFace::Bold, 18, 30), Ink) ] ];
		Keys->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(9, 0, 30, 0)[ SNew(STextBlock).Text(FText::FromString(K.Value)).Font(Font(EFace::Text, 19, 15)).ColorAndOpacity(Ink).ShadowOffset(FVector2D(1, 1)).ShadowColorAndOpacity(FLinearColor(0, 0, 0, .7f)) ];
	}
	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(24)[ SNew(STextBlock).Font(Font(EFace::Bold, 19, 20)).ColorAndOpacity(Ink).ShadowOffset(FVector2D(1, 1))
			.Text_Lambda([]() { const UMazeSettings* S = UMazeSettings::Get(); return S && S->bShowFPS ? FText::FromString(FString::Printf(TEXT("%.0f FPS   %.1f MS"), GAverageFPS, GAverageMS)) : FText::GetEmpty(); }) ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 74)[ Keys ]
	];
	Keys->SetRenderOpacity(0.f);
	Keys->SetVisibility(TAttribute<EVisibility>::CreateLambda([P, Live, K = TWeakPtr<SWidget>(Keys)]() { const float A = Live() ? FMath::Clamp(P->HintLeft, 0.f, 1.f) * FMath::Clamp(P->Intro >= 0.f ? P->Intro - 3.f : 1.f, 0.f, 1.f) : 0.f; if (const TSharedPtr<SWidget> W = K.Pin()) { W->SetRenderOpacity(A); } return A > .001f ? EVisibility::HitTestInvisible : EVisibility::Hidden; }));
}
