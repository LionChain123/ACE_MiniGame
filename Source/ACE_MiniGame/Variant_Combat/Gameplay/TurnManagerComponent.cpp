#include "TurnManagerComponent.h"

#include "GameFramework/Actor.h"

DEFINE_LOG_CATEGORY_STATIC(LogTurnManager, Log, All);

bool UTurnManagerComponent::StartBattle(const TArray<FTurnParticipant>& OrderedParticipants)
{
	if (Phase == ETurnPhase::AwaitingAction || Phase == ETurnPhase::ExecutingAction)
	{
		return false;
	}

	TSet<AActor*> RegisteredActors;
	bool bHasPlayer = false;
	bool bHasEnemy = false;
	for (const FTurnParticipant& Participant : OrderedParticipants)
	{
		AActor* Actor = Participant.Actor.Get();
		if (!Actor || Actor->GetWorld() != GetWorld() || RegisteredActors.Contains(Actor))
		{
			UE_LOG(LogTurnManager, Warning, TEXT("Battle requires unique, valid actors from this world."));
			return false;
		}
		RegisteredActors.Add(Actor);
		bHasPlayer |= Participant.Team == ETurnTeam::Player;
		bHasEnemy |= Participant.Team == ETurnTeam::Enemy;
	}

	if (!bHasPlayer || !bHasEnemy)
	{
		UE_LOG(LogTurnManager, Warning, TEXT("Battle requires an actor on each team."));
		return false;
	}

	for (FTurnParticipant& Participant : Participants)
	{
		RemoveParticipant(Participant);
	}
	Participants = OrderedParticipants;
	for (AActor* Actor : RegisteredActors)
	{
		Actor->OnDestroyed.AddDynamic(this, &UTurnManagerComponent::OnParticipantDestroyed);
	}

	CurrentIndex = INDEX_NONE;
	Round = 1;
	ActiveActionId = 0;
	Result = ETurnBattleResult::Undecided;
	AdvanceTurn();
	OnActiveParticipantsChanged.Broadcast();
	return true;
}

uint64 UTurnManagerComponent::SubmitAction(const AActor* ActingActor)
{
	if (Phase != ETurnPhase::AwaitingAction || !ActingActor || ActingActor != GetCurrentActor())
	{
		UE_LOG(LogTurnManager, Log, TEXT("Action rejected for %s."), *GetNameSafe(ActingActor));
		return 0;
	}

	Phase = ETurnPhase::ExecutingAction;
	const uint64 ActionId = ++LastActionId;
	ActiveActionId = ActionId;
	UE_LOG(LogTurnManager, Log, TEXT("Action %llu started for %s."), ActionId, *GetNameSafe(ActingActor));
	OnActionStarted.Broadcast();
	return ActionId;
}

bool UTurnManagerComponent::FinishAction(uint64 ActionId, const TArray<AActor*>& DefeatedActors)
{
	if (Phase != ETurnPhase::ExecutingAction || ActionId != ActiveActionId)
	{
		UE_LOG(LogTurnManager, Log, TEXT("Completion rejected for action %llu."), ActionId);
		return false;
	}

	bool bParticipantsChanged = false;
	for (FTurnParticipant& Participant : Participants)
	{
		AActor* Actor = Participant.Actor.Get();
		if (Actor && DefeatedActors.Contains(Actor))
		{
			RemoveParticipant(Participant);
			bParticipantsChanged = true;
		}
	}

	UE_LOG(LogTurnManager, Log, TEXT("Action %llu finished."), ActionId);
	ActiveActionId = 0;
	if (!CheckBattleResult())
	{
		AdvanceTurn();
	}
	if (bParticipantsChanged)
	{
		OnActiveParticipantsChanged.Broadcast();
	}
	return true;
}

AActor* UTurnManagerComponent::GetCurrentActor() const
{
	return Participants.IsValidIndex(CurrentIndex) ? Participants[CurrentIndex].Actor.Get() : nullptr;
}

