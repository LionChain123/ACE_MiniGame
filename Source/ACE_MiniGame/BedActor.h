// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BedActor.generated.h"

class APawn;
class SInteractionPrompt;
class UBoxComponent;
class UPrimitiveComponent;
class UStaticMeshComponent;
class UWidgetComponent;

UCLASS()
class ACE_MINIGAME_API ABedActor : public AActor
{
	GENERATED_BODY()

public:
	ABedActor();

	/** Returns whether a player is inside this bed's interaction range. */
	UFUNCTION(BlueprintPure, Category="Bed")
	bool CanSleep(const APawn* PlayerPawn) const;

	/** Starts the sleep transition. The day advances at full black on a successful return. */
	UFUNCTION(BlueprintCallable, Category="Bed")
	bool TrySleep(APawn* PlayerPawn);

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Bed", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UBoxComponent> InteractionBox;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Bed", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UWidgetComponent> InteractionPrompt;

	TSharedPtr<SInteractionPrompt> PromptWidget;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Bed", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UStaticMeshComponent> BedMesh;

	UFUNCTION()
	void OnInteractionBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnInteractionEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex);

	void RefreshInteractionPrompt();
};
