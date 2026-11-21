#include "SCityHud.h"

#include "CitySimSubsystem.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Styling/CoreStyle.h"

void SCityHud::Construct(const FArguments& InArgs)
{
	Sim = InArgs._Sim;

	// Only the panel and buttons are hit-testable; the rest of the screen passes input to the game.
	SetVisibility(EVisibility::SelfHitTestInvisible);

	ChildSlot
	.HAlign(HAlign_Left)
	.VAlign(VAlign_Top)
	.Padding(16.f)
	[
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetDefaultBrush())
		.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.6f))
		.Padding(FMargin(14.f, 12.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock)
				.Text(this, &SCityHud::GetStatsText)
				.ColorAndOpacity(FLinearColor::White)
				.Font(FCoreStyle::GetDefaultFontStyle("Mono", 13))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(2.f)
				[ SNew(SButton).Text(FText::FromString(TEXT("Pause"))).OnClicked(this, &SCityHud::OnPause) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(2.f)
				[ SNew(SButton).Text(FText::FromString(TEXT("1x"))).OnClicked(this, &SCityHud::OnNormal) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(2.f)
				[ SNew(SButton).Text(FText::FromString(TEXT("Fast"))).OnClicked(this, &SCityHud::OnFast) ]
			]
		]
	];
}

FText SCityHud::GetStatsText() const
{
	const UCitySimSubsystem* S = Sim.Get();
	if (!S || !S->IsReady())
	{
		return FText::FromString(TEXT("Generating city..."));
	}

	const int M = S->MinuteOfDay();
	const TCHAR* SpeedLabel =
		S->GetSpeed() == ESimSpeed::Paused ? TEXT("Paused") :
		S->GetSpeed() == ESimSpeed::Fast   ? TEXT("Fast")   : TEXT("1x");

	const FString Str = FString::Printf(
		TEXT("Population  %s\nDay %u    %02d:%02d\nCitizens %s    Buildings %s\nAvg commute %.1f min\n%.0f fps    [%s]\n(speed keys: 1 pause  2 normal  3 fast)"),
		*FText::AsNumber(S->Population()).ToString(),
		S->Day(), M / 60, M % 60,
		*FText::AsNumber(S->CitizenCount()).ToString(),
		*FText::AsNumber(S->BuildingCount()).ToString(),
		S->AvgCommuteMin(),
		S->Fps(),
		SpeedLabel);

	return FText::FromString(Str);
}

FReply SCityHud::OnPause()
{
	if (UCitySimSubsystem* S = Sim.Get()) { S->SetSpeed(ESimSpeed::Paused); }
	return FReply::Handled();
}

FReply SCityHud::OnNormal()
{
	if (UCitySimSubsystem* S = Sim.Get()) { S->SetSpeed(ESimSpeed::Normal); }
	return FReply::Handled();
}

FReply SCityHud::OnFast()
{
	if (UCitySimSubsystem* S = Sim.Get()) { S->SetSpeed(ESimSpeed::Fast); }
	return FReply::Handled();
}
