#include "ExecutionPlaybackComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float CameraLeadDuration = 0.24f;
	constexpr float CameraBlendDuration = 0.30f;

	bool SampleRoot(const ACharacter& Character, const UAnimMontage& Montage, float Time, FTransform& Out)
	{
		if (Montage.SlotAnimTracks.IsEmpty())
			return false;

		Time = FMath::Clamp(Time, 0.f, FMath::Max(0.f, Montage.GetPlayLength() - UE_KINDA_SMALL_NUMBER));
		const FAnimSegment* Segment = Montage.SlotAnimTracks[0].AnimTrack.GetSegmentAtTime(Time);
		float ClipTime = 0.f;
		const UAnimSequence* Clip = Segment ? Cast<UAnimSequence>(Segment->GetAnimationData(Time, ClipTime)) : nullptr;
		if (!Clip || !Clip->GetSkeleton())
			return false;

		FTransform Root;
		Clip->GetBoneTransform(Root, FSkeletonPoseBoneIndex(0), FAnimExtractContext(static_cast<double>(ClipTime)), false);
		const FTransform& Rest = Clip->GetSkeleton()->GetReferenceSkeleton().GetRefBonePose()[0];
		const FQuat Basis = Character.GetBaseRotationOffset();
		const FQuat Rotation = Basis * Root.GetRotation() * Rest.GetRotation().Inverse() * Basis.Inverse();
		const FVector Translation = Basis.RotateVector((Root.GetTranslation() - Rest.GetTranslation()) *
			Character.GetMesh()->GetRelativeScale3D());
		Out = FTransform(FRotator(0., Rotation.Rotator().Yaw, 0.), FVector(Translation.X, Translation.Y, 0.));
		return true;
	}

	float ImpactPulse(float Elapsed)
	{
		return Elapsed > 0.f && Elapsed < 0.12f
			? FMath::Sin(Elapsed * UE_TWO_PI / 0.12f) * (1.f - Elapsed / 0.12f) : 0.f;
	}
}

UExecutionPlaybackComponent::UExecutionPlaybackComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;

	static const ConstructorHelpers::FObjectFinder<UAnimMontage> GroundAttacker(
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/AM_Excute_Attacker.AM_Excute_Attacker"));
	static const ConstructorHelpers::FObjectFinder<UAnimMontage> GroundVictim(
		TEXT("/Game/Variant_Combat/Anims/AM_Excute_Victim.AM_Excute_Victim"));
	OpenGroundPlayback.AttackerMontage = GroundAttacker.Object;
	OpenGroundPlayback.VictimMontage = GroundVictim.Object;
	OpenGroundPlayback.CameraBlendOutAt = 1.20f;
	OpenGroundPlayback.CameraImpactTimes = {0.29f, 0.83f};
}

void UExecutionPlaybackComponent::FMovementLock::Lock(ACharacter& Character)
{
	UCharacterMovementComponent* Movement = Character.GetCharacterMovement();
	Mode = Movement->MovementMode;
	CustomMode = Movement->CustomMovementMode;
	Movement->StopMovementImmediately();
	Movement->DisableMovement();
	Character.StopJumping();
	Character.ConsumeMovementInputVector();
}

void UExecutionPlaybackComponent::FMovementLock::Restore(ACharacter& Character) const
{
	UCharacterMovementComponent* Movement = Character.GetCharacterMovement();
	if (Movement->MovementMode == MOVE_None)
		Movement->SetMovementMode(static_cast<EMovementMode>(Mode), CustomMode);
}

