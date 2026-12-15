#pragma once

#include "GameplayEffect.h"
#include "NativeGameplayTags.h"
#include "CombatDamageEffect.generated.h"

UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_CombatHitReaction);

UCLASS()
class UCombatDamageEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UCombatDamageEffect();

	static float ApplyDamage(UAbilitySystemComponent& Target, AActor* DamageCauser, float Damage);
};
