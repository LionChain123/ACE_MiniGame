// Copyright Epic Games, Inc. All Rights Reserved.


#include "CombatEnemy.h"
#include "AttackGameplayAbility.h"
#include "TurnBasedCombatGameMode.h"
#include "Gameplay/CombatAttributeSet.h"
#include "Gameplay/CombatDamageEffect.h"
#include "HitReactionGameplayAbility.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "CombatAIController.h"
#include "Components/WidgetComponent.h"
#include "Engine/DamageEvents.h"
#include "CombatLifeBar.h"
#include "TimerManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"

ACombatEnemy::ACombatEnemy()
{
	PrimaryActorTick.bCanEverTick = true;
	AbilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
	CombatAttributes = CreateDefaultSubobject<UCombatAttributeSet>(TEXT("CombatAttributes"));

	// bind the attack montage ended delegate
	OnAttackMontageEnded.BindUObject(this, &ACombatEnemy::AttackMontageEnded);

	// set the AI Controller class by default
	AIControllerClass = ACombatAIController::StaticClass();

	// use an AI Controller regardless of whether we're placed or spawned
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// ignore the controller's yaw rotation
	bUseControllerRotationYaw = false;

	// create the life bar
	LifeBar = CreateDefaultSubobject<UWidgetComponent>(TEXT("LifeBar"));
	LifeBar->SetupAttachment(RootComponent);

	// set the collision capsule size
	GetCapsuleComponent()->SetCapsuleSize(35.0f, 90.0f);

	// set the character movement properties
	GetCharacterMovement()->bUseControllerDesiredRotation = true;

}

UAbilitySystemComponent* ACombatEnemy::GetAbilitySystemComponent() const
{
	return AbilitySystem;
}

void ACombatEnemy::DoAIComboAttack()
{
	// ignore if we're already playing an attack animation
	if (bIsAttacking)
	{
		return;
	}

	// raise the attacking flag
	bIsAttacking = true;

	// choose how many times we're going to attack
	TargetComboCount = FMath::RandRange(1, ComboSectionNames.Num() - 1);

	// reset the attack counter
	CurrentComboAttack = 0;

	// play the attack montage
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		const float MontageLength = AnimInstance->Montage_Play(ComboAttackMontage, 1.0f, EMontagePlayReturnType::MontageLength, 0.0f, true);

		// subscribe to montage completed and interrupted events
		if (MontageLength > 0.0f)
		{
			// set the end delegate for the montage
			AnimInstance->Montage_SetEndDelegate(OnAttackMontageEnded, ComboAttackMontage);
		}
	}
}

void ACombatEnemy::DoAIChargedAttack()
{
	// ignore if we're already playing an attack animation
	if (bIsAttacking)
	{
		return;
	}

	// raise the attacking flag
	bIsAttacking = true;

	// choose how many loops are we going to charge for
	TargetChargeLoops = FMath::RandRange(MinChargeLoops, MaxChargeLoops);

	// reset the charge loop counter
	CurrentChargeLoop = 0;

	// play the attack montage
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		const float MontageLength = AnimInstance->Montage_Play(ChargedAttackMontage, 1.0f, EMontagePlayReturnType::MontageLength, 0.0f, true);

		// subscribe to montage completed and interrupted events
		if (MontageLength > 0.0f)
		{
			// set the end delegate for the montage
			AnimInstance->Montage_SetEndDelegate(OnAttackMontageEnded, ChargedAttackMontage);
		}
	}
}

void ACombatEnemy::AttackMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	// reset the attacking flag
	bIsAttacking = false;

	// call the attack completed delegate so the StateTree can continue execution
	OnAttackCompleted.ExecuteIfBound();
}

const FVector& ACombatEnemy::GetLastDangerLocation() const
{
	return LastDangerLocation;
}

float ACombatEnemy::GetLastDangerTime() const
{
	return LastDangerTime;
}