bool UExecutionPlaybackComponent::PlayExecution(ACharacter* Target, const FExecutionPlaybackSettings& Settings)
{
	ACharacter* Attacker = Cast<ACharacter>(GetOwner());
	if (!Attacker || !IsValid(Target) || Attacker == Target || Target->GetWorld() != GetWorld() ||
		GetWorld()->GetNetMode() != NM_Standalone || bAttackerPlaying || bVictimPlaying || MeshFinalizedHandle.IsValid() ||
		bAttackerIgnoresVictim || bVictimIgnoresAttacker ||
		!Settings.AttackerMontage || !Settings.VictimMontage ||
		Settings.AttackerMontage->HasRootMotion() || Settings.VictimMontage->HasRootMotion())
		return false;

	USkeletalMeshComponent* Mesh = Attacker->GetMesh();
	UAnimInstance* A = Mesh->GetAnimInstance();
	UAnimInstance* V = Target->GetMesh()->GetAnimInstance();
	FTransform InitialRoot;
	if (!A || !V || !SampleRoot(*Attacker, *Settings.AttackerMontage, 0.f, InitialRoot))
		return false;

	if (A->Montage_Play(Settings.AttackerMontage, 1.f, EMontagePlayReturnType::MontageLength, 0.f, false) <= 0.f)
		return false;
	if (V->Montage_Play(Settings.VictimMontage, 1.f, EMontagePlayReturnType::MontageLength, 0.f, false) <= 0.f)
	{
		A->Montage_Stop(0.f, Settings.AttackerMontage);
		return false;
	}

	ActiveSettings = Settings;
	AttackerAnim = A;
	VictimAnim = V;
	Victim = Target;
	bAttackerPlaying = true;
	bVictimPlaying = true;
	if (!HasExecutionCamera())
		bHasShot = false;
	CameraReleaseTime = -1.;
	LastAttackerTime = 0.f;
	ReleaseTime = Settings.AttackerMontage->GetPlayLength();
	if (const FAnimNotifyEvent* Notify = Settings.AttackerMontage->Notifies.FindByPredicate([](const FAnimNotifyEvent& Event)
	{
		return Event.Notify && Event.Notify->GetNotifyName() == TEXT("ExcuteRelease");
	}))
		ReleaseTime = Notify->GetTriggerTime();

	OriginalAttacker = Attacker->GetActorTransform();
	MeshRelative = Mesh->GetRelativeTransform();
	const FQuat StartRotation = OriginalAttacker.GetRotation() * InitialRoot.GetRotation().Inverse();
	const FVector FirstTravel = StartRotation.RotateVector(InitialRoot.GetTranslation() * OriginalAttacker.GetScale3D());
	StartBasis = FTransform(StartRotation, OriginalAttacker.GetLocation() - FirstTravel, OriginalAttacker.GetScale3D());
	AnchorBasis = Settings.AttackerRelativeToVictim * Target->GetActorTransform();
	AnchorBasis.SetScale3D(OriginalAttacker.GetScale3D());
	// Preserve the authored ground contact when the two characters have different capsule heights.
	AnchorBasis.AddToTranslation(FVector(0., 0., Attacker->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() -
		Target->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));

	AttackerMovement.Lock(*Attacker);
	VictimMovement.Lock(*Target);
	if (auto* PC = Cast<APlayerController>(Attacker->GetController()); PC && PC->IsLocalController())
	{
		PC->SetIgnoreMoveInput(true);
		PC->SetIgnoreLookInput(true);
		PC->RotationInput = FRotator::ZeroRotator;
		LockedController = PC;
	}
	if (!Attacker->GetCapsuleComponent()->GetMoveIgnoreActors().Contains(Target))
	{
		Attacker->GetCapsuleComponent()->IgnoreActorWhenMoving(Target, true);
		bAttackerIgnoresVictim = true;
	}
	if (!Target->GetCapsuleComponent()->GetMoveIgnoreActors().Contains(Attacker))
	{
		Target->GetCapsuleComponent()->IgnoreActorWhenMoving(Attacker, true);
		bVictimIgnoresAttacker = true;
	}
	MeshFinalizedHandle = Mesh->RegisterOnBoneTransformsFinalizedDelegate(
		FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &UExecutionPlaybackComponent::UpdateExitMesh));
	SetComponentTickEnabled(true);
	return true;
}

bool UExecutionPlaybackComponent::AlignAttacker(float Time)
{
	ACharacter* Attacker = CastChecked<ACharacter>(GetOwner());
	FTransform Root;
	if (!SampleRoot(*Attacker, *ActiveSettings.AttackerMontage, Time, Root))
		return false;

	const float Alpha = ActiveSettings.AlignDuration > 0.f ? FMath::SmoothStep(0.f, ActiveSettings.AlignDuration, Time) : 1.f;
	FTransform Basis;
	Basis.Blend(StartBasis, AnchorBasis, Alpha);
	FVector Travel = Basis.TransformVector(Root.GetTranslation());
	Travel.Z = 0.;
	const float FacingFullAt = FMath::Max(ActiveSettings.AlignDuration + UE_KINDA_SMALL_NUMBER, FMath::Min(1.5f, ReleaseTime));
	const float Facing = FMath::SmoothStep(ActiveSettings.AlignDuration, FacingFullAt, Time);
	// The turn camera is attached to this capsule. Keep its normal heading while the
	// mesh below compensates for the pair's authored root rotation.
	const FQuat CapsuleRotation = HasExecutionCamera() ? OriginalAttacker.GetRotation()
		: Basis.GetRotation() * FQuat::Slerp(FQuat::Identity, Root.GetRotation(), Facing);
	FHitResult Hit;
	Attacker->SetActorLocationAndRotation(Basis.GetLocation() + Travel, CapsuleRotation, true, &Hit);
	if (Hit.bBlockingHit)
		return false;

	const FTransform Actor = Attacker->GetActorTransform();
	Attacker->GetMesh()->SetRelativeLocationAndRotation(
		Actor.InverseTransformPosition(Basis.TransformPosition(MeshRelative.GetLocation())),
		Actor.GetRotation().Inverse() * Basis.GetRotation() * MeshRelative.GetRotation());
	return true;
}

void UExecutionPlaybackComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	if (bAttackerPlaying)
	{
		UAnimInstance* Anim = AttackerAnim.Get();
		if (!Victim.IsValid() || !Anim)
			CancelExecution();
		else if (Anim->Montage_IsActive(ActiveSettings.AttackerMontage))
		{
			LastAttackerTime = Anim->Montage_GetPosition(ActiveSettings.AttackerMontage);
			if (!AlignAttacker(FMath::Min(LastAttackerTime, ReleaseTime)))
				CancelExecution();
			else if (LastAttackerTime >= ReleaseTime - UE_KINDA_SMALL_NUMBER)
				ReleaseAttacker(false);
		}
		else if (LastAttackerTime + DeltaTime * 2.f >= ReleaseTime)
		{
			if (AlignAttacker(ReleaseTime))
				ReleaseAttacker(false);
			else
				CancelExecution();
		}
		else
			CancelExecution();
	}
	if (bVictimPlaying && (!Victim.IsValid() || !VictimAnim.IsValid() ||
		!VictimAnim->Montage_IsActive(ActiveSettings.VictimMontage)))
	{
		// After release the victim can already be simulating physics. Still wait for
		// the montage to finish before the ability reports death and returns the camera.
		if (HasExecutionCamera() && bAttackerPlaying)
			CancelExecution();
		else if (!HasExecutionCamera() || !Victim.IsValid() || !VictimAnim.IsValid() ||
			!VictimAnim->GetInstanceForMontage(ActiveSettings.VictimMontage))
			ReleaseVictim(false);
	}
	if (!bAttackerPlaying && !bVictimPlaying)
	{
		RestorePairCollision(false);
		if (!bAttackerIgnoresVictim && !bVictimIgnoresAttacker && !MeshFinalizedHandle.IsValid())
			SetComponentTickEnabled(false);
	}
}

