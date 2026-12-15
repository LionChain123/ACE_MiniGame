// Fill out your copyright notice in the Description page of Project Settings.

#include "BedActor.h"

#include "ACE_MiniGameCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "DayGameInstance.h"
#include "GameFramework/Pawn.h"
#include "InputCoreTypes.h"
#include "UI/SInteractionPrompt.h"

ABedActor::ABedActor()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	BedMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BedMesh"));
	BedMesh->SetupAttachment(RootComponent);
	BedMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	InteractionBox->SetupAttachment(RootComponent);
	InteractionBox->InitBoxExtent(FVector(120.0, 95.0, 90.0));
	InteractionBox->SetRelativeLocation(FVector(0.0, 0.0, 60.0));
	InteractionBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	InteractionBox->SetGenerateOverlapEvents(true);
	InteractionBox->OnComponentBeginOverlap.AddDynamic(this, &ABedActor::OnInteractionBeginOverlap);
	InteractionBox->OnComponentEndOverlap.AddDynamic(this, &ABedActor::OnInteractionEndOverlap);

	InteractionPrompt = CreateDefaultSubobject<UWidgetComponent>(TEXT("InteractionPrompt"));
	InteractionPrompt->SetupAttachment(RootComponent);
	InteractionPrompt->SetRelativeLocation(FVector(0.0, 0.0, 125.0));
	InteractionPrompt->SetWidgetSpace(EWidgetSpace::Screen);
	InteractionPrompt->SetDrawAtDesiredSize(true);
	InteractionPrompt->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	InteractionPrompt->SetVisibility(false);
}

void ABedActor::BeginPlay()
{
	Super::BeginPlay();

	PromptWidget = SInteractionPrompt::Attach(*InteractionPrompt, *BedMesh, EKeys::F);
	if (PromptWidget)
	{
		PromptWidget->SetAction(NSLOCTEXT("BedActor", "SleepAction", "睡觉"));
	}

	RefreshInteractionPrompt();
}

bool ABedActor::CanSleep(const APawn* PlayerPawn) const
{
	const auto* Instance = GetGameInstance<UDayGameInstance>();
	return Instance && !Instance->IsFadingBetweenLevels() && IsValid(PlayerPawn)
		&& PlayerPawn->IsA<AACE_MiniGameCharacter>() && PlayerPawn->IsPlayerControlled() && PlayerPawn->IsLocallyControlled()
		&& InteractionBox->IsOverlappingActor(PlayerPawn);
}

bool ABedActor::TrySleep(APawn* PlayerPawn)
{
	if (!CanSleep(PlayerPawn))
	{
		return false;
	}

	return GetGameInstance<UDayGameInstance>()->TryStartSleep(*CastChecked<AACE_MiniGameCharacter>(PlayerPawn));
}

void ABedActor::OnInteractionBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	RefreshInteractionPrompt();
}

void ABedActor::OnInteractionEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex)
{
	RefreshInteractionPrompt();
}

void ABedActor::RefreshInteractionPrompt()
{
	TArray<AActor*> OverlappingPawns;
	InteractionBox->GetOverlappingActors(OverlappingPawns, APawn::StaticClass());
	for (const AActor* Actor : OverlappingPawns)
	{
		const APawn* Pawn = CastChecked<APawn>(Actor);
		if (Pawn->IsPlayerControlled() && Pawn->IsLocallyControlled())
		{
			if (PromptWidget && !InteractionPrompt->IsVisible())
			{
				PromptWidget->PlayIntro();
			}
			InteractionPrompt->SetVisibility(true);
			return;
		}
	}

	InteractionPrompt->SetVisibility(false);
}

