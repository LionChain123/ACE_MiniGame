// Fill out your copyright notice in the Description page of Project Settings.

#include "CollectActor.h"

#include "DaliyPlayerState.h"
#include "GameFramework/Pawn.h"
#include "NativeGameplayTags.h"

namespace
{
	UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Collection_Wind, TEXT("风"));
	UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Collection_Forest, TEXT("林"));
	UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Collection_Fire, TEXT("火"));
	UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Collection_Mountain, TEXT("山"));
}

const TArray<FGameplayTag>& ACollectActor::GetTagsInSceneOrder()
{
	static const TArray<FGameplayTag> Tags = {
		TAG_Collection_Wind, TAG_Collection_Forest, TAG_Collection_Fire, TAG_Collection_Mountain
	};
	return Tags;
}

void ACollectActor::OnInteract(APawn& PlayerPawn)
{
	if (ADaliyPlayerState* PlayerState = PlayerPawn.GetPlayerState<ADaliyPlayerState>())
	{
		PlayerState->AddCollection(CollectionTag);
	}
}

ACollectActor::FPrompt ACollectActor::GetPromptFor(const APawn& PlayerPawn) const
{
	if (!CollectionTag.IsValid())
	{
		return { NSLOCTEXT("CollectActor", "CollectPrompt", "收集") };
	}
	return { FText::Format(NSLOCTEXT("CollectActor", "CollectItem", "收集·{0}"),
		FText::FromName(CollectionTag.GetTagName())) };
}
