#include "SCityMenu.h"

#include "CitySimSubsystem.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Styling/CoreStyle.h"
#include "Brushes/SlateRoundedBoxBrush.h"

namespace
{
	// The dark rounded panel behind the menu list (white; the owning border tints it translucent dark).
	const FSlateBrush* MenuPanelBrush()
	{
		static FSlateRoundedBoxBrush Brush(FLinearColor::White, 10.f, FVector2D(380.f, 420.f));
		return &Brush;
	}
}

void SCityMenu::Construct(const FArguments& InArgs)
{
	Sim = InArgs._Sim;

	// CS-style menu item: a full-width row, transparent until hovered, then a blue highlight bar.
	const FVector2D ItemSize(344.f, 52.f);
	MenuButtonStyle = FButtonStyle()
		.SetNormal(FSlateRoundedBoxBrush(FLinearColor(1.f, 1.f, 1.f, 0.f), 3.f, ItemSize))
		.SetHovered(FSlateRoundedBoxBrush(FLinearColor(0.18f, 0.46f, 0.84f, 0.95f), 3.f, ItemSize))
		.SetPressed(FSlateRoundedBoxBrush(FLinearColor(0.24f, 0.56f, 0.96f, 1.f), 3.f, ItemSize))
		.SetNormalPadding(FMargin(0.f))
		.SetPressedPadding(FMargin(0.f));

	auto MakeItem = [this, ItemSize](const FString& Label, FReply(SCityMenu::*Handler)(), TAttribute<EVisibility> Vis) -> TSharedRef<SWidget>
	{
		return SNew(SBox).WidthOverride(ItemSize.X).HeightOverride(ItemSize.Y).Visibility(Vis)
		[
			SNew(SButton)
			.ButtonStyle(&MenuButtonStyle)
			.ContentPadding(FMargin(12.f, 10.f))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.OnClicked(this, Handler)
			[
				SNew(STextBlock).Text(FText::FromString(Label.ToUpper()))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 20))
				.ColorAndOpacity(FLinearColor(0.92f, 0.94f, 0.98f))
			]
		];
	};

	// Full-screen: a dark scrim, then the logo + a centred vertical menu panel (Cities: Skylines style).
	ChildSlot
	.HAlign(HAlign_Fill)
	.VAlign(VAlign_Fill)
	[
		SNew(SOverlay)

		// Backdrop scrim so the menu reads over whatever is behind it.
		+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Fill)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetDefaultBrush())
			.BorderBackgroundColor(FLinearColor(0.01f, 0.015f, 0.03f, 0.72f))
		]

		// Logo + menu panel, centred.
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SVerticalBox)

			// Title (our own; no CS logo).
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(STextBlock).Text(FText::FromString(TEXT("CITYBUILDER")))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 52))
				.ColorAndOpacity(FLinearColor::White)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 2.f, 0.f, 26.f)
			[
				SNew(STextBlock).Text(FText::FromString(TEXT("MODULAR CITY BUILDER")))
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 13))
				.ColorAndOpacity(FLinearColor(0.55f, 0.6f, 0.7f))
			]

			// The vertical menu panel.
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(SBorder)
				.BorderImage(MenuPanelBrush())
				.BorderBackgroundColor(FLinearColor(0.05f, 0.06f, 0.09f, 0.92f))
				.Padding(FMargin(34.f, 28.f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f)
					[ MakeItem(TEXT("New City"), &SCityMenu::OnNew, TAttribute<EVisibility>(this, &SCityMenu::ButtonsVisibility)) ]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f)
					[ MakeItem(TEXT("Load City"), &SCityMenu::OnLoad, TAttribute<EVisibility>(this, &SCityMenu::LoadVisibility)) ]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f)
					[ MakeItem(TEXT("Quit"), &SCityMenu::OnQuit, TAttribute<EVisibility>(this, &SCityMenu::ButtonsVisibility)) ]

					// Status line while a city is generating / loading.
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 14.f, 0.f, 0.f)
					[
						SNew(STextBlock)
						.Visibility(this, &SCityMenu::StatusVisibility)
						.Text(this, &SCityMenu::StatusText)
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 13))
						.ColorAndOpacity(FLinearColor(1.f, 0.85f, 0.4f))
					]
				]
			]
		]
	];
}

bool SCityMenu::IsBusy() const
{
	const UCitySimSubsystem* S = Sim.Get();
	return S && S->GetAppState() == EAppState::Loading;
}

EVisibility SCityMenu::ButtonsVisibility() const
{
	return IsBusy() ? EVisibility::Collapsed : EVisibility::Visible;
}

EVisibility SCityMenu::LoadVisibility() const
{
	const UCitySimSubsystem* S = Sim.Get();
	const bool bShow = S && !IsBusy() && S->HasSave();
	return bShow ? EVisibility::Visible : EVisibility::Collapsed;
}

EVisibility SCityMenu::StatusVisibility() const
{
	return IsBusy() ? EVisibility::Visible : EVisibility::Collapsed;
}

FText SCityMenu::StatusText() const
{
	return FText::FromString(TEXT("Generating city... (1,000,000 citizens)"));
}

FReply SCityMenu::OnNew()
{
	if (UCitySimSubsystem* S = Sim.Get()) { S->NewCity(); }
	return FReply::Handled();
}

FReply SCityMenu::OnLoad()
{
	if (UCitySimSubsystem* S = Sim.Get()) { S->LoadCity(); }
	return FReply::Handled();
}

FReply SCityMenu::OnQuit()
{
	if (UCitySimSubsystem* S = Sim.Get()) { S->QuitGame(); }
	return FReply::Handled();
}
