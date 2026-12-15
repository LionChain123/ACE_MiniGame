#pragma once

#include "Blueprint/UserWidget.h"
#include "DayCounterWidget.generated.h"

class UDayGameInstance;
class ULocalPlayer;
class UTextBlock;

UCLASS()
class ACE_MINIGAME_API UDayCounterWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="UI|Schedule")
	void SetDisplayedDay(int32 CurrentDay);

	void SetDisplayedCollectionCounts(const UDayGameInstance& GameInstance, ULocalPlayer& Player);

protected:
	virtual void NativeOnInitialized() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DayText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CollectionText;
};
