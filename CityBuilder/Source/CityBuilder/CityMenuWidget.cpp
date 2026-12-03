#include "CityMenuWidget.h"

#include "CitySimSubsystem.h"

void UCityMenuWidget::NewCity()
{
	if (UCitySimSubsystem* S = Sim.Get()) { S->NewCity(); }
}

void UCityMenuWidget::LoadCity()
{
	if (UCitySimSubsystem* S = Sim.Get()) { S->LoadCity(); }
}

void UCityMenuWidget::QuitGame()
{
	if (UCitySimSubsystem* S = Sim.Get()) { S->QuitGame(); }
}

bool UCityMenuWidget::HasSave() const
{
	const UCitySimSubsystem* S = Sim.Get();
	return S && S->HasSave();
}

bool UCityMenuWidget::IsBusy() const
{
	const UCitySimSubsystem* S = Sim.Get();
	return S && S->GetAppState() == EAppState::Loading;
}

FText UCityMenuWidget::GetStatusText() const
{
	return FText::FromString(TEXT("Generating city... (1,000,000 citizens)"));
}
