#include "SCityHud.h"

#include "CitySimSubsystem.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Styling/CoreStyle.h"

void SCityHud::Construct(const FArguments& InArgs)
{
	Sim = InArgs._Sim;

	// Only the bar and buttons are hit-testable; the rest of the screen passes input to the game.
	SetVisibility(EVisibility::SelfHitTestInvisible);

	ChildSlot
	.VAlign(VAlign_Bottom)
	.HAlign(HAlign_Fill)
	[
		SNew(SBox)
		.HeightOverride(78.f)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetDefaultBrush())
			.BorderBackgroundColor(FLinearColor(0.02f, 0.02f, 0.03f, 0.93f))   // near-black bar
			.VAlign(VAlign_Center)
			.Padding(FMargin(22.f, 6.f))
			[
				SNew(SHorizontalBox)

				// Left: live stats.
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text(this, &SCityHud::GetStatsText)
					.ColorAndOpacity(FLinearColor::White)
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 13))
				]

				// Middle: build tools (Cities-Skylines-style), with a Zones section.
				+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Center).VAlign(VAlign_Center)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f)
					[ MakeToolButton(TEXT("Select"), ETool::Select, FLinearColor(0.45f, 0.45f, 0.5f)) ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14.f, 0.f, 4.f, 0.f)
					[ SNew(STextBlock).Text(FText::FromString(TEXT("Zones:"))).ColorAndOpacity(FLinearColor(0.7f, 0.7f, 0.7f)) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f)
					[ MakeToolButton(TEXT("Residential"), ETool::ZoneResidential, FLinearColor(0.22f, 0.6f, 0.28f)) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f)
					[ MakeToolButton(TEXT("Commercial"), ETool::ZoneCommercial, FLinearColor(0.22f, 0.4f, 0.78f)) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f)
					[ MakeToolButton(TEXT("Industrial"), ETool::ZoneIndustrial, FLinearColor(0.78f, 0.68f, 0.15f)) ]
				]

				// Right: speed controls, active one highlighted.
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f)[ MakeSpeedButton(TEXT("Pause"), ESimSpeed::Paused) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f)[ MakeSpeedButton(TEXT("1x"), ESimSpeed::Normal) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f)[ MakeSpeedButton(TEXT("Fast"), ESimSpeed::Fast) ]
				]
			]
		]
	];
}

TSharedRef<SWidget> SCityHud::MakeSpeedButton(const FString& Label, ESimSpeed ForSpeed)
{
	return SNew(SButton)
		.ContentPadding(FMargin(16.f, 6.f))
		.ButtonColorAndOpacity_Lambda([this, ForSpeed]() -> FSlateColor
		{
			const UCitySimSubsystem* S = Sim.Get();
			const bool bActive = S && S->GetSpeed() == ForSpeed;
			return bActive ? FSlateColor(FLinearColor(0.18f, 0.5f, 0.9f, 1.f))
			               : FSlateColor(FLinearColor(0.22f, 0.22f, 0.25f, 1.f));
		})
		.OnClicked_Lambda([this, ForSpeed]() -> FReply
		{
			if (UCitySimSubsystem* S = Sim.Get()) { S->SetSpeed(ForSpeed); }
			return FReply::Handled();
		})
		[
			SNew(STextBlock)
			.Text(FText::FromString(Label))
			.ColorAndOpacity(FLinearColor::White)
		];
}

TSharedRef<SWidget> SCityHud::MakeToolButton(const FString& Label, ETool ForTool, const FLinearColor& Accent)
{
	return SNew(SButton)
		.ContentPadding(FMargin(12.f, 6.f))
		.ButtonColorAndOpacity_Lambda([this, ForTool, Accent]() -> FSlateColor
		{
			const UCitySimSubsystem* S = Sim.Get();
			const bool bActive = S && S->GetTool() == ForTool;
			return bActive ? FSlateColor(Accent) : FSlateColor(FLinearColor(0.22f, 0.22f, 0.25f));
		})
		.OnClicked_Lambda([this, ForTool]() -> FReply
		{
			if (UCitySimSubsystem* S = Sim.Get()) { S->SetTool(ForTool); }
			return FReply::Handled();
		})
		[
			SNew(STextBlock).Text(FText::FromString(Label)).ColorAndOpacity(FLinearColor::White)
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
		TEXT("Pop %s     Day %u   %02d:%02d     Avg commute %.1f min\nBuildings %s     %.0f fps     speed [%s]   (1/2/3 speed, LMB inspect, F5 save, M menu)"),
		*FText::AsNumber(S->Population()).ToString(),
		S->Day(), M / 60, M % 60,
		S->AvgCommuteMin(),
		*FText::AsNumber(S->BuildingCount()).ToString(),
		S->Fps(),
		SpeedLabel);

	return FText::FromString(Str);
}
