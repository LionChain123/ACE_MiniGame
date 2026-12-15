#include "AttackGameplayAbility.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "AbilitySystemGlobals.h"
#include "Algo/Reverse.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "ExecutionPlaybackComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NativeGameplayTags.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "TimerManager.h"
#include "Variant_Combat/AI/CombatEnemy.h"
#include "Variant_Combat/CombatCharacter.h"
#include "Variant_Combat/Gameplay/CombatAttributeSet.h"
#include "Variant_Combat/Gameplay/CombatResourceEffects.h"
#include "Variant_Combat/TurnBasedCombatGameMode.h"
#include "Variant_Combat/TurnBasedCombatPlayerController.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_TurnAttackLight, "Event.Combat.Attack.Light");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_TurnAttackHeavy, "Event.Combat.Attack.Heavy");
DEFINE_LOG_CATEGORY_STATIC(LogTurnAttack, Log, All);

namespace
{
	const FName LightAttackSection(TEXT("Melee01"));
	constexpr float ApproachGap = 20.0f;
	constexpr float WaypointTolerance = 7.0f;
	constexpr float RouteSampleDistance = 35.0f;
	constexpr float ExecutionTickInterval = 1.0f / 60.0f;
	constexpr float AttackCameraLeadDistance = 150.0f;
	constexpr float AttackCameraBlendTime = 0.4f;
	constexpr float OverviewBlendTime = 0.8f;

	float GetAttackManaCost(ETurnCombatAttackType Type)
	{
		return Type == ETurnCombatAttackType::Heavy ? 2.0f : 1.0f;
	}

	float GetHealth(const AActor* Actor)
	{
		const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor);
		return ASC ? ASC->GetNumericAttribute(UCombatAttributeSet::GetHealthAttribute()) : 0.0f;
	}

	bool IsAlive(const AActor* Actor)
	{
		return GetHealth(Actor) > 0.0f;
	}

	void FacePoint(ACharacter& Character, const FVector& Point)
	{
		const FVector Direction = (Point - Character.GetActorLocation()).GetSafeNormal2D();
		if (!Direction.IsNearlyZero())
		{
			Character.SetActorRotation(Direction.Rotation());
		}
	}
}

UAttackGameplayAbility::UAttackGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	for (const ETurnCombatAttackType Type : { ETurnCombatAttackType::Light, ETurnCombatAttackType::Heavy })
	{
		FAbilityTriggerData& Trigger = AbilityTriggers.AddDefaulted_GetRef();
		Trigger.TriggerTag = GetAttackEventTag(Type);
		Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	}
}

FGameplayTag UAttackGameplayAbility::GetAttackEventTag(ETurnCombatAttackType AttackType)
{
	return AttackType == ETurnCombatAttackType::Heavy ? TAG_TurnAttackHeavy : TAG_TurnAttackLight;
}

bool UAttackGameplayAbility::CanAffordPlayerAttack(const AActor* Combatant, ETurnCombatAttackType AttackType)
{
	const UAbilitySystemComponent* System = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Combatant);
	return System && System->GetNumericAttribute(UCombatAttributeSet::GetManaAttribute()) >= GetAttackManaCost(AttackType);
}

float UAttackGameplayAbility::ConsumeHitDamage(AActor* HitActor)
{
	// Only the selected player can be hit by this enemy's single-target attack.
	if (!IsActive() || bReturning || !IsValid(HitActor)
		|| (HitActor != Target.Get() && Cast<ACombatEnemy>(Attacker.Get())))
	{
		return 0.0f;
	}

	bool bAlreadyHit = false;
	DamagedActors.Add(HitActor, &bAlreadyHit);
	return bAlreadyHit ? 0.0f : AttackDamage;
}

void UAttackGameplayAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	ACharacter* Character = Cast<ACharacter>(ActorInfo->AvatarActor.Get());
	ICombatAttacker* Combatant = Cast<ICombatAttacker>(Character);
	AActor* Enemy = TriggerEventData ? const_cast<AActor*>(TriggerEventData->Target.Get()) : nullptr;
	ATurnBasedCombatGameMode* Mode = GetWorld()->GetAuthGameMode<ATurnBasedCombatGameMode>();
	const bool bHeavy = TriggerEventData && TriggerEventData->EventTag == TAG_TurnAttackHeavy;
	UAnimMontage* Montage = Combatant ? Combatant->GetTurnAttackMontage(bHeavy) : nullptr;
	const FName Section = bHeavy ? NAME_None : LightAttackSection;

	if (!Mode || !Character || !IsAlive(Character) || !IsAlive(Enemy)
		|| !Mode->CanStartAttack(Character, Enemy) || !Montage
		|| (!Section.IsNone() && !Montage->IsValidSectionName(Section)) || !ActorInfo->GetAnimInstance())
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	ACombatCharacter* Player = Cast<ACombatCharacter>(Character);
	const ETurnCombatAttackType AttackType = bHeavy ? ETurnCombatAttackType::Heavy : ETurnCombatAttackType::Light;
	// The resource may have changed since the player opened targeting.
	if (Player && !CanAffordPlayerAttack(Player, AttackType))
	{
		if (auto* Controller = GetWorld()->GetFirstPlayerController<ATurnBasedCombatPlayerController>())
		{
			Controller->NotifyInsufficientMana();
		}
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (!BuildApproach(*Character, *Enemy) || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	Battle = Mode;
	if (Player)
	{
		const FGameplayEffectSpecHandle Cost = MakeOutgoingGameplayEffectSpec(UCombatManaEffect::StaticClass());
		if (!Cost.IsValid())
		{
			EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
			return;
		}
		Cost.Data->SetSetByCallerMagnitude(TAG_CombatResourceDelta, -GetAttackManaCost(AttackType));

		// Pay once per accepted player action, independent of hit count or execution animation.
		PlayerActionId = Mode->BeginPlayerAction(Player);
		if (!PlayerActionId || !ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, Cost).WasSuccessfullyApplied())
		{
			EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
			return;
		}

		if (auto* Controller = GetWorld()->GetFirstPlayerController<ATurnBasedCombatPlayerController>())
		{
			Controller->SwitchToMainCamera();
		}
	}

	Attacker = Character;
	Target = Enemy;
	AttackMontage = Montage;
	MontageSection = Section;
	AttackDamage = Combatant->GetTurnAttackDamage(bHeavy);
	HomeLocation = Character->GetActorLocation();
	HomeRotation = Character->GetActorRotation();
	ReturnPoints.Add(HomeLocation);

	UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	bSavedControllerYaw = Character->bUseControllerRotationYaw;
	bSavedOrientToMovement = Movement->bOrientRotationToMovement;
	bSavedControllerRotation = Movement->bUseControllerDesiredRotation;
	bSavedRunPhysics = Movement->bRunPhysicsWithNoController;
	bSavedDisabledMovement = Movement->MovementMode == MOVE_None;
	bRestoreMovementSettings = true;
	Character->bUseControllerRotationYaw = false;
	Movement->bOrientRotationToMovement = false;
	Movement->bUseControllerDesiredRotation = false;
	Movement->bRunPhysicsWithNoController = true; // The second party member is not possessed.
	if (bSavedDisabledMovement)
	{
		Movement->SetDefaultMovementMode();
	}

	StartWalking();
}

