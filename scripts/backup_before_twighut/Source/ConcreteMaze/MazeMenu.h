#pragma once
#include "CoreMinimal.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
class AMazePlayerController; class SBox; class SVerticalBox; class SImage; class STextBlock;

/** Big stencil menu word. Slides in, and gets a slab of paint behind it when picked. */
class SMazeButton : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMazeButton) : _Size(46), _Delay(0.f), _bActive(false) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AMazePlayerController>, PC)
		SLATE_ARGUMENT(FString, Label)
		SLATE_ARGUMENT(int32, Size)
		SLATE_ARGUMENT(float, Delay)
		SLATE_ARGUMENT(bool, bActive)
		SLATE_ARGUMENT(FName, Sound)
		SLATE_ARGUMENT(TFunction<void()>, Do)
	SLATE_END_ARGS()
	void Construct(const FArguments& Args);
	virtual void Tick(const FGeometry& Geo, const double Now, const float Dt) override;
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual void OnMouseEnter(const FGeometry& Geo, const FPointerEvent& E) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geo, const FPointerEvent& E) override;
	virtual FReply OnKeyDown(const FGeometry& Geo, const FKeyEvent& Key) override;
	virtual FReply OnFocusReceived(const FGeometry& Geo, const FFocusEvent& E) override;
	virtual FCursorReply OnCursorQuery(const FGeometry& Geo, const FPointerEvent& E) const override { return FCursorReply::Cursor(EMouseCursor::Hand); }
private:
	TWeakObjectPtr<AMazePlayerController> PC; TFunction<void()> Do; FName Sound; TSharedPtr<SImage> Slab; TSharedPtr<STextBlock> Text; float Hot = 0.f, Age = 0.f, Delay = 0.f; bool bActive = false;
	FReply Fire();
};

/** Main menu, pause menu, escaped screen and settings. */
class SMazeMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMazeMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AMazePlayerController>, PC)
	SLATE_END_ARGS()
	void Construct(const FArguments& Args);
	void OpenSettings(int32 Tab);
	/** Middle of the Nth button on screen, for the automated check. */
	FVector2D ButtonCentre(int32 Index) const;
	virtual void Tick(const FGeometry& Geo, const double Now, const float Dt) override;
	/** Everyone in this game and how they did, kept up to date by itself. */
	static TSharedRef<SWidget> Board(TWeakObjectPtr<AMazePlayerController> PC, int32 Size);
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnMouseButtonDown(const FGeometry& Geo, const FPointerEvent& Mouse) override { return FReply::Handled(); }
	virtual FReply OnKeyDown(const FGeometry& Geo, const FKeyEvent& Key) override;
	virtual FReply OnKeyUp(const FGeometry& Geo, const FKeyEvent& Key) override;
private:
	TWeakObjectPtr<AMazePlayerController> PC; TSharedPtr<SBox> Holder; FButtonStyle Bare; FSliderStyle Sld; FScrollBarStyle Bar; bool bInSettings = false, bPicking = false; TArray<TSharedPtr<SMazeButton>> Buttons;
	void Home(); void UpdatePage(); int32 UpdateSerial = -1; bool bOnHome = false, bUpdating = false; void PickCharacter(); void Multiplayer(); void FillFound(); TSharedPtr<SVerticalBox> List; int32 ListSerial = -1; float NextFind = 0.f; bool bFinding = false, bWasRunning = false;
	TSharedRef<SWidget> Field(const FString& Value, const FString& Hint, int32 Max, TFunction<void(const FString&)> Changed, TFunction<void()> Enter); void ConfirmLeave(); void Show(TSharedRef<SWidget> Page); void Sfx(const TCHAR* Name, float Pitch = 1.f) const;
	TSharedRef<SWidget> Button(const FString& Label, TFunction<void()> Do, int32 Size, FName Sound = TEXT("SW_UI_Select"), bool bActive = false);
	TSharedRef<SWidget> Row(const FString& Label, TSharedRef<SWidget> Control);
	void Heading(TSharedRef<SVerticalBox> Box, const FString& Text);
	void Option(TSharedRef<SVerticalBox> Box, const FString& Label, TArray<FString> Names, TFunction<int32()> Get, TFunction<void(int32)> Set);
	void Level(TSharedRef<SVerticalBox> Box, const FString& Label, TFunction<int32()> Get, TFunction<void(int32)> Set);
	void Slider(TSharedRef<SVerticalBox> Box, const FString& Label, float Min, float Max, TFunction<float()> Get, TFunction<void(float)> Set, TFunction<FString(float)> Show);
};

/** Frame rate, key hints and the shift warning. */
class SMazeHUD : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMazeHUD) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AMazePlayerController>, PC)
	SLATE_END_ARGS()
	void Construct(const FArguments& Args);
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
private:
	TWeakObjectPtr<AMazePlayerController> PC;
};
