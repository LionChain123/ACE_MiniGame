#include "TurnOrderButton.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "GameFramework/Actor.h"
#include "Styling/CoreStyle.h"

void UTurnOrderButton::NativeOnInitialized()
{
	SetVisibility(ESlateVisibility::HitTestInvisible);
	SetIsFocusable(false);
	SetShouldUseFallbackDefaultInputAction(false);
	SetHideInputAction(true);
	bApplyAlphaOnDisable = false;
	SetIsInteractionEnabled(false);
	SetRenderTransformPivot(FVector2D(0.0, 0.5));

	if (!WidgetTree->RootWidget)
	{
		SetMinDimensions(132, 36);

		TeamBackground = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TeamBackground"));
		TeamBackground->SetBrush(*FCoreStyle::Get().GetBrush("WhiteBrush"));
		TeamBackground->SetPadding(FMargin(12.0f, 6.0f));
		TeamBackground->SetHorizontalAlignment(HAlign_Left);
		TeamBackground->SetVerticalAlignment(VAlign_Center);

		ParticipantLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ParticipantLabel"));
		ParticipantLabel->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 15));
		ParticipantLabel->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		TeamBackground->SetContent(ParticipantLabel);
		WidgetTree->RootWidget = TeamBackground;
	}

	Super::NativeOnInitialized();
}

void UTurnOrderButton::InitializeParticipant(AActor& InParticipant, bool bFriendly, const FText& DisplayName)
{
	Participant = &InParticipant;
	if (TeamBackground)
	{
		TeamBackground->SetBrushColor(bFriendly ? FriendlyColor : EnemyColor);
	}
	if (ParticipantLabel)
	{
		ParticipantLabel->SetText(DisplayName);
	}
}

void UTurnOrderButton::SetCurrentTurn(bool bCurrent, float ActiveScale)
{
	SetRenderScale(FVector2D(bCurrent ? ActiveScale : 1.0f));
}
