#pragma once

#include "CoreMinimal.h"
#include "AttackGameplayAbility.h"
#include "Components/SlateWrapperTypes.h"
#include "GameFramework/PlayerController.h"
#include "TurnBasedCombatPlayerController.generated.h"

class ACameraActor;
class UAdventureMenu;
class USpringArmComponent;
class UTurnCombatMenuComponent;
class UTurnManagerComponent;
class UWidgetComponent;

UENUM(BlueprintType)
enum class ETurnCombatTargetTeam : uint8
{
	Ally,
	Enemy,
	Either
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnTurnCombatTargetSelected, AActor*, ActingCombatant, AActor*, Target);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTurnCombatTargetSelectionCanceled);
DECLARE_DELEGATE_OneParam(FOnSkillCameraReady, bool /* bReady */);

UCLASS()
class ACE_MINIGAME_API ATurnBasedCombatPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	bool IsAdventureMenuOpen() const;

	UFUNCTION(BlueprintCallable, Category = "Battle|Targeting")
	bool BeginTargetSelection(ETurnCombatTargetTeam TargetTeam);

	UFUNCTION(BlueprintCallable, Category = "Battle|Targeting")
	bool BeginAttackSelection(AActor* Combatant, ETurnCombatAttackType AttackType);

	UFUNCTION(BlueprintCallable, Category = "Battle|Targeting")
	void CancelTargetSelection();

	// Also accepts a combatant chosen through a HUD button or another input source.
	UFUNCTION(BlueprintCallable, Category = "Battle|Targeting")
	bool ConfirmTarget(AActor* Target);

	UFUNCTION(BlueprintPure, Category = "Battle|Targeting")
	bool IsSelectingTarget() const;

	bool IsSelectingEnemyTarget() const;

	UFUNCTION(BlueprintCallable, Category = "Battle|Targeting")
	AActor* GetSelectableTargetUnderCursor() const;

	UPROPERTY(BlueprintAssignable, Category = "Battle|Targeting")
	FOnTurnCombatTargetSelected OnTargetSelected;

	UPROPERTY(BlueprintAssignable, Category = "Battle|Targeting")
	FOnTurnCombatTargetSelectionCanceled OnTargetSelectionCanceled;

	FSimpleMulticastDelegate OnTargetSelectionChanged;
	FSimpleMulticastDelegate OnResourceFull;
	FSimpleMulticastDelegate OnInsufficientMana;
	void NotifyResourceFull();
	void NotifyInsufficientMana();

	void SetMainCameraClass(TSubclassOf<ACameraActor> CameraClass);
	bool PlayBattleIntro();
	void ShowTurnCamera();
	bool IsCameraBlending() const;
	void InitializeCombatantUI(UTurnManagerComponent& TurnManager);
	bool CanShowCombatantUI(const AActor* Combatant) const;
	void SetCombatMenuSecondaryPage(UTurnCombatMenuComponent* Menu, bool bSecondaryPage);
	bool BeginSkillCamera(const AActor* Combatant, FOnSkillCameraReady OnReady);
	virtual void SetViewTarget(AActor* NewViewTarget, FViewTargetTransitionParams TransitionParams = FViewTargetTransitionParams()) override;

	UFUNCTION(BlueprintPure, Category = "Battle|Camera")
	bool IsBattleIntroPlaying() const;

	UFUNCTION(BlueprintCallable, Category = "Battle|Camera")
	bool SwitchToMainCamera(float BlendTime = 0.0f);

	UFUNCTION(BlueprintCallable, Category = "Battle|Camera")
	bool SwitchToCharacterCamera(AActor* ViewCharacter, float BlendTime = 0.25f);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaSeconds) override;
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
	virtual void UpdateCameraManager(float DeltaSeconds) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UAdventureMenu> AdventureMenu;

	struct FCombatantWidget
	{
		TWeakObjectPtr<UWidgetComponent> Component;
		ESlateVisibility WidgetVisibility;
		ECollisionEnabled::Type Collision;
		bool bComponentVisible;
	};

	struct FSkillCamera
	{
		float OriginalArmLength = 0.0f;
		float Progress = 0.0f;
		FOnSkillCameraReady OnReady;
	};

	struct FCombatMenuOrbit
	{
		TWeakObjectPtr<UTurnCombatMenuComponent> Menu;
		TWeakObjectPtr<USpringArmComponent> CameraBoom;
		TOptional<FSkillCamera> Skill;
		FRotator OriginalBoomRotation;
		FVector OriginalSocketOffset = FVector::ZeroVector;
		FRotator InitialAim;
		float Progress = 0.0f;
		bool bSecondaryPage = true;
		bool bUsedPawnControlRotation = false;
		bool bUsedAbsoluteRotation = false;
		bool bHadRotationLag = false;
	};

	bool CanSelectTarget(const AActor* Target) const;
	void ConfirmTargetUnderCursor();
	void CancelCombatInput();
	void FinishBattleIntro();
	void RefreshCombatantUI();
	void SetCombatantUIVisible(const AActor* Combatant, bool bVisible);
	void UpdateCombatMenuOrbit(float DeltaSeconds);
	void ResetCombatMenuOrbit();

	TWeakObjectPtr<AActor> SelectingCombatant;
	TOptional<ETurnCombatAttackType> PendingAttack;
	ETurnCombatTargetTeam AllowedTargetTeam = ETurnCombatTargetTeam::Enemy;

	UPROPERTY(Transient)
	TSubclassOf<ACameraActor> MainCameraClass;
	TWeakObjectPtr<ACameraActor> MainCamera;
	FTimerHandle BattleIntroTimer;
	TMap<TWeakObjectPtr<const AActor>, TArray<FCombatantWidget>> CombatantWidgets;
	TWeakObjectPtr<const AActor> CombatantShowingUI;
	TOptional<FCombatMenuOrbit> CombatMenuOrbit;
};
