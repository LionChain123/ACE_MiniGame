#pragma once

#include "CoreMinimal.h"
#include "CommonButtonBase.h"
#include "TurnOrderButton.generated.h"

class UBorder;
class UTextBlock;

UCLASS(Blueprintable)
class UTurnOrderButton : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	void InitializeParticipant(AActor& InParticipant, bool bFriendly, const FText& DisplayName);
	void SetCurrentTurn(bool bCurrent, float ActiveScale);

	UFUNCTION(BlueprintPure, Category = "Turn Order")
	AActor* GetParticipant() const { return Participant.Get(); }

protected:
	virtual void NativeOnInitialized() override;

	UPROPERTY(EditDefaultsOnly, Category = "Turn Order")
	FLinearColor FriendlyColor = FLinearColor(0.024f, 0.13f, 0.42f);

	UPROPERTY(EditDefaultsOnly, Category = "Turn Order")
	FLinearColor EnemyColor = FLinearColor(0.42f, 0.035f, 0.05f);

	UPROPERTY(BlueprintReadOnly, Category = "Turn Order", meta = (BindWidgetOptional))
	TObjectPtr<UBorder> TeamBackground;

	UPROPERTY(BlueprintReadOnly, Category = "Turn Order", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ParticipantLabel;

private:
	TWeakObjectPtr<AActor> Participant;
};
