#include "SCityHud.h"

#include "CityIcons.h"
#include "CitySimSubsystem.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Images/SImage.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"

namespace
{
	// Circle fill when a button is not active (dark neutral); active uses the tool/overlay accent.
	const FLinearColor IdleCircle(0.16f, 0.16f, 0.19f, 1.f);

	// First visible character of a label, used as a placeholder glyph when no icon file is present.
	FString FirstGlyph(const FText& Label)
	{
		const FString S = Label.ToString();
		return S.IsEmpty() ? TEXT("?") : S.Left(1).ToUpper();
	}
}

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

	// Build the toolbar from the registered tools; a wider gap marks a change of category.
	TSharedRef<SHorizontalBox> ToolBar = SNew(SHorizontalBox);
	if (const UCitySimSubsystem* S = Sim.Get())
	{
		FName LastCategory = NAME_None;
		bool bFirst = true;
		for (const FUiTool& Tool : S->UI().Tools())
		{
			const float LeftPad = (!bFirst && Tool.Category != LastCategory) ? 16.f : 4.f;
			ToolBar->AddSlot().AutoWidth().Padding(LeftPad, 0.f, 4.f, 0.f)
			[
				MakeToolButton(Tool)
			];
			LastCategory = Tool.Category;
			bFirst = false;
		}

		// Overlay (info view) toggles after a wider gap.
		if (S->UI().Overlays().Num() > 0)
		{
			for (const FUiOverlay& Overlay : S->UI().Overlays())
			{
				const bool bLead = (&Overlay == &S->UI().Overlays()[0]);
				ToolBar->AddSlot().AutoWidth().Padding(bLead ? 18.f : 4.f, 0.f, 4.f, 0.f)
				[
					MakeOverlayButton(Overlay)
				];
			}
		}
	}

	ChildSlot
	.VAlign(VAlign_Bottom)
	.HAlign(HAlign_Fill)
	[
		SNew(SBox)
		.HeightOverride(84.f)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetDefaultBrush())
			.BorderBackgroundColor(FLinearColor(0.02f, 0.02f, 0.03f, 0.94f))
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

				// Middle: build tools + info views, as round icon buttons from the registry.
				+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Center).VAlign(VAlign_Center)
				[
					ToolBar
				]

				// Right: save / menu, then speed controls — all round icon buttons.
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)
					[ MakeIconButton(TEXT("Modules/Core/ui/app_save.png"), FText::FromString(TEXT("Save (F5)")), TEXT("S"),
						[] { return false; }, FLinearColor(0.3f, 0.3f, 0.35f), [this] { Send(TEXT("Core.app.save")); }) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f, 14.f, 0.f)
					[ MakeIconButton(TEXT("Modules/Core/ui/app_menu.png"), FText::FromString(TEXT("Main menu (M)")), TEXT("M"),
						[] { return false; }, FLinearColor(0.3f, 0.3f, 0.35f), [this] { Send(TEXT("Core.app.menu")); }) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f)[ MakeSpeedButton(TEXT("Modules/Core/ui/time_pause.png"), FText::FromString(TEXT("Pause")), TEXT("II"), TEXT("paused")) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f)[ MakeSpeedButton(TEXT("Modules/Core/ui/time_play.png"),  FText::FromString(TEXT("1x")),    TEXT(">"),  TEXT("normal")) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(3.f, 0.f)[ MakeSpeedButton(TEXT("Modules/Core/ui/time_fast.png"),  FText::FromString(TEXT("Fast")),  TEXT(">>"), TEXT("fast")) ]
				]
			]
		]
	];
}

