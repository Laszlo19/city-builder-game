#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

class UCitySimSubsystem;
enum class ESimSpeed : uint8;   // defined in CitySimSubsystem.h
enum class ETool : uint8;

// Cities-Skylines-style bottom bar: a full-width black bar with live stats on the left, speed
// controls on the right, and the centre reserved for the build menu later. Code-only Slate.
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
	TSharedRef<SWidget> MakeSpeedButton(const FString& Label, ESimSpeed ForSpeed);
	TSharedRef<SWidget> MakeToolButton(const FString& Label, ETool ForTool, const FLinearColor& Accent);
};
