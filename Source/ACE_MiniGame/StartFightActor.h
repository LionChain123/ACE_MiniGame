// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "ProximityInteractionActor.h"
#include "StartFightActor.generated.h"

UCLASS()
class ACE_MINIGAME_API AStartFightActor : public AProximityInteractionActor
{
	GENERATED_BODY()

public:
	AStartFightActor();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnInteract(APawn& PlayerPawn) override;
	virtual FPrompt GetPromptFor(const APawn& PlayerPawn) const override;

private:
	UPROPERTY(EditDefaultsOnly, Category="Combat")
	TSoftObjectPtr<UWorld> CombatLevel;
};
