#include "SCityHud.h"

#include "CityIcons.h"
#include "CitySimSubsystem.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Images/SImage.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Brushes/SlateRoundedBoxBrush.h"

namespace
{
	// First visible character of a label, used as a placeholder glyph when no icon file is present.
	FString FirstGlyph(const FText& Label)
	{
		const FString S = Label.ToString();
		return S.IsEmpty() ? TEXT("?") : S.Left(1).ToUpper();
	}

	// Flat icon button (CS-style): transparent until hovered, then a faint light wash; a soft blue
	// press. The active-tool tint is drawn by the button's SBorder child, on top of this.
	const FButtonStyle& FlatIconButtonStyle()
	{
		static FButtonStyle Style = []
		{
			const FVector2D Sz(40.f, 40.f);
			return FButtonStyle()
				.SetNormal(FSlateRoundedBoxBrush(FLinearColor(1.f, 1.f, 1.f, 0.f), 6.f, Sz))
				.SetHovered(FSlateRoundedBoxBrush(FLinearColor(1.f, 1.f, 1.f, 0.10f), 6.f, Sz))
				.SetPressed(FSlateRoundedBoxBrush(FLinearColor(0.18f, 0.45f, 0.82f, 0.35f), 6.f, Sz))
				.SetNormalPadding(FMargin(0.f))
				.SetPressedPadding(FMargin(0.f));
		}();
		return Style;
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
		.HeightOverride(96.f)
		[
			SNew(SOverlay)

			// The bar itself.
			+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Fill)
			[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetDefaultBrush())
			.BorderBackgroundColor(FLinearColor(0.03f, 0.035f, 0.045f, 0.95f))
			.VAlign(VAlign_Center)
			.Padding(FMargin(18.f, 8.f))
			[
				SNew(SVerticalBox)

				// Row 1: build tools + info views (round icon buttons from the registry), left-aligned.
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						ToolBar
					]
				]

				// Row 2: speed + clock + city name on the left, live stat pills + save/menu on the right.
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)

					// Speed controls.
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 10.f, 0.f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0.f)[ MakeSpeedButton(TEXT("Modules/Core/ui/time_pause.png"), FText::FromString(TEXT("Pause")), TEXT("II"), TEXT("paused")) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0.f)[ MakeSpeedButton(TEXT("Modules/Core/ui/time_play.png"),  FText::FromString(TEXT("1x")),    TEXT(">"),  TEXT("normal")) ]
						+ SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0.f)[ MakeSpeedButton(TEXT("Modules/Core/ui/time_fast.png"),  FText::FromString(TEXT("Fast")),  TEXT(">>"), TEXT("fast")) ]
					]

					// Clock.
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6.f, 0.f, 12.f, 0.f)
					[
						SNew(STextBlock)
						.Text_Lambda([this] { return Read(TEXT("Core.sim.clock")); })
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
						.ColorAndOpacity(FLinearColor(0.85f, 0.88f, 0.95f))
					]

					// City name pill.
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						MakeStatPill(FText::GetEmpty(), TEXT("Core.city.name"), FLinearColor(0.2f, 0.65f, 0.95f))
					]

					// Spacer.
					+ SHorizontalBox::Slot().FillWidth(1.f)[ SNullWidget::NullWidget ]

					// Live stat pills (our real data, CS-styled — no invented numbers).
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4.f, 0.f)
					[ MakeStatPill(FText::FromString(TEXT("Pop")),      TEXT("Core.sim.population"), FLinearColor(0.35f, 0.75f, 0.4f)) ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4.f, 0.f)
					[ MakeStatPill(FText::FromString(TEXT("Buildings")), TEXT("Core.sim.buildings"), FLinearColor(0.45f, 0.55f, 0.85f)) ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4.f, 0.f)
					[ MakeStatPill(FText::FromString(TEXT("Commute")),   TEXT("Core.sim.avgCommute"), FLinearColor(0.85f, 0.7f, 0.3f)) ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4.f, 0.f)
					[ MakeStatPill(FText::FromString(TEXT("FPS")),        TEXT("Core.sim.fps"), FLinearColor(0.55f, 0.55f, 0.62f)) ]

					// Save / menu.
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.f, 0.f, 2.f, 0.f)
					[ MakeIconButton(TEXT("Modules/Core/ui/app_save.png"), FText::FromString(TEXT("Save (F5)")), TEXT("S"),
						[] { return false; }, FLinearColor(0.3f, 0.3f, 0.35f), [this] { Send(TEXT("Core.app.save")); }) ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2.f, 0.f)
					[ MakeIconButton(TEXT("Modules/Core/ui/app_menu.png"), FText::FromString(TEXT("Main menu (M)")), TEXT("M"),
						[] { return false; }, FLinearColor(0.3f, 0.3f, 0.35f), [this] { Send(TEXT("Core.app.menu")); }) ]
					]
				]
			]

			// A subtle lighter top edge on the bar (CS1-style highlight).
			+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Top)
			[
				SNew(SBox).HeightOverride(2.f)
				[
					SNew(SBorder)
					.BorderImage(FCoreStyle::Get().GetDefaultBrush())
					.BorderBackgroundColor(FLinearColor(0.55f, 0.6f, 0.68f, 0.22f))
				]
			]
		]
	];
}

