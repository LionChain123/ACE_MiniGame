// Copyright Epic Games, Inc. All Rights Reserved.

#include "ACE_MiniGameCharacter.h"
#include "ExecutionPlaybackComponent.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "UObject/ConstructorHelpers.h"
#include "ACE_MiniGame.h"
#include "BedActor.h"
#include "ProximityInteractionActor.h"

AACE_MiniGameCharacter::AACE_MiniGameCharacter()
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
		
	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

	// Note: For faster iteration times these variables, and many more, can be tweaked in the Character Blueprint
	// instead of recompiling to adjust them
	GetCharacterMovement()->JumpZVelocity = 500.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	ExecutionPlayback = CreateDefaultSubobject<UExecutionPlaybackComponent>(TEXT("ExecutionPlayback"));

	static const ConstructorHelpers::FObjectFinder<UInputAction> DefaultSleepAction(TEXT("/Game/Input/Actions/IA_Sleep.IA_Sleep"));
	SleepAction = DefaultSleepAction.Object;

	static const ConstructorHelpers::FObjectFinder<UInputAction> DefaultInteractionAction(
		TEXT("/Game/Input/Actions/IA_Interaction.IA_Interaction"));
	InteractionAction = DefaultInteractionAction.Object;

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named ThirdPersonCharacter (to avoid direct content references in C++)
}

bool AACE_MiniGameCharacter::BeginScreenTransition(APlayerController& Player)
{
	if (Transition || GetController() != &Player)
	{
		return false;
	}

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	FTransitionState& Saved = Transition.Emplace();
	Saved.Controller = &Player;
	Saved.ArmLength = CameraBoom->TargetArmLength;
	Saved.MovementMode = Movement->MovementMode;
	Saved.CustomMovementMode = Movement->CustomMovementMode;
	Saved.bInputEnabled = InputEnabled();

	DisableInput(&Player);
	Player.SetIgnoreMoveInput(true);
	Player.SetIgnoreLookInput(true);
	Player.RotationInput = FRotator::ZeroRotator;
	StopJumping();
	ConsumeMovementInputVector();
	Movement->StopMovementImmediately();
	Movement->DisableMovement();
	return true;
}

void AACE_MiniGameCharacter::UpdateCombatEntry(float Progress)
{
	if (Transition)
	{
		// Only extend the boom. The existing spring arm still resolves camera collisions.
		CameraBoom->TargetArmLength = Transition->ArmLength + CombatEntryPullback * Progress;
	}
}

bool AACE_MiniGameCharacter::WakeAtPlayerStart(const APlayerStart& Start)
{
	APlayerController* Player = Transition ? Transition->Controller.Get() : nullptr;
	if (!Player || Player->GetPawn() != this || Start.GetWorld() != GetWorld())
	{
		return false;
	}

	// Match GameMode's spawn convention: upright capsule, camera facing the start rotation.
	FRotator ViewRotation = Start.GetActorRotation();
	ViewRotation.Roll = 0.0f;
	if (!TeleportTo(Start.GetActorLocation(), FRotator(0.0f, ViewRotation.Yaw, 0.0f)))
	{
		return false;
	}
	Player->SetControlRotation(ViewRotation);
	// Settle onto the floor during the blackout, with input still locked.
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->SetDefaultMovementMode();
	return true;
}

void AACE_MiniGameCharacter::EndScreenTransition()
{
	if (!Transition)
	{
		return;
	}

	CameraBoom->TargetArmLength = Transition->ArmLength;
	if (GetCharacterMovement()->MovementMode == MOVE_None)
	{
		GetCharacterMovement()->SetMovementMode(Transition->MovementMode, Transition->CustomMovementMode);
	}
	if (APlayerController* Player = Transition->Controller.Get())
	{
		Player->SetIgnoreMoveInput(false);
		Player->SetIgnoreLookInput(false);
	}
	if (Transition->bInputEnabled)
	{
		EnableInput(nullptr);
	}
	Transition.Reset();
}

