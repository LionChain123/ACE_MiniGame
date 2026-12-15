#pragma once

#include "GameplayEffect.h"
#include "NativeGameplayTags.h"
#include "CombatResourceEffects.generated.h"

UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_CombatResourceDelta);

/** Signed MP change for attack costs and meditation. */
UCLASS()
class UCombatManaEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UCombatManaEffect();
};

UCLASS()
class UCombatHealEffect : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UCombatHealEffect();
};
