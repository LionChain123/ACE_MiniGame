#pragma once

#include "CommonButtonBase.h"
#include "Engine/TimerHandle.h"
#include "TurnCombatPrompt.generated.h"

class UCommonTextBlock;
class UTurnManagerComponent;

UCLASS(Blueprintable)
class UTurnCombatPrompt : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	void SetTurnManager(UTurnManagerComponent& InTurnManager);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(BlueprintReadOnly, Category = "Battle Prompt", meta = (BindWidgetOptional))
	TObjectPtr<UCommonTextBlock> PromptText;

	UPROPERTY(EditDefaultsOnly, Category = "Battle Prompt", meta = (ClampMin = "0.1", Units = "s"))
	float ResourcePromptDuration = 2.0f;

private:
	void ShowResourcePrompt(FText Message);
	void ClearResourcePrompt();
	void OnTurnStarted(AActor* ActingActor);
	void RefreshPrompt();

	TWeakObjectPtr<UTurnManagerComponent> TurnManager;
	FText ResourceMessage;
	FTimerHandle ResourcePromptTimer;
};
