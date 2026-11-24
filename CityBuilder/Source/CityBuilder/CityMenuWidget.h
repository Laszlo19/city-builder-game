#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CityMenuWidget.generated.h"

class UCitySimSubsystem;

// Base class for the main-menu Widget Blueprint (WBP_CityMenu). Design the menu visually in the
// UMG editor on a Blueprint that derives from this class, then wire the buttons' OnClicked events
// to NewCity / LoadCity / QuitGame, and (optionally) bind visibility/text to the BlueprintPure
// getters below. The widget owns no game state: it only calls the subsystem (the same app flow the
// Slate menu used). See docs/ui.md (Player UI: UMG + Common UI) and Content/UI/README.
UCLASS()
class CITYBUILDER_API UCityMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// Called once by the subsystem after the widget is created.
	void SetSim(UCitySimSubsystem* InSim) { Sim = InSim; }

	// Hook these to button OnClicked events in the designer.
	UFUNCTION(BlueprintCallable, Category = "City Menu") void NewCity();
	UFUNCTION(BlueprintCallable, Category = "City Menu") void LoadCity();
	UFUNCTION(BlueprintCallable, Category = "City Menu") void QuitGame();

	// Bind these in the designer (e.g. Load button visibility, status text while generating).
	UFUNCTION(BlueprintPure, Category = "City Menu") bool HasSave() const;
	UFUNCTION(BlueprintPure, Category = "City Menu") bool IsBusy() const;     // generating / loading
	UFUNCTION(BlueprintPure, Category = "City Menu") FText GetStatusText() const;

private:
	UPROPERTY()
	TWeakObjectPtr<UCitySimSubsystem> Sim;
};
