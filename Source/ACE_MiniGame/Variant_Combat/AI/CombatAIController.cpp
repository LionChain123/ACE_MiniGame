// Copyright Epic Games, Inc. All Rights Reserved.


#include "CombatAIController.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "Components/StateTreeAIComponent.h"
#include "Engine/World.h"
#include "TurnBasedCombatGameMode.h"
#include "UObject/ConstructorHelpers.h"

ACombatAIController::ACombatAIController()
{
	static const ConstructorHelpers::FObjectFinder<UBehaviorTree> TurnTree(
		TEXT("/Game/Variant_Combat/Blueprints/AI/BT_EnemyTurn.BT_EnemyTurn"));
	EnemyTurnTree = TurnTree.Object;

	// create the StateTree AI Component
	StateTreeAI = CreateDefaultSubobject<UStateTreeAIComponent>(TEXT("StateTreeAI"));
	check(StateTreeAI);

	// OnPossess starts the StateTree only outside turn-based battles.
	bStartAILogicOnPossess = false;
	StateTreeAI->SetStartLogicAutomatically(false);

	// ensure we're attached to the possessed character.
	// this is necessary for EnvQueries to work correctly
	bAttachToPawn = true;
}

void ACombatAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	if (!GetWorld()->GetAuthGameMode<ATurnBasedCombatGameMode>())
	{
		StateTreeAI->StartLogic();
	}
}

bool ACombatAIController::StartEnemyTurn(uint64 ActionId)
{
	UBlackboardComponent* Board = nullptr;
	if (!ActionId || TurnActionId || !EnemyTurnTree || !EnemyTurnTree->RootNode
		|| !UseBlackboard(EnemyTurnTree->BlackboardAsset, Board))
	{
		return false;
	}

	// RunBehaviorTree loops by default. Start one pass only when the manager grants a turn.
	auto* Tree = Cast<UBehaviorTreeComponent>(BrainComponent);
	if (!Tree)
	{
		Tree = NewObject<UBehaviorTreeComponent>(this);
		BrainComponent = Tree;
		Tree->RegisterComponent();
	}
	TurnActionId = ActionId;
	Tree->StartTree(*EnemyTurnTree, EBTExecutionMode::SingleRun);
	if (!Tree->IsRunning())
	{
		TurnActionId = 0;
		return false;
	}
	return true;
}

void ACombatAIController::FinishEnemyTurn()
{
	const uint64 ActionId = TurnActionId;
	TurnActionId = 0;
	if (auto* Mode = GetWorld()->GetAuthGameMode<ATurnBasedCombatGameMode>(); Mode && ActionId)
	{
		Mode->FinishCombatAction(ActionId);
	}
}

void ACombatAIController::OnUnPossess()
{
	Super::OnUnPossess();
	if (TurnActionId)
	{
		FinishEnemyTurn();
	}
}
