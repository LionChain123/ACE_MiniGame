#pragma once

#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "TurnOrderList.generated.h"

class UTurnManagerComponent;
class UTurnOrderButton;
class UVerticalBox;

UCLASS(Blueprintable)
class UTurnOrderList : public UCommonUserWidget
{
	GENERATED_BODY()

public:
	// Supply the battle source before adding the widget to the screen.
	void SetTurnManager(UTurnManagerComponent& InTurnManager);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	// Override to obtain a player-facing character name. SlotNumber starts at 1.
	UFUNCTION(BlueprintNativeEvent, Category = "Turn Order")
	FText GetParticipantDisplayName(AActor* Participant, bool bFriendly, int32 SlotNumber) const;

	UPROPERTY(EditDefaultsOnly, Category = "Turn Order")
	TSubclassOf<UTurnOrderButton> EntryClass;

	UPROPERTY(EditDefaultsOnly, Category = "Turn Order", meta = (ClampMin = "0.0"))
	float EntrySpacing = 8.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Turn Order", meta = (ClampMin = "1.0"))
	float ActiveScale = 1.1f;

	UPROPERTY(BlueprintReadOnly, Category = "Turn Order", meta = (BindWidgetOptional))
	TObjectPtr<UVerticalBox> ParticipantList;

private:
	void RefreshParticipants();
	void UpdateCurrentTurn(AActor* ActingActor);
	void ClearCurrentTurn();

	TWeakObjectPtr<UTurnManagerComponent> TurnManager;
};
