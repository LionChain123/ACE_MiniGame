#include "ProximityInteractionActor.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/Pawn.h"
#include "InputCoreTypes.h"
#include "UI/SInteractionPrompt.h"

AProximityInteractionActor::AProximityInteractionActor()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	InteractionBox->SetupAttachment(RootComponent);
	InteractionBox->InitBoxExtent(FVector(120.0, 95.0, 90.0));
	InteractionBox->SetRelativeLocation(FVector(0.0, 0.0, 60.0));
	InteractionBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	InteractionBox->SetGenerateOverlapEvents(true);
	InteractionBox->OnComponentBeginOverlap.AddDynamic(this, &AProximityInteractionActor::OnInteractionBeginOverlap);
	InteractionBox->OnComponentEndOverlap.AddDynamic(this, &AProximityInteractionActor::OnInteractionEndOverlap);

	InteractionPrompt = CreateDefaultSubobject<UWidgetComponent>(TEXT("InteractionPrompt"));
	InteractionPrompt->SetupAttachment(RootComponent);
	InteractionPrompt->SetRelativeLocation(FVector(0.0, 0.0, 125.0));
	InteractionPrompt->SetWidgetSpace(EWidgetSpace::Screen);
	InteractionPrompt->SetDrawAtDesiredSize(true);
	InteractionPrompt->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	InteractionPrompt->SetVisibility(false);
}

void AProximityInteractionActor::BeginPlay()
{
	Super::BeginPlay();

	PromptWidget = SInteractionPrompt::Attach(*InteractionPrompt, *Mesh, EKeys::E);
	RefreshInteractionPrompt();
}

void AProximityInteractionActor::SetInteractionEnabled(bool bEnabled)
{
	SetActorEnableCollision(bEnabled);
	RefreshInteractionPrompt();
}

bool AProximityInteractionActor::IsInInteractionRange(const APawn* PlayerPawn) const
{
	return GetActorEnableCollision() && IsValid(PlayerPawn) && PlayerPawn->IsPlayerControlled()
		&& InteractionBox->IsOverlappingActor(PlayerPawn);
}

void AProximityInteractionActor::Interact(APawn& PlayerPawn)
{
	if (IsInInteractionRange(&PlayerPawn))
	{
		OnInteract(PlayerPawn);
	}
}

void AProximityInteractionActor::OnInteractionBeginOverlap(UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor, UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep,
	const FHitResult& SweepResult)
{
	RefreshInteractionPrompt();
}

void AProximityInteractionActor::OnInteractionEndOverlap(UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor, UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex)
{
	RefreshInteractionPrompt();
}

void AProximityInteractionActor::RefreshInteractionPrompt()
{
	if (!GetActorEnableCollision())
	{
		InteractionPrompt->SetVisibility(false);
		return;
	}

	TArray<AActor*> OverlappingPawns;
	InteractionBox->GetOverlappingActors(OverlappingPawns, APawn::StaticClass());
	for (AActor* Actor : OverlappingPawns)
	{
		const APawn* Pawn = CastChecked<APawn>(Actor);
		if (Pawn->IsPlayerControlled() && Pawn->IsLocallyControlled())
		{
			if (PromptWidget)
			{
				const FPrompt Prompt = GetPromptFor(*Pawn);
				PromptWidget->SetAction(Prompt.Text, Prompt.bAvailable);
				if (!InteractionPrompt->IsVisible())
				{
					PromptWidget->PlayIntro();
				}
			}
			InteractionPrompt->SetVisibility(true);
			return;
		}
	}

	InteractionPrompt->SetVisibility(false);
}
