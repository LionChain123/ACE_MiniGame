#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TurnCombatTestPanel.generated.h"

class ATurnBasedCombatGameMode;
enum class ETurnCombatTargetTeam : uint8;

UCLASS()
class UTurnCombatTestPanel : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetGameMode(ATurnBasedCombatGameMode* InGameMode);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	FText GetBattleStatus() const;
	FText GetFeedback() const;
	FReply SubmitAction();
	FReply FinishAction(bool bDefeatEnemy);
	FReply BeginTargetSelection(ETurnCombatTargetTeam TargetTeam);

	UFUNCTION()
	void ShowSelectedTarget(AActor* ActingCombatant, AActor* Target);

	UFUNCTION()
	void ShowTargetSelectionCanceled();

	TWeakObjectPtr<ATurnBasedCombatGameMode> GameMode;
	FText Feedback;
};
