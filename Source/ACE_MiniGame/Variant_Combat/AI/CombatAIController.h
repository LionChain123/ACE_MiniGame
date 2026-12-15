// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "CombatAIController.generated.h"

class UStateTreeAIComponent;
class UBehaviorTree;

/**
 *	Runs StateTree in real-time combat or a single behavior tree per enemy turn.
 */
UCLASS(abstract)
class ACombatAIController : public AAIController
{
	GENERATED_BODY()

	/** StateTree Component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	UStateTreeAIComponent* StateTreeAI;

	UPROPERTY(EditDefaultsOnly, Category = "Battle")
	TObjectPtr<UBehaviorTree> EnemyTurnTree;

	uint64 TurnActionId = 0;

public:

	/** Constructor */
	ACombatAIController();

	bool StartEnemyTurn(uint64 ActionId);
	void FinishEnemyTurn();

protected:

	/** Pawn Initialization */
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
};
