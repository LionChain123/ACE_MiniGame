#pragma once

#include "CommonUserWidget.h"
#include "CombatPartyStatus.generated.h"

class UCombatStatusCard;
class UHorizontalBox;
class UTurnManagerComponent;

UCLASS(Blueprintable)
class UCombatPartyStatus : public UCommonUserWidget
{
	GENERATED_BODY()

public:
	void SetTurnManager(UTurnManagerComponent& InTurnManager);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(EditDefaultsOnly, Category = "Party Status")
	TSubclassOf<UCombatStatusCard> CardClass;

	UPROPERTY(EditDefaultsOnly, Category = "Party Status", meta = (ClampMin = "0.0"))
	float CardSpacing = 12.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Party Status", meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> PartyList;

private:
	void RefreshParty();

	TWeakObjectPtr<UTurnManagerComponent> TurnManager;
};
