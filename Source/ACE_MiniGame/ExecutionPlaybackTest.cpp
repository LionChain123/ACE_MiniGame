#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "ACE_MiniGameCharacter.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/BlendProfile.h"
#include "Animation/Skeleton.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "ExecutionPlaybackComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FACEExecutionPlaybackTest, "ACE.Execution.Playback",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FACEExecutionPlaybackTest::RunTest(const FString& Parameters)
{
	UClass* CharacterClass = LoadClass<AACE_MiniGameCharacter>(nullptr,
		TEXT("/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter.BP_ThirdPersonCharacter_C"));
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!TestNotNull(TEXT("Template player Blueprint loads"), CharacterClass) || !Cube)
		return false;

	UGameInstance* Instance = NewObject<UGameInstance>(GEngine);
	Instance->InitializeStandalone();
	UWorld* World = Instance->GetWorld();
	ON_SCOPE_EXIT
	{
		World->EndPlay(EEndPlayReason::EndPlayInEditor);
		Instance->Shutdown();
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
	};
	World->SetGameMode(FURL(nullptr, TEXT("/Engine/Maps/Entry?game=/Script/Engine.GameModeBase"), TRAVEL_Absolute));
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();

	AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>(FVector(0., 0., -50.), FRotator::ZeroRotator);
	Floor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	Floor->GetStaticMeshComponent()->SetStaticMesh(Cube);
	Floor->SetActorScale3D(FVector(20., 20., 1.));
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AACE_MiniGameCharacter* Player = World->SpawnActor<AACE_MiniGameCharacter>(CharacterClass, FVector(400., 0., 100.), FRotator::ZeroRotator, Spawn);
	ACharacter* Target = World->SpawnActor<ACharacter>(CharacterClass, FVector(565., 0., 100.), FRotator(0., 180., 0.), Spawn);
	APlayerController* PC = World->SpawnActor<APlayerController>();
	if (!Player || !Target || !PC || !PC->PlayerCameraManager)
		return false;
	PC->SetPlayer(NewObject<ULocalPlayer>(GEngine));
	PC->Possess(Player);
	PC->SetViewTarget(Player);
	PC->SetControlRotation(FRotator(-15., 22., 0.));
	Target->GetCharacterMovement()->bRunPhysicsWithNoController = true;
	Target->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	for (ACharacter* Character : {static_cast<ACharacter*>(Player), Target})
		Character->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	auto Tick = [&]
	{
		++GFrameCounter;
		World->Tick(LEVELTICK_All, 1.f / 60.f);
	};
	for (int32 Frame = 0; Frame < 36; ++Frame)
		Tick();

	UExecutionPlaybackComponent* Playback = Player->FindComponentByClass<UExecutionPlaybackComponent>();
	if (!TestNotNull(TEXT("The template character exposes the playback component"), Playback))
		return false;
	const UAnimMontage* GroundAttacker = Playback->OpenGroundPlayback.AttackerMontage;
	if (!TestNotNull(TEXT("Migrated ground attacker montage"), GroundAttacker))
		return false;
	USkeleton* Skeleton = GroundAttacker->GetSkeleton();
	const UBlendProfile* Profile = Skeleton ? Skeleton->GetBlendProfile(TEXT("ExcuteReleaseRoot")) : nullptr;
	TestTrue(TEXT("Ground montage resolves its authored root release profile"),
		Profile && GroundAttacker->BlendProfileOut == Profile &&
		Profile->GetMode() == EBlendProfileMode::TimeFactor && Profile->GetBoneBlendScale(FName(TEXT("root"))) == 0.f);
	for (const TCHAR* Path : {
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/AM_BeAttacked.AM_BeAttacked"),
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/AM_Defense.AM_Defense") })
	{
		const UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr, Path);
		if (!TestNotNull(Path, Montage))
			return false;
		TestTrue(TEXT("Additional montage uses the target template skeleton"), Montage->GetSkeleton() == Skeleton);
		TSet<const UAnimSequence*> Sequences;
		for (const FSlotAnimationTrack& Slot : Montage->SlotAnimTracks)
		{
			for (const FAnimSegment& Segment : Slot.AnimTrack.AnimSegments)
			{
				if (const auto* Sequence = Cast<UAnimSequence>(Segment.GetAnimReference()))
					Sequences.Add(Sequence);
			}
		}
		TestEqual(TEXT("Both authored animation assets resolve"), Sequences.Num(), 2);
	}
	const FTransform Start = Player->GetActorTransform();
	const FTransform MeshStart = Player->GetMesh()->GetRelativeTransform();
	const FTransform TargetStart = Target->GetActorTransform();
	if (!TestTrue(TEXT("The unpossessed test target starts on the floor"), Target->GetCharacterMovement()->IsMovingOnGround()))
		return false;
	const float GameplayFOV = PC->PlayerCameraManager->GetFOVAngle();
	UAnimInstance* PlayerAnim = Player->GetMesh()->GetAnimInstance();
	UAnimInstance* TargetAnim = Target->GetMesh()->GetAnimInstance();
	if (!TestTrue(TEXT("Open-ground pair starts from an explicit target"), Playback->PlayExecution(Target, Playback->OpenGroundPlayback)))
		return false;
	TestTrue(TEXT("Both actors start their supplied montage in the same frame"),
		PlayerAnim->Montage_IsPlaying(Playback->OpenGroundPlayback.AttackerMontage) &&
		TargetAnim->Montage_IsPlaying(Playback->OpenGroundPlayback.VictimMontage));

	int32 MovingFrames = 0;
	int32 ReleaseFrame = INDEX_NONE;
	bool bVictimStillPlayingAtRelease = false;
	float MinFOV = GameplayFOV;
	FVector Previous = Player->GetActorLocation();
	for (int32 Frame = 0; Frame < 240; ++Frame)
	{
		Tick();
		if (Frame == 16)
		{
			TestTrue(TEXT("Both template AnimBPs evaluate the montage slot"),
				PlayerAnim->GetSlotMontageGlobalWeight(TEXT("DefaultSlot")) > 0.5f &&
				TargetAnim->GetSlotMontageGlobalWeight(TEXT("DefaultSlot")) > 0.5f);
		}
		if (PC->IsMoveInputIgnored() && FVector::Dist2D(Player->GetActorLocation(), Previous) > 0.1)
			++MovingFrames;
		Previous = Player->GetActorLocation();
		MinFOV = FMath::Min(MinFOV, PC->PlayerCameraManager->GetFOVAngle());
		if (ReleaseFrame == INDEX_NONE && !PC->IsMoveInputIgnored())
		{
			ReleaseFrame = Frame;
			bVictimStillPlayingAtRelease = TargetAnim->Montage_IsPlaying(Playback->OpenGroundPlayback.VictimMontage);
		}
	}
	TestTrue(TEXT("Authored root travel moves the capsule during the pair"), MovingFrames > 8);
	TestTrue(TEXT("Attacker releases while victim can finish its follow-through"), ReleaseFrame > 60 && bVictimStillPlayingAtRelease);
	TestTrue(TEXT("Camera pushes in and restores the gameplay FOV"),
		MinFOV < GameplayFOV - 5.f && FMath::IsNearlyEqual(PC->PlayerCameraManager->GetFOVAngle(), GameplayFOV, 0.5f));
	TestFalse(TEXT("Camera input is restored"), PC->IsLookInputIgnored());
	TestTrue(TEXT("Attacker movement is restored"), Player->GetCharacterMovement()->IsMovingOnGround());
	TestTrue(TEXT("Victim movement is restored"), Target->GetCharacterMovement()->IsMovingOnGround());
	AddInfo(FString::Printf(TEXT("Victim end mode: %d, Z: %.2f, montage active: %d"),
		Target->GetCharacterMovement()->MovementMode.GetValue(), Target->GetActorLocation().Z,
		TargetAnim->Montage_IsActive(Playback->OpenGroundPlayback.VictimMontage)));
	TestTrue(TEXT("Attacker mesh offset is restored"), Player->GetMesh()->GetRelativeTransform().Equals(MeshStart, 0.01));

	Player->SetActorTransform(Start, false, nullptr, ETeleportType::TeleportPhysics);
	Target->SetActorTransform(TargetStart, false, nullptr, ETeleportType::TeleportPhysics);
	Tick();
	if (!TestTrue(TEXT("The ground pair can be replayed"), Playback->PlayExecution(Target, Playback->OpenGroundPlayback)))
		return false;
	for (int32 Frame = 0; Frame < 20; ++Frame)
		Tick();
	Playback->CancelExecution();
	for (int32 Frame = 0; Frame < 30; ++Frame)
		Tick();
	TestTrue(TEXT("Cancellation restores input and returns the actor to its start"),
		!PC->IsMoveInputIgnored() && !PC->IsLookInputIgnored() && Player->GetActorLocation().Equals(Start.GetLocation(), 3.));
	TestTrue(TEXT("Pair collision is restored after separation"),
		!Player->GetCapsuleComponent()->GetMoveIgnoreActors().Contains(Target) &&
		!Target->GetCapsuleComponent()->GetMoveIgnoreActors().Contains(Player));
	return !HasAnyErrors();
}

#endif
