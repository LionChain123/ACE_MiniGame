#include "TurnCombatTestPanel.h"

#include "Gameplay/TurnManagerComponent.h"
#include "TurnBasedCombatGameMode.h"
#include "TurnBasedCombatPlayerController.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void UTurnCombatTestPanel::SetGameMode(ATurnBasedCombatGameMode* InGameMode)
{
	GameMode = InGameMode;
	if (ATurnBasedCombatPlayerController* Controller = GetOwningPlayer<ATurnBasedCombatPlayerController>())
	{
		Controller->OnTargetSelected.AddUniqueDynamic(this, &UTurnCombatTestPanel::ShowSelectedTarget);
		Controller->OnTargetSelectionCanceled.AddUniqueDynamic(this, &UTurnCombatTestPanel::ShowTargetSelectionCanceled);
	}
}

TSharedRef<SWidget> UTurnCombatTestPanel::RebuildWidget()
{
	return SNew(SOverlay)
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Top)
		.Padding(24.f)
		[
			SNew(SBorder)
			.Padding(16.f)
			.BorderBackgroundColor(FLinearColor(0.035f, 0.05f, 0.075f, 0.96f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 12.f)
				[
					SNew(STextBlock)
					.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 16))
					.Text_UObject(this, &UTurnCombatTestPanel::GetBattleStatus)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
				[
					SNew(SButton)
					.Text(NSLOCTEXT("TurnCombatTest", "SelectEnemy", "点选敌人"))
					.OnClicked_UObject(this, &UTurnCombatTestPanel::BeginTargetSelection, ETurnCombatTargetTeam::Enemy)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
				[
					SNew(SButton)
					.Text(NSLOCTEXT("TurnCombatTest", "SelectAlly", "点选友军"))
					.OnClicked_UObject(this, &UTurnCombatTestPanel::BeginTargetSelection, ETurnCombatTargetTeam::Ally)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
				[
					SNew(SButton)
					.Text(NSLOCTEXT("TurnCombatTest", "Submit", "提交测试行动"))
					.OnClicked_UObject(this, &UTurnCombatTestPanel::SubmitAction)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
				[
					SNew(SButton)
					.Text(NSLOCTEXT("TurnCombatTest", "Finish", "完成行动"))
					.OnClicked_UObject(this, &UTurnCombatTestPanel::FinishAction, false)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
				[
					SNew(SButton)
					.Text(NSLOCTEXT("TurnCombatTest", "Defeat", "击倒敌人并完成"))
					.OnClicked_UObject(this, &UTurnCombatTestPanel::FinishAction, true)
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Text_UObject(this, &UTurnCombatTestPanel::GetFeedback)
				]
			]
		];
}

FText UTurnCombatTestPanel::GetBattleStatus() const
{
	const ATurnBasedCombatGameMode* Mode = GameMode.Get();
	if (!Mode || Mode->GetTurnManager().GetPhase() == ETurnPhase::NotStarted)
	{
		return NSLOCTEXT("TurnCombatTest", "NotStarted", "战斗未开始，请查看 Output Log");
	}

	const UTurnManagerComponent& Manager = Mode->GetTurnManager();
	if (Manager.GetPhase() == ETurnPhase::Finished)
	{
		FText Result = NSLOCTEXT("TurnCombatTest", "Draw", "平局");
		if (Manager.GetResult() == ETurnBattleResult::PlayerVictory)
		{
			Result = NSLOCTEXT("TurnCombatTest", "Victory", "胜利");
		}
		else if (Manager.GetResult() == ETurnBattleResult::EnemyVictory)
		{
			Result = NSLOCTEXT("TurnCombatTest", "DefeatResult", "失败");
		}
		return FText::Format(NSLOCTEXT("TurnCombatTest", "Result", "第 {0} 轮 · {1}"), Manager.GetRound(), Result);
	}

	const bool bPlayerTurn = Mode->GetCurrentPlayerCombatant() != nullptr;
	const int32 SlotNumber = Mode->GetBattleSlotIndex(Manager.GetCurrentActor()) + 1;
	return FText::Format(NSLOCTEXT("TurnCombatTest", "BattleStateWithSlot", "第 {0} 轮 · {1} {2} · {3}"),
		Manager.GetRound(),
		bPlayerTurn ? NSLOCTEXT("TurnCombatTest", "Player", "玩家") : NSLOCTEXT("TurnCombatTest", "Enemy", "敌人"),
		SlotNumber,
		Manager.GetPhase() == ETurnPhase::ExecutingAction
			? NSLOCTEXT("TurnCombatTest", "Executing", "执行中")
			: NSLOCTEXT("TurnCombatTest", "Awaiting", "等待指令"));
}

FText UTurnCombatTestPanel::GetFeedback() const
{
	return Feedback;
}

FReply UTurnCombatTestPanel::SubmitAction()
{
	ATurnBasedCombatGameMode* Mode = GameMode.Get();
	Feedback = Mode && Mode->SubmitTestAction(Mode->GetCurrentPlayerCombatant())
		? NSLOCTEXT("TurnCombatTest", "Submitted", "已提交，等待行动完成。")
		: NSLOCTEXT("TurnCombatTest", "SubmitRejected", "当前阶段无法提交行动。");
	return FReply::Handled();
}

FReply UTurnCombatTestPanel::FinishAction(bool bDefeatEnemy)
{
	ATurnBasedCombatGameMode* Mode = GameMode.Get();
	Feedback = Mode && Mode->FinishTestAction(bDefeatEnemy)
		? NSLOCTEXT("TurnCombatTest", "Completed", "本次行动已结算。")
		: NSLOCTEXT("TurnCombatTest", "FinishRejected", "请先提交一次测试行动。");
	return FReply::Handled();
}

FReply UTurnCombatTestPanel::BeginTargetSelection(ETurnCombatTargetTeam TargetTeam)
{
	ATurnBasedCombatPlayerController* Controller = GetOwningPlayer<ATurnBasedCombatPlayerController>();
	Feedback = Controller && Controller->BeginTargetSelection(TargetTeam)
		? NSLOCTEXT("TurnCombatTest", "ChoosingTarget", "左键选择场景中的角色，右键取消。")
		: NSLOCTEXT("TurnCombatTest", "ChooseRejected", "当前阶段无法选择目标。");
	return FReply::Handled();
}

void UTurnCombatTestPanel::ShowSelectedTarget(AActor* ActingCombatant, AActor* Target)
{
	if (const ATurnBasedCombatGameMode* Mode = GameMode.Get())
	{
		const bool bEnemy = Mode->GetTurnManager().IsParticipantOnTeam(Target, ETurnTeam::Enemy);
		Feedback = FText::Format(NSLOCTEXT("TurnCombatTest", "SelectedTarget", "已选中{0} {1}。"),
			bEnemy ? NSLOCTEXT("TurnCombatTest", "Enemy", "敌人") : NSLOCTEXT("TurnCombatTest", "Ally", "友军"),
			Mode->GetBattleSlotIndex(Target) + 1);
	}
}

void UTurnCombatTestPanel::ShowTargetSelectionCanceled()
{
	Feedback = NSLOCTEXT("TurnCombatTest", "SelectionCanceled", "已取消选择目标。");
}
