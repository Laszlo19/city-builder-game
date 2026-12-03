#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "UiFramework.h"

class UCitySimSubsystem;

// Cities-Skylines-style bottom bar. Reads values and fires commands through the UI framework by name
// (Core.sim.*, Core.time.*, Core.tool.*) — it holds no game data and no game enums.
class SCityHud : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCityHud) {}
		SLATE_ARGUMENT(TWeakObjectPtr<UCitySimSubsystem>, Sim)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TWeakObjectPtr<UCitySimSubsystem> Sim;

	FText Read(FName Name) const;
	void Send(FName Name, const FString& Arg = FString()) const;

	// A CS-style round icon button. Loads the icon at IconPath (module convention) or draws Fallback
	// text; tints the circle with Accent when IsActive() is true. OnClick fires the command.
	TSharedRef<SWidget> MakeIconButton(const FString& IconPath, const FText& Tooltip, const FString& Fallback,
		TFunction<bool()> IsActive, const FLinearColor& Accent, TFunction<void()> OnClick);

	TSharedRef<SWidget> MakeSpeedButton(const FString& IconPath, const FText& Tooltip, const FString& Fallback, const FString& SpeedId);
	TSharedRef<SWidget> MakeToolButton(const FUiTool& Tool);
	TSharedRef<SWidget> MakeOverlayButton(const FUiOverlay& Overlay);

	// A CS-style dark readout pill: a small accent dot, a dim caption, and a live value binding.
	TSharedRef<SWidget> MakeStatPill(const FText& Caption, FName ValueBinding, const FLinearColor& Accent);
};
