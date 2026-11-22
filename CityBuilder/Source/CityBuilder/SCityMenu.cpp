#include "SCityMenu.h"

#include "CitySimSubsystem.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Styling/CoreStyle.h"

void SCityMenu::Construct(const FArguments& InArgs)
{
	Sim = InArgs._Sim;

	auto MakeButton = [this](const FString& Label, FReply(SCityMenu::*Handler)(), TAttribute<EVisibility> Vis) -> TSharedRef<SWidget>
	{
		return SNew(SBox).WidthOverride(240.f).Visibility(Vis)
		[
			SNew(SButton)
			.ContentPadding(FMargin(16.f, 10.f))
			.HAlign(HAlign_Center)
			.OnClicked(this, Handler)
			[
				SNew(STextBlock).Text(FText::FromString(Label))
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 15))
				.ColorAndOpacity(FLinearColor::White)
			]
		];
	};

	ChildSlot
	.HAlign(HAlign_Center)
	.VAlign(VAlign_Center)
	[
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetDefaultBrush())
		.BorderBackgroundColor(FLinearColor(0.02f, 0.02f, 0.03f, 0.95f))
		.Padding(FMargin(40.f, 32.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 24.f)
			[
				SNew(STextBlock).Text(FText::FromString(TEXT("CityBuilder")))
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 28))
				.ColorAndOpacity(FLinearColor::White)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f)
			[ MakeButton(TEXT("New City"), &SCityMenu::OnNew, TAttribute<EVisibility>(this, &SCityMenu::ButtonsVisibility)) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f)
			[ MakeButton(TEXT("Load City"), &SCityMenu::OnLoad, TAttribute<EVisibility>(this, &SCityMenu::LoadVisibility)) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f)
			[ MakeButton(TEXT("Quit"), &SCityMenu::OnQuit, TAttribute<EVisibility>(this, &SCityMenu::ButtonsVisibility)) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 16.f, 0.f, 0.f)
			[
				SNew(STextBlock)
				.Visibility(this, &SCityMenu::StatusVisibility)
				.Text(this, &SCityMenu::StatusText)
				.ColorAndOpacity(FLinearColor(1.f, 0.85f, 0.4f))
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
