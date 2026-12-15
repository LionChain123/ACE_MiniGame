#pragma once

#include "CoreMinimal.h"
#include "CommonButtonBase.h"
#include "TurnCombatMenuButton.generated.h"

class UTextBlock;

UCLASS()
class UTurnCombatMenuButton : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	void SetLabel(const FText& Text);

protected:
	virtual void InitializeNativeClassData() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Label;
};
