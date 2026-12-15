#include "TurnBasedCombatPlayerController.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemGlobals.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Camera/CameraTypes.h"
#include "CombatCharacter.h"
#include "Components/InputComponent.h"
#include "DayGameInstance.h"
#include "Engine/EngineTypes.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/SpringArmComponent.h"
#include "Gameplay/CombatAttributeSet.h"
#include "Gameplay/TurnManagerComponent.h"
#include "InputCoreTypes.h"
#include "TimerManager.h"
#include "TurnBasedCombatGameMode.h"
#include "UI/AdventureMenu.h"
#include "UI/TurnCombatMenu.h"
#include "UI/TurnCombatMenuComponent.h"

namespace
{
	constexpr float BattleIntroDuration = 1.0f;
	constexpr double BattleIntroPullback = 100.0;
	constexpr float CombatMenuOrbitDuration = 0.5f;
	constexpr double CombatMenuCameraRightOffset = 60.0;
	constexpr float SkillCameraDuration = 0.5f;
	constexpr float SkillCameraPullback = 150.0f;
}

void ATurnBasedCombatPlayerController::BeginPlay()
{
	Super::BeginPlay();
	AdventureMenu = UAdventureMenu::Install(*this, true);
}

void ATurnBasedCombatPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AdventureMenu)
	{
		AdventureMenu->Uninstall();
		AdventureMenu = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

bool ATurnBasedCombatPlayerController::IsAdventureMenuOpen() const
{
	return AdventureMenu && AdventureMenu->IsOpen();
}

void ATurnBasedCombatPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this,
		&ATurnBasedCombatPlayerController::ConfirmTargetUnderCursor).bConsumeInput = false;
	InputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this,
		&ATurnBasedCombatPlayerController::CancelCombatInput).bConsumeInput = false;
}

void ATurnBasedCombatPlayerController::PlayerTick(float DeltaSeconds)
{
	Super::PlayerTick(DeltaSeconds);
	UpdateCombatMenuOrbit(DeltaSeconds);
}

bool ATurnBasedCombatPlayerController::BeginTargetSelection(ETurnCombatTargetTeam TargetTeam)
{
	const ATurnBasedCombatGameMode* Mode = GetWorld()->GetAuthGameMode<ATurnBasedCombatGameMode>();
	AActor* CurrentCombatant = Mode ? Mode->GetCurrentPlayerCombatant() : nullptr;
	if (IsAdventureMenuOpen() || !IsLocalController() || !Mode || !Mode->CanAcceptPlayerAction(CurrentCombatant))
	{
		return false;
	}

	SelectingCombatant = CurrentCombatant;
	AllowedTargetTeam = TargetTeam;
	PendingAttack.Reset();
	ResetCombatMenuOrbit();
	SwitchToMainCamera();
	OnTargetSelectionChanged.Broadcast();
	return true;
}

bool ATurnBasedCombatPlayerController::BeginAttackSelection(AActor* Combatant, ETurnCombatAttackType AttackType)
{
	const ATurnBasedCombatGameMode* Mode = GetWorld()->GetAuthGameMode<ATurnBasedCombatGameMode>();
	if (!Mode || !Mode->CanAcceptPlayerAction(Combatant))
	{
		return false;
	}
	if (!UAttackGameplayAbility::CanAffordPlayerAttack(Combatant, AttackType))
	{
		NotifyInsufficientMana();
		return false;
	}
	if (!BeginTargetSelection(ETurnCombatTargetTeam::Enemy))
	{
		return false;
	}

	PendingAttack = AttackType;
	return true;
}

void ATurnBasedCombatPlayerController::CancelTargetSelection()
{
	PendingAttack.Reset();
	if (!SelectingCombatant.IsExplicitlyNull())
	{
		SelectingCombatant.Reset();
		ShowTurnCamera();
		OnTargetSelectionChanged.Broadcast();
		OnTargetSelectionCanceled.Broadcast();
	}
}

