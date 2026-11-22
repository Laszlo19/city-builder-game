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
	if (!S || !S->IsReady())
	{
		return FText::GetEmpty();
	}

	const int32 Index = S->GetSelectedBuilding();
	FSimBridge* Bridge = S->GetSim();
	if (Index < 0 || !Bridge || static_cast<size_t>(Index) >= Bridge->BuildingCount())
	{
		return FText::GetEmpty();
	}

	const FSimBridge::FBuildingView B = Bridge->GetBuilding(static_cast<size_t>(Index));
	const bool bResidential = (B.Kind == 0);
	const uint32_t Occ = B.Occupied;
	const uint32_t Cap = B.Capacity;
	const float Pct = Cap > 0 ? 100.f * float(Occ) / float(Cap) : 0.f;
	const uint32_t Free = Cap > Occ ? Cap - Occ : 0u;

	FString Status;
	if (bResidential)
	{
		Status = (Free > 0) ? FString::Printf(TEXT("%u homes vacant"), Free) : TEXT("Fully occupied");
	}
	else
	{
		Status = (Free > 0) ? FString::Printf(TEXT("%u jobs open"), Free) : TEXT("Fully staffed");
	}

	const FString Text = FString::Printf(
		TEXT("%s\nZone %d\n%s: %u / %u  (%.0f%%)\n%s"),
		bResidential ? TEXT("Residential") : TEXT("Workplace"),
		B.Zone,
		bResidential ? TEXT("Residents") : TEXT("Jobs filled"),
		Occ, Cap, Pct,
		*Status);

	return FText::FromString(Text);
}