void ACombatEnemy::DoAttackTrace(FName DamageSourceBone)
{
	UAttackGameplayAbility* TurnAttack = Cast<UAttackGameplayAbility>(AbilitySystem->GetAnimatingAbility());
	if (!TurnAttack && GetWorld()->GetAuthGameMode<ATurnBasedCombatGameMode>())
	{
		return; // Ignore late notifies outside our turn attack.
	}

	// sweep for objects in front of the character to be hit by the attack
	TArray<FHitResult> OutHits;

	// start at the provided socket location, sweep forward
	const FVector TraceStart = GetMesh()->GetSocketLocation(DamageSourceBone);
	const FVector TraceEnd = TraceStart + (GetActorForwardVector() * MeleeTraceDistance);

	// enemies only affect Pawn collision objects; they don't knock back boxes
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);

	// use a sphere shape for the sweep
	FCollisionShape CollisionShape;
	CollisionShape.SetSphere(MeleeTraceRadius);

	// ignore self
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);

	if (GetWorld()->SweepMultiByObjectType(OutHits, TraceStart, TraceEnd, FQuat::Identity, ObjectParams, CollisionShape, QueryParams))
	{
		// iterate over each object hit
		for (const FHitResult& CurrentHit : OutHits)
		{
			AActor* HitActor = CurrentHit.GetActor();
			if (!HitActor || (!TurnAttack && !HitActor->ActorHasTag(TEXT("Player"))))
			{
				continue;
			}
			if (ICombatDamageable* Damageable = Cast<ICombatDamageable>(HitActor))
			{
				const float Damage = TurnAttack ? TurnAttack->ConsumeHitDamage(HitActor) : MeleeDamage;
				if (Damage > 0.0f)
				{
					Damageable->ApplyMeleeHit(Damage, this, CurrentHit);
				}
			}
		}
	}
}

void ACombatEnemy::CheckCombo()
{
	// increase the combo counter
	++CurrentComboAttack;

	// do we still have attacks to play in this string?
	if (CurrentComboAttack < TargetComboCount)
	{
		// jump to the next attack section
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			AnimInstance->Montage_JumpToSection(ComboSectionNames[CurrentComboAttack], ComboAttackMontage);
		}
	}
}

void ACombatEnemy::CheckChargedAttack()
{
	// increase the charge loop counter
	++CurrentChargeLoop;

	// jump to either the loop or attack section of the montage depending on whether we hit the loop target
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		AnimInstance->Montage_JumpToSection(CurrentChargeLoop >= TargetChargeLoops ? ChargeAttackSection : ChargeLoopSection, ChargedAttackMontage);
	}
}

void ACombatEnemy::ApplyDamage(float Damage, AActor* DamageCauser, const FVector& DamageLocation, const FVector& DamageImpulse)
{
	FDamageEvent DamageEvent;
	const float ActualDamage = TakeDamage(Damage, DamageEvent, nullptr, DamageCauser);
	if (ActualDamage > 0.0f)
	{
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance(); AnimInstance && bIsAttacking)
		{
			if (ComboAttackMontage)
			{
				AnimInstance->Montage_Stop(0.1f, ComboAttackMontage);
			}
			if (ChargedAttackMontage)
			{
				AnimInstance->Montage_Stop(0.1f, ChargedAttackMontage);
			}
		}

		ReceivedDamage(ActualDamage, DamageLocation, (GetActorLocation() - DamageLocation).GetSafeNormal());
	}
}

void ACombatEnemy::ApplyExecutionDamage(AActor* Attacker, float Damage)
{
	if (CurrentHP <= 0.0f || Damage < CurrentHP)
	{
		return;
	}

	bExecutionDeathPending = true;
	UCombatDamageEffect::ApplyDamage(*AbilitySystem, Attacker, Damage);
	if (CurrentHP > 0.0f)
	{
		bExecutionDeathPending = false;
	}
}

void ACombatEnemy::UpdateExecutionRagdoll(UAnimMontage* VictimMontage)
{
	if (!bExecutionDeathPending || CurrentHP > 0.0f || !VictimMontage || GetMesh()->IsSimulatingPhysics())
	{
		return;
	}

	UAnimInstance* Anim = GetMesh()->GetAnimInstance();
	FAnimMontageInstance* Instance = Anim ? Anim->GetActiveInstanceForMontage(VictimMontage) : nullptr;
	if (!Instance)
	{
		return;
	}

	// Keep the fallen pose on this instance even if a long frame skips the handoff window.
	constexpr float RagdollLeadTime = 0.12f;
	const float Remaining = VictimMontage->GetPlayLength() - Instance->GetPosition();
	if (Remaining > RagdollLeadTime)
	{
		Instance->bEnableAutoBlendOut = false;
		return;
	}

	GetMesh()->SetSimulatePhysics(true);
	Instance->bEnableAutoBlendOut = true;
	if (!Instance->IsPlaying())
	{
		// The montage already reached its end while auto blend-out was suspended.
		Anim->Montage_Stop(0.0f, VictimMontage);
	}
}

