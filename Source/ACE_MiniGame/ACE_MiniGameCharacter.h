// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "ACE_MiniGameCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UExecutionPlaybackComponent;
class APlayerStart;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A simple player-controllable third person character
 *  Implements a controllable orbiting camera
 */
UCLASS(abstract)
class AACE_MiniGameCharacter : public ACharacter
{
	GENERATED_BODY()

	/** Camera boom positioning the camera behind the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Execution", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UExecutionPlaybackComponent> ExecutionPlayback;

	/** Follow camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;
	
protected:

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MouseLookAction;

	/** Sleep Input Action */
	UPROPERTY(EditDefaultsOnly, Category="Input")
	TObjectPtr<UInputAction> SleepAction;

	UPROPERTY(EditDefaultsOnly, Category="Input")
	TObjectPtr<UInputAction> InteractionAction;

	/** Extra distance along the current camera boom when entering a battle. */
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Entry", meta = (ClampMin = "0.0", Units = "cm"))
	float CombatEntryPullback = 500.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Entry", meta = (ClampMin = "0.1", Units = "s"))
	float CombatEntryDuration = 2.0f;

public:

	/** Constructor */
	AACE_MiniGameCharacter();

	bool BeginScreenTransition(APlayerController& Player);
	void EndScreenTransition();
	bool WakeAtPlayerStart(const APlayerStart& Start);
	void UpdateCombatEntry(float Progress);
	float GetCombatEntryDuration() const { return CombatEntryDuration; }

	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;	

protected:

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Initialize input action bindings */
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

protected:

	/** Called for movement input */
	void Move(const FInputActionValue& Value);

	/** Called for looking input */
	void Look(const FInputActionValue& Value);

public:

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles look inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLook(float Yaw, float Pitch);

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

public:

	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }

private:
	struct FTransitionState
	{
		TWeakObjectPtr<APlayerController> Controller;
		float ArmLength;
		EMovementMode MovementMode;
		uint8 CustomMovementMode;
		bool bInputEnabled;
	};

	TOptional<FTransitionState> Transition;

	void SleepAtNearestBed();
	void InteractWithNearestActor();
};

