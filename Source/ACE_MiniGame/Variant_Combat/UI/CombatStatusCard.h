#pragma once

#include "CommonUserWidget.h"
#include "CombatStatusCard.generated.h"

struct FOnAttributeChangeData;
class UAbilitySystemComponent;
class UCombatLifeBar;
class UCombatManaBar;
class UImage;
class UTextBlock;
class UTexture2D;

UCLASS(Blueprintable)
class UCombatStatusCard : public UCommonUserWidget
{
	GENERATED_BODY()

public:
	UCombatStatusCard(const FObjectInitializer& ObjectInitializer);

	// Set the source before adding the card to the party panel.
	void SetCombatant(AActor& InCombatant);

	UFUNCTION(BlueprintPure, Category = "Combat Status")
	AActor* GetCombatant() const { return Combatant.Get(); }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(EditDefaultsOnly, Category = "Combat Status")
	TObjectPtr<UTexture2D> DefaultPortrait;

	UPROPERTY(EditDefaultsOnly, Category = "Combat Status")
	TSubclassOf<UCombatLifeBar> LifeBarClass;

	UPROPERTY(BlueprintReadOnly, Category = "Combat Status", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Portrait;

	UPROPERTY(BlueprintReadOnly, Category = "Combat Status", meta = (BindWidgetOptional))
	TObjectPtr<UCombatLifeBar> LifeBar;

	UPROPERTY(BlueprintReadOnly, Category = "Combat Status", meta = (BindWidgetOptional))
	TObjectPtr<UCombatManaBar> ManaBar;

	UPROPERTY(BlueprintReadOnly, Category = "Combat Status", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LifeValue;

	UPROPERTY(BlueprintReadOnly, Category = "Combat Status", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ManaValue;

private:
	void BuildDefaultLayout();
	void RefreshValues();
	void OnAttributeChanged(const FOnAttributeChangeData& Change);

	TWeakObjectPtr<AActor> Combatant;
	TWeakObjectPtr<UAbilitySystemComponent> AbilitySystem;
};
