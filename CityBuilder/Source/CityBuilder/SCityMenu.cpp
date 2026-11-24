#include "SCityMenu.h"

#include "CitySimSubsystem.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Styling/CoreStyle.h"
#include "Brushes/SlateRoundedBoxBrush.h"

void SCityMenu::Construct(const FArguments& InArgs)
{
	Sim = InArgs._Sim;

	// CS-style menu button: a slightly rounded box that lightens on hover / brightens when pressed.
	const FVector2D BtnSize(210.f, 52.f);
	MenuButtonStyle = FButtonStyle()
		.SetNormal(FSlateRoundedBoxBrush(FLinearColor(0.11f, 0.11f, 0.14f, 1.f), 6.f, BtnSize))
		.SetHovered(FSlateRoundedBoxBrush(FLinearColor(0.20f, 0.24f, 0.34f, 1.f), 6.f, BtnSize))
		.SetPressed(FSlateRoundedBoxBrush(FLinearColor(0.18f, 0.42f, 0.78f, 1.f), 6.f, BtnSize))
		.SetNormalPadding(FMargin(0.f))
		.SetPressedPadding(FMargin(0.f));

	auto MakeButton = [this, BtnSize](const FString& Label, FReply(SCityMenu::*Handler)(), TAttribute<EVisibility> Vis) -> TSharedRef<SWidget>
	{
		return SNew(SBox).WidthOverride(BtnSize.X).HeightOverride(BtnSize.Y).Visibility(Vis)
		[
			SNew(SButton)
			.ButtonStyle(&MenuButtonStyle)
			.ContentPadding(FMargin(16.f, 10.f))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.OnClicked(this, Handler)
			[
				SNew(STextBlock).Text(FText::FromString(Label))
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 16))
				.ColorAndOpacity(FLinearColor::White)
			]
		];
	};

	// A full-width black strip across the vertical middle of the screen, Cities-Skylines style.
	ChildSlot
	.HAlign(HAlign_Fill)
	.VAlign(VAlign_Center)
	[
		SNew(SBox).HeightOverride(220.f)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetDefaultBrush())
			.BorderBackgroundColor(FLinearColor(0.015f, 0.015f, 0.02f, 0.95f))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.Padding(FMargin(40.f, 24.f))
			[
				SNew(SVerticalBox)

				// Title + tagline.
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(STextBlock).Text(FText::FromString(TEXT("CITYBUILDER")))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 40))
					.ColorAndOpacity(FLinearColor::White)
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 2.f, 0.f, 22.f)
				[
					SNew(STextBlock).Text(FText::FromString(TEXT("Modular City Builder")))
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 13))
					.ColorAndOpacity(FLinearColor(0.6f, 0.62f, 0.68f))
				]

				// Buttons in a row (the strip).
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f)
					[ MakeButton(TEXT("New City"), &SCityMenu::OnNew, TAttribute<EVisibility>(this, &SCityMenu::ButtonsVisibility)) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f)
					[ MakeButton(TEXT("Load City"), &SCityMenu::OnLoad, TAttribute<EVisibility>(this, &SCityMenu::LoadVisibility)) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f)
					[ MakeButton(TEXT("Quit"), &SCityMenu::OnQuit, TAttribute<EVisibility>(this, &SCityMenu::ButtonsVisibility)) ]
				]

				// Status line while a city is generating / loading.
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 18.f, 0.f, 0.f)
				[
					SNew(STextBlock)
					.Visibility(this, &SCityMenu::StatusVisibility)
					.Text(this, &SCityMenu::StatusText)
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 14))
					.ColorAndOpacity(FLinearColor(1.f, 0.85f, 0.4f))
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
