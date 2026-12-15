#include "CombatPartyStatus.h"

#include "Blueprint/WidgetTree.h"
#include "CombatStatusCard.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Gameplay/TurnManagerComponent.h"

void UCombatPartyStatus::SetTurnManager(UTurnManagerComponent& InTurnManager)
{
	TurnManager = &InTurnManager;
}

void UCombatPartyStatus::NativeOnInitialized()
{
	SetVisibility(ESlateVisibility::HitTestInvisible);
	SetIsFocusable(false);
	if (!WidgetTree->RootWidget)
	{
		PartyList = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("PartyList"));
		WidgetTree->RootWidget = PartyList;
	}
	Super::NativeOnInitialized();
}

void UCombatPartyStatus::NativeConstruct()
{
	if (UTurnManagerComponent* Manager = TurnManager.Get())
	{
		Manager->OnActiveParticipantsChanged.AddUObject(this, &UCombatPartyStatus::RefreshParty);
		RefreshParty();
	}
	Super::NativeConstruct();
}

void UCombatPartyStatus::NativeDestruct()
{
	if (UTurnManagerComponent* Manager = TurnManager.Get())
	{
		Manager->OnActiveParticipantsChanged.RemoveAll(this);
	}
	Super::NativeDestruct();
}

void UCombatPartyStatus::RefreshParty()
{
	const UTurnManagerComponent* Manager = TurnManager.Get();
	if (!Manager || !ensureMsgf(PartyList, TEXT("Party Status requires a Horizontal Box named PartyList.")))
	{
		return;
	}

	TArray<AActor*> Allies;
	for (const FTurnParticipant& Participant : Manager->GetActiveParticipants())
	{
		if (AActor* Actor = Participant.Actor.Get(); Actor && Participant.Team == ETurnTeam::Player)
		{
			Allies.Add(Actor);
		}
	}

	bool bSameParty = PartyList->GetChildrenCount() == Allies.Num();
	for (int32 Index = 0; bSameParty && Index < Allies.Num(); ++Index)
	{
		const UCombatStatusCard* Card = Cast<UCombatStatusCard>(PartyList->GetChildAt(Index));
		bSameParty = Card && Card->GetCombatant() == Allies[Index];
	}
	if (bSameParty)
	{
		return;
	}

	PartyList->ClearChildren();
	const TSubclassOf<UCombatStatusCard> CardWidgetClass = CardClass ? CardClass.Get() : UCombatStatusCard::StaticClass();
	for (AActor* Ally : Allies)
	{
		if (UCombatStatusCard* Card = CreateWidget<UCombatStatusCard>(this, CardWidgetClass))
		{
			Card->SetCombatant(*Ally);
			const float LeftPadding = PartyList->GetChildrenCount() > 0 ? CardSpacing : 0.0f;
			PartyList->AddChildToHorizontalBox(Card)->SetPadding(FMargin(LeftPadding, 0.0f, 0.0f, 0.0f));
		}
	}
}
