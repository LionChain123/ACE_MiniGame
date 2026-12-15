#include "TurnBasedCombatGameMode.h"

#include "AI/CombatAIController.h"
#include "AI/CombatEnemy.h"
#include "AbilitySystemGlobals.h"
#include "Camera/CameraActor.h"
#include "Components/CapsuleComponent.h"
#include "DayGameInstance.h"
#include "Engine/Engine.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Gameplay/CombatAttributeSet.h"
#include "Gameplay/TurnManagerComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "TurnBasedCombatPlayerController.h"
#include "UI/TurnBasedCombatHUD.h"
#include "UObject/UObjectGlobals.h"

DEFINE_LOG_CATEGORY_STATIC(LogBattleFormation, Log, All);

namespace
{
	const FName PlayerHomeTag(TEXT("Battle.PlayerHome"));
	const FName EnemyHomeTag(TEXT("Battle.EnemyHome"));
	constexpr float VictoryDisplaySeconds = 3.0f;

	TArray<const ATargetPoint*> FindHomePoints(UWorld& World, FName TeamTag, int32 NumSlots)
	{
		TArray<const ATargetPoint*> Points;
		Points.Init(nullptr, NumSlots);
		for (TActorIterator<ATargetPoint> Point(&World); Point; ++Point)
		{
			if (!Point->ActorHasTag(TeamTag))
			{
				continue;
			}

			int32 SlotIndex = INDEX_NONE;
			for (int32 Index = 0; Index < NumSlots; ++Index)
			{
				const FName SlotTag(*FString::Printf(TEXT("Battle.Slot.%d"), Index));
				if (Point->ActorHasTag(SlotTag))
				{
					if (SlotIndex != INDEX_NONE || Points[Index])
					{
						UE_LOG(LogBattleFormation, Error, TEXT("Duplicate slot tag %s on team %s (%s)."),
							*SlotTag.ToString(), *TeamTag.ToString(), *Point->GetName());
						return {};
					}
					SlotIndex = Index;
				}
			}
			if (SlotIndex == INDEX_NONE)
			{
				UE_LOG(LogBattleFormation, Error, TEXT("%s needs a Battle.Slot index between 0 and %d."),
					*Point->GetName(), NumSlots - 1);
				return {};
			}
			Points[SlotIndex] = *Point;
		}
		for (int32 Index = 0; Index < NumSlots; ++Index)
		{
			if (!Points[Index])
			{
				UE_LOG(LogBattleFormation, Error, TEXT("Missing %s TargetPoint with Battle.Slot.%d."),
					*TeamTag.ToString(), Index);
				return {};
			}
		}
		return Points;
	}

	FTransform MakeHomeTransform(const ATargetPoint& Point, const ACharacter& Character)
	{
		const float HalfHeight = Character.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FVector Center = Point.GetActorLocation() + FVector(0.0, 0.0, HalfHeight);
		const FRotator Facing(0.0, Point.GetActorRotation().Yaw, 0.0);
		return FTransform(Facing, Center, Character.GetActorScale3D());
	}
}

ATurnBasedCombatGameMode::ATurnBasedCombatGameMode()
{
	TurnManager = CreateDefaultSubobject<UTurnManagerComponent>(TEXT("TurnManager"));
	HUDClass = ATurnBasedCombatHUD::StaticClass();
	PlayerControllerClass = ATurnBasedCombatPlayerController::StaticClass();
	DefaultPawnClass = nullptr;
}

void ATurnBasedCombatGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	// The combat Blueprints reference Niagara emitters. Loading them during native
	// class default object construction can precede Niagara startup in cooked builds.
	if (!DefaultPawnClass || !AllyClass)
	{
		UClass* PlayerClass = LoadClass<ACharacter>(nullptr,
			TEXT("/Game/Variant_Combat/Blueprints/BP_CombatCharacter.BP_CombatCharacter_C"));
		if (!DefaultPawnClass)
		{
			DefaultPawnClass = PlayerClass;
		}
		if (!AllyClass)
		{
			AllyClass = PlayerClass;
		}
	}

	if (EnemyClasses.IsEmpty())
	{
		UClass* EnemyClass = LoadClass<ACombatEnemy>(nullptr,
			TEXT("/Game/Variant_Combat/Blueprints/AI/BP_CombatEnemy.BP_CombatEnemy_C"));
		EnemyClasses.Init(EnemyClass, 3);
	}

	if (!BattleCameraClass)
	{
		BattleCameraClass = LoadClass<ACameraActor>(nullptr,
			TEXT("/Game/Variant_Combat/Blueprints/MainCamera.MainCamera_C"));
	}

	Super::InitGame(MapName, Options, ErrorMessage);
}

