// Fill out your copyright notice in the Description page of Project Settings.

#include "StartFightActor.h"

#include "DaliyPlayerState.h"
#include "DayGameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

AStartFightActor::AStartFightActor()
	: CombatLevel(FSoftObjectPath(TEXT("/Game/Variant_Combat/Lvl_Combat.Lvl_Combat")))
{
}

void AStartFightActor::BeginPlay()
{
	Super::BeginPlay();
	if (UDayGameInstance* Instance = GetGameInstance<UDayGameInstance>())
	{
		Instance->OnCollectionCountsChanged.AddWeakLambda(this, [this](ULocalPlayer&)
		{
			RefreshInteractionPrompt();
		});
	}
}

void AStartFightActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDayGameInstance* Instance = GetGameInstance<UDayGameInstance>())
	{
		Instance->OnCollectionCountsChanged.RemoveAll(this);
	}
	Super::EndPlay(EndPlayReason);
}

void AStartFightActor::OnInteract(APawn& PlayerPawn)
{
	if (ADaliyPlayerState* PlayerState = PlayerPawn.GetPlayerState<ADaliyPlayerState>())
	{
		PlayerState->TryStartFight(CombatLevel);
	}
}

AStartFightActor::FPrompt AStartFightActor::GetPromptFor(const APawn& PlayerPawn) const
{
	const ADaliyPlayerState* State = PlayerPawn.GetPlayerState<ADaliyPlayerState>();
	if (!State || !State->HasRequiredCollections())
	{
		return { NSLOCTEXT("StartFightActor", "MissingCollections", "尚未集齐风林火山"), false };
	}
	return { NSLOCTEXT("StartFightActor", "StartFightPrompt", "开始战斗") };
}