TArray<FTurnParticipant> UTurnManagerComponent::GetActiveParticipants() const
{
	return Participants.FilterByPredicate([](const FTurnParticipant& Participant)
	{
		return Participant.Actor.IsValid();
	});
}

bool UTurnManagerComponent::IsParticipantOnTeam(const AActor* Actor, ETurnTeam Team) const
{
	return Actor && Participants.ContainsByPredicate([Actor, Team](const FTurnParticipant& Participant)
	{
		return Participant.Team == Team && Participant.Actor.Get() == Actor;
	});
}

void UTurnManagerComponent::AdvanceTurn()
{
	// The battle has at least one remaining participant on both teams here.
	do
	{
		++CurrentIndex;
		if (CurrentIndex == Participants.Num())
		{
			CurrentIndex = 0;
			++Round;
		}
	}
	while (!Participants[CurrentIndex].Actor.IsValid());

	Phase = ETurnPhase::AwaitingAction;
	AActor* Actor = GetCurrentActor();
	UE_LOG(LogTurnManager, Log, TEXT("Round %d: %s is awaiting an action."), Round, *GetNameSafe(Actor));
	OnTurnStarted.Broadcast(Actor);
}

bool UTurnManagerComponent::CheckBattleResult()
{
	bool bHasPlayer = false;
	bool bHasEnemy = false;
	for (const FTurnParticipant& Participant : Participants)
	{
		if (Participant.Actor.IsValid())
		{
			bHasPlayer |= Participant.Team == ETurnTeam::Player;
			bHasEnemy |= Participant.Team == ETurnTeam::Enemy;
		}
	}

	if (bHasPlayer && bHasEnemy)
	{
		return false;
	}

	Result = ETurnBattleResult::Draw;
	if (bHasPlayer)
	{
		Result = ETurnBattleResult::PlayerVictory;
	}
	else if (bHasEnemy)
	{
		Result = ETurnBattleResult::EnemyVictory;
	}
	Phase = ETurnPhase::Finished;
	CurrentIndex = INDEX_NONE;
	UE_LOG(LogTurnManager, Log, TEXT("Battle finished in round %d (%s)."), Round,
		bHasPlayer ? TEXT("player victory") : bHasEnemy ? TEXT("enemy victory") : TEXT("draw"));
	OnBattleFinished.Broadcast();
	return true;
}

void UTurnManagerComponent::RemoveParticipant(FTurnParticipant& Participant)
{
	if (AActor* Actor = Participant.Actor.Get())
	{
		Actor->OnDestroyed.RemoveDynamic(this, &UTurnManagerComponent::OnParticipantDestroyed);
	}
	Participant.Actor.Reset();
}

void UTurnManagerComponent::OnParticipantDestroyed(AActor* DestroyedActor)
{
	if (Phase == ETurnPhase::NotStarted)
	{
		return;
	}

	const TWeakObjectPtr<AActor> DestroyedParticipant(DestroyedActor);
	const int32 Index = Participants.IndexOfByPredicate([DestroyedParticipant](const FTurnParticipant& Participant)
	{
		return Participant.Actor.HasSameIndexAndSerialNumber(DestroyedParticipant);
	});
	if (Index == INDEX_NONE)
	{
		return;
	}

	Participants[Index].Actor.Reset();
	if (Phase != ETurnPhase::Finished && (Phase != ETurnPhase::ExecutingAction || Index == CurrentIndex))
	{
		ActiveActionId = 0;
		if (!CheckBattleResult() && Index == CurrentIndex)
		{
			AdvanceTurn();
		}
	}
	OnActiveParticipantsChanged.Broadcast();
}

void UTurnManagerComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (FTurnParticipant& Participant : Participants)
	{
		RemoveParticipant(Participant);
	}
	Super::EndPlay(EndPlayReason);
}
