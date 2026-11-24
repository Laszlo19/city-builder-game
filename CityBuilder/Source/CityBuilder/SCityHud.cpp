#include "SCityHud.h"

#include "CitySimSubsystem.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Styling/CoreStyle.h"

FText SCityHud::Read(FName Name) const
{
	const UCitySimSubsystem* S = Sim.Get();
	return S ? S->UI().Read(Name) : FText::GetEmpty();
}

void SCityHud::Send(FName Name, const FString& Arg) const
{
	if (const UCitySimSubsystem* S = Sim.Get())
	{
		S->UI().Run(Name, Arg);
	}
}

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
			.BorderBackgroundColor(FLinearColor(0.02f, 0.02f, 0.03f, 0.93f))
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

				// Middle: build tools, with a Zones section.
				+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Center).VAlign(VAlign_Center)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f)
					[ MakeToolButton(TEXT("Select"), TEXT("select"), FLinearColor(0.45f, 0.45f, 0.5f)) ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14.f, 0.f, 4.f, 0.f)
					[ SNew(STextBlock).Text(FText::FromString(TEXT("Zones:"))).ColorAndOpacity(FLinearColor(0.7f, 0.7f, 0.7f)) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f)
					[ MakeToolButton(TEXT("Residential"), TEXT("zoneR"), FLinearColor(0.22f, 0.6f, 0.28f)) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f)
					[ MakeToolButton(TEXT("Commercial"), TEXT("zoneC"), FLinearColor(0.22f, 0.4f, 0.78f)) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f)
					[ MakeToolButton(TEXT("Industrial"), TEXT("zoneI"), FLinearColor(0.78f, 0.68f, 0.15f)) ]
				]

				// Right: speed controls.
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f)[ MakeSpeedButton(TEXT("Pause"), TEXT("paused")) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f)[ MakeSpeedButton(TEXT("1x"), TEXT("normal")) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f)[ MakeSpeedButton(TEXT("Fast"), TEXT("fast")) ]
				]
			]
		]
	];
}

TSharedRef<SWidget> SCityHud::MakeSpeedButton(const FString& Label, const FString& SpeedId)
{
	return SNew(SButton)
		.ContentPadding(FMargin(16.f, 6.f))
		.ButtonColorAndOpacity_Lambda([this, SpeedId]() -> FSlateColor
		{
			const bool bActive = Read(TEXT("Core.time.speedId")).ToString() == SpeedId;
			return bActive ? FSlateColor(FLinearColor(0.18f, 0.5f, 0.9f, 1.f))
			               : FSlateColor(FLinearColor(0.22f, 0.22f, 0.25f));
		})
		.OnClicked_Lambda([this, SpeedId]() -> FReply { Send(TEXT("Core.time.setSpeed"), SpeedId); return FReply::Handled(); })
		[
			SNew(STextBlock).Text(FText::FromString(Label)).ColorAndOpacity(FLinearColor::White)
		];
}

TSharedRef<SWidget> SCityHud::MakeToolButton(const FString& Label, const FString& ToolId, const FLinearColor& Accent)
{
	return SNew(SButton)
		.ContentPadding(FMargin(12.f, 6.f))
		.ButtonColorAndOpacity_Lambda([this, ToolId, Accent]() -> FSlateColor
		{
			const bool bActive = Read(TEXT("Core.tool.currentId")).ToString() == ToolId;
			return bActive ? FSlateColor(Accent) : FSlateColor(FLinearColor(0.22f, 0.22f, 0.25f));
		})
		.OnClicked_Lambda([this, ToolId]() -> FReply { Send(TEXT("Core.tool.set"), ToolId); return FReply::Handled(); })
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

	const FString Str = FString::Printf(
		TEXT("Pop %s     %s     Avg commute %s\nBuildings %s     %s fps     speed [%s]   (1/2/3 speed, LMB inspect, F5 save, M menu)"),
		*Read(TEXT("Core.sim.population")).ToString(),
		*Read(TEXT("Core.sim.clock")).ToString(),
		*Read(TEXT("Core.sim.avgCommute")).ToString(),
		*Read(TEXT("Core.sim.buildings")).ToString(),
		*Read(TEXT("Core.sim.fps")).ToString(),
		*Read(TEXT("Core.time.speedLabel")).ToString());

	return FText::FromString(Str);
}