void ATurnBasedCombatPlayerController::CancelCombatInput()
{
	if (IsAdventureMenuOpen())
	{
		return;
	}
	if (!SelectingCombatant.IsExplicitlyNull())
	{
		CancelTargetSelection();
		return;
	}

	if (UTurnCombatMenuComponent* Component = CombatMenuOrbit ? CombatMenuOrbit->Menu.Get() : nullptr)
	{
		if (UTurnCombatMenu* Menu = Cast<UTurnCombatMenu>(Component->GetUserWidgetObject()))
		{
			Menu->ReturnToMainMenu();
		}
	}
}

bool ATurnBasedCombatPlayerController::IsSelectingTarget() const
{
	const ATurnBasedCombatGameMode* Mode = GetWorld()->GetAuthGameMode<ATurnBasedCombatGameMode>();
	return Mode && Mode->CanAcceptPlayerAction(SelectingCombatant.Get());
}

bool ATurnBasedCombatPlayerController::IsSelectingEnemyTarget() const
{
	return AllowedTargetTeam == ETurnCombatTargetTeam::Enemy && IsSelectingTarget();
}

void ATurnBasedCombatPlayerController::NotifyResourceFull()
{
	OnResourceFull.Broadcast();
}

void ATurnBasedCombatPlayerController::NotifyInsufficientMana()
{
	OnInsufficientMana.Broadcast();
}

bool ATurnBasedCombatPlayerController::CanSelectTarget(const AActor* Target) const
{
	if (IsAdventureMenuOpen() || !IsValid(Target) || !IsSelectingTarget())
	{
		return false;
	}

	const UTurnManagerComponent& Manager = GetWorld()->GetAuthGameMode<ATurnBasedCombatGameMode>()->GetTurnManager();
	return (AllowedTargetTeam != ETurnCombatTargetTeam::Enemy && Manager.IsParticipantOnTeam(Target, ETurnTeam::Player))
		|| (AllowedTargetTeam != ETurnCombatTargetTeam::Ally && Manager.IsParticipantOnTeam(Target, ETurnTeam::Enemy));
}

AActor* ATurnBasedCombatPlayerController::GetSelectableTargetUnderCursor() const
{
	if (IsAdventureMenuOpen() || !IsSelectingTarget())
	{
		return nullptr;
	}

	const TArray<TEnumAsByte<EObjectTypeQuery>> ObjectTypes = {
		UEngineTypes::ConvertToObjectType(ECC_Pawn), UEngineTypes::ConvertToObjectType(ECC_WorldStatic)
	};
	FHitResult Hit;
	if (GetHitResultUnderCursorForObjects(ObjectTypes, false, Hit) && CanSelectTarget(Hit.GetActor()))
	{
		return Hit.GetActor();
	}
	return nullptr;
}

bool ATurnBasedCombatPlayerController::ConfirmTarget(AActor* Target)
{
	if (!CanSelectTarget(Target))
	{
		return false;
	}

	AActor* ActingCombatant = SelectingCombatant.Get();
	const TOptional<ETurnCombatAttackType> Attack = PendingAttack;
	PendingAttack.Reset();
	SelectingCombatant.Reset();
	OnTargetSelectionChanged.Broadcast();
	if (Attack.IsSet())
	{
		FGameplayEventData Event;
		Event.EventTag = UAttackGameplayAbility::GetAttackEventTag(Attack.GetValue());
		Event.Instigator = ActingCombatant;
		Event.Target = Target;
		UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(ActingCombatant, Event.EventTag, Event);
	}
	// An accepted attack keeps the selection overview. A rejected one needs its menu back.
	const auto* Mode = GetWorld()->GetAuthGameMode<ATurnBasedCombatGameMode>();
	if (!Attack.IsSet() || (Mode && Mode->CanAcceptPlayerAction(ActingCombatant)))
	{
		ShowTurnCamera();
	}
	OnTargetSelected.Broadcast(ActingCombatant, Target);
	return true;
}

void ATurnBasedCombatPlayerController::ConfirmTargetUnderCursor()
{
	if (AActor* Target = GetSelectableTargetUnderCursor())
	{
		ConfirmTarget(Target);
	}
}

