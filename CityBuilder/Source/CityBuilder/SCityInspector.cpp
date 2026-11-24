#include "SCityInspector.h"

#include "CitySimSubsystem.h"
#include "SimBridge.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"

void SCityInspector::Construct(const FArguments& InArgs)
{
	Sim = InArgs._Sim;

	ChildSlot
	.HAlign(HAlign_Right)
	.VAlign(VAlign_Top)
	.Padding(16.f)
	[
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetDefaultBrush())
		.BorderBackgroundColor(FLinearColor(0.02f, 0.02f, 0.03f, 0.9f))
		.Padding(FMargin(14.f, 12.f))
		[
			SNew(STextBlock)
			.Text(this, &SCityInspector::GetInfoText)
			.ColorAndOpacity(FLinearColor::White)
			.Font(FCoreStyle::GetDefaultFontStyle("Regular", 13))
		]
	];
}

FText SCityInspector::GetInfoText() const
{
	const UCitySimSubsystem* S = Sim.Get();
	if (!S || !S->IsReady() || S->GetSelectedBuilding() < 0)
	{
		return FText::GetEmpty();
	}

	// Compose every registered inspector section that applies to the current selection.
	FString Out;
	for (const FInspectorSection& Section : S->UI().InspectorSections())
	{
		FText Title, Body;
		if (Section.Build(Title, Body))
		{
			if (!Out.IsEmpty())
			{
				Out += TEXT("\n\n");
			}
			Out += Title.ToString() + TEXT("\n") + Body.ToString();
		}
	}
	return FText::FromString(Out);
}