void ACombatEnemy::FinishExecutionDeath()
{
	if (bExecutionDeathPending)
	{
		bExecutionDeathPending = false;
		if (CurrentHP <= 0.0f)
		{
			HandleDeath();
		}
	}
}

void ACombatEnemy::HandleDeath()
{
	AbilitySystem->CancelAbility(GetMutableDefault<UHitReactionGameplayAbility>());

	// hide the life bar
	LifeBar->SetHiddenInGame(true);

	// disable the collision capsule to avoid being hit again while dead
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// disable character movement
	GetCharacterMovement()->DisableMovement();

	// Normal deaths and interrupted executions may still need the physics handoff.
	if (!GetMesh()->IsSimulatingPhysics())
	{
		GetMesh()->SetSimulatePhysics(true);
	}

	// call the died delegate to notify any subscribers
	OnEnemyDied.Broadcast();

	// set up the death timer
	GetWorld()->GetTimerManager().SetTimer(DeathTimer, this, &ACombatEnemy::RemoveFromLevel, DeathRemovalTime);
}

void ACombatEnemy::ApplyHealing(float Healing, AActor* Healer)
{
	// stub
}

void ACombatEnemy::NotifyDanger(const FVector& DangerLocation, AActor* DangerSource)
{
	// ensure we're being attacked by the player
	if (DangerSource && DangerSource->ActorHasTag(FName("Player")))
	{
		// save the danger location and game time
		LastDangerLocation = DangerLocation;
		LastDangerTime = GetWorld()->GetTimeSeconds();
	}
}

void ACombatEnemy::RemoveFromLevel()
{
	// destroy this actor
	Destroy();
}

float ACombatEnemy::TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	return UCombatDamageEffect::ApplyDamage(*AbilitySystem, DamageCauser, Damage);
}

void ACombatEnemy::OnCombatHealthChanged(const FOnAttributeChangeData& Change)
{
	CurrentHP = Change.NewValue;
	if (LifeBarWidget)
	{
		const float MaxHealth = CombatAttributes->GetMaxHealth();
		LifeBarWidget->SetLifePercentage(MaxHealth > 0.0f ? CurrentHP / MaxHealth : 0.0f);
	}

	if (Change.OldValue > 0.0f && CurrentHP <= 0.0f)
	{
		if (bExecutionDeathPending)
		{
			LifeBar->SetHiddenInGame(true);
		}
		else
		{
			HandleDeath();
		}
	}
}

void ACombatEnemy::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);

	// call the landed Delegate for StateTree
	OnEnemyLanded.ExecuteIfBound();
}

void ACombatEnemy::BeginPlay()
{
	// Initialize before Blueprint BeginPlay so StateTree sees the configured health.
	AbilitySystem->InitAbilityActorInfo(this, this);
	AbilitySystem->SetNumericAttributeBase(UCombatAttributeSet::GetMaxHealthAttribute(), MaxHP);
	AbilitySystem->SetNumericAttributeBase(UCombatAttributeSet::GetHealthAttribute(), CombatAttributes->GetMaxHealth());
	CurrentHP = CombatAttributes->GetHealth();
	AbilitySystem->GetGameplayAttributeValueChangeDelegate(UCombatAttributeSet::GetHealthAttribute())
		.AddUObject(this, &ACombatEnemy::OnCombatHealthChanged);
	if (HasAuthority())
	{
		AbilitySystem->GiveAbility(FGameplayAbilitySpec(UHitReactionGameplayAbility::StaticClass(), 1));
		if (GetWorld()->GetAuthGameMode<ATurnBasedCombatGameMode>())
		{
			AbilitySystem->GiveAbility(FGameplayAbilitySpec(UAttackGameplayAbility::StaticClass(), 1));
		}
	}
	Super::BeginPlay();

	// get the life bar widget from the widget comp
	LifeBarWidget = Cast<UCombatLifeBar>(LifeBar->GetUserWidgetObject());
	check(LifeBarWidget);

	// fill the life bar
	LifeBarWidget->SetLifePercentage(CurrentHP > 0.0f ? 1.0f : 0.0f);
}

void ACombatEnemy::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	// clear the death timer
	GetWorld()->GetTimerManager().ClearTimer(DeathTimer);
}
