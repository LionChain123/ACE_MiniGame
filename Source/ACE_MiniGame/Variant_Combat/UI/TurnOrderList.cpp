#include "TurnOrderList.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Gameplay/TurnManagerComponent.h"
#include "TurnBasedCombatGameMode.h"
#include "TurnOrderButton.h"

#define LOCTEXT_NAMESPACE "TurnOrder"

void UTurnOrderList::SetTurnManager(UTurnManagerComponent& InTurnManager)
{
	TurnManager = &InTurnManager;
}

void UTurnOrderList::NativeOnInitialized()
{
	SetVisibility(ESlateVisibility::HitTestInvisible);
	SetIsFocusable(false);

	if (!WidgetTree->RootWidget)
	{
		UOverlay* Layout = WidgetTree->ConstructWidget<UOverlay>();
		WidgetTree->RootWidget = Layout;
		ParticipantList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ParticipantList"));
		UOverlaySlot* ListSlot = Layout->AddChildToOverlay(ParticipantList);
		ListSlot->SetHorizontalAlignment(HAlign_Left);
		ListSlot->SetVerticalAlignment(VAlign_Top);
		ListSlot->SetPadding(FMargin(24.0f));
	}

	Super::NativeOnInitialized();
}

void UTurnOrderList::NativeConstruct()
{
	if (UTurnManagerComponent* Manager = TurnManager.Get())
	{
		Manager->OnActiveParticipantsChanged.AddUObject(this, &UTurnOrderList::RefreshParticipants);
		Manager->OnTurnStarted.AddUObject(this, &UTurnOrderList::UpdateCurrentTurn);
		Manager->OnBattleFinished.AddUObject(this, &UTurnOrderList::ClearCurrentTurn);
		RefreshParticipants();
	}
	Super::NativeConstruct();
}

void UTurnOrderList::NativeDestruct()
{
	if (UTurnManagerComponent* Manager = TurnManager.Get())
	{
		Manager->OnActiveParticipantsChanged.RemoveAll(this);
		Manager->OnTurnStarted.RemoveAll(this);
		Manager->OnBattleFinished.RemoveAll(this);
	}
	Super::NativeDestruct();
}

void UTurnOrderList::RefreshParticipants()
{
	const UTurnManagerComponent* Manager = TurnManager.Get();
	if (!Manager || !ensureMsgf(ParticipantList, TEXT("Turn Order List requires a Vertical Box named ParticipantList.")))
	{
		return;
	}

	const ATurnBasedCombatGameMode* GameMode = Cast<ATurnBasedCombatGameMode>(Manager->GetOwner());
	const TSubclassOf<UTurnOrderButton> ButtonClass = EntryClass ? EntryClass.Get() : UTurnOrderButton::StaticClass();
	ParticipantList->ClearChildren();
	for (const FTurnParticipant& Participant : Manager->GetActiveParticipants())
	{
		AActor* Actor = Participant.Actor.Get();
		if (!Actor)
		{
			continue;
		}

		UTurnOrderButton* Button = CreateWidget<UTurnOrderButton>(GetOwningPlayer(), ButtonClass);
		if (!Button)
		{
			continue;
		}

		const bool bFriendly = Participant.Team == ETurnTeam::Player;
		const int32 SlotNumber = GameMode ? GameMode->GetBattleSlotIndex(Actor) + 1 : 0;
		Button->InitializeParticipant(*Actor, bFriendly, GetParticipantDisplayName(Actor, bFriendly, SlotNumber));
		UVerticalBoxSlot* ButtonSlot = ParticipantList->AddChildToVerticalBox(Button);
		ButtonSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, EntrySpacing));
	}
	UpdateCurrentTurn(Manager->GetCurrentActor());
}

void UTurnOrderList::UpdateCurrentTurn(AActor* ActingActor)
{
	if (ParticipantList)
	{
		for (UWidget* Child : ParticipantList->GetAllChildren())
		{
			if (UTurnOrderButton* Button = Cast<UTurnOrderButton>(Child))
			{
				Button->SetCurrentTurn(ActingActor && Button->GetParticipant() == ActingActor, ActiveScale);
			}
		}
	}
}

void UTurnOrderList::ClearCurrentTurn()
{
	UpdateCurrentTurn(nullptr);
}

FText UTurnOrderList::GetParticipantDisplayName_Implementation(AActor* Participant, bool bFriendly, int32 SlotNumber) const
{
	if (SlotNumber <= 0)
	{
		return bFriendly ? LOCTEXT("Ally", "友方") : LOCTEXT("Enemy", "敌方");
	}
	return FText::Format(bFriendly ? LOCTEXT("AllyWithSlot", "友方 {0}") : LOCTEXT("EnemyWithSlot", "敌方 {0}"), SlotNumber);
}

#undef LOCTEXT_NAMESPACE