void ATurnBasedCombatGameMode::StartPlay()
{
	Super::StartPlay();

	ATurnBasedCombatPlayerController* Controller = Cast<ATurnBasedCombatPlayerController>(GetWorld()->GetFirstPlayerController());
	if (!Controller || !Controller->IsLocalController())
	{
		return;
	}

	Controller->SetShowMouseCursor(true);
	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	Controller->SetInputMode(InputMode);
	Controller->SetIgnoreMoveInput(true);
	Controller->SetIgnoreLookInput(true);

	ACharacter* Player = Cast<ACharacter>(Controller->GetPawn());
	if (!Player)
	{
		UE_LOG(LogBattleFormation, Error, TEXT("Turn battle needs a possessed player character."));
		return;
	}

	if (StartFixedBattle(*Player))
	{
		TurnManager->OnTurnStarted.AddUObject(this, &ATurnBasedCombatGameMode::OnTurnStarted);
		TurnManager->OnBattleFinished.AddUObject(this, &ATurnBasedCombatGameMode::OnBattleFinished);
		TurnManager->OnBattleFinished.AddUObject(Controller, &ATurnBasedCombatPlayerController::CancelTargetSelection);
		Controller->SetControlRotation(Player->GetActorRotation());
		Controller->SetMainCameraClass(BattleCameraClass);
		if (!Controller->PlayBattleIntro())
		{
			UE_LOG(LogBattleFormation, Warning, TEXT("Place the configured battle camera in the combat level."));
			Controller->ShowTurnCamera();
		}
		Controller->InitializeCombatantUI(*TurnManager);
		if (ATurnBasedCombatHUD* HUD = Controller->GetHUD<ATurnBasedCombatHUD>())
		{
			HUD->ShowBattle(*TurnManager);
		}
	}
}

bool ATurnBasedCombatGameMode::StartFixedBattle(ACharacter& Player)
{
	if (!AllyClass || EnemyClasses.IsEmpty() || EnemyClasses.ContainsByPredicate(
		[](const TSubclassOf<ACombatEnemy>& EnemyClass) { return !EnemyClass; }))
	{
		UE_LOG(LogBattleFormation, Error, TEXT("Configure an ally class and a class for every enemy in the formation."));
		return false;
	}

	UWorld& World = *GetWorld();
	const TArray<const ATargetPoint*> PlayerPoints = FindHomePoints(World, PlayerHomeTag, 2);
	const TArray<const ATargetPoint*> EnemyPoints = FindHomePoints(World, EnemyHomeTag, EnemyClasses.Num());
	if (PlayerPoints.IsEmpty() || EnemyPoints.IsEmpty())
	{
		return false;
	}

	const FTransform OriginalPlayerTransform = Player.GetActorTransform();
	const FTransform PlayerHome = MakeHomeTransform(*PlayerPoints[0], Player);
	if (World.EncroachingBlockingGeometry(&Player, PlayerHome.GetLocation(), PlayerHome.Rotator())
		|| !Player.TeleportTo(PlayerHome.GetLocation(), PlayerHome.Rotator(), false, true))
	{
		UE_LOG(LogBattleFormation, Error, TEXT("Could not place the player at %s."), *PlayerPoints[0]->GetName());
		return false;
	}

	TArray<FTurnParticipant> Roster = { { &Player, ETurnTeam::Player } };
	BattleHomes.Add(&Player, { PlayerHome, 0 });
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;
	SpawnParams.TransformScaleMethod = ESpawnActorScaleMethod::OverrideRootScale;
	const auto SpawnParticipant = [&](TSubclassOf<ACharacter> CharacterClass, const ATargetPoint& Point,
		ETurnTeam Team, int32 SlotIndex)
	{
		const FTransform Home = MakeHomeTransform(Point, *CharacterClass.GetDefaultObject());
		ACharacter* Character = World.SpawnActor<ACharacter>(CharacterClass, Home, SpawnParams);
		if (!Character)
		{
			UE_LOG(LogBattleFormation, Error, TEXT("Could not spawn %s at %s (%s)."),
				*GetNameSafe(CharacterClass.Get()), *Point.GetName(), *Home.GetLocation().ToString());
			return false;
		}
		Roster.Add({ Character, Team });
		BattleHomes.Add(Character, { Home, SlotIndex });
		if (Team == ETurnTeam::Enemy)
		{
			EnemiesInSlotOrder.Add(Character);
		}
		return true;
	};

	bool bPlacedFormation = SpawnParticipant(AllyClass, *PlayerPoints[1], ETurnTeam::Player, 1);
	for (int32 Index = 0; bPlacedFormation && Index < EnemyClasses.Num(); ++Index)
	{
		bPlacedFormation = SpawnParticipant(EnemyClasses[Index], *EnemyPoints[Index], ETurnTeam::Enemy, Index);
	}
	if (bPlacedFormation && TurnManager->StartBattle(Roster))
	{
		return true;
	}

	// Keep the level playable if a spot or character class is misconfigured.
	for (int32 Index = 1; Index < Roster.Num(); ++Index)
	{
		if (AActor* Spawned = Roster[Index].Actor.Get())
		{
			Spawned->Destroy();
		}
	}
	BattleHomes.Reset();
	EnemiesInSlotOrder.Reset();
	Player.TeleportTo(OriginalPlayerTransform.GetLocation(), OriginalPlayerTransform.Rotator(), false, true);
	return false;
}

