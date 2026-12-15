// Copyright Epic Games, Inc. All Rights Reserved.


#include "ACE_MiniGamePlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "Blueprint/UserWidget.h"
#include "ACE_MiniGame.h"
#include "DayCounterWidget.h"
#include "DayGameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "UI/AdventureMenu.h"
#include "Widgets/Input/SVirtualJoystick.h"

void AACE_MiniGamePlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (GetLocalPlayer())
	{
		// The shared viewport can still use the combat level's mouse capture mode.
		SetShowMouseCursor(false);
		FInputModeGameOnly InputMode;
		InputMode.SetConsumeCaptureMouseDown(false);
		SetInputMode(InputMode);
	}

	if (GetLocalPlayer() && UGameplayStatics::GetCurrentLevelName(this) == TEXT("Lvl_ThirdPerson"))
	{
		AdventureMenu = UAdventureMenu::Install(*this, false);
		if (AdventureMenu && AdventureMenu->IsOpen())
		{
			AdventureMenu->OnGameStarted.BindUObject(this, &AACE_MiniGamePlayerController::CreateGameplayHUD);
			return;
		}
	}
	CreateGameplayHUD();
}

void AACE_MiniGamePlayerController::CreateGameplayHUD()
{
	UDayGameInstance* DayGameInstance = GetGameInstance<UDayGameInstance>();
	if (ULocalPlayer* LocalPlayer = GetLocalPlayer(); LocalPlayer && DayGameInstance)
	{
		DayCounterWidget = CreateWidget<UDayCounterWidget>(this);
		if (DayCounterWidget)
		{
			DayCounterWidget->SetDisplayedDay(DayGameInstance->GetCurrentDay());
			DayCounterWidget->SetDisplayedCollectionCounts(*DayGameInstance, *LocalPlayer);
			DayCounterWidget->AddToPlayerScreen();
			DayGameInstance->OnDayChanged.AddUniqueDynamic(this, &AACE_MiniGamePlayerController::HandleDayChanged);
			DayGameInstance->OnCollectionCountsChanged.AddUObject(this, &AACE_MiniGamePlayerController::HandleCollectionCountsChanged);
		}
	}

	// only spawn touch controls on local player controllers
	if (IsLocalPlayerController() && ShouldUseTouchControls())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);

		} else {

			UE_LOG(LogACE_MiniGame, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}
}

void AACE_MiniGamePlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AdventureMenu)
	{
		AdventureMenu->Uninstall();
		AdventureMenu = nullptr;
	}
	if (DayCounterWidget)
	{
		if (UDayGameInstance* DayGameInstance = GetGameInstance<UDayGameInstance>())
		{
			DayGameInstance->OnDayChanged.RemoveDynamic(this, &AACE_MiniGamePlayerController::HandleDayChanged);
			DayGameInstance->OnCollectionCountsChanged.RemoveAll(this);
		}

		DayCounterWidget->RemoveFromParent();
		DayCounterWidget = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

void AACE_MiniGamePlayerController::HandleDayChanged(int32 CurrentDay, int32 SceneIndex)
{
	DayCounterWidget->SetDisplayedDay(CurrentDay);
}

void AACE_MiniGamePlayerController::HandleCollectionCountsChanged(ULocalPlayer& ChangedPlayer)
{
	const UDayGameInstance* DayGameInstance = GetGameInstance<UDayGameInstance>();
	if (&ChangedPlayer == GetLocalPlayer() && DayCounterWidget && DayGameInstance)
	{
		DayCounterWidget->SetDisplayedCollectionCounts(*DayGameInstance, ChangedPlayer);
	}
}

void AACE_MiniGamePlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Contexts
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}
	}
}

bool AACE_MiniGamePlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}