void ATurnBasedCombatPlayerController::SetMainCameraClass(TSubclassOf<ACameraActor> CameraClass)
{
	MainCameraClass = CameraClass;
	MainCamera.Reset();
}

bool ATurnBasedCombatPlayerController::PlayBattleIntro()
{
	if (!SwitchToMainCamera())
	{
		return false;
	}

	// Hold the opening frame until the incoming level is visible. Direct PIE starts have no fade.
	const auto* Instance = GetGameInstance<UDayGameInstance>();
	const float HoldDuration = Instance ? Instance->GetLevelFadeInDuration() : 0.0f;
	GetWorldTimerManager().SetTimer(BattleIntroTimer, this, &ATurnBasedCombatPlayerController::FinishBattleIntro,
		HoldDuration + BattleIntroDuration, false);
	SetViewTarget(this);
	return true;
}

bool ATurnBasedCombatPlayerController::IsBattleIntroPlaying() const
{
	return GetWorldTimerManager().IsTimerActive(BattleIntroTimer);
}

void ATurnBasedCombatPlayerController::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	if (const ACameraActor* Camera = MainCamera.Get(); Camera && IsBattleIntroPlaying())
	{
		Camera->GetCameraComponent()->GetCameraView(DeltaTime, OutResult);
		const float Elapsed = BattleIntroDuration - GetWorldTimerManager().GetTimerRemaining(BattleIntroTimer);
		const float Progress = FMath::SmoothStep(0.0f, BattleIntroDuration, Elapsed);
		OutResult.Location -= OutResult.Rotation.Vector() * (BattleIntroPullback * (1.0f - Progress));
		return;
	}
	Super::CalcCamera(DeltaTime, OutResult);
}

void ATurnBasedCombatPlayerController::FinishBattleIntro()
{
	GetWorldTimerManager().ClearTimer(BattleIntroTimer);
	SwitchToMainCamera();
	ShowTurnCamera();
}

void ATurnBasedCombatPlayerController::ShowTurnCamera()
{
	if (IsBattleIntroPlaying())
	{
		return;
	}
	const ATurnBasedCombatGameMode* Mode = GetWorld()->GetAuthGameMode<ATurnBasedCombatGameMode>();
	if (Mode && !SwitchToCharacterCamera(Mode->GetCurrentPlayerCombatant()))
	{
		SwitchToMainCamera();
	}
}

bool ATurnBasedCombatPlayerController::IsCameraBlending() const
{
	return PlayerCameraManager && PlayerCameraManager->PendingViewTarget.Target != nullptr;
}

void ATurnBasedCombatPlayerController::InitializeCombatantUI(UTurnManagerComponent& TurnManager)
{
	for (const FTurnParticipant& Participant : TurnManager.GetActiveParticipants())
	{
		AActor* Combatant = Participant.Actor.Get();
		if (!Combatant)
		{
			continue;
		}
		for (UTurnCombatMenuComponent* Component : TInlineComponentArray<UTurnCombatMenuComponent*>(Combatant))
		{
			if (const UUserWidget* Widget = Component->GetUserWidgetObject())
			{
				CombatantWidgets.FindOrAdd(Combatant).Add({
					Component, Widget->GetVisibility(), Component->GetCollisionEnabled(), Component->IsVisible()
				});
			}
		}
		SetCombatantUIVisible(Combatant, false);
	}

	TurnManager.OnActionStarted.AddUObject(this, &ATurnBasedCombatPlayerController::RefreshCombatantUI);
	TurnManager.OnBattleFinished.AddUObject(this, &ATurnBasedCombatPlayerController::RefreshCombatantUI);
	RefreshCombatantUI();
}

