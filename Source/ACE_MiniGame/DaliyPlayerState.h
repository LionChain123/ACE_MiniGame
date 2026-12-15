// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "GameplayTagContainer.h"
#include "DaliyPlayerState.generated.h"

class ULocalPlayer;

UCLASS()
class ACE_MINIGAME_API ADaliyPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category="Collection")
	int32 GetCollectionCount(FGameplayTag Tag) const;

	void AddCollection(FGameplayTag Tag);
	bool HasRequiredCollections() const;
	void TryStartFight(const TSoftObjectPtr<UWorld>& CombatLevel);

private:
	ULocalPlayer* GetOwningLocalPlayer() const;
};
