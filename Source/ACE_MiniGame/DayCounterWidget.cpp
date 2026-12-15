#include "DayCounterWidget.h"

#include "Blueprint/WidgetTree.h"
#include "CollectActor.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DayGameInstance.h"

#define LOCTEXT_NAMESPACE "DayCounterWidget"

void UDayCounterWidget::NativeOnInitialized()
{
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Canvas;
	SetVisibility(ESlateVisibility::HitTestInvisible);

	UVerticalBox* StatusBox = WidgetTree->ConstructWidget<UVerticalBox>();
	UCanvasPanelSlot* StatusSlot = Canvas->AddChildToCanvas(StatusBox);
	StatusSlot->SetAnchors(FAnchors(0.0f, 0.0f));
	StatusSlot->SetPosition(FVector2D(24.0, 24.0));
	StatusSlot->SetAutoSize(true);

	DayText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("DayText"));
	CollectionText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CollectionText"));
	for (UTextBlock* Text : { DayText.Get(), CollectionText.Get() })
	{
		Text->SetShadowOffset(FVector2D(1.0, 2.0));
		Text->SetShadowColorAndOpacity(FLinearColor::Black);
	}

	StatusBox->AddChildToVerticalBox(DayText);
	StatusBox->AddChildToVerticalBox(CollectionText)->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));

	Super::NativeOnInitialized();
}

void UDayCounterWidget::SetDisplayedDay(int32 CurrentDay)
{
	if (DayText)
	{
		DayText->SetText(FText::Format(LOCTEXT("DayNumber", "第 {0} 天"), FText::AsNumber(CurrentDay)));
	}
}

void UDayCounterWidget::SetDisplayedCollectionCounts(const UDayGameInstance& GameInstance, ULocalPlayer& Player)
{
	const TArray<FGameplayTag>& Tags = ACollectActor::GetTagsInSceneOrder();
	TArray<FText> CountLabels;
	CountLabels.Reserve(Tags.Num());
	for (const FGameplayTag& Tag : Tags)
	{
		CountLabels.Add(FText::Format(LOCTEXT("CollectionCount", "{0} {1}"),
			FText::FromName(Tag.GetTagName()), FText::AsNumber(GameInstance.GetCollectionCount(Player, Tag))));
	}

	CollectionText->SetText(FText::Join(LOCTEXT("CollectionSeparator", "    "), CountLabels));
}

#undef LOCTEXT_NAMESPACE
