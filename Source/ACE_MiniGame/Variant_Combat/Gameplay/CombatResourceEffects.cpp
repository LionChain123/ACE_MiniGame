#include "CombatResourceEffects.h"

#include "CombatAttributeSet.h"

UE_DEFINE_GAMEPLAY_TAG(TAG_CombatResourceDelta, "Data.Combat.ResourceDelta");

namespace
{
	FGameplayModifierInfo MakeResourceModifier(const FGameplayAttribute& Attribute)
	{
		FSetByCallerFloat Delta;
		Delta.DataTag = TAG_CombatResourceDelta;
		FGameplayModifierInfo Modifier;
		Modifier.Attribute = Attribute;
		Modifier.ModifierOp = EGameplayModOp::Additive;
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(Delta);
		return Modifier;
	}
}

UCombatManaEffect::UCombatManaEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	Modifiers.Add(MakeResourceModifier(UCombatAttributeSet::GetManaAttribute()));
}

UCombatHealEffect::UCombatHealEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	Modifiers.Add(MakeResourceModifier(UCombatAttributeSet::GetHealthAttribute()));
}
