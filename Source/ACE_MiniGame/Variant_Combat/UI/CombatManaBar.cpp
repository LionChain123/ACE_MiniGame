#include "CombatManaBar.h"

#include "Blueprint/WidgetTree.h"
#include "Components/ProgressBar.h"

void UCombatManaBar::NativeOnInitialized()
{
	SetVisibility(ESlateVisibility::HitTestInvisible);
	SetIsFocusable(false);
	if (!WidgetTree->RootWidget)
	{
		ManaProgress = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("ManaProgress"));
		WidgetTree->RootWidget = ManaProgress;
	}
	if (ManaProgress)
	{
		ManaProgress->SetFillColorAndOpacity(FillColor);
	}
	Super::NativeOnInitialized();
}

void UCombatManaBar::SetManaPercentage(float Percent)
{
	if (ManaProgress)
	{
		ManaProgress->SetPercent(FMath::Clamp(Percent, 0.0f, 1.0f));
	}
}
