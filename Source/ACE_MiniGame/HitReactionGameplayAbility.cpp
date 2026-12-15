#include "HitReactionGameplayAbility.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "UObject/ConstructorHelpers.h"
#include "Variant_Combat/Gameplay/CombatAttributeSet.h"
#include "Variant_Combat/Gameplay/CombatDamageEffect.h"

UHitReactionGameplayAbility::UHitReactionGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	bRetriggerInstancedAbility = true;

	FAbilityTriggerData& Trigger = AbilityTriggers.AddDefaulted_GetRef();
	Trigger.TriggerTag = TAG_CombatHitReaction;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;

	static const ConstructorHelpers::FObjectFinder<UAnimMontage> Montage(
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/AM_BeAttacked.AM_BeAttacked"));
	HitMontage = Montage.Object;
}

void UHitReactionGameplayAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	UAnimInstance* AnimInstance = ActorInfo->GetAnimInstance();
	if (!TriggerEventData || TriggerEventData->EventMagnitude <= 0.0f || !HitMontage || !AnimInstance
		|| ActorInfo->AbilitySystemComponent->GetNumericAttribute(UCombatAttributeSet::GetHealthAttribute()) <= 0.0f
		|| !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UAbilityTask_PlayMontageAndWait* Task = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this, NAME_None, HitMontage, 1.0f, NAME_None, true, 1.0f, 0.0f, true);
	Task->OnCompleted.AddDynamic(this, &UHitReactionGameplayAbility::K2_EndAbility);
	Task->OnInterrupted.AddDynamic(this, &UHitReactionGameplayAbility::K2_EndAbility);
	Task->OnCancelled.AddDynamic(this, &UHitReactionGameplayAbility::K2_EndAbility);
	Task->ReadyForActivation();

	// Suppress translation and rotation only for this playback, including its blend out.
	if (FAnimMontageInstance* Instance = AnimInstance->GetActiveInstanceForMontage(HitMontage))
	{
		Instance->PushDisableRootMotion();
	}
}
