// Fill out your copyright notice in the Description page of Project Settings.


#include "EscapeGameplayAbility.h"

#include "Engine/World.h"
#include "TurnBasedCombatGameMode.h"

UEscapeGameplayAbility::UEscapeGameplayAbility()
{
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
}

void UEscapeGameplayAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	UWorld* World = GetWorld();
	const auto* Mode = World ? World->GetAuthGameMode<ATurnBasedCombatGameMode>() : nullptr;
	const bool bCanEscape = Mode && Mode->CanAcceptPlayerAction(ActorInfo->AvatarActor.Get())
		&& CommitAbility(Handle, ActorInfo, ActivationInfo);
	if (bCanEscape)
	{
		Mode->ReturnToThirdPerson();
	}
	EndAbility(Handle, ActorInfo, ActivationInfo, true, !bCanEscape);
}