const UTurnManagerComponent& ATurnBasedCombatGameMode::GetTurnManager() const
{
	return *TurnManager;
}

int32 ATurnBasedCombatGameMode::GetBattleSlotIndex(const AActor* Combatant) const
{
	const FBattleHome* Home = BattleHomes.Find(Combatant);
	return Home ? Home->SlotIndex : INDEX_NONE;
}

bool ATurnBasedCombatGameMode::GetBattleHomeTransform(const AActor* Combatant, FTransform& HomeTransform) const
{
	const FBattleHome* Home = BattleHomes.Find(Combatant);
	HomeTransform = Home ? Home->Transform : FTransform::Identity;
	return Home != nullptr;
}

APawn* ATurnBasedCombatGameMode::GetCurrentPlayerCombatant() const
{
	AActor* CurrentActor = TurnManager->GetCurrentActor();
	return TurnManager->IsParticipantOnTeam(CurrentActor, ETurnTeam::Player) ? Cast<APawn>(CurrentActor) : nullptr;
}

bool ATurnBasedCombatGameMode::CanAcceptPlayerAction(const AActor* Combatant) const
{
	const auto* Controller = Cast<ATurnBasedCombatPlayerController>(GetWorld()->GetFirstPlayerController());
	return !IsLeavingCombat() && IsValid(Combatant) && Combatant == GetCurrentPlayerCombatant()
		&& TurnManager->GetPhase() == ETurnPhase::AwaitingAction && (!Controller || !Controller->IsBattleIntroPlaying());
}

bool ATurnBasedCombatGameMode::CanStartAttack(const AActor* Attacker, const AActor* Target) const
{
	// The enemy tree already owns the submitted action while it chooses its target.
	if (TurnManager->IsParticipantOnTeam(Attacker, ETurnTeam::Enemy))
	{
		return Attacker == TurnManager->GetCurrentActor() && TurnManager->GetPhase() == ETurnPhase::ExecutingAction
			&& TurnManager->IsParticipantOnTeam(Target, ETurnTeam::Player);
	}
	return CanAcceptPlayerAction(Attacker)
		&& TurnManager->IsParticipantOnTeam(Target, ETurnTeam::Enemy);
}

uint64 ATurnBasedCombatGameMode::BeginPlayerAction(const AActor* Combatant)
{
	return CanAcceptPlayerAction(Combatant) ? TurnManager->SubmitAction(Combatant) : 0;
}

void ATurnBasedCombatGameMode::FinishCombatAction(uint64 ActionId)
{
	// Ability cancellation during level teardown must not start another turn.
	if (!GetWorld() || GetWorld()->bIsTearingDown)
	{
		return;
	}

	const FGameplayAttribute Health = UCombatAttributeSet::GetHealthAttribute();
	TArray<AActor*> DefeatedActors;
	for (const FTurnParticipant& Participant : TurnManager->GetActiveParticipants())
	{
		AActor* Actor = Participant.Actor.Get();
		const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor);
		if (ASC && ASC->HasAttributeSetForAttribute(Health) && ASC->GetNumericAttribute(Health) <= 0.0f)
		{
			DefeatedActors.Add(Actor);
		}
	}
	TurnManager->FinishAction(ActionId, DefeatedActors);
}