bool ATurnBasedCombatPlayerController::CanShowCombatantUI(const AActor* Combatant) const
{
	if (!IsLocalController() || !IsValid(Combatant) || !PlayerCameraManager || IsCameraBlending()
		|| PlayerCameraManager->ViewTarget.Target != Combatant || IsBattleIntroPlaying() || SelectingCombatant.IsValid())
	{
		return false;
	}

	const ATurnBasedCombatGameMode* Mode = GetWorld()->GetAuthGameMode<ATurnBasedCombatGameMode>();
	if (!Mode || !Mode->CanAcceptPlayerAction(Combatant))
	{
		return false;
	}

	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Combatant);
	if (!ASC)
	{
		return true;
	}

	static const FGameplayAttribute Health = UCombatAttributeSet::GetHealthAttribute();
	return (!ASC->HasAttributeSetForAttribute(Health) || ASC->GetNumericAttribute(Health) > 0.0f)
		&& !ASC->GetActivatableAbilities().ContainsByPredicate([](const FGameplayAbilitySpec& Spec) { return Spec.IsActive(); });
}

void ATurnBasedCombatPlayerController::SetCombatMenuSecondaryPage(UTurnCombatMenuComponent* Menu, bool bSecondaryPage)
{
	if (!IsValid(Menu))
	{
		return;
	}
	if (CombatMenuOrbit && CombatMenuOrbit->Menu.Get() == Menu)
	{
		CombatMenuOrbit->bSecondaryPage = bSecondaryPage;
		return;
	}
	ACombatCharacter* Combatant = Cast<ACombatCharacter>(Menu->GetOwner());
	if (!bSecondaryPage || !CanShowCombatantUI(Combatant))
	{
		return;
	}

	ResetCombatMenuOrbit();
	USpringArmComponent* Boom = Combatant->GetCameraBoom();
	FCombatMenuOrbit& Orbit = CombatMenuOrbit.Emplace();
	Orbit.Menu = Menu;
	Orbit.CameraBoom = Boom;
	Orbit.OriginalBoomRotation = Boom->GetRelativeRotation();
	Orbit.OriginalSocketOffset = Boom->SocketOffset;
	Orbit.InitialAim = (Combatant->GetActorQuat().Inverse() * Boom->GetTargetRotation().Quaternion()).Rotator();
	Orbit.bUsedPawnControlRotation = Boom->bUsePawnControlRotation;
	Orbit.bUsedAbsoluteRotation = Boom->IsUsingAbsoluteRotation();
	Orbit.bHadRotationLag = Boom->bEnableCameraRotationLag;

	Boom->bUsePawnControlRotation = false;
	Boom->SetUsingAbsoluteRotation(true);
	Boom->bEnableCameraRotationLag = false;
	UpdateCombatMenuOrbit(0.0f);
}

bool ATurnBasedCombatPlayerController::BeginSkillCamera(const AActor* Combatant, FOnSkillCameraReady OnReady)
{
	USpringArmComponent* Boom = CombatMenuOrbit ? CombatMenuOrbit->CameraBoom.Get() : nullptr;
	if (!Boom || Boom->GetOwner() != Combatant || CombatMenuOrbit->Skill)
	{
		return false;
	}

	FSkillCamera& Skill = CombatMenuOrbit->Skill.Emplace();
	Skill.OriginalArmLength = Boom->TargetArmLength;
	Skill.OnReady = MoveTemp(OnReady);
	return true;
}