bool UAttackGameplayAbility::BuildApproach(const ACharacter& Character, const AActor& Enemy)
{
	const UCapsuleComponent* Capsule = Character.GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	float EnemyRadius = 0.0f;
	float EnemyHalfHeight = 0.0f;
	Enemy.GetSimpleCollisionCylinder(EnemyRadius, EnemyHalfHeight);
	const float StandOff = Radius + EnemyRadius + ApproachGap;
	const FVector Start = Character.GetActorLocation();
	const FVector EnemyLocation = Enemy.GetActorLocation();
	const FVector ApproachDirection = (Start - EnemyLocation).GetSafeNormal2D(
		UE_SMALL_NUMBER, -Character.GetActorForwardVector().GetSafeNormal2D());

	UWorld* World = Character.GetWorld();
	const FVector FootOffset(0, 0, HalfHeight);
	const FCollisionShape Probe = FCollisionShape::MakeCapsule(Radius, HalfHeight - 5.0f);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(TurnAttackRoute), false, &Character);
	const FCollisionResponseParams Responses(Capsule->GetCollisionResponseToChannels());
	const auto IsClear = [&](const FVector& From, const FVector& To)
	{
		return !World->SweepTestByChannel(From, To, FQuat::Identity, Capsule->GetCollisionObjectType(), Probe, Query, Responses);
	};

	// Try spots around the target so a nearer formation member cannot block every approach.
	for (const float Angle : { 0.0f, 30.0f, -30.0f, 60.0f, -60.0f, 90.0f, -90.0f, 150.0f, -150.0f, 180.0f })
	{
		FVector Goal = EnemyLocation + StandOff * ApproachDirection.RotateAngleAxis(Angle, FVector::UpVector);
		Goal.Z = EnemyLocation.Z - EnemyHalfHeight + HalfHeight;
		if (IsClear(Start, Goal))
		{
			ApproachPoints = { Goal };
			return true;
		}

		const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(
			World, Start - FootOffset, Goal - FootOffset);
		if (!Path || !Path->IsValid() || Path->IsPartial() || Path->PathPoints.Num() < 2)
		{
			continue;
		}

		TArray<FVector> Points;
		FVector From = Start;
		for (int32 Index = 1; Index < Path->PathPoints.Num() - 1; ++Index)
		{
			const FVector Point = Path->PathPoints[Index] + FootOffset;
			if (!IsClear(From, Point))
			{
				break;
			}
			Points.Add(Point);
			From = Point;
		}
		if (Points.Num() == Path->PathPoints.Num() - 2 && IsClear(From, Goal))
		{
			Points.Add(Goal);
			ApproachPoints = MoveTemp(Points);
			return true;
		}
	}
	UE_LOG(LogTurnAttack, Warning, TEXT("No attack route from %s to %s."), *Character.GetName(), *Enemy.GetName());
	return false;
}

bool UAttackGameplayAbility::IsNearAttackPosition(FVector Location) const
{
	// Count the remaining route so a bend around another combatant cannot start the blend early.
	double Remaining = 0.0;
	for (int32 Index = Waypoint; Index < ApproachPoints.Num(); ++Index)
	{
		Remaining += FVector::Dist2D(Location, ApproachPoints[Index]);
		if (Remaining > AttackCameraLeadDistance)
		{
			return false;
		}
		Location = ApproachPoints[Index];
	}
	return true;
}

void UAttackGameplayAbility::StartWalking()
{
	const TArray<FVector>& Points = bReturning ? ReturnPoints : ApproachPoints;
	const ACharacter* Character = Attacker.Get();
	PreviousWalkLocation = Character->GetActorLocation();
	FVector Previous = PreviousWalkLocation;
	float Distance = 0.0f;
	for (const FVector& Point : Points)
	{
		Distance += FVector::Dist2D(Previous, Point);
		Previous = Point;
	}
	const float Speed = FMath::Max(1.0f, Character->GetCharacterMovement()->GetMaxSpeed());
	WalkDeadline = GetWorld()->GetTimeSeconds() + 2.0 + 2.0 * Distance / Speed + 0.25 * Points.Num();
	Waypoint = 0;
	// Returning from an execution replaces its looping timer with one-shot movement ticks.
	GetWorld()->GetTimerManager().ClearTimer(WalkTimer);
	TickWalking();
}

