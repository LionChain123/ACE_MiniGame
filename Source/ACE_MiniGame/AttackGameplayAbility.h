#pragma once

#include "Abilities/GameplayAbility.h"
#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "AttackGameplayAbility.generated.h"

class ACharacter;
class ATurnBasedCombatGameMode;
class UAnimInstance;
class UAnimMontage;
struct FBranchingPointNotifyPayload;

UENUM(BlueprintType)
enum class ETurnCombatAttackType : uint8
{
	Light,
	Heavy
};

UCLASS()
class ACE_MINIGAME_API UAttackGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UAttackGameplayAbility();

	static FGameplayTag GetAttackEventTag(ETurnCombatAttackType AttackType);
	static bool CanAffordPlayerAttack(const AActor* Combatant, ETurnCombatAttackType AttackType);

	/** Return the damage once per actor, even if the montage traces it multiple times. */
	float ConsumeHitDamage(AActor* HitActor);
	virtual void CancelAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateCancelAbility) override;

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	enum class EExecutionPhase : uint8 { None, Framing, Playing, Recovering };

	bool BuildApproach(const ACharacter& Character, const AActor& Enemy);
	bool IsNearAttackPosition(FVector Location) const;
	void StartWalking();
	void TickWalking();
	void PlayAttack();
	bool TryBeginExecution();
	void TickExecution();
	void FinishExecution();
	void StartReturn();

	UFUNCTION()
	void OnExecutionNotify(FName NotifyName, const FBranchingPointNotifyPayload& Payload);

	UFUNCTION()
	void OnAttackMontageEnded();

	TWeakObjectPtr<ACharacter> Attacker;
	TWeakObjectPtr<AActor> Target;
	TWeakObjectPtr<ATurnBasedCombatGameMode> Battle;

	UPROPERTY()
	TObjectPtr<UAnimMontage> AttackMontage;

	FName MontageSection;
	float AttackDamage = 0.0f;
	TSet<TWeakObjectPtr<AActor>> DamagedActors;
	EExecutionPhase ExecutionPhase = EExecutionPhase::None;
	TWeakObjectPtr<UAnimInstance> ExecutionAnim;
	FRotator OriginalVictimRotation = FRotator::ZeroRotator;
	double ExecutionDeadline = 0.0;
	TOptional<bool> DeferredCancelReplication;
	FVector HomeLocation = FVector::ZeroVector;
	FVector PreviousWalkLocation = FVector::ZeroVector;
	FRotator HomeRotation = FRotator::ZeroRotator;
	TArray<FVector> ApproachPoints;
	TArray<FVector> ReturnPoints;
	FTimerHandle WalkTimer;
	double WalkDeadline = 0.0;
	int32 Waypoint = 0;
	// Enemy actions are owned and completed by the single-run behavior tree.
	uint64 PlayerActionId = 0;
	bool bReturning = false;
	bool bAttackCameraRequested = false;
	bool bRestoreMovementSettings = false;
	bool bSavedControllerYaw = false;
	bool bSavedOrientToMovement = false;
	bool bSavedControllerRotation = false;
	bool bSavedRunPhysics = false;
	bool bSavedDisabledMovement = false;
};
