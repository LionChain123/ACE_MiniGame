#include "PropsGameplayAbility.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"
#include "Variant_Combat/CombatCharacter.h"
#include "Variant_Combat/Gameplay/CombatAttributeSet.h"
#include "Variant_Combat/Gameplay/CombatResourceEffects.h"
#include "Variant_Combat/TurnBasedCombatGameMode.h"
#include "Variant_Combat/TurnBasedCombatPlayerController.h"

UE_DEFINE_GAMEPLAY_TAG(TAG_CombatMeditate, "Event.Combat.Props.Meditate");
UE_DEFINE_GAMEPLAY_TAG(TAG_CombatHeal, "Event.Combat.Props.Heal");

UPropsGameplayAbility::UPropsGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	for (const FGameplayTag Tag : { TAG_CombatMeditate.GetTag(), TAG_CombatHeal.GetTag() })
	{
		FAbilityTriggerData& Trigger = AbilityTriggers.AddDefaulted_GetRef();
		Trigger.TriggerTag = Tag;
		Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	}

	static const ConstructorHelpers::FObjectFinder<UAnimMontage> Montage(
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/AM_Defense.AM_Defense"));
	DefenseMontage = Montage.Object;
}

void UPropsGameplayAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	AActor* Combatant = ActorInfo->AvatarActor.Get();
	ATurnBasedCombatGameMode* Mode = GetWorld()->GetAuthGameMode<ATurnBasedCombatGameMode>();
	const UAbilitySystemComponent* AbilitySystem = ActorInfo->AbilitySystemComponent.Get();
	if (!TriggerEventData || TriggerEventData->Target != Combatant
		|| (TriggerEventData->EventTag != TAG_CombatMeditate && TriggerEventData->EventTag != TAG_CombatHeal)
		|| !Mode || !Mode->CanAcceptPlayerAction(Combatant) || !AbilitySystem
		|| AbilitySystem->GetNumericAttribute(UCombatAttributeSet::GetHealthAttribute()) <= 0.0f)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	auto* Controller = Cast<ATurnBasedCombatPlayerController>(GetWorld()->GetFirstPlayerController());
	const bool bMeditate = TriggerEventData->EventTag == TAG_CombatMeditate;
	const FGameplayAttribute Resource = bMeditate ? UCombatAttributeSet::GetManaAttribute() : UCombatAttributeSet::GetHealthAttribute();
	const FGameplayAttribute Maximum = bMeditate ? UCombatAttributeSet::GetMaxManaAttribute() : UCombatAttributeSet::GetMaxHealthAttribute();
	if (AbilitySystem->GetNumericAttribute(Resource) >= AbilitySystem->GetNumericAttribute(Maximum))
	{
		if (Controller)
		{
			Controller->NotifyResourceFull();
		}
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (!DefenseMontage || !ActorInfo->GetAnimInstance() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Retain the menu camera before submitting the action hides the menu.
	const bool bWaitingForCamera = Controller && Controller->BeginSkillCamera(Combatant,
		FOnSkillCameraReady::CreateUObject(this, &UPropsGameplayAbility::OnSkillCameraReady));
	const uint64 ActionId = Mode->BeginPlayerAction(Combatant);
	if (!ActionId)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// The action includes the camera move. Cancellation during either phase finishes it once.
	OnGameplayAbilityEnded.AddWeakLambda(Mode, [Mode, ActionId](UGameplayAbility*)
	{
		Mode->FinishCombatAction(ActionId);
	});
	if (!bWaitingForCamera)
	{
		OnSkillCameraReady(true);
	}
}

void UPropsGameplayAbility::OnSkillCameraReady(bool bReady)
{
	if (!IsEndAbilityValid(CurrentSpecHandle, CurrentActorInfo))
	{
		return;
	}
	UAnimInstance* AnimInstance = CurrentActorInfo->GetAnimInstance();
	if (!bReady || !AnimInstance)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	UAbilityTask_PlayMontageAndWait* Task = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this, NAME_None, DefenseMontage, 1.0f, NAME_None, true, 1.0f, 0.0f, true);
	Task->OnCompleted.AddDynamic(this, &UPropsGameplayAbility::OnSkillMontageCompleted);
	Task->OnInterrupted.AddDynamic(this, &UPropsGameplayAbility::K2_EndAbility);
	Task->OnCancelled.AddDynamic(this, &UPropsGameplayAbility::K2_EndAbility);
	Task->ReadyForActivation();

	// A failed montage can end the ability synchronously.
	if (!IsActive())
	{
		return;
	}
	FAnimMontageInstance* Instance = AnimInstance->GetActiveInstanceForMontage(DefenseMontage);
	if (!Instance)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	Instance->PushDisableRootMotion();
	// Play through the guard idle once, even if the asset links it back to itself.
	const int32 SectionCount = DefenseMontage->GetNumSections();
	for (int32 Index = 0; Index < SectionCount; ++Index)
	{
		Instance->SetNextSectionID(Index, Index + 1 < SectionCount ? Index + 1 : INDEX_NONE);
	}
}

void UPropsGameplayAbility::OnSkillMontageCompleted()
{
	if (!IsEndAbilityValid(CurrentSpecHandle, CurrentActorInfo))
	{
		return;
	}

	const auto* Character = Cast<ACombatCharacter>(CurrentActorInfo->AvatarActor.Get());
	const auto* Mode = GetWorld()->GetAuthGameMode<ATurnBasedCombatGameMode>();
	const UAbilitySystemComponent* System = CurrentActorInfo->AbilitySystemComponent.Get();
	if (!Character || !Mode || Mode->GetCurrentPlayerCombatant() != Character || !System
		|| System->GetNumericAttribute(UCombatAttributeSet::GetHealthAttribute()) <= 0.0f)
	{
		K2_EndAbility();
		return;
	}

	const bool bMeditate = CurrentEventData.EventTag == TAG_CombatMeditate;
	const FGameplayEffectSpecHandle Recovery = MakeOutgoingGameplayEffectSpec(
		bMeditate ? UCombatManaEffect::StaticClass() : UCombatHealEffect::StaticClass());
	if (Recovery.IsValid())
	{
		const float Amount = bMeditate ? Character->GetMeditateManaRestore() : Character->GetHealHealthRestore();
		Recovery.Data->SetSetByCallerMagnitude(TAG_CombatResourceDelta, Amount);
		ApplyGameplayEffectSpecToOwner(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, Recovery);
	}
	K2_EndAbility();
}

