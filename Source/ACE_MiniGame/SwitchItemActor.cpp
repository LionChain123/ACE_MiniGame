// Fill out your copyright notice in the Description page of Project Settings.

#include "SwitchItemActor.h"

#include "ACE_MiniGame.h"
#include "CollectActor.h"
#include "Components/SceneComponent.h"
#include "DayGameInstance.h"

void ASwitchItemActor::BeginPlay()
{
	Super::BeginPlay();

	GetOnSwitchDelegate().AddUObject(this, &ASwitchItemActor::HandleOptionSelected);
	if (UDayGameInstance* DayGameInstance = GetGameInstance<UDayGameInstance>())
	{
		DayGameInstance->OnDayChanged.AddUniqueDynamic(this, &ASwitchItemActor::HandleDayChanged);
		SelectItemForScene(DayGameInstance->GetSceneIndex());
	}
	else
	{
		HandleOptionSelected(GetSelectedOption());
	}
}

void ASwitchItemActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetOnSwitchDelegate().RemoveAll(this);
	if (UDayGameInstance* DayGameInstance = GetGameInstance<UDayGameInstance>())
	{
		DayGameInstance->OnDayChanged.RemoveDynamic(this, &ASwitchItemActor::HandleDayChanged);
	}

	Super::EndPlay(EndPlayReason);
}

void ASwitchItemActor::HandleDayChanged(int32 /*CurrentDay*/, int32 SceneIndex)
{
	SelectItemForScene(SceneIndex);
}

void ASwitchItemActor::SelectItemForScene(int32 SceneIndex)
{
	const TArray<FGameplayTag>& SceneTags = ACollectActor::GetTagsInSceneOrder();
	if (!SceneTags.IsValidIndex(SceneIndex))
	{
		return;
	}

	const FGameplayTag& SceneTag = SceneTags[SceneIndex];
	const TArray<AActor*> Options = GetOptions();
	TArray<ACollectActor*> CollectItems;
	for (int32 Index = 0; Index < Options.Num(); ++Index)
	{
		if (ACollectActor* Item = Cast<ACollectActor>(Options[Index]))
		{
			if (Item->GetCollectionTag() == SceneTag)
			{
				SelectOption(Index);
				return;
			}
			CollectItems.Add(Item);
		}
	}

	if (CollectItems.IsEmpty())
	{
		SelectOption(SceneIndex);
		return;
	}

	for (ACollectActor* Item : CollectItems)
	{
		Item->GetRootComponent()->SetVisibility(false, true);
		Item->SetInteractionEnabled(false);
	}
	UE_LOG(LogACE_MiniGame, Warning, TEXT("%s has no collection item for scene %d (tag '%s')."),
		*GetName(), SceneIndex, *SceneTag.ToString());
}

void ASwitchItemActor::HandleOptionSelected(int32 OptionIndex)
{
	const TArray<AActor*> Options = GetOptions();
	ACollectActor* ActiveItem = nullptr;
	for (int32 Index = 0; Index < Options.Num(); ++Index)
	{
		if (ACollectActor* Item = Cast<ACollectActor>(Options[Index]))
		{
			if (Index == OptionIndex && Item->GetRootComponent()->IsVisible() && !Item->IsHidden())
			{
				ActiveItem = Item;
			}
			else
			{
				Item->SetInteractionEnabled(false);
			}
		}
	}

	if (ActiveItem)
	{
		ActiveItem->SetInteractionEnabled(true);
	}
}