void UAttackGameplayAbility::TickWalking()
{
	ACharacter* Character = Attacker.Get();
	if (!IsAlive(Character))
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	// CharacterMovement consumes input every frame. A fixed-rate timer leaves gaps
	// that brake the character and send the locomotion graph back to idle.
	WalkTimer = GetWorld()->GetTimerManager().SetTimerForNextTick(this, &UAttackGameplayAbility::TickWalking);

	auto* Controller = PlayerActionId ? GetWorld()->GetFirstPlayerController<ATurnBasedCombatPlayerController>() : nullptr;
	// Hold the attack pose and facing until the overview is actually on screen.
	if (bReturning && Controller && Controller->IsCameraBlending())
	{
		return;
	}

	const FVector Location = Character->GetActorLocation();
	if (!bReturning && FVector::DistSquared2D(ReturnPoints.Last(), Location) >= FMath::Square(RouteSampleDistance))
	{
		ReturnPoints.Add(Location);
	}

	const TArray<FVector>& Points = bReturning ? ReturnPoints : ApproachPoints;
	// At low frame rates a single movement step can cross a waypoint's radius.
	PreviousWalkLocation.Z = Location.Z;
	while (Points.IsValidIndex(Waypoint))
	{
		FVector Point = Points[Waypoint];
		Point.Z = Location.Z;
		if (FMath::PointDistToSegmentSquared(Point, PreviousWalkLocation, Location) > FMath::Square(WaypointTolerance))
		{
			break;
		}
		++Waypoint;
	}
	PreviousWalkLocation = Location;

	if (!bReturning && !bAttackCameraRequested && Controller && IsNearAttackPosition(Location) && IsAlive(Target.Get()))
	{
		ACombatCharacter* Player = CastChecked<ACombatCharacter>(Character);
		Player->BeginAttackCamera(*Target.Get(), ApproachPoints.Last());
		bAttackCameraRequested = Controller->SwitchToCharacterCamera(Player, AttackCameraBlendTime);
		if (!bAttackCameraRequested)
		{
			Player->EndAttackCamera();
		}
	}

	if (!Points.IsValidIndex(Waypoint))
	{
		Character->GetCharacterMovement()->StopMovementImmediately();
		Character->ConsumeMovementInputVector();
		if (bReturning)
		{
			// Finish the last few centimeters without stepping through collision.
			Character->SetActorLocation(HomeLocation, true);
			Character->SetActorRotation(HomeRotation);
			if (DeferredCancelReplication.IsSet())
			{
				Super::CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, DeferredCancelReplication.GetValue());
			}
			else
			{
				EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
			}
		}
		else if (IsAlive(Target.Get()))
		{
			FacePoint(*Character, Target->GetActorLocation());
			// A short approach can finish before the camera does.
			if (bAttackCameraRequested && Controller && Controller->IsCameraBlending())
			{
				return;
			}
			ReturnPoints.Add(Location);
			if (!TryBeginExecution())
			{
				GetWorld()->GetTimerManager().ClearTimer(WalkTimer);
				PlayAttack();
			}
		}
		else
		{
			StartReturn();
		}
		return;
	}

	if (GetWorld()->GetTimeSeconds() >= WalkDeadline || (!bReturning && !IsAlive(Target.Get())))
	{
		if (bReturning)
		{
			UE_LOG(LogTurnAttack, Warning, TEXT("Return route blocked for %s."), *Character->GetName());
			EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		}
		else
		{
			StartReturn();
		}
		return;
	}

	const FVector& Goal = Points[Waypoint];
	FacePoint(*Character, Goal);
	const float InputScale = Waypoint == Points.Num() - 1
		? FMath::Clamp(FVector::Dist2D(Goal, Location) / 75.0f, 0.15f, 1.0f) : 1.0f;
	Character->AddMovementInput((Goal - Location).GetSafeNormal2D(), InputScale, true);
}

bool UAttackGameplayAbility::TryBeginExecution()
{
	ACombatCharacter* Character = Cast<ACombatCharacter>(Attacker.Get());
	ACombatEnemy* Enemy = Cast<ACombatEnemy>(Target.Get());
	// Check the acting party member, not possession: the second player has no controller.
	if (!Character || !Enemy || !Battle.IsValid() || Battle->GetCurrentPlayerCombatant() != Character
		|| AttackDamage < GetHealth(Enemy) || !Character->GetExecutionPlayback()->BeginExecutionCamera(Enemy))
	{
		return false;
	}

	OriginalVictimRotation = Enemy->GetActorRotation();
	Enemy->SetActorRotation((-Character->GetActorForwardVector()).Rotation());
	ExecutionPhase = EExecutionPhase::Framing;
	ExecutionDeadline = GetWorld()->GetTimeSeconds() + 2.0;
	FTimerManagerTimerParameters Parameters;
	Parameters.bLoop = true;
	Parameters.bMaxOncePerFrame = true;
	GetWorld()->GetTimerManager().SetTimer(WalkTimer, this, &UAttackGameplayAbility::TickExecution, ExecutionTickInterval, Parameters);
	return true;
}

