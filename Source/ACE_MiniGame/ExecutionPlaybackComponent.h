#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraTypes.h"
#include "Components/ActorComponent.h"
#include "ExecutionPlaybackComponent.generated.h"

class ACharacter;
class APlayerController;
class UAnimInstance;
class UAnimMontage;

USTRUCT(BlueprintType)
struct FExecutionPlaybackSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution")
	TObjectPtr<UAnimMontage> AttackerMontage = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution")
	TObjectPtr<UAnimMontage> VictimMontage = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution")
	FTransform AttackerRelativeToVictim = FTransform::Identity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution", meta = (ClampMin = "0.0"))
	float AlignDuration = 0.22f;

	/** Montage times in seconds. A negative blend-out time uses the release notify minus the blend duration. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution")
	float CameraBlendOutAt = -1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Execution")
	TArray<float> CameraImpactTimes;
};

/** Plays a supplied pair on the current world. The caller chooses the target and animation. */
UCLASS(ClassGroup = (Animation), meta = (BlueprintSpawnableComponent))
class ACE_MINIGAME_API UExecutionPlaybackComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UExecutionPlaybackComponent();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Execution")
	FExecutionPlaybackSettings OpenGroundPlayback;

	UFUNCTION(BlueprintCallable, Category = "Execution")
	bool PlayExecution(ACharacter* Target, const FExecutionPlaybackSettings& Settings);

	UFUNCTION(BlueprintCallable, Category = "Execution")
	void CancelExecution();

	/** Optional lead-in for turn combat. The paired montages start only after a full camera frame. */
	bool BeginExecutionCamera(ACharacter* Target);
	bool HasExecutionCamera() const { return CameraStartTime >= 0.; }
	bool IsCameraReady() const { return bCameraReady; }
	bool IsCameraReturning() const;
	bool IsPlayingExecution() const { return bAttackerPlaying || bVictimPlaying; }
	void EndExecutionCamera();
	void ModifyCamera(FMinimalViewInfo& View, const FVector* AttackCameraOffset = nullptr);

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FMovementLock
	{
		uint8 Mode = 0;
		uint8 CustomMode = 0;
		void Lock(ACharacter& Character);
		void Restore(ACharacter& Character) const;
	};

	bool AlignAttacker(float Time);
	void ReleaseAttacker(bool bInterrupted);
	void ReleaseVictim(bool bInterrupted);
	void RestorePairCollision(bool bForce);
	void UpdateExitMesh();

	UPROPERTY(Transient)
	FExecutionPlaybackSettings ActiveSettings;
	TWeakObjectPtr<ACharacter> Victim;
	TWeakObjectPtr<APlayerController> LockedController;
	TWeakObjectPtr<UAnimInstance> AttackerAnim;
	TWeakObjectPtr<UAnimInstance> VictimAnim;
	FMovementLock AttackerMovement;
	FMovementLock VictimMovement;
	FTransform OriginalAttacker;
	FTransform StartBasis;
	FTransform AnchorBasis;
	FTransform MeshRelative;
	FDelegateHandle MeshFinalizedHandle;
	bool bAttackerPlaying = false;
	bool bVictimPlaying = false;
	bool bAttackerIgnoresVictim = false;
	bool bVictimIgnoresAttacker = false;
	float ReleaseTime = 0.f;
	float LastAttackerTime = 0.f;
	double CameraStartTime = -1.;
	double CameraReleaseTime = -1.;
	bool bCameraReady = false;
	bool bHasShot = false;
	FMinimalViewInfo LastShot;
};