void ATurnBasedCombatPlayerController::UpdateCombatMenuOrbit(float DeltaSeconds)
{
	if (!CombatMenuOrbit)
	{
		return;
	}
	FCombatMenuOrbit& Orbit = CombatMenuOrbit.GetValue();
	UTurnCombatMenuComponent* Menu = Orbit.Menu.Get();
	USpringArmComponent* Boom = Orbit.CameraBoom.Get();
	if (!Menu || !Boom || !IsValid(Boom->GetOwner()))
	{
		ResetCombatMenuOrbit();
		return;
	}

	const bool bShowFront = Orbit.bSecondaryPage || Orbit.Skill.IsSet();
	const float Target = bShowFront ? 1.0f : 0.0f;
	Orbit.Progress = FMath::FInterpConstantTo(Orbit.Progress, Target, DeltaSeconds, 1.0f / CombatMenuOrbitDuration);
	if (!bShowFront && Orbit.Progress == 0.0f)
	{
		ResetCombatMenuOrbit();
		return;
	}

	const float Alpha = FMath::SmoothStep(0.0f, 1.0f, Orbit.Progress);
	FRotator Aim = Orbit.InitialAim;
	// A signed yaw arc gives an unambiguous clockwise path at 180 degrees.
	Aim.Yaw += 180.0 * Alpha;
	const FQuat CameraRotation = Boom->GetOwner()->GetActorQuat() * Aim.Quaternion();
	Boom->SetWorldRotation(CameraRotation);
	Boom->SocketOffset = Orbit.OriginalSocketOffset + FVector(0.0, CombatMenuCameraRightOffset * Alpha, 0.0);
	Menu->ApplyPageTransition(Alpha);

	// A fast click may arrive while the menu is still rotating to the front.
	if (Orbit.Skill && Orbit.Progress == 1.0f)
	{
		FSkillCamera& Skill = Orbit.Skill.GetValue();
		Skill.Progress = FMath::FInterpConstantTo(Skill.Progress, 1.0f, DeltaSeconds, 1.0f / SkillCameraDuration);
		const float PullbackAlpha = FMath::SmoothStep(0.0f, 1.0f, Skill.Progress);
		Boom->TargetArmLength = Skill.OriginalArmLength + SkillCameraPullback * PullbackAlpha;

		// The boom pivot itself sits above and to the side of the character.
		const FVector Pivot = Boom->GetComponentLocation() + Boom->TargetOffset;
		FVector CenteredOffset = CameraRotation.UnrotateVector(Boom->GetOwner()->GetActorLocation() - Pivot);
		CenteredOffset.X = Orbit.OriginalSocketOffset.X;
		Boom->SocketOffset = FMath::Lerp(Boom->SocketOffset, CenteredOffset, PullbackAlpha);
	}
}

void ATurnBasedCombatPlayerController::ResetCombatMenuOrbit()
{
	if (!CombatMenuOrbit)
	{
		return;
	}
	const FCombatMenuOrbit Orbit = CombatMenuOrbit.GetValue();
	CombatMenuOrbit.Reset();
	if (USpringArmComponent* Boom = Orbit.CameraBoom.Get())
	{
		Boom->SetUsingAbsoluteRotation(Orbit.bUsedAbsoluteRotation);
		Boom->SetRelativeRotation(Orbit.OriginalBoomRotation);
		Boom->SocketOffset = Orbit.OriginalSocketOffset;
		if (Orbit.Skill)
		{
			Boom->TargetArmLength = Orbit.Skill->OriginalArmLength;
		}
		Boom->bUsePawnControlRotation = Orbit.bUsedPawnControlRotation;
		// Rebase spring-arm lag so a view cut cannot leave part of the orbit in the next shot.
		Boom->PreviousDesiredRot = Boom->GetTargetRotation();
		Boom->bEnableCameraRotationLag = Orbit.bHadRotationLag;
	}
	if (UTurnCombatMenuComponent* Menu = Orbit.Menu.Get())
	{
		Menu->RestoreMainPage();
	}
	if (Orbit.Skill)
	{
		Orbit.Skill->OnReady.ExecuteIfBound(false);
	}
}

void ATurnBasedCombatPlayerController::SetCombatantUIVisible(const AActor* Combatant, bool bVisible)
{
	const TArray<FCombatantWidget>* Widgets = CombatantWidgets.Find(Combatant);
	if (!Widgets)
	{
		return;
	}
	for (const FCombatantWidget& Entry : *Widgets)
	{
		if (UWidgetComponent* Component = Entry.Component.Get())
		{
			Component->SetVisibility(bVisible && Entry.bComponentVisible);
			Component->SetCollisionEnabled(bVisible ? Entry.Collision : ECollisionEnabled::NoCollision);
			if (UUserWidget* Widget = Component->GetUserWidgetObject())
			{
				Widget->SetVisibility(bVisible ? Entry.WidgetVisibility : ESlateVisibility::Collapsed);
			}
		}
	}
}

