// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "ProximityInteractionActor.h"
#include "CollectActor.generated.h"

UCLASS()
class ACE_MINIGAME_API ACollectActor : public AProximityInteractionActor
{
	GENERATED_BODY()

public:
	static const TArray<FGameplayTag>& GetTagsInSceneOrder();
	const FGameplayTag& GetCollectionTag() const { return CollectionTag; }

protected:
	virtual void OnInteract(APawn& PlayerPawn) override;
	virtual FPrompt GetPromptFor(const APawn& PlayerPawn) const override;

private:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Collection",
		meta=(AllowPrivateAccess="true", Categories="风,林,火,山"))
	FGameplayTag CollectionTag;
};
