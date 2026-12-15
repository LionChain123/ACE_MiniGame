// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "EscapeGameplayAbility.generated.h"

/**
 * 
 */
UCLASS()
class ACE_MINIGAME_API UEscapeGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UEscapeGameplayAbility();

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
};
