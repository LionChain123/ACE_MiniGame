#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "NativeGameplayTags.h"
#include "PropsGameplayAbility.generated.h"

class UAnimMontage;

UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_CombatMeditate);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_CombatHeal);

/** Self-targeted skills selected from the combat menu. */
UCLASS()
class ACE_MINIGAME_API UPropsGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UPropsGameplayAbility();

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

private:
	void OnSkillCameraReady(bool bReady);

	UFUNCTION()
	void OnSkillMontageCompleted();

	UPROPERTY()
	TObjectPtr<UAnimMontage> DefenseMontage;
};
