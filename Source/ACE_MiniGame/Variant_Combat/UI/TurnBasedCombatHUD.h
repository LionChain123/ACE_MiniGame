#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "TurnBasedCombatHUD.generated.h"

class UCombatPartyStatus;
class UTurnCombatPrompt;
class UTurnManagerComponent;
class UTurnOrderList;
class UUserWidget;

UCLASS()
class ATurnBasedCombatHUD : public AHUD
{
	GENERATED_BODY()

public:
	ATurnBasedCombatHUD();
	void ShowBattle(UTurnManagerComponent& TurnManager);

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditDefaultsOnly, Category = "Battle|UI")
	TSubclassOf<UUserWidget> BattleHUDClass;

	UPROPERTY(EditDefaultsOnly, Category = "Battle|UI")
	TSubclassOf<UTurnOrderList> TurnOrderListClass;

	UPROPERTY(EditDefaultsOnly, Category = "Battle|UI")
	TSubclassOf<UCombatPartyStatus> PartyStatusClass;

	UPROPERTY(EditDefaultsOnly, Category = "Battle|UI")
	TSubclassOf<UTurnCombatPrompt> CombatPromptClass;

private:
	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> BattleWidget;
};
