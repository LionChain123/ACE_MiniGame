#include "UI/AdventureMenu.h"

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "DayGameInstance.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/KismetSystemLibrary.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "CommonTextBlock.h"
#include "Components/Border.h"
#include "Components/WidgetSwitcher.h"

#define LOCTEXT_NAMESPACE "AdventureMenu"

UAdventureMenu::UAdventureMenu(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	static ConstructorHelpers::FObjectFinder<UInputAction> Action(TEXT("/Game/Input/Actions/IA_Menu.IA_Menu"));
	MenuAction = Action.Object;
}

UAdventureMenu* UAdventureMenu::Install(APlayerController& Player, bool bCombat)
{
	ULocalPlayer* Local = Player.GetLocalPlayer();
	auto* Instance = Player.GetGameInstance<UDayGameInstance>();
	auto* Input = Local ? Local->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (!Instance || !Input)
	{
		return nullptr;
	}

	UAdventureMenu* Menu = CreateWidget<UAdventureMenu>(&Player);
	if (!Menu || !Menu->MenuAction || !Menu->AddToPlayerScreen(200))
	{
		return nullptr;
	}

	Menu->bInCombat = bCombat;
	if (bCombat)
	{
		// Direct combat PIE also counts as a running game when it returns to exploration.
		Instance->MarkGameStarted();
		Menu->CombatMapping = NewObject<UInputMappingContext>(Menu);
		Menu->CombatMapping->MapKey(Menu->MenuAction, EKeys::Tab);
		Input->AddMappingContext(Menu->CombatMapping, 1);
	}

	// Keep IA_Menu on top of the input stack. Only block lower bindings while visible.
	Menu->MenuInput = NewObject<UEnhancedInputComponent>(&Player);
	Menu->MenuInput->RegisterComponent();
	Menu->MenuInput->BindAction(Menu->MenuAction, ETriggerEvent::Started, Menu, &UAdventureMenu::Toggle);
	Player.PushInputComponent(Menu->MenuInput);
	Instance->OnLevelFadeStarted.AddUObject(Menu, &UAdventureMenu::HideImmediately);
	Menu->bAtTitle = !Instance->HasStartedGame();
	if (Menu->bAtTitle)
	{
		Menu->Show();
	}
	return Menu;
}

void UAdventureMenu::Uninstall()
{
	GetWorld()->GetTimerManager().ClearTimer(FadeTimer);
	if (auto* Instance = GetGameInstance<UDayGameInstance>())
	{
		Instance->OnLevelFadeStarted.RemoveAll(this);
	}
	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->PopInputComponent(MenuInput);
		if (CombatMapping && Player->GetLocalPlayer())
		{
			if (auto* Input = Player->GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				Input->RemoveMappingContext(CombatMapping);
			}
		}
	}
	MenuInput->DestroyComponent();
	RemoveFromParent();
}

void UAdventureMenu::NativeOnInitialized()
{
	SetVisibility(ESlateVisibility::Collapsed);
	SetConsumePointerInput(true);
	BuildLayout();
	Super::NativeOnInitialized();
}

void UAdventureMenu::Toggle()
{
	const auto* Instance = GetGameInstance<UDayGameInstance>();
	if (bAtTitle || !Instance || Instance->IsFadingBetweenLevels())
	{
		return;
	}
	if (!IsOpen())
	{
		Show();
		return;
	}
	// Rapid taps reverse the current transition without stacking input locks.
	if (bClosing && StartButton->GetVisibility() != ESlateVisibility::Collapsed)
	{
		// A quick Tab after Start must reopen the in-game page, never the title.
		ShowMainPage();
	}
	bClosing = !bClosing;
	GetWorld()->GetTimerManager().ClearTimer(FadeTimer);
	UpdateFade();
}

void UAdventureMenu::Show()
{
	APlayerController* Player = GetOwningPlayer();
	MenuInput->bBlockInput = true;
	if (!bInCombat)
	{
		Player->SetIgnoreMoveInput(true);
		Player->SetIgnoreLookInput(true);
		Player->RotationInput = FRotator::ZeroRotator;
	}
	Player->SetShowMouseCursor(true);
	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	Player->SetInputMode(InputMode);
	// No button takes keyboard focus. Tab must reach Enhanced Input on both pages.
	UWidgetBlueprintLibrary::SetFocusToGameViewport();

	bClosing = false;
	ShowMainPage();
	SetVisibility(ESlateVisibility::Visible);
	UpdateFade();
}

void UAdventureMenu::StartGame()
{
	if (bAtTitle && !bClosing && Pages->GetActiveWidgetIndex() == 0)
	{
		bAtTitle = false;
		GetGameInstance<UDayGameInstance>()->MarkGameStarted();
		OnGameStarted.ExecuteIfBound();
		Toggle();
	}
}

void UAdventureMenu::ShowMainPage()
{
	Pages->SetActiveWidgetIndex(0);
	StartButton->SetVisibility(bAtTitle ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	Heading->SetText(bAtTitle ? LOCTEXT("Title", "风 林 火 山") : LOCTEXT("Menu", "游戏菜单"));
	Hint->SetText(bAtTitle ? LOCTEXT("StartHint", "点击「开始游戏」踏上旅途") : LOCTEXT("CloseHint", "Tab   返回游戏"));
}

void UAdventureMenu::ShowHelp()
{
	Pages->SetActiveWidgetIndex(1);
	Heading->SetText(LOCTEXT("Guide", "操作提示"));
	Hint->SetText(bAtTitle ? LOCTEXT("BackHint", "返回主菜单后开始游戏") : LOCTEXT("CloseHint", "Tab   返回游戏"));
}

void UAdventureMenu::QuitGame()
{
	if (!bClosing)
	{
		UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
	}
}

void UAdventureMenu::UpdateFade()
{
	const float Step = GetWorld()->GetDeltaSeconds() / 0.16f;
	FadeProgress = FMath::Clamp(FadeProgress + (bClosing ? -Step : Step), 0.0f, 1.0f);
	const float Alpha = FMath::SmoothStep(0.0f, 1.0f, FadeProgress);
	SetRenderOpacity(Alpha);
	Panel->SetRenderTranslation(FVector2D(0.0, 12.0 * (1.0f - Alpha)));
	if (bClosing && FadeProgress <= 0.0f)
	{
		HideImmediately();
	}
	else if (bClosing || FadeProgress < 1.0f)
	{
		FadeTimer = GetWorld()->GetTimerManager().SetTimerForNextTick(this, &UAdventureMenu::UpdateFade);
	}
}

void UAdventureMenu::HideImmediately()
{
	if (!IsOpen())
	{
		return;
	}
	GetWorld()->GetTimerManager().ClearTimer(FadeTimer);
	SetVisibility(ESlateVisibility::Collapsed);
	FadeProgress = 0.0f;
	MenuInput->bBlockInput = false;
	if (!bInCombat)
	{
		APlayerController* Player = GetOwningPlayer();
		Player->SetIgnoreMoveInput(false);
		Player->SetIgnoreLookInput(false);
		Player->SetShowMouseCursor(false);
		FInputModeGameOnly InputMode;
		InputMode.SetConsumeCaptureMouseDown(false);
		Player->SetInputMode(InputMode);
	}
}

#undef LOCTEXT_NAMESPACE