void AACE_MiniGameCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	EndScreenTransition();
	Super::EndPlay(EndPlayReason);
}

void AACE_MiniGameCharacter::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	Super::CalcCamera(DeltaTime, OutResult);
	if (ExecutionPlayback)
		ExecutionPlayback->ModifyCamera(OutResult);
}

void AACE_MiniGameCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {
		
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AACE_MiniGameCharacter::Move);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AACE_MiniGameCharacter::Look);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AACE_MiniGameCharacter::Look);

		if (SleepAction)
		{
			EnhancedInputComponent->BindAction(SleepAction, ETriggerEvent::Started, this, &AACE_MiniGameCharacter::SleepAtNearestBed);
		}
		if (InteractionAction)
		{
			EnhancedInputComponent->BindAction(InteractionAction, ETriggerEvent::Started,
				this, &AACE_MiniGameCharacter::InteractWithNearestActor);
		}
	}
	else
	{
		UE_LOG(LogACE_MiniGame, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void AACE_MiniGameCharacter::SleepAtNearestBed()
{
	TArray<AActor*> OverlappingBeds;
	GetOverlappingActors(OverlappingBeds, ABedActor::StaticClass());

	ABedActor* ClosestBed = nullptr;
	double ClosestDistanceSquared = TNumericLimits<double>::Max();
	for (AActor* Actor : OverlappingBeds)
	{
		ABedActor* Bed = CastChecked<ABedActor>(Actor);
		if (!Bed->CanSleep(this))
		{
			continue;
		}

		const double DistanceSquared = FVector::DistSquared(GetActorLocation(), Bed->GetActorLocation());
		if (DistanceSquared < ClosestDistanceSquared)
		{
			ClosestBed = Bed;
			ClosestDistanceSquared = DistanceSquared;
		}
	}

	if (ClosestBed)
	{
		ClosestBed->TrySleep(this);
	}
}

void AACE_MiniGameCharacter::InteractWithNearestActor()
{
	if (Transition)
	{
		return;
	}
	TArray<AActor*> OverlappingActors;
	GetOverlappingActors(OverlappingActors, AProximityInteractionActor::StaticClass());

	AProximityInteractionActor* ClosestActor = nullptr;
	double ClosestDistanceSquared = TNumericLimits<double>::Max();
	for (AActor* Actor : OverlappingActors)
	{
		AProximityInteractionActor* Interactable = CastChecked<AProximityInteractionActor>(Actor);
		if (!Interactable->IsInInteractionRange(this))
		{
			continue;
		}

		const double DistanceSquared = FVector::DistSquared(GetActorLocation(), Interactable->GetActorLocation());
		if (DistanceSquared < ClosestDistanceSquared)
		{
			ClosestActor = Interactable;
			ClosestDistanceSquared = DistanceSquared;
		}
	}

	if (ClosestActor)
	{
		ClosestActor->Interact(*this);
	}
}

void AACE_MiniGameCharacter::Move(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D MovementVector = Value.Get<FVector2D>();

	// route the input
	DoMove(MovementVector.X, MovementVector.Y);
}

void AACE_MiniGameCharacter::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// route the input
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void AACE_MiniGameCharacter::DoMove(float Right, float Forward)
{
	if (GetController() != nullptr)
	{
		// find out which way is forward
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		// get forward vector
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

		// get right vector 
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// add movement 
		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void AACE_MiniGameCharacter::DoLook(float Yaw, float Pitch)
{
	if (GetController() != nullptr)
	{
		// add yaw and pitch input to controller
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AACE_MiniGameCharacter::DoJumpStart()
{
	if (!Transition)
	{
		Jump();
	}
}

void AACE_MiniGameCharacter::DoJumpEnd()
{
	// signal the character to stop jumping
	StopJumping();
}