bool ATurnBasedCombatGameMode::SubmitTestAction(const APawn* Player)
{
	const uint64 ActionId = BeginPlayerAction(Player);
	if (!ActionId)
	{
		return false;
	}
	PendingPlayerAction = ActionId;
	return true;
}

bool ATurnBasedCombatGameMode::FinishTestAction(bool bDefeatEnemy)
{
	TArray<AActor*> DefeatedActors;
	if (bDefeatEnemy)
	{
		for (const TWeakObjectPtr<AActor>& Candidate : EnemiesInSlotOrder)
		{
			if (AActor* Enemy = Candidate.Get(); TurnManager->IsParticipantOnTeam(Enemy, ETurnTeam::Enemy))
			{
				DefeatedActors.Add(Enemy);
				break;
			}
		}
	}
	if (!TurnManager->FinishAction(PendingPlayerAction, DefeatedActors))
	{
		return false;
	}

	PendingPlayerAction = 0;
	if (!DefeatedActors.IsEmpty())
	{
		DefeatedActors[0]->Destroy();
	}
	return true;
}

void ATurnBasedCombatGameMode::OnTurnStarted(AActor* ActingActor)
{
	if (ATurnBasedCombatPlayerController* Controller = Cast<ATurnBasedCombatPlayerController>(GetWorld()->GetFirstPlayerController()))
	{
		Controller->CancelTargetSelection();
		Controller->ShowTurnCamera();
	}

	if (TurnManager->IsParticipantOnTeam(ActingActor, ETurnTeam::Enemy))
	{
		GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(
			this, &ATurnBasedCombatGameMode::ExecuteEnemyTurn, TWeakObjectPtr<AActor>(ActingActor)));
	}
}

void ATurnBasedCombatGameMode::OnBattleFinished()
{
	if (TurnManager->GetResult() != ETurnBattleResult::PlayerVictory)
	{
		return;
	}

	FTimerHandle ReturnTimer;
	GetWorldTimerManager().SetTimer(ReturnTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (TurnManager->GetResult() == ETurnBattleResult::PlayerVictory)
		{
			ReturnToThirdPerson();
		}
	}), VictoryDisplaySeconds, false);
}

bool ATurnBasedCombatGameMode::IsLeavingCombat() const
{
	const UWorld* World = GetWorld();
	const FWorldContext* Context = World && !World->bIsTearingDown ? GEngine->GetWorldContextFromWorld(World) : nullptr;
	const UDayGameInstance* Instance = GetGameInstance<UDayGameInstance>();
	return !Context || !Context->TravelURL.IsEmpty() || (Instance && Instance->IsFadingBetweenLevels());
}

void ATurnBasedCombatGameMode::ReturnToThirdPerson() const
{
	if (IsLeavingCombat())
	{
		return;
	}
	static const FName ThirdPersonLevel(TEXT("/Game/ThirdPerson/Lvl_ThirdPerson"));
	if (UDayGameInstance* Instance = GetGameInstance<UDayGameInstance>())
	{
		Instance->OpenLevelWithFade(ThirdPersonLevel);
	}
	else
	{
		UGameplayStatics::OpenLevel(this, ThirdPersonLevel);
	}
}

void ATurnBasedCombatGameMode::ExecuteEnemyTurn(TWeakObjectPtr<AActor> Enemy)
{
	ACombatEnemy* ActingEnemy = Cast<ACombatEnemy>(Enemy.Get());
	if (!ActingEnemy || ActingEnemy != TurnManager->GetCurrentActor() || GetWorld()->bIsTearingDown)
	{
		return;
	}

	if (const uint64 ActionId = TurnManager->SubmitAction(ActingEnemy))
	{
		auto* AI = Cast<ACombatAIController>(ActingEnemy->GetController());
		if (!AI || !AI->StartEnemyTurn(ActionId))
		{
			UE_LOG(LogBattleFormation, Warning, TEXT("Could not start the turn tree for %s. Skipping."), *ActingEnemy->GetName());
			FinishCombatAction(ActionId);
		}
	}
}