void UAttackGameplayAbility::TickExecution()
{
	ACombatCharacter* Character = Cast<ACombatCharacter>(Attacker.Get());
	if (!IsAlive(Character))
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	UExecutionPlaybackComponent* Playback = Character->GetExecutionPlayback();
	ACombatEnemy* Enemy = Cast<ACombatEnemy>(Target.Get());
	if (ExecutionPhase == EExecutionPhase::Recovering)
	{
		if (!Playback->IsCameraReturning())
		{
			ExecutionPhase = EExecutionPhase::None;
			StartReturn();
		}
		return;
	}

	if (!Enemy || !Playback->HasExecutionCamera() || GetWorld()->GetTimeSeconds() >= ExecutionDeadline
		|| (!IsAlive(Enemy) && !DamagedActors.Contains(Enemy)))
	{
		FinishExecution();
		return;
	}

	if (ExecutionPhase == EExecutionPhase::Framing)
	{
		if (!Playback->IsCameraReady())
		{
			return;
		}
		const FExecutionPlaybackSettings& Pair = Playback->OpenGroundPlayback;
		UAnimInstance* Anim = CurrentActorInfo->GetAnimInstance();
		if (!Anim || AttackDamage < GetHealth(Enemy) || !Playback->PlayExecution(Enemy, Pair))
		{
			UE_LOG(LogTurnAttack, Warning, TEXT("Could not start execution for %s."), *GetNameSafe(Character));
			FinishExecution();
			return;
		}
		ExecutionPhase = EExecutionPhase::Playing;
		ExecutionAnim = Anim;
		Anim->OnPlayMontageNotifyBegin.AddDynamic(this, &UAttackGameplayAbility::OnExecutionNotify);
		ExecutionDeadline = GetWorld()->GetTimeSeconds() + 2.0 +
			FMath::Max(Pair.AttackerMontage->GetPlayLength(), Pair.VictimMontage->GetPlayLength());
	}
	else if (!Playback->IsPlayingExecution())
	{
		FinishExecution();
	}
	else
	{
		Enemy->UpdateExecutionRagdoll(Playback->OpenGroundPlayback.VictimMontage);
	}
}

void UAttackGameplayAbility::OnExecutionNotify(FName NotifyName, const FBranchingPointNotifyPayload& Payload)
{
	static const FName Release(TEXT("ExcuteRelease"));
	ACombatCharacter* Character = Cast<ACombatCharacter>(Attacker.Get());
	ACombatEnemy* Enemy = Cast<ACombatEnemy>(Target.Get());
	if (ExecutionPhase != EExecutionPhase::Playing || NotifyName != Release || !IsAlive(Character) || !IsAlive(Enemy)
		|| Payload.SequenceAsset != Character->GetExecutionPlayback()->OpenGroundPlayback.AttackerMontage)
	{
		return;
	}
	Enemy->ApplyExecutionDamage(Character, ConsumeHitDamage(Enemy));
}

void UAttackGameplayAbility::FinishExecution()
{
	if (ExecutionPhase == EExecutionPhase::None || ExecutionPhase == EExecutionPhase::Recovering)
	{
		return;
	}
	ExecutionPhase = EExecutionPhase::Recovering;
	if (UAnimInstance* Anim = ExecutionAnim.Get())
	{
		Anim->OnPlayMontageNotifyBegin.RemoveDynamic(this, &UAttackGameplayAbility::OnExecutionNotify);
	}
	ExecutionAnim.Reset();
	if (ACombatCharacter* Character = Cast<ACombatCharacter>(Attacker.Get()))
	{
		Character->GetExecutionPlayback()->CancelExecution();
	}
	if (ACombatEnemy* Enemy = Cast<ACombatEnemy>(Target.Get()))
	{
		if (IsAlive(Enemy))
		{
			Enemy->SetActorRotation(OriginalVictimRotation);
		}
		Enemy->FinishExecutionDeath();
	}
}

