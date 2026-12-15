#include "CombatDamageEffect.h"

#include "AbilitySystemGlobals.h"
#include "CombatAttacker.h"
#include "CombatAttributeSet.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_CombatDamage, "Data.Combat.Damage");
UE_DEFINE_GAMEPLAY_TAG(TAG_CombatHitReaction, "Event.Combat.HitReaction");

UCombatDamageEffect::UCombatDamageEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FSetByCallerFloat DamageMagnitude;
	DamageMagnitude.DataTag = TAG_CombatDamage;
	FGameplayModifierInfo& Modifier = Modifiers.AddDefaulted_GetRef();
	Modifier.Attribute = UCombatAttributeSet::GetHealthAttribute();
	Modifier.ModifierOp = EGameplayModOp::Additive;
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(DamageMagnitude);
}

float UCombatDamageEffect::ApplyDamage(UAbilitySystemComponent& Target, AActor* DamageCauser, float Damage)
{
	const FGameplayAttribute Health = UCombatAttributeSet::GetHealthAttribute();
	const float PreviousHealth = Target.GetNumericAttribute(Health);
	if (Damage <= 0.0f || !FMath::IsFinite(Damage) || PreviousHealth <= 0.0f)
	{
		return 0.0f;
	}

	UAbilitySystemComponent* Source = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(DamageCauser);
	if (!Source)
	{
		Source = &Target;
	}
	FGameplayEffectContextHandle Context = Source->MakeEffectContext();
	if (DamageCauser && Source == &Target)
	{
		Context.AddInstigator(DamageCauser, DamageCauser);
	}

	const FGameplayEffectSpecHandle Spec = Source->MakeOutgoingSpec(StaticClass(), 1.0f, Context);
	if (Spec.IsValid())
	{
		Spec.Data->SetSetByCallerMagnitude(TAG_CombatDamage, -Damage);
		Source->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), &Target);
	}

	const float RemainingHealth = Target.GetNumericAttribute(Health);
	const float ActualDamage = PreviousHealth - RemainingHealth;
	if (ActualDamage > 0.0f && RemainingHealth > 0.0f && Cast<ICombatAttacker>(DamageCauser))
	{
		FGameplayEventData Event;
		Event.EventTag = TAG_CombatHitReaction;
		Event.Instigator = DamageCauser;
		Event.Target = Target.GetAvatarActor();
		Event.EventMagnitude = ActualDamage;
		Event.ContextHandle = Context;
		Target.HandleGameplayEvent(Event.EventTag, &Event);
	}
	return ActualDamage;
}
