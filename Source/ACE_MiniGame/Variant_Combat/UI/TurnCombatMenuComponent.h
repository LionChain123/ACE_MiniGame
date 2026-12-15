#pragma once

#include "CoreMinimal.h"
#include "Components/WidgetComponent.h"
#include "TurnCombatMenuComponent.generated.h"

UCLASS(ClassGroup = (UI), meta = (BlueprintSpawnableComponent))
class UTurnCombatMenuComponent : public UWidgetComponent
{
	GENERATED_BODY()

public:
	UTurnCombatMenuComponent();
	virtual void InitWidget() override;
	void ApplyPageTransition(float Alpha);
	void RestoreMainPage();

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	bool bUsePageTransform = false;
};