void UAttackGameplayAbility::CancelAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateCancelAbility)
{
	// Do not allow the next turn's camera to replace the interrupted shot mid-blend.
	if (ExecutionPhase != EExecutionPhase::None && CanBeCanceled() && IsAlive(Attacker.Get())
		&& GetWorld() && !GetWorld()->bIsTearingDown)
	{
		DeferredCancelReplication = bReplicateCancelAbility;
		FinishExecution();
		return;
	}
	Super::CancelAbility(Handle, ActorInfo, ActivationInfo, bReplicateCancelAbility);
}

void UAttackGameplayAbility::PlayAttack()
{
	UAbilityTask_PlayMontageAndWait* MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this, NAME_None, AttackMontage, 1.0f, MontageSection, true, 1.0f, 0.0f, true);
	MontageTask->OnCompleted.AddDynamic(this, &UAttackGameplayAbility::OnAttackMontageEnded);
	MontageTask->OnInterrupted.AddDynamic(this, &UAttackGameplayAbility::OnAttackMontageEnded);
	MontageTask->OnCancelled.AddDynamic(this, &UAttackGameplayAbility::OnAttackMontageEnded);
	MontageTask->ReadyForActivation();

	if (!MontageSection.IsNone() && IsActive() && !bReturning)
	{
		CurrentActorInfo->GetAnimInstance()->Montage_SetNextSection(MontageSection, NAME_None, AttackMontage);
	}
}

void UAttackGameplayAbility::OnAttackMontageEnded()
{
	StartReturn();
}

void UAttackGameplayAbility::StartReturn()
{
	if (bReturning || !IsActive())
	{
		return;
	}
	ACharacter* Character = Attacker.Get();
	if (!IsAlive(Character))
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	Character->GetCharacterMovement()->StopMovementImmediately();
	Character->ConsumeMovementInputVector();
	if (auto* Controller = GetWorld()->GetFirstPlayerController<ATurnBasedCombatPlayerController>(); Controller && bAttackCameraRequested)
	{
		Controller->SwitchToMainCamera(OverviewBlendTime);
	}
	Algo::Reverse(ReturnPoints);
	bReturning = true;
	StartWalking();
}

void UAttackGameplayAbility::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	if (!IsEndAbilityValid(Handle, ActorInfo))
	{
		return;
	}
	if (ScopeLockCount > 0)
	{
		WaitingToExecute.Add(FPostLockDelegate::CreateUObject(
			this, &UAttackGameplayAbility::EndAbility, Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled));
		return;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(WalkTimer);
	}
	FinishExecution();
	ExecutionPhase = EExecutionPhase::None;
	DeferredCancelReplication.Reset();
	if (ACharacter* Character = Attacker.Get(); Character && bRestoreMovementSettings)
	{
		UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
		Movement->StopMovementImmediately();
		Character->ConsumeMovementInputVector();
		if (ACombatCharacter* Player = Cast<ACombatCharacter>(Character))
		{
			Player->EndAttackCamera();
		}
		Character->bUseControllerRotationYaw = bSavedControllerYaw;
		Movement->bOrientRotationToMovement = bSavedOrientToMovement;
		Movement->bUseControllerDesiredRotation = bSavedControllerRotation;
		if (bSavedDisabledMovement)
		{
			Movement->DisableMovement();
		}
		Movement->bRunPhysicsWithNoController = bSavedRunPhysics;
	}

	const uint64 FinishedAction = PlayerActionId;
	const TWeakObjectPtr<ATurnBasedCombatGameMode> Mode = Battle;
	PlayerActionId = 0;
	bReturning = false;
	bAttackCameraRequested = false;
	bRestoreMovementSettings = false;
	ApproachPoints.Reset();
	ReturnPoints.Reset();
	AttackMontage = nullptr;
	AttackDamage = 0.0f;
	DamagedActors.Reset();
	Attacker.Reset();
	Target.Reset();
	Battle.Reset();

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
	if (FinishedAction && Mode.IsValid())
	{
		Mode->FinishCombatAction(FinishedAction);
	}
}
