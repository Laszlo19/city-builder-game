#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Styling/SlateTypes.h"

class UCitySimSubsystem;

// Main menu: New City / Load City / Quit, centred on a dark panel. Shown while not in game; a
// status line appears while a city is generating or loading. Code-only Slate.
class SCityMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCityMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<UCitySimSubsystem>, Sim)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TWeakObjectPtr<UCitySimSubsystem> Sim;
	FButtonStyle MenuButtonStyle;        // rounded CS-style menu button (built in Construct)

	bool IsBusy() const;                 // generating/loading
	EVisibility ButtonsVisibility() const;
	EVisibility LoadVisibility() const;  // hidden when there is no save
	EVisibility StatusVisibility() const;
	FText StatusText() const;

	FReply OnNew();
	FReply OnLoad();
	FReply OnQuit();
};
