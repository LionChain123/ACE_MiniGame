#pragma once

#include "Abilities/GameplayAbility.h"
#include "HitReactionGameplayAbility.generated.h"

class UAnimMontage;

/** Passive reaction to a surviving melee hit. It never submits a turn action. */
UCLASS()
class ACE_MINIGAME_API UHitReactionGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UHitReactionGameplayAbility();

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

private:
	UPROPERTY()
	TObjectPtr<UAnimMontage> HitMontage;
};
