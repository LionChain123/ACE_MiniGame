#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TurnBasedCombatGameMode.generated.h"

class ACameraActor;
class ACharacter;
class ACombatEnemy;
class UTurnManagerComponent;

UCLASS()
class ATurnBasedCombatGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATurnBasedCombatGameMode();
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;

	const UTurnManagerComponent& GetTurnManager() const;
	int32 GetBattleSlotIndex(const AActor* Combatant) const;
	bool CanAcceptPlayerAction(const AActor* Combatant) const;
	uint64 BeginPlayerAction(const AActor* Combatant);
	void FinishCombatAction(uint64 ActionId);
	bool CanStartAttack(const AActor* Attacker, const AActor* Target) const;
	void ReturnToThirdPerson() const;

	UFUNCTION(BlueprintPure, Category = "Battle")
	bool GetBattleHomeTransform(const AActor* Combatant, FTransform& HomeTransform) const;

	UFUNCTION(BlueprintPure, Category = "Battle")
	APawn* GetCurrentPlayerCombatant() const;

	UFUNCTION(BlueprintCallable, Category = "Battle|Testing")
	bool SubmitTestAction(const APawn* Player);

	UFUNCTION(BlueprintCallable, Category = "Battle|Testing")
	bool FinishTestAction(bool bDefeatEnemy);

protected:
	virtual void StartPlay() override;

private:
	struct FBattleHome
	{
		FTransform Transform;
		int32 SlotIndex;
	};

	bool StartFixedBattle(ACharacter& Player);
	bool IsLeavingCombat() const;
	void OnTurnStarted(AActor* ActingActor);
	void OnBattleFinished();
	void ExecuteEnemyTurn(TWeakObjectPtr<AActor> Enemy);

	UPROPERTY(VisibleAnywhere, Category = "Battle")
	TObjectPtr<UTurnManagerComponent> TurnManager;

	UPROPERTY(EditDefaultsOnly, Category = "Battle|Formation")
	TSubclassOf<ACharacter> AllyClass;

	UPROPERTY(EditDefaultsOnly, Category = "Battle|Formation")
	TArray<TSubclassOf<ACombatEnemy>> EnemyClasses;

	UPROPERTY(EditDefaultsOnly, Category = "Battle|Camera")
	TSubclassOf<ACameraActor> BattleCameraClass;

	TMap<TWeakObjectPtr<const AActor>, FBattleHome> BattleHomes;
	TArray<TWeakObjectPtr<AActor>> EnemiesInSlotOrder;
	uint64 PendingPlayerAction = 0;
};
