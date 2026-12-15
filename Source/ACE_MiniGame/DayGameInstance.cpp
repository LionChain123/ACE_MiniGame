// Fill out your copyright notice in the Description page of Project Settings.

#include "DayGameInstance.h"

#include "ACE_MiniGame.h"
#include "ACE_MiniGameCharacter.h"
#include "Blueprint/GameViewportSubsystem.h"
#include "Components/Image.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"

namespace
{
	constexpr float FadeToBlackSeconds = 1.5f;
	constexpr float FadeFromBlackSeconds = 0.75f;
	constexpr float SleepBlackoutSeconds = 0.5f;
	constexpr float WakeFadeSeconds = 1.0f;
}

void UDayGameInstance::Init()
{
	Super::Init();
	GEngine->OnTravelFailure().AddUObject(this, &UDayGameInstance::HandleCombatTravelFailure);
}

void UDayGameInstance::Shutdown()
{
	ClearLevelFade();
	ClearPendingCombatTravel();
	GEngine->OnTravelFailure().RemoveAll(this);
	Super::Shutdown();
}

void UDayGameInstance::AddCollection(ULocalPlayer& Player, FGameplayTag Tag)
{
	int32& Count = CollectionCountsByPlayer.FindOrAdd(&Player).FindOrAdd(Tag);
	if (Count < MAX_int32)
	{
		++Count;
		OnCollectionCountsChanged.Broadcast(Player);
	}
}

int32 UDayGameInstance::GetCollectionCount(ULocalPlayer& Player, FGameplayTag Tag) const
{
	const TMap<FGameplayTag, int32>* Counts = CollectionCountsByPlayer.Find(&Player);
	return Counts ? Counts->FindRef(Tag) : 0;
}

bool UDayGameInstance::TryStartSleep(AACE_MiniGameCharacter& Character)
{
	const FWorldContext* Context = GetWorldContext();
	auto* Player = Cast<APlayerController>(Character.GetController());
	if (!Player || !Player->IsLocalController() || LevelFadeOverlay || !Context || !Context->TravelURL.IsEmpty()
		|| GetWorld() != Character.GetWorld() || GetWorld()->bIsTearingDown)
	{
		return false;
	}

	AGameModeBase* Mode = GetWorld()->GetAuthGameMode();
	APlayerStart* Start = Mode ? Cast<APlayerStart>(Mode->FindPlayerStart(Player)) : nullptr;
	if (!IsValid(Start))
	{
		UE_LOG(LogACE_MiniGame, Warning, TEXT("Cannot sleep without a PlayerStart for %s."), *Player->GetName());
		return false;
	}
	if (!CreateFadeOverlay())
	{
		return false;
	}
	if (!Character.BeginScreenTransition(*Player))
	{
		ClearLevelFade();
		return false;
	}

	TransitionCharacter = &Character;
	WakePoint = Start;
	StartFade(EFadePhase::SleepOut);
	return true;
}

void UDayGameInstance::OpenCombatLevel(ULocalPlayer& Player, const TSoftObjectPtr<UWorld>& Level,
	const TArray<FGameplayTag>& RequiredTags)
{
	UWorld* World = GetWorld();
	const FWorldContext* CurrentContext = GEngine->GetWorldContextFromWorld(World);
	if (!CurrentContext || !CurrentContext->TravelURL.IsEmpty() || LevelFadeOverlay || !PendingCombatMap.IsEmpty())
	{
		return;
	}

	FString MapName = Level.ToSoftObjectPath().GetLongPackageName();
	if (MapName.IsEmpty() || !GEngine->MakeSureMapNameIsValid(MapName))
	{
		UE_LOG(LogACE_MiniGame, Warning, TEXT("Cannot open combat level '%s'."), *Level.ToString());
		return;
	}

	// Keep the cost pending until Unreal confirms that the destination loaded.
	PendingCombatPlayer = &Player;
	PendingCombatMap = MapName;
	PendingCombatCost = RequiredTags;
	OpenLevelWithFade(FName(*MapName));
	if (APlayerController* Controller = Player.GetPlayerController(World); LevelFadeOverlay && Controller)
	{
		if (auto* Character = Controller->GetPawn<AACE_MiniGameCharacter>(); Character && Character->BeginScreenTransition(*Controller))
		{
			TransitionCharacter = Character;
		}
	}
}

void UDayGameInstance::OpenLevelWithFade(FName Destination)
{
	const FWorldContext* Context = GetWorldContext();
	if (Destination.IsNone() || LevelFadeOverlay || !Context || !Context->TravelURL.IsEmpty())
	{
		return;
	}

	if (!CreateFadeOverlay())
	{
		UGameplayStatics::OpenLevel(this, Destination);
		return;
	}
	FadeDestination = Destination;
	StartFade(EFadePhase::TravelOut);
}

bool UDayGameInstance::CreateFadeOverlay()
{
	// Keep the black layer above both HUDs without retaining either level's player controller.
	UGameViewportSubsystem* Viewport = UGameViewportSubsystem::Get();
	UImage* Overlay = NewObject<UImage>(this);
	Overlay->SetBrush(*FCoreStyle::Get().GetBrush("WhiteBrush"));
	Overlay->SetColorAndOpacity(FLinearColor::Black);
	Overlay->SetRenderOpacity(0.0f);
	Overlay->SetVisibility(ESlateVisibility::Visible);
	Overlay->SetCursor(EMouseCursor::None);
	FGameViewportWidgetSlot Slot;
	Slot.ZOrder = 1000;
	Slot.bAutoRemoveOnWorldRemoved = false;
	if (!Viewport || !GetGameViewportClient() || !Viewport->AddWidget(Overlay, Slot))
	{
		return false;
	}

	LevelFadeOverlay = Overlay;
	return true;
}

