// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "SwitchActor.h"
#include "SwitchItemActor.generated.h"

/** Selects a scene option when play starts and whenever the day changes. */
UCLASS()
class ACE_MINIGAME_API ASwitchItemActor : public ASwitchActor
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void SelectItemForScene(int32 SceneIndex);
	void HandleOptionSelected(int32 OptionIndex);

	UFUNCTION()
	void HandleDayChanged(int32 CurrentDay, int32 SceneIndex);
};
