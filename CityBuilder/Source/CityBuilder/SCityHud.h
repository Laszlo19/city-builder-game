#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

class UCitySimSubsystem;

// Minimal in-game HUD: a top-left panel with the live simulation stats and Pause / 1x / Fast speed
// buttons. Code-only Slate (no UMG assets). Reads stats from and drives the city sim subsystem.
class SCityHud : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCityHud) {}
		SLATE_ARGUMENT(TWeakObjectPtr<UCitySimSubsystem>, Sim)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TWeakObjectPtr<UCitySimSubsystem> Sim;

	FText GetStatsText() const;
	FReply OnPause();
	FReply OnNormal();
	FReply OnFast();
};
