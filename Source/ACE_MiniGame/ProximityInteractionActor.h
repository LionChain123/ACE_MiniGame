#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProximityInteractionActor.generated.h"

class APawn;
class SInteractionPrompt;
class UBoxComponent;
class UStaticMeshComponent;
class UWidgetComponent;

UCLASS(Abstract)
class ACE_MINIGAME_API AProximityInteractionActor : public AActor
{
	GENERATED_BODY()

public:
	AProximityInteractionActor();

	void SetInteractionEnabled(bool bEnabled);
	bool IsInInteractionRange(const APawn* PlayerPawn) const;
	void Interact(APawn& PlayerPawn);

protected:
	struct FPrompt
	{
		FText Text;
		bool bAvailable = true;
	};

	virtual void BeginPlay() override;
	virtual void OnInteract(APawn& PlayerPawn) PURE_VIRTUAL(AProximityInteractionActor::OnInteract, );
	virtual FPrompt GetPromptFor(const APawn& PlayerPawn) const PURE_VIRTUAL(AProximityInteractionActor::GetPromptFor, return {};);
	void RefreshInteractionPrompt();

private:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Interaction", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Interaction", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UBoxComponent> InteractionBox;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Interaction", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UWidgetComponent> InteractionPrompt;

	TSharedPtr<SInteractionPrompt> PromptWidget;

	UFUNCTION()
	void OnInteractionBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnInteractionEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex);
};