TSharedRef<SWidget> SCityHud::MakeIconButton(const FString& IconPath, const FText& Tooltip, const FString& Fallback,
	TFunction<bool()> IsActive, const FLinearColor& Accent, TFunction<void()> OnClick)
{
	const UCitySimSubsystem* S = Sim.Get();
	const FSlateBrush* Icon = S ? S->Icons().Get(IconPath) : nullptr;

	// Icon image if the file loaded, otherwise a bold placeholder glyph.
	TSharedRef<SWidget> Inner = Icon
		? StaticCastSharedRef<SWidget>(
			SNew(SBox).WidthOverride(26.f).HeightOverride(26.f)
			[ SNew(SImage).Image(Icon) ])
		: StaticCastSharedRef<SWidget>(
			SNew(STextBlock)
			.Text(FText::FromString(Fallback))
			.ColorAndOpacity(FLinearColor::White)
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 13)));

	// A borderless button so the circle (and its dynamic tint) comes entirely from the SBorder child.
	const FButtonStyle& NoBorder = FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder");

	TFunction<bool()> ActiveFn = MoveTemp(IsActive);
	FLinearColor AccentCopy = Accent;

	return SNew(SBox).WidthOverride(46.f).HeightOverride(46.f)
	[
		SNew(SButton)
		.ButtonStyle(&NoBorder)
		.ContentPadding(FMargin(0.f))
		.ToolTipText(Tooltip)
		.OnClicked_Lambda([OnClick = MoveTemp(OnClick)]() -> FReply { OnClick(); return FReply::Handled(); })
		[
			SNew(SBorder)
			.BorderImage(CityCircleBrush())
			.BorderBackgroundColor_Lambda([ActiveFn, AccentCopy]() -> FSlateColor
			{
				return FSlateColor(ActiveFn() ? AccentCopy : IdleCircle);
			})
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.Padding(FMargin(0.f))
			[
				Inner
			]
		]
	];
}

TSharedRef<SWidget> SCityHud::MakeToolButton(const FUiTool& Tool)
{
	const FString Id = Tool.Id.ToString();
	return MakeIconButton(Tool.IconPath, Tool.Label, FirstGlyph(Tool.Label),
		[this, Id] { return Read(TEXT("Core.tool.currentId")).ToString() == Id; },
		Tool.Accent,
		[this, Id] { Send(TEXT("Core.tool.set"), Id); });
}

TSharedRef<SWidget> SCityHud::MakeOverlayButton(const FUiOverlay& Overlay)
{
	const FString Id = Overlay.Id.ToString();
	return MakeIconButton(Overlay.IconPath, Overlay.Label, FirstGlyph(Overlay.Label),
		[this, Id] { return Read(TEXT("Core.overlay.currentId")).ToString() == Id; },
		FLinearColor(0.4f, 0.5f, 0.7f),
		[this, Id] { Send(TEXT("Core.overlay.set"), Id); });
}

TSharedRef<SWidget> SCityHud::MakeSpeedButton(const FString& IconPath, const FText& Tooltip, const FString& Fallback, const FString& SpeedId)
{
	return MakeIconButton(IconPath, Tooltip, Fallback,
		[this, SpeedId] { return Read(TEXT("Core.time.speedId")).ToString() == SpeedId; },
		FLinearColor(0.18f, 0.5f, 0.9f),
		[this, SpeedId] { Send(TEXT("Core.time.setSpeed"), SpeedId); });
}

FText SCityHud::GetStatsText() const
{
	const UCitySimSubsystem* S = Sim.Get();
	if (!S || !S->IsReady())
	{
		return FText::FromString(TEXT("Generating city..."));
	}

	const FString Str = FString::Printf(
		TEXT("Pop %s     %s     Avg commute %s\nBuildings %s     %s fps     speed [%s]   (1/2/3 speed, LMB inspect)"),
		*Read(TEXT("Core.sim.population")).ToString(),
		*Read(TEXT("Core.sim.clock")).ToString(),
		*Read(TEXT("Core.sim.avgCommute")).ToString(),
		*Read(TEXT("Core.sim.buildings")).ToString(),
		*Read(TEXT("Core.sim.fps")).ToString(),
		*Read(TEXT("Core.time.speedLabel")).ToString());

	return FText::FromString(Str);
}
