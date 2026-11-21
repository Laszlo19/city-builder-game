// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "CityBuilderGameModeBase.generated.h"

/**
 * Phase 0 game mode: uses the city-builder camera pawn and spawns a minimal lit backdrop
 * (sun + a 20 km grid floor) so the camera has something to fly over. Buildings and citizen
 * dots are drawn on top in the next slice.
 */
UCLASS()
class CITYBUILDER_API ACityBuilderGameModeBase : public AGameModeBase
{
	GENERATED_BODY()

public:
	ACityBuilderGameModeBase();

protected:
	virtual void BeginPlay() override;
};
