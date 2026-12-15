#include "TurnBasedCombatHUD.h"

#include "Blueprint/UserWidget.h"
#include "CombatPartyStatus.h"
#include "Components/NamedSlot.h"
#include "GameFramework/PlayerController.h"
#include "TurnCombatPrompt.h"
#include "TurnOrderList.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogTurnBasedCombatHUD, Log, All);

ATurnBasedCombatHUD::ATurnBasedCombatHUD()
{
	static const ConstructorHelpers::FClassFinder<UUserWidget> MainWidgetClass(
		TEXT("/Game/Variant_Combat/UI/UI_Main"));
	BattleHUDClass = MainWidgetClass.Class;
	TurnOrderListClass = UTurnOrderList::StaticClass();
	PartyStatusClass = UCombatPartyStatus::StaticClass();
	CombatPromptClass = UTurnCombatPrompt::StaticClass();
}

void ATurnBasedCombatHUD::ShowBattle(UTurnManagerComponent& TurnManager)
{
	APlayerController* Controller = GetOwningPlayerController();
	if (!Controller || !Controller->IsLocalController() || !BattleHUDClass || BattleWidget)
	{
		return;
	}

	UUserWidget* Widget = CreateWidget<UUserWidget>(Controller, BattleHUDClass);
	if (!Widget)
	{
		return;
	}

	if (TurnOrderListClass)
	{
		static const FName TurnOrderSlotName(TEXT("TurnOrderSlot"));
		if (UNamedSlot* TurnOrderSlot = Cast<UNamedSlot>(Widget->GetWidgetFromName(TurnOrderSlotName)))
		{
			if (UTurnOrderList* TurnOrder = CreateWidget<UTurnOrderList>(Widget, TurnOrderListClass))
			{
				TurnOrder->SetTurnManager(TurnManager);
				TurnOrderSlot->SetContent(TurnOrder);
			}
		}
		else
		{
			UE_LOG(LogTurnBasedCombatHUD, Warning, TEXT("%s needs a Named Slot called %s for the turn order."),
				*GetNameSafe(BattleHUDClass), *TurnOrderSlotName.ToString());
		}
	}

	if (PartyStatusClass)
	{
		static const FName PartyStatusSlotName(TEXT("PartyStatusSlot"));
		if (UNamedSlot* PartyStatusSlot = Cast<UNamedSlot>(Widget->GetWidgetFromName(PartyStatusSlotName)))
		{
			if (UCombatPartyStatus* PartyStatus = CreateWidget<UCombatPartyStatus>(Widget, PartyStatusClass))
			{
				PartyStatus->SetTurnManager(TurnManager);
				PartyStatusSlot->SetContent(PartyStatus);
			}
		}
		else
		{
			UE_LOG(LogTurnBasedCombatHUD, Warning, TEXT("%s needs a Named Slot called %s for party status."),
				*GetNameSafe(BattleHUDClass), *PartyStatusSlotName.ToString());
		}
	}

	if (CombatPromptClass)
	{
		static const FName PromptSlotName(TEXT("CombatPromptSlot"));
		if (UNamedSlot* PromptSlot = Cast<UNamedSlot>(Widget->GetWidgetFromName(PromptSlotName)))
		{
			if (UTurnCombatPrompt* Prompt = CreateWidget<UTurnCombatPrompt>(Widget, CombatPromptClass))
			{
				Prompt->SetTurnManager(TurnManager);
				PromptSlot->SetContent(Prompt);
			}
		}
		else
		{
			UE_LOG(LogTurnBasedCombatHUD, Warning, TEXT("%s needs a Named Slot called %s for combat prompts."),
				*GetNameSafe(BattleHUDClass), *PromptSlotName.ToString());
		}
	}

	if (Widget->AddToPlayerScreen())
	{
		BattleWidget = Widget;
	}
}

void ATurnBasedCombatHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (BattleWidget)
	{
		BattleWidget->RemoveFromParent();
		BattleWidget = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}
