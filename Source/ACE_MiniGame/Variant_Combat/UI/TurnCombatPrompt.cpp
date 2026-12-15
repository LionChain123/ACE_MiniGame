#include "TurnCombatPrompt.h"

#include "Blueprint/WidgetTree.h"
#include "CommonTextBlock.h"
#include "Components/Border.h"
#include "Engine/World.h"
#include "Gameplay/TurnManagerComponent.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"
#include "TurnBasedCombatPlayerController.h"

#define LOCTEXT_NAMESPACE "TurnCombatPrompt"

void UTurnCombatPrompt::SetTurnManager(UTurnManagerComponent& InTurnManager)
{
	TurnManager = &InTurnManager;
}

void UTurnCombatPrompt::NativeOnInitialized()
{
	SetVisibility(ESlateVisibility::Collapsed);
	SetIsFocusable(false);
	SetShouldUseFallbackDefaultInputAction(false);
	SetHideInputAction(true);
	bApplyAlphaOnDisable = false;
	SetIsInteractionEnabled(false);

	if (!WidgetTree->RootWidget)
	{
		SetMinDimensions(172, 38);
		UBorder* Background = WidgetTree->ConstructWidget<UBorder>();
		Background->SetBrush(*FCoreStyle::Get().GetBrush("WhiteBrush"));
		Background->SetBrushColor(FLinearColor(0.024f, 0.041f, 0.072f, 0.95f));
		Background->SetPadding(FMargin(16.0f, 6.0f));
		Background->SetHorizontalAlignment(HAlign_Center);
		Background->SetVerticalAlignment(VAlign_Center);

		PromptText = WidgetTree->ConstructWidget<UCommonTextBlock>(UCommonTextBlock::StaticClass(), TEXT("PromptText"));
		PromptText->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 16));
		PromptText->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		Background->SetContent(PromptText);
		WidgetTree->RootWidget = Background;
	}

	Super::NativeOnInitialized();
}

void UTurnCombatPrompt::NativeConstruct()
{
	Super::NativeConstruct();
	if (ATurnBasedCombatPlayerController* Controller = GetOwningPlayer<ATurnBasedCombatPlayerController>())
	{
		Controller->OnTargetSelectionChanged.AddUObject(this, &UTurnCombatPrompt::ClearResourcePrompt);
		Controller->OnResourceFull.AddUObject(this, &UTurnCombatPrompt::ShowResourcePrompt,
			LOCTEXT("ResourceFull", "状态已满"));
		Controller->OnInsufficientMana.AddUObject(this, &UTurnCombatPrompt::ShowResourcePrompt,
			LOCTEXT("InsufficientMana", "蓝量不足"));
	}
	if (UTurnManagerComponent* Manager = TurnManager.Get())
	{
		Manager->OnTurnStarted.AddUObject(this, &UTurnCombatPrompt::OnTurnStarted);
		Manager->OnActionStarted.AddUObject(this, &UTurnCombatPrompt::ClearResourcePrompt);
		Manager->OnBattleFinished.AddUObject(this, &UTurnCombatPrompt::ClearResourcePrompt);
	}
	RefreshPrompt();
}

void UTurnCombatPrompt::NativeDestruct()
{
	if (ATurnBasedCombatPlayerController* Controller = GetOwningPlayer<ATurnBasedCombatPlayerController>())
	{
		Controller->OnTargetSelectionChanged.RemoveAll(this);
		Controller->OnResourceFull.RemoveAll(this);
		Controller->OnInsufficientMana.RemoveAll(this);
	}
	if (UTurnManagerComponent* Manager = TurnManager.Get())
	{
		Manager->OnTurnStarted.RemoveAll(this);
		Manager->OnActionStarted.RemoveAll(this);
		Manager->OnBattleFinished.RemoveAll(this);
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ResourcePromptTimer);
	}
	ResourceMessage = FText::GetEmpty();
	Super::NativeDestruct();
}

void UTurnCombatPrompt::ShowResourcePrompt(FText Message)
{
	if (UWorld* World = GetWorld())
	{
		ResourceMessage = MoveTemp(Message);
		World->GetTimerManager().SetTimer(ResourcePromptTimer, this, &UTurnCombatPrompt::ClearResourcePrompt, ResourcePromptDuration);
		RefreshPrompt();
	}
}

void UTurnCombatPrompt::ClearResourcePrompt()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ResourcePromptTimer);
	}
	ResourceMessage = FText::GetEmpty();
	RefreshPrompt();
}

void UTurnCombatPrompt::OnTurnStarted(AActor*)
{
	ClearResourcePrompt();
}

void UTurnCombatPrompt::RefreshPrompt()
{
	const UTurnManagerComponent* Manager = TurnManager.Get();
	const auto* Controller = GetOwningPlayer<ATurnBasedCombatPlayerController>();
	FText Message = ResourceMessage;
	if (Manager && Manager->GetResult() == ETurnBattleResult::PlayerVictory)
	{
		Message = LOCTEXT("Victory", "胜利");
	}
	else if (Manager && Manager->IsParticipantOnTeam(Manager->GetCurrentActor(), ETurnTeam::Enemy))
	{
		Message = LOCTEXT("EnemyTurn", "敌人回合");
	}
	else if (Controller && Controller->IsSelectingEnemyTarget())
	{
		Message = LOCTEXT("SelectEnemy", "选择敌人");
	}

	if (PromptText)
	{
		PromptText->SetText(Message);
	}
	SetVisibility(Message.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

#undef LOCTEXT_NAMESPACE
