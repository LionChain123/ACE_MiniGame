#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TurnManagerComponent.generated.h"

enum class ETurnTeam : uint8
{
	Player,
	Enemy
};

enum class ETurnPhase : uint8
{
	NotStarted,
	AwaitingAction,
	ExecutingAction,
	Finished
};

enum class ETurnBattleResult : uint8
{
	Undecided,
	PlayerVictory,
	EnemyVictory,
	Draw
};

struct FTurnParticipant
{
	TWeakObjectPtr<AActor> Actor;
	ETurnTeam Team = ETurnTeam::Player;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnTurnStarted, AActor*);

UCLASS()
class UTurnManagerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// Participants act in the supplied order. Both teams must have at least one actor.
	bool StartBattle(const TArray<FTurnParticipant>& OrderedParticipants);

	// The executor keeps the returned ID until its action finishes. Zero means rejected.
	uint64 SubmitAction(const AActor* ActingActor);
	bool FinishAction(uint64 ActionId, const TArray<AActor*>& DefeatedActors = {});

	AActor* GetCurrentActor() const;
	// A snapshot of the remaining combatants in their original turn order.
	TArray<FTurnParticipant> GetActiveParticipants() const;
	bool IsParticipantOnTeam(const AActor* Actor, ETurnTeam Team) const;
	int32 GetRound() const { return Round; }
	ETurnPhase GetPhase() const { return Phase; }
	ETurnBattleResult GetResult() const { return Result; }

	FOnTurnStarted OnTurnStarted;
	FSimpleMulticastDelegate OnActionStarted;
	FSimpleMulticastDelegate OnActiveParticipantsChanged;
	FSimpleMulticastDelegate OnBattleFinished;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void AdvanceTurn();
	bool CheckBattleResult();
	void RemoveParticipant(FTurnParticipant& Participant);

	UFUNCTION()
	void OnParticipantDestroyed(AActor* DestroyedActor);

	TArray<FTurnParticipant> Participants;
	int32 CurrentIndex = INDEX_NONE;
	int32 Round = 0;
	uint64 LastActionId = 0;
	uint64 ActiveActionId = 0;
	ETurnPhase Phase = ETurnPhase::NotStarted;
	ETurnBattleResult Result = ETurnBattleResult::Undecided;
};