TSharedRef<SWidget> SCityHud::MakeStatPill(const FText& Caption, FName ValueBinding, const FLinearColor& Accent)
{
	const FName Binding = ValueBinding;
	const FLinearColor AccentCopy = Accent;

	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);

	// Accent dot.
	Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 7.f, 0.f)
	[
		SNew(SBox).WidthOverride(9.f).HeightOverride(9.f)
		[
			SNew(SBorder).BorderImage(CityCircleBrush()).BorderBackgroundColor(AccentCopy)
		]
	];

	// Caption (optional).
	if (!Caption.IsEmpty())
	{
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 6.f, 0.f)
		[
			SNew(STextBlock).Text(Caption)
			.Font(FCoreStyle::GetDefaultFontStyle("Regular", 11))
			.ColorAndOpacity(FLinearColor(0.6f, 0.63f, 0.7f))
		];
	}

	// Live value.
	Row->AddSlot().AutoWidth().VAlign(VAlign_Center)
	[
		SNew(STextBlock)
		.Text_Lambda([this, Binding] { return Read(Binding); })
		.Font(FCoreStyle::GetDefaultFontStyle("Bold", 13))
		.ColorAndOpacity(FLinearColor::White)
	];

	return SNew(SBox).HeightOverride(30.f)
	[
		SNew(SBorder)
		.BorderImage(CityPillBrush())
		.BorderBackgroundColor(FLinearColor(0.08f, 0.09f, 0.12f, 0.92f))
		.VAlign(VAlign_Center)
		.Padding(FMargin(11.f, 3.f))
		[
			Row
		]
	];
}

TSharedRef<SWidget> SCityHud::MakeIconButton(const FString& IconPath, const FText& Tooltip, const FString& Fallback,
	TFunction<bool()> IsActive, const FLinearColor& Accent, TFunction<void()> OnClick)
{
	const UCitySimSubsystem* S = Sim.Get();
	const FSlateBrush* Icon = S ? S->Icons().Get(IconPath) : nullptr;

	// Flat icon image if the file loaded, otherwise a bold placeholder glyph (no circle behind it).
	TSharedRef<SWidget> Inner = Icon
		? StaticCastSharedRef<SWidget>(
			SNew(SBox).WidthOverride(30.f).HeightOverride(30.f)
			[ SNew(SImage).Image(Icon) ])
		: StaticCastSharedRef<SWidget>(
			SNew(STextBlock)
			.Text(FText::FromString(Fallback))
			.ColorAndOpacity(FLinearColor(0.9f, 0.92f, 0.96f))
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 13)));

	TFunction<bool()> ActiveFn = MoveTemp(IsActive);
	FLinearColor AccentCopy = Accent;

	// Flat button: hover/press come from the button style; the active tool gets a soft tinted
	// rounded backing from the SBorder (transparent otherwise).
	return SNew(SBox).WidthOverride(40.f).HeightOverride(40.f)
	[
		SNew(SButton)
		.ButtonStyle(&FlatIconButtonStyle())
		.ContentPadding(FMargin(0.f))
		.ToolTipText(Tooltip)
		.OnClicked_Lambda([OnClick = MoveTemp(OnClick)]() -> FReply { OnClick(); return FReply::Handled(); })
		[
			SNew(SBorder)
			.BorderImage(CityPillBrush())
			.BorderBackgroundColor_Lambda([ActiveFn, AccentCopy]() -> FSlateColor
			{
				return ActiveFn() ? FSlateColor(FLinearColor(AccentCopy.R, AccentCopy.G, AccentCopy.B, 0.5f))
				                  : FSlateColor(FLinearColor(0.f, 0.f, 0.f, 0.f));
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
