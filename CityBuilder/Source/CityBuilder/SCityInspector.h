#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

class UCitySimSubsystem;

// Building inspector: a top-right panel showing the selected building's type, zone and occupancy
// in plain language (pillar #4: transparency). Display only; the subsystem toggles its visibility.
class SCityInspector : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCityInspector) {}
		SLATE_ARGUMENT(TWeakObjectPtr<UCitySimSubsystem>, Sim)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TWeakObjectPtr<UCitySimSubsystem> Sim;
	FText GetInfoText() const;
};
