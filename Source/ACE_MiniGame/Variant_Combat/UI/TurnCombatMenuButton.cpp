#include "TurnCombatMenuButton.h"

#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"

void UTurnCombatMenuButton::InitializeNativeClassData()
{
	Super::InitializeNativeClassData();
	WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	Label = WidgetTree->ConstructWidget<UTextBlock>();
	Label->SetJustification(ETextJustify::Center);
	Label->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = Label;
}

void UTurnCombatMenuButton::SetLabel(const FText& Text)
{
	Label->SetText(Text);
}
