// Fill out your copyright notice in the Description page of Project Settings.

#include "DaliyPlayerState.h"

#include "CollectActor.h"
#include "DayGameInstance.h"
#include "GameFramework/PlayerController.h"

int32 ADaliyPlayerState::GetCollectionCount(FGameplayTag Tag) const
{
	const UDayGameInstance* GameInstance = GetGameInstance<UDayGameInstance>();
	ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	return GameInstance && LocalPlayer ? GameInstance->GetCollectionCount(*LocalPlayer, Tag) : 0;
}

void ADaliyPlayerState::AddCollection(FGameplayTag Tag)
{
	if (!HasAuthority() || !ACollectActor::GetTagsInSceneOrder().Contains(Tag))
	{
		return;
	}

	UDayGameInstance* GameInstance = GetGameInstance<UDayGameInstance>();
	ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	if (GameInstance && LocalPlayer)
	{
		GameInstance->AddCollection(*LocalPlayer, Tag);
	}
}

bool ADaliyPlayerState::HasRequiredCollections() const
{
	for (const FGameplayTag& Tag : ACollectActor::GetTagsInSceneOrder())
	{
		if (GetCollectionCount(Tag) < 1)
		{
			return false;
		}
	}
	return true;
}

void ADaliyPlayerState::TryStartFight(const TSoftObjectPtr<UWorld>& CombatLevel)
{
	UDayGameInstance* GameInstance = GetGameInstance<UDayGameInstance>();
	ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	if (HasAuthority() && GameInstance && LocalPlayer && HasRequiredCollections())
	{
		GameInstance->OpenCombatLevel(*LocalPlayer, CombatLevel, ACollectActor::GetTagsInSceneOrder());
	}
}

ULocalPlayer* ADaliyPlayerState::GetOwningLocalPlayer() const
{
	const APlayerController* Controller = GetPlayerController();
	return Controller ? Controller->GetLocalPlayer() : nullptr;
}
