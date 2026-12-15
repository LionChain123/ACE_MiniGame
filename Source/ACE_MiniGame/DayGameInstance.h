// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/TimerHandle.h"
#include "GameplayTagContainer.h"
#include "DayGameInstance.generated.h"

class AACE_MiniGameCharacter;
class APlayerStart;
class UImage;
class ULocalPlayer;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDayChangedSignature, int32, CurrentDay, int32, SceneIndex);
DECLARE_MULTICAST_DELEGATE_OneParam(FCollectionCountsChangedSignature, ULocalPlayer&);

UCLASS()
class ACE_MINIGAME_API UDayGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;
	virtual void Shutdown() override;
	virtual void LoadComplete(const float LoadTime, const FString& MapName) override;

	void AddCollection(ULocalPlayer& Player, FGameplayTag Tag);
	int32 GetCollectionCount(ULocalPlayer& Player, FGameplayTag Tag) const;
	bool TryStartSleep(AACE_MiniGameCharacter& Character);
	void OpenCombatLevel(ULocalPlayer& Player, const TSoftObjectPtr<UWorld>& Level,
		const TArray<FGameplayTag>& RequiredTags);
	void OpenLevelWithFade(FName Destination);
	bool IsFadingBetweenLevels() const { return LevelFadeOverlay != nullptr; }
	float GetLevelFadeInDuration() const;
	bool HasStartedGame() const { return bHasStartedGame; }
	void MarkGameStarted() { bHasStartedGame = true; }

	FSimpleMulticastDelegate OnLevelFadeStarted;
	FCollectionCountsChangedSignature OnCollectionCountsChanged;

	/** Returns the current day number, starting at 1 for a new session. */
	UFUNCTION(BlueprintPure, Category="Schedule")
	int32 GetCurrentDay() const;

	/** Returns the zero-based scene index in the four-day cycle. */
	UFUNCTION(BlueprintPure, Category="Schedule")
	int32 GetSceneIndex() const;

	/** Call once when the player completes sleeping. */
	UFUNCTION(BlueprintCallable, Category="Schedule")
	void AdvanceDay();

	UPROPERTY(BlueprintAssignable, Category="Schedule")
	FDayChangedSignature OnDayChanged;

private:
	enum class EFadePhase : uint8 { TravelOut, TravelIn, SleepOut, SleepIn };

	void HandleCombatTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& Error);
	void ClearPendingCombatTravel();
	bool CreateFadeOverlay();
	void StartFade(EFadePhase Phase, float Delay = 0.0f);
	void UpdateLevelFade();
	void ClearLevelFade();

	UPROPERTY(Transient, VisibleInstanceOnly, Category = "Level Transition")
	TObjectPtr<UImage> LevelFadeOverlay;

	FTimerHandle LevelFadeTimer;
	EFadePhase FadePhase = EFadePhase::TravelOut;
	FName FadeDestination;
	double FadeStartTime = 0.0;
	TWeakObjectPtr<AACE_MiniGameCharacter> TransitionCharacter;
	TWeakObjectPtr<APlayerStart> WakePoint;
	bool bHasStartedGame = false;

	TMap<TWeakObjectPtr<ULocalPlayer>, TMap<FGameplayTag, int32>> CollectionCountsByPlayer;

	TWeakObjectPtr<ULocalPlayer> PendingCombatPlayer;
	FString PendingCombatMap;
	TArray<FGameplayTag> PendingCombatCost;

	UPROPERTY(Transient)
	int32 CurrentDay = 1;
};
