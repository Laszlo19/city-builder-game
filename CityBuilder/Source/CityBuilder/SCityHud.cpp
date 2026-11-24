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

	// Build the toolbar from the registered tools, inserting a label when the category changes.
	TSharedRef<SHorizontalBox> ToolBar = SNew(SHorizontalBox);
	if (const UCitySimSubsystem* S = Sim.Get())
	{
		FName LastCategory = NAME_None;
		for (const FUiTool& Tool : S->UI().Tools())
		{
			if (!Tool.Category.IsNone() && Tool.Category != LastCategory)
			{
				ToolBar->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(14.f, 0.f, 4.f, 0.f)
				[
					SNew(STextBlock)
					.Text(FText::FromString(Tool.Category.ToString() + TEXT(":")))
					.ColorAndOpacity(FLinearColor(0.7f, 0.7f, 0.7f))
				];
				LastCategory = Tool.Category;
			}
			ToolBar->AddSlot().AutoWidth().Padding(3.f, 0.f)
			[
				MakeToolButton(Tool.Label, Tool.Id, Tool.Accent)
			];
		}

		// Overlay (info view) toggles after the tools.
		if (S->UI().Overlays().Num() > 0)
		{
			ToolBar->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(18.f, 0.f, 4.f, 0.f)
			[
				SNew(STextBlock).Text(FText::FromString(TEXT("View:"))).ColorAndOpacity(FLinearColor(0.7f, 0.7f, 0.7f))
			];
			for (const FUiOverlay& Overlay : S->UI().Overlays())
			{
				ToolBar->AddSlot().AutoWidth().Padding(3.f, 0.f)
				[
					MakeOverlayButton(Overlay.Label, Overlay.Id)
				];
			}
		}
	}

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

				// Middle: build tools, built from the UI tool registry.
				+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Center).VAlign(VAlign_Center)
				[
					ToolBar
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

TSharedRef<SWidget> SCityHud::MakeToolButton(const FText& Label, FName ToolId, const FLinearColor& Accent)
{
	const FString Id = ToolId.ToString();
	return SNew(SButton)
		.ContentPadding(FMargin(12.f, 6.f))
		.ButtonColorAndOpacity_Lambda([this, Id, Accent]() -> FSlateColor
		{
			const bool bActive = Read(TEXT("Core.tool.currentId")).ToString() == Id;
			return bActive ? FSlateColor(Accent) : FSlateColor(FLinearColor(0.22f, 0.22f, 0.25f));
		})
		.OnClicked_Lambda([this, Id]() -> FReply { Send(TEXT("Core.tool.set"), Id); return FReply::Handled(); })
		[
			SNew(STextBlock).Text(Label).ColorAndOpacity(FLinearColor::White)
		];
}

TSharedRef<SWidget> SCityHud::MakeOverlayButton(const FText& Label, FName OverlayId)
{
	const FString Id = OverlayId.ToString();
	return SNew(SButton)
		.ContentPadding(FMargin(10.f, 6.f))
		.ButtonColorAndOpacity_Lambda([this, Id]() -> FSlateColor
		{
			const bool bActive = Read(TEXT("Core.overlay.currentId")).ToString() == Id;
			return bActive ? FSlateColor(FLinearColor(0.4f, 0.5f, 0.7f)) : FSlateColor(FLinearColor(0.22f, 0.22f, 0.25f));
		})
		.OnClicked_Lambda([this, Id]() -> FReply { Send(TEXT("Core.overlay.set"), Id); return FReply::Handled(); })
		[
			SNew(STextBlock).Text(Label).ColorAndOpacity(FLinearColor::White)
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
