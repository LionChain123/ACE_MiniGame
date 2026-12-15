#include "EnemyTurnTasks.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AttackGameplayAbility.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "CombatAIController.h"
#include "CombatEnemy.h"
#include "Engine/World.h"
#include "Gameplay/CombatAttributeSet.h"
#include "Gameplay/TurnManagerComponent.h"
#include "TurnBasedCombatGameMode.h"

UBTTask_FindNearestPlayer::UBTTask_FindNearestPlayer()
{
	NodeName = TEXT("Find Nearest Living Player");
	BlackboardKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_FindNearestPlayer, BlackboardKey), AActor::StaticClass());
	BlackboardKey.SelectedKeyName = TEXT("TargetActor");
}

EBTNodeResult::Type UBTTask_FindNearestPlayer::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	const AAIController* AI = OwnerComp.GetAIOwner();
	const APawn* Enemy = AI ? AI->GetPawn() : nullptr;
	const auto* Mode = OwnerComp.GetWorld()->GetAuthGameMode<ATurnBasedCombatGameMode>();
	UBlackboardComponent* Board = OwnerComp.GetBlackboardComponent();
	if (!Enemy || !Mode || !Board || Mode->GetTurnManager().GetCurrentActor() != Enemy)
	{
		return EBTNodeResult::Failed;
	}

	AActor* Nearest = nullptr;
	double BestDistanceSquared = TNumericLimits<double>::Max();
	for (const FTurnParticipant& Candidate : Mode->GetTurnManager().GetActiveParticipants())
	{
		AActor* Player = Candidate.Actor.Get();
		if (Candidate.Team != ETurnTeam::Player || !Player)
		{
			continue;
		}
		const auto* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Player);
		if (!ASC || ASC->GetNumericAttribute(UCombatAttributeSet::GetHealthAttribute()) <= 0.0f)
		{
			continue;
		}
		const double DistanceSquared = FVector::DistSquared(Enemy->GetActorLocation(), Player->GetActorLocation());
		if (DistanceSquared < BestDistanceSquared)
		{
			BestDistanceSquared = DistanceSquared;
			Nearest = Player;
		}
	}

	Board->SetValueAsObject(GetSelectedBlackboardKey(), Nearest);
	return Nearest ? EBTNodeResult::Succeeded : EBTNodeResult::Failed;
}

UBTTask_ExecuteTurnAttack::UBTTask_ExecuteTurnAttack()
{
	NodeName = TEXT("Light Attack and Return");
	BlackboardKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_ExecuteTurnAttack, BlackboardKey), AActor::StaticClass());
	BlackboardKey.SelectedKeyName = TEXT("TargetActor");
}

EBTNodeResult::Type UBTTask_ExecuteTurnAttack::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* AI = OwnerComp.GetAIOwner();
	ACombatEnemy* Enemy = AI ? Cast<ACombatEnemy>(AI->GetPawn()) : nullptr;
	const UBlackboardComponent* Board = OwnerComp.GetBlackboardComponent();
	AActor* Target = Board ? Cast<AActor>(Board->GetValueAsObject(GetSelectedBlackboardKey())) : nullptr;
	if (!Enemy || !IsValid(Target))
	{
		return EBTNodeResult::Failed;
	}

	FGameplayEventData Event;
	Event.EventTag = UAttackGameplayAbility::GetAttackEventTag(ETurnCombatAttackType::Light);
	Event.Instigator = Enemy;
	Event.Target = Target;
	UAbilitySystemComponent* ASC = Enemy->GetAbilitySystemComponent();
	ASC->HandleGameplayEvent(Event.EventTag, &Event);

	// Activation can fail synchronously, for example if all approach routes are blocked.
	const FGameplayAbilitySpec* Spec = ASC->FindAbilitySpecFromClass(UAttackGameplayAbility::StaticClass());
	UGameplayAbility* Attack = Spec ? Spec->GetPrimaryInstance() : nullptr;
	if (!Attack || !Attack->IsActive())
	{
		return EBTNodeResult::Failed;
	}

	// GAS clears this delegate on completion. The montage ends before the walk back does.
	Attack->OnGameplayAbilityEnded.AddWeakLambda(&OwnerComp, [this, &OwnerComp](UGameplayAbility*)
	{
		if (OwnerComp.GetTaskStatus(this) == EBTTaskStatus::Active)
		{
			FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
		}
	});
	return EBTNodeResult::InProgress;
}

UBTTask_EndEnemyTurn::UBTTask_EndEnemyTurn()
{
	NodeName = TEXT("End Enemy Turn");
}

EBTNodeResult::Type UBTTask_EndEnemyTurn::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	if (auto* AI = Cast<ACombatAIController>(OwnerComp.GetAIOwner()))
	{
		// Queue shutdown now. The next enemy may start in this frame's timer pass,
		// before a single-run tree would otherwise process the end of its sequence.
		OwnerComp.StopTree(EBTStopMode::Safe);
		AI->FinishEnemyTurn();
		return EBTNodeResult::Succeeded;
	}
	return EBTNodeResult::Failed;
}