void UExecutionPlaybackComponent::ReleaseAttacker(bool bInterrupted)
{
	if (!bAttackerPlaying)
		return;
	bAttackerPlaying = false;
	ACharacter* Attacker = CastChecked<ACharacter>(GetOwner());
	if (bInterrupted)
	{
		FVector Location = OriginalAttacker.GetLocation();
		FRotator Facing = OriginalAttacker.Rotator();
		if (GetWorld()->FindTeleportSpot(Attacker, Location, Facing))
			Attacker->SetActorLocationAndRotation(Location, Facing, false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (auto* Anim = AttackerAnim.Get())
	{
		const float BlendTime = bInterrupted ? 0.10f : ActiveSettings.AttackerMontage->GetDefaultBlendOutTime();
		Anim->Montage_Stop(BlendTime, ActiveSettings.AttackerMontage);
	}
	AttackerMovement.Restore(*Attacker);
	if (auto* PC = LockedController.Get())
	{
		PC->SetIgnoreMoveInput(false);
		PC->SetIgnoreLookInput(false);
	}
	LockedController.Reset();
	if (auto* Boom = Attacker->FindComponentByClass<USpringArmComponent>(); Boom && Boom->IsRegistered())
		Boom->TickComponent(0.f, LEVELTICK_All, nullptr);
	if (!HasExecutionCamera())
		CameraReleaseTime = bHasShot ? GetWorld()->GetTimeSeconds() : -1.;
	UpdateExitMesh();
}

void UExecutionPlaybackComponent::ReleaseVictim(bool bInterrupted)
{
	if (!bVictimPlaying)
		return;
	bVictimPlaying = false;
	if (UAnimInstance* Anim = VictimAnim.Get(); Anim && bInterrupted)
		Anim->Montage_Stop(0.1f, ActiveSettings.VictimMontage);
	if (ACharacter* Target = Victim.Get(); Target && !Target->GetMesh()->IsSimulatingPhysics())
		VictimMovement.Restore(*Target);
}

void UExecutionPlaybackComponent::RestorePairCollision(bool bForce)
{
	ACharacter* Attacker = CastChecked<ACharacter>(GetOwner());
	if (ACharacter* Target = Victim.Get())
	{
		UCapsuleComponent* A = Attacker->GetCapsuleComponent();
		UCapsuleComponent* V = Target->GetCapsuleComponent();
		if (!bForce && (bAttackerIgnoresVictim || bVictimIgnoresAttacker) &&
			V->OverlapComponent(A->GetComponentLocation(), A->GetComponentQuat(), A->GetCollisionShape()))
			return;
		if (bAttackerIgnoresVictim)
			A->IgnoreActorWhenMoving(Target, false);
		if (bVictimIgnoresAttacker)
			V->IgnoreActorWhenMoving(Attacker, false);
	}
	bAttackerIgnoresVictim = false;
	bVictimIgnoresAttacker = false;
}

void UExecutionPlaybackComponent::UpdateExitMesh()
{
	if (bAttackerPlaying || !MeshFinalizedHandle.IsValid())
		return;
	ACharacter* Attacker = CastChecked<ACharacter>(GetOwner());
	USkeletalMeshComponent* Mesh = Attacker->GetMesh();
	const UAnimInstance* Anim = AttackerAnim.Get();
	const auto& Bones = Mesh->GetBoneSpaceTransforms();
	if (Anim && Anim->GetInstanceForMontage(ActiveSettings.AttackerMontage) &&
		Mesh->GetSkeletalMeshAsset() && !Bones.IsEmpty())
	{
		const FTransform& Rest = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton().GetRefBonePose()[0];
		const FQuat Root = Bones[0].GetRotation() * Rest.GetRotation().Inverse();
		const FQuat Rotation = MeshRelative.GetRotation() * FRotator(0., Root.Rotator().Yaw, 0.).Quaternion().Inverse();
		FVector Offset = Rotation.RotateVector((Bones[0].GetTranslation() - Rest.GetTranslation()) * MeshRelative.GetScale3D());
		Offset.Z = 0.;
		Mesh->SetRelativeLocationAndRotation(MeshRelative.GetLocation() - Offset, Rotation);
		return;
	}
	Mesh->SetRelativeLocationAndRotation(MeshRelative.GetLocation(), MeshRelative.GetRotation());
	Mesh->UnregisterOnBoneTransformsFinalizedDelegate(MeshFinalizedHandle);
	MeshFinalizedHandle.Reset();
}

void UExecutionPlaybackComponent::CancelExecution()
{
	ReleaseAttacker(true);
	ReleaseVictim(true);
	RestorePairCollision(false);
	EndExecutionCamera();
}

void UExecutionPlaybackComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ACharacter* Attacker = Cast<ACharacter>(GetOwner()))
	{
		CancelExecution();
		RestorePairCollision(true);
		if (MeshFinalizedHandle.IsValid())
			Attacker->GetMesh()->UnregisterOnBoneTransformsFinalizedDelegate(MeshFinalizedHandle);
	}
	Super::EndPlay(EndPlayReason);
}

bool UExecutionPlaybackComponent::BeginExecutionCamera(ACharacter* Target)
{
	if (!IsValid(Target) || Target == GetOwner() || IsPlayingExecution() || HasExecutionCamera() ||
		!OpenGroundPlayback.AttackerMontage || !OpenGroundPlayback.VictimMontage)
		return false;

	Victim = Target;
	CameraStartTime = GetWorld()->GetTimeSeconds();
	CameraReleaseTime = -1.;
	bCameraReady = false;
	bHasShot = false;
	return true;
}

void UExecutionPlaybackComponent::EndExecutionCamera()
{
	if (HasExecutionCamera())
	{
		CameraStartTime = -1.;
		bCameraReady = false;
		CameraReleaseTime = bHasShot ? GetWorld()->GetTimeSeconds() : -1.;
	}
}

bool UExecutionPlaybackComponent::IsCameraReturning() const
{
	return CameraReleaseTime >= 0. && GetWorld()->GetTimeSeconds() - CameraReleaseTime < CameraBlendDuration;
}

