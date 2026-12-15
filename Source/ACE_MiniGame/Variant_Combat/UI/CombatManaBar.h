#pragma once

#include "CommonUserWidget.h"
#include "CombatManaBar.generated.h"

class UProgressBar;

UCLASS(Blueprintable)
class UCombatManaBar : public UCommonUserWidget
{
	GENERATED_BODY()

public:
	void SetManaPercentage(float Percent);

protected:
	virtual void NativeOnInitialized() override;

	UPROPERTY(EditDefaultsOnly, Category = "Mana Bar")
	FLinearColor FillColor = FLinearColor(0.025f, 0.31f, 0.83f);

	UPROPERTY(BlueprintReadOnly, Category = "Mana Bar", meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> ManaProgress;
};
