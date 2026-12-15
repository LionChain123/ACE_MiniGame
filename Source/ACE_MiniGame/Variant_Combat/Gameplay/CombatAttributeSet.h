#pragma once

#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "CombatAttributeSet.generated.h"

UCLASS()
class UCombatAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	ATTRIBUTE_ACCESSORS_BASIC(UCombatAttributeSet, Health)
	ATTRIBUTE_ACCESSORS_BASIC(UCombatAttributeSet, MaxHealth)
	ATTRIBUTE_ACCESSORS_BASIC(UCombatAttributeSet, Mana)
	ATTRIBUTE_ACCESSORS_BASIC(UCombatAttributeSet, MaxMana)

	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;

private:
	void ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const;

	UPROPERTY()
	FGameplayAttributeData Health;

	UPROPERTY()
	FGameplayAttributeData MaxHealth;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|Mana", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Mana;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|Mana", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData MaxMana;
};