void UExecutionPlaybackComponent::ModifyCamera(FMinimalViewInfo& View, const FVector* AttackCameraOffset)
{
	const ACharacter* Attacker = CastChecked<ACharacter>(GetOwner());
	// A party member can be the local view target without being the possessed pawn.
	const bool bPreFramed = HasExecutionCamera();
	if (!bPreFramed && CameraReleaseTime < 0. && (!Attacker->IsPlayerControlled() || !Attacker->IsLocallyControlled()))
		return;

	const ACharacter* Target = Victim.Get();
	const UAnimInstance* Anim = AttackerAnim.Get();
	const FVector GameplayEye = View.Location;
	if (Target && (bPreFramed || (bAttackerPlaying && Anim)))
	{
		// In turn combat the camera leads the montage. Impact times always belong to the montage.
		const float MontageTime = bAttackerPlaying && Anim ? Anim->Montage_GetPosition(ActiveSettings.AttackerMontage) : 0.f;
		const float Time = bPreFramed ? static_cast<float>(GetWorld()->GetTimeSeconds() - CameraStartTime) : MontageTime;
		float Weight = FMath::SmoothStep(0.f, CameraLeadDuration, Time);
		if (!bPreFramed)
		{
			const float BlendOutAt = ActiveSettings.CameraBlendOutAt >= 0.f ? ActiveSettings.CameraBlendOutAt
				: FMath::Max(0.f, ReleaseTime - CameraBlendDuration);
			Weight *= 1.f - FMath::SmoothStep(BlendOutAt, BlendOutAt + CameraBlendDuration, Time);
		}
		if (Weight <= UE_KINDA_SMALL_NUMBER)
		{
			bHasShot = false;
			return;
		}
		const FName Chest(TEXT("spine_03"));
		const FVector Focus = (Attacker->GetMesh()->GetSocketLocation(Chest) + Target->GetMesh()->GetSocketLocation(Chest)) * 0.5;
		// The original close-up is 255 cm out and 42 cm high. Scale with the configured
		// attack view and keep its azimuth rather than adding the standalone orbit.
		const FVector CloseOffset = AttackCameraOffset
			? *AttackCameraOffset * FVector(255. / 350., 255. / 350., 42. / 40.)
			: FRotator(0., View.Rotation.Yaw + 24., 0.).RotateVector(FVector(-255., 0., 42.));
		View.Location = FMath::Lerp(GameplayEye, Focus + CloseOffset, Weight);
		float Kick = 0.f;
		for (int32 Index = 0; bAttackerPlaying && Index < ActiveSettings.CameraImpactTimes.Num(); ++Index)
			Kick += ImpactPulse(MontageTime - ActiveSettings.CameraImpactTimes[Index]) * (Index == 0 ? 1.f : 1.3f);
		FHitResult Hit;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(ExecutionCamera), false, Attacker);
		Query.AddIgnoredActor(Target);
		if (GetWorld()->SweepSingleByChannel(Hit, Focus, View.Location, FQuat::Identity, ECC_Camera,
			FCollisionShape::MakeSphere(10.f), Query))
			View.Location = Hit.bStartPenetrating ? GameplayEye : Hit.Location;
		FRotator Aim = (Focus - View.Location).Rotation();
		Aim.Pitch += 1.1f * Kick;
		View.Rotation = FQuat::Slerp(View.Rotation.Quaternion(), Aim.Quaternion(), Weight).Rotator();
		View.FOV -= 8.f * Weight;
		LastShot = View;
		bHasShot = true;
		bCameraReady = bPreFramed && Time >= CameraLeadDuration;
		return;
	}
	if (CameraReleaseTime < 0.)
		return;
	const float Elapsed = static_cast<float>(GetWorld()->GetTimeSeconds() - CameraReleaseTime);
	if (Elapsed >= CameraBlendDuration)
	{
		CameraReleaseTime = -1.;
		return;
	}
	const float Alpha = FMath::SmoothStep(0.f, CameraBlendDuration, Elapsed);
	View.Location = FMath::Lerp(LastShot.Location, GameplayEye, Alpha);
	View.Rotation = FQuat::Slerp(LastShot.Rotation.Quaternion(), View.Rotation.Quaternion(), Alpha).Rotator();
	View.FOV = FMath::Lerp(LastShot.FOV, View.FOV, Alpha);
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(ExecutionCameraExit), false, Attacker);
	Query.AddIgnoredActor(Target);
	if (GetWorld()->SweepSingleByChannel(Hit, GameplayEye, View.Location, FQuat::Identity, ECC_Camera,
		FCollisionShape::MakeSphere(10.f), Query))
		View.Location = Hit.bStartPenetrating ? GameplayEye : Hit.Location;
}