void ATurnBasedCombatPlayerController::RefreshCombatantUI()
{
	if (CombatantWidgets.IsEmpty())
	{
		return;
	}

	const AActor* FocusedActor = PlayerCameraManager ? PlayerCameraManager->ViewTarget.Target.Get() : nullptr;
	const AActor* VisibleActor = CanShowCombatantUI(FocusedActor) ? FocusedActor : nullptr;
	if (CombatMenuOrbit)
	{
		const UTurnCombatMenuComponent* Menu = CombatMenuOrbit->Menu.Get();
		const AActor* CameraOwner = VisibleActor;
		if (CombatMenuOrbit->Skill)
		{
			// The casting character keeps the front view while its menu is collapsed.
			const auto* Mode = GetWorld()->GetAuthGameMode<ATurnBasedCombatGameMode>();
			CameraOwner = Mode && Mode->GetTurnManager().GetPhase() == ETurnPhase::ExecutingAction
				? Mode->GetCurrentPlayerCombatant() : nullptr;
		}
		if (!Menu || Menu->GetOwner() != CameraOwner)
		{
			ResetCombatMenuOrbit();
		}
	}
	if (VisibleActor != CombatantShowingUI.Get())
	{
		SetCombatantUIVisible(CombatantShowingUI.Get(), false);
		CombatantShowingUI = VisibleActor;
		SetCombatantUIVisible(VisibleActor, true);
	}
}

void ATurnBasedCombatPlayerController::SetViewTarget(AActor* NewViewTarget, FViewTargetTransitionParams TransitionParams)
{
	if (CombatMenuOrbit)
	{
		const UTurnCombatMenuComponent* Menu = CombatMenuOrbit->Menu.Get();
		if (!Menu || Menu->GetOwner() != NewViewTarget)
		{
			// Blend from the last skill frame, even as we restore the outgoing character's boom.
			if (CombatMenuOrbit->Skill)
			{
				TransitionParams.bLockOutgoing = true;
			}
			ResetCombatMenuOrbit();
		}
	}
	Super::SetViewTarget(NewViewTarget, TransitionParams);
	RefreshCombatantUI();
}

void ATurnBasedCombatPlayerController::UpdateCameraManager(float DeltaSeconds)
{
	Super::UpdateCameraManager(DeltaSeconds);
	// Wait for the spring arm and camera manager to apply the final pose before starting the montage.
	if (CombatMenuOrbit && CombatMenuOrbit->Skill && CombatMenuOrbit->Skill->Progress == 1.0f)
	{
		FOnSkillCameraReady OnReady = MoveTemp(CombatMenuOrbit->Skill->OnReady);
		OnReady.ExecuteIfBound(true);
	}
	// The camera manager promotes the pending target only after the blend finishes.
	RefreshCombatantUI();
}

bool ATurnBasedCombatPlayerController::SwitchToMainCamera(float BlendTime)
{
	if (MainCameraClass && !MainCamera.IsValid())
	{
		TActorIterator<ACameraActor> Camera(GetWorld(), MainCameraClass);
		if (Camera)
		{
			MainCamera = *Camera;
		}
	}

	if (ACameraActor* Camera = MainCamera.Get())
	{
		SetViewTargetWithBlend(Camera, FMath::Max(0.0f, BlendTime), VTBlend_Cubic);
		return true;
	}
	return false;
}

bool ATurnBasedCombatPlayerController::SwitchToCharacterCamera(AActor* ViewCharacter, float BlendTime)
{
	if (!IsValid(ViewCharacter) || ViewCharacter->GetWorld() != GetWorld())
	{
		return false;
	}

	const TInlineComponentArray<UCameraComponent*> Cameras(ViewCharacter);
	for (const UCameraComponent* Camera : Cameras)
	{
		if (Camera->IsActive())
		{
			SetViewTargetWithBlend(ViewCharacter, FMath::Max(0.0f, BlendTime), VTBlend_Cubic);
			return true;
		}
	}
	return false;
}