void UDayGameInstance::StartFade(EFadePhase Phase, float Delay)
{
	FadePhase = Phase;
	FadeStartTime = GetWorld()->GetTimeSeconds() + Delay;
	if (Phase == EFadePhase::TravelOut || Phase == EFadePhase::SleepOut)
	{
		OnLevelFadeStarted.Broadcast();
	}
	LevelFadeTimer = GetTimerManager().SetTimerForNextTick(this, &UDayGameInstance::UpdateLevelFade);
}

float UDayGameInstance::GetLevelFadeInDuration() const
{
	if (!LevelFadeOverlay)
	{
		return 0.0f;
	}
	return FadePhase == EFadePhase::SleepIn || FadePhase == EFadePhase::SleepOut ? WakeFadeSeconds : FadeFromBlackSeconds;
}

void UDayGameInstance::UpdateLevelFade()
{
	const bool bToBlack = FadePhase == EFadePhase::TravelOut || FadePhase == EFadePhase::SleepOut;
	AACE_MiniGameCharacter* EnteringCharacter = FadePhase == EFadePhase::TravelOut ? TransitionCharacter.Get() : nullptr;
	const float FadeOutDuration = EnteringCharacter ? EnteringCharacter->GetCombatEntryDuration() : FadeToBlackSeconds;
	const float Duration = bToBlack ? FadeOutDuration : GetLevelFadeInDuration();
	const float Elapsed = GetWorld()->GetTimeSeconds() - FadeStartTime;
	const float Alpha = FMath::SmoothStep(0.0f, Duration, Elapsed);
	if (EnteringCharacter)
	{
		EnteringCharacter->UpdateCombatEntry(Alpha);
	}
	LevelFadeOverlay->SetRenderOpacity(bToBlack ? Alpha : 1.0f - Alpha);
	if (Elapsed < Duration)
	{
		LevelFadeTimer = GetTimerManager().SetTimerForNextTick(this, &UDayGameInstance::UpdateLevelFade);
		return;
	}

	const FWorldContext* Context = GetWorldContext();
	if (!bToBlack || !Context || !Context->TravelURL.IsEmpty() || GetWorld()->bIsTearingDown)
	{
		ClearLevelFade();
		ClearPendingCombatTravel();
		return;
	}

	if (FadePhase == EFadePhase::SleepOut)
	{
		// Commit the new day only after a successful teleport, entirely behind the black overlay.
		AACE_MiniGameCharacter* Character = TransitionCharacter.Get();
		APlayerStart* Start = WakePoint.Get();
		if (Character && Start && Character->WakeAtPlayerStart(*Start))
		{
			AdvanceDay();
			StartFade(EFadePhase::SleepIn, SleepBlackoutSeconds);
		}
		else
		{
			UE_LOG(LogACE_MiniGame, Warning, TEXT("Sleep canceled: could not return to PlayerStart."));
			StartFade(EFadePhase::SleepIn);
		}
	}
	else
	{
		// OpenLevel queues travel for the next frame. Hold black until LoadComplete.
		UGameplayStatics::OpenLevel(this, FadeDestination);
	}
}

void UDayGameInstance::ClearLevelFade()
{
	GetTimerManager().ClearTimer(LevelFadeTimer);
	if (AACE_MiniGameCharacter* Character = TransitionCharacter.Get())
	{
		Character->EndScreenTransition();
	}
	TransitionCharacter.Reset();
	WakePoint.Reset();
	if (LevelFadeOverlay)
	{
		LevelFadeOverlay->RemoveFromParent();
		LevelFadeOverlay = nullptr;
	}
	FadeDestination = NAME_None;
}

void UDayGameInstance::LoadComplete(const float LoadTime, const FString& MapName)
{
	Super::LoadComplete(LoadTime, MapName);
	if (LevelFadeOverlay)
	{
		if (FadeDestination == FName(*UWorld::RemovePIEPrefix(MapName)))
		{
			FadeDestination = NAME_None;
			StartFade(EFadePhase::TravelIn);
		}
		else
		{
			ClearLevelFade();
		}
	}
	ULocalPlayer* Player = PendingCombatPlayer.Get();
	const bool bCountsChanged = Player && !PendingCombatCost.IsEmpty()
		&& PendingCombatMap == UWorld::RemovePIEPrefix(MapName);
	if (bCountsChanged)
	{
		TMap<FGameplayTag, int32>& Counts = CollectionCountsByPlayer.FindChecked(Player);
		for (const FGameplayTag& Tag : PendingCombatCost)
		{
			--Counts.FindChecked(Tag);
		}
	}
	ClearPendingCombatTravel();

	if (bCountsChanged)
	{
		OnCollectionCountsChanged.Broadcast(*Player);
	}
}

void UDayGameInstance::HandleCombatTravelFailure(UWorld* World, ETravelFailure::Type FailureType,
	const FString& Error)
{
	if (World && World->GetGameInstance() == this)
	{
		ClearLevelFade();
		ClearPendingCombatTravel();
	}
}

void UDayGameInstance::ClearPendingCombatTravel()
{
	PendingCombatPlayer.Reset();
	PendingCombatMap.Reset();
	PendingCombatCost.Reset();
}

int32 UDayGameInstance::GetCurrentDay() const
{
	return CurrentDay;
}

int32 UDayGameInstance::GetSceneIndex() const
{
	constexpr int32 DaysPerCycle = 4;
	return (CurrentDay - 1) % DaysPerCycle;
}

void UDayGameInstance::AdvanceDay()
{
	++CurrentDay;
	OnDayChanged.Broadcast(CurrentDay, GetSceneIndex());
}

