#include "UI/AdventureMenu.h"
#include "UI/AdventurePalette.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "CommonTextBlock.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "AdventureMenu"

namespace AdventureStyle
{
	UCommonTextBlock* Text(UWidgetTree& Tree, const FText& Value, int32 Size, FLinearColor Color, bool bBold = false)
	{
		auto* Block = Tree.ConstructWidget<UCommonTextBlock>();
		Block->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), Size));
		Block->SetColorAndOpacity(FSlateColor(Color));
		Block->SetText(Value);
		Block->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Block;
	}

	void AddCentered(UVerticalBox& Box, UWidget* Child, float Margin = 0.0f)
	{
		UVerticalBoxSlot* Slot = Box.AddChildToVerticalBox(Child);
		Slot->SetHorizontalAlignment(HAlign_Center);
		Slot->SetPadding(FMargin(0.0f, Margin));
	}

	UHorizontalBox* Ornament(UWidgetTree& Tree)
	{
		auto* Row = Tree.ConstructWidget<UHorizontalBox>();
		for (int32 Index = -2; Index <= 2; ++Index)
		{
			const bool bLine = FMath::Abs(Index) == 2;
			const float Edge = Index == 0 ? 10.0f : 5.0f;
			auto* Mark = Tree.ConstructWidget<UImage>();
			FSlateBrush Brush = *FCoreStyle::Get().GetBrush("WhiteBrush");
			Brush.SetImageSize(bLine ? FVector2D(100.0, 2.0) : FVector2D(Edge));
			Mark->SetBrush(Brush);
			Mark->SetColorAndOpacity(Index == 0 ? Gold : Rule);
			Mark->SetRenderTransformAngle(bLine ? 0.0f : 45.0f);
			auto* Slot = Row->AddChildToHorizontalBox(Mark);
			Slot->SetVerticalAlignment(VAlign_Center);
			Slot->SetPadding(FMargin(5.0f, 0.0f));
		}
		return Row;
	}
}

UAdventureMenuButtonStyle::UAdventureMenuButtonStyle()
{
	using namespace AdventureStyle;
	NormalBase = FSlateRoundedBoxBrush(FLinearColor(0.026f, 0.047f, 0.072f), 4.0f, Rule, 1.5f);
	NormalHovered = FSlateRoundedBoxBrush(Gold, 4.0f, Paper, 1.5f);
	NormalPressed = FSlateRoundedBoxBrush(FLinearColor(0.73f, 0.47f, 0.17f), 4.0f, Gold, 1.5f);
	MinWidth = 300;
	MinHeight = 58;
}

void UAdventureMenuButton::NativeOnInitialized()
{
	SetShouldUseFallbackDefaultInputAction(false);
	SetHideInputAction(true);
	SetIsFocusable(false);
	SetStyle(UAdventureMenuButtonStyle::StaticClass());
	SetRenderTransformPivot(FVector2D(0.5, 0.5));
	auto* Content = WidgetTree->ConstructWidget<USizeBox>();
	Content->SetVisibility(ESlateVisibility::HitTestInvisible);
	Label = AdventureStyle::Text(*WidgetTree, FText::GetEmpty(), 18, AdventureStyle::Paper, true);
	Label->SetJustification(ETextJustify::Center);
	CastChecked<USizeBoxSlot>(Content->AddChild(Label))->SetVerticalAlignment(VAlign_Center);
	WidgetTree->RootWidget = Content;
	Super::NativeOnInitialized();
}

void UAdventureMenuButton::SetLabel(const FText& Text)
{
	Label->SetText(Text);
}

void UAdventureMenuButton::NativeOnHovered()
{
	Super::NativeOnHovered();
	SetHighlight(true);
}

void UAdventureMenuButton::NativeOnUnhovered()
{
	Super::NativeOnUnhovered();
	SetHighlight(false);
}

void UAdventureMenuButton::SetHighlight(bool bHighlight)
{
	using namespace AdventureStyle;
	Label->SetColorAndOpacity(FSlateColor(bHighlight ? Ink : Paper));
	SetRenderScale(FVector2D(bHighlight ? 1.04 : 1.0));
}

UAdventureMenuButton* UAdventureMenu::AddButton(UVerticalBox& Column, FName Name, const FText& Text)
{
	auto* Button = WidgetTree->ConstructWidget<UAdventureMenuButton>(UAdventureMenuButton::StaticClass(), Name);
	Button->SetLabel(Text);
	AdventureStyle::AddCentered(Column, Button, 7.0f);
	return Button;
}

void UAdventureMenu::BuildLayout()
{
	using namespace AdventureStyle;
	UWidgetTree& Tree = *WidgetTree;
	auto* Backdrop = Tree.ConstructWidget<UBackgroundBlur>();
	Backdrop->SetBlurStrength(6.0f);
	Backdrop->SetHorizontalAlignment(HAlign_Fill);
	Backdrop->SetVerticalAlignment(VAlign_Fill);
	WidgetTree->RootWidget = Backdrop;
	auto* Veil = Tree.ConstructWidget<UBorder>();
	Veil->SetBrush(*FCoreStyle::Get().GetBrush("WhiteBrush"));
	Veil->SetBrushColor(FLinearColor(0.003f, 0.008f, 0.016f, 0.56f));
	Veil->SetPadding(FMargin(24.0f));
	Backdrop->SetContent(Veil);

	// Keep the entire guide and its back button on screen even in a small PIE viewport.
	auto* Fit = Tree.ConstructWidget<UScaleBox>();
	Fit->SetStretch(EStretch::ScaleToFit);
	Fit->SetStretchDirection(EStretchDirection::DownOnly);
	Veil->SetContent(Fit);
	Panel = Tree.ConstructWidget<UBorder>();
	Panel->SetBrush(FSlateRoundedBoxBrush(Ink, 9.0f, Rule, 1.5f));
	Panel->SetPadding(FMargin(48.0f, 30.0f));
	auto* FitSlot = CastChecked<UScaleBoxSlot>(Fit->AddChild(Panel));
	FitSlot->SetHorizontalAlignment(HAlign_Center);
	FitSlot->SetVerticalAlignment(VAlign_Center);

	auto* Body = Tree.ConstructWidget<UVerticalBox>();
	Panel->SetContent(Body);
	Heading = Text(Tree, FText::GetEmpty(), 30, Gold, true);
	AddCentered(*Body, Heading);
	AddCentered(*Body, Ornament(Tree), 18.0f);
	Pages = Tree.ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass(), TEXT("MenuPages"));
	Body->AddChild(Pages);
	Hint = Text(Tree, FText::GetEmpty(), 13, Muted);
	AddCentered(*Body, Hint, 10.0f);

	auto* Main = Tree.ConstructWidget<UVerticalBox>();
	Pages->AddChild(Main);
	StartButton = AddButton(*Main, TEXT("StartButton"), LOCTEXT("Start", "开始游戏"));
	StartButton->OnClicked().AddUObject(this, &UAdventureMenu::StartGame);
	AddButton(*Main, TEXT("HelpButton"), LOCTEXT("Guide", "操作提示"))->OnClicked().AddUObject(this, &UAdventureMenu::ShowHelp);
	AddButton(*Main, TEXT("QuitButton"), LOCTEXT("Quit", "退出游戏"))->OnClicked().AddUObject(this, &UAdventureMenu::QuitGame);

	auto* Guide = Tree.ConstructWidget<UVerticalBox>();
	Pages->AddChild(Guide);
	auto AddSection = [&Tree, Guide](const FText& Title, const FText& Description)
	{
		Guide->AddChildToVerticalBox(Text(Tree, Title, 17, Gold, true))->SetPadding(FMargin(0, 4));
		auto* Lines = Text(Tree, Description, 15, Paper);
		Lines->SetLineHeightPercentage(1.25f);
		Guide->AddChildToVerticalBox(Lines)->SetPadding(FMargin(0, 0, 0, 10));
	};
	AddSection(LOCTEXT("Explore", "01    探索"),
		LOCTEXT("ExploreBody", "W A S D 或方向键移动，鼠标转动视角，空格跳跃。\n靠近物品按 E 互动。在床边按 F 睡觉，进入下一天。\n游戏中按 Tab 打开或关闭菜单，战斗仍会继续。"));
	AddSection(LOCTEXT("Collect", "02    收集与入战"),
		LOCTEXT("CollectBody", "每天的收集物按风、林、火、山轮换，左上角显示数量。\n集齐四种后，靠近战斗入口按 E。进入战斗会各消耗一份。"));
	AddSection(LOCTEXT("Battle", "03    回合战斗"),
		LOCTEXT("BattleBody", "按左侧顺序行动。轻攻击消耗 1 MP，重攻击消耗 2 MP。\n选好攻击后左键点敌人，右键取消选敌或返回上级。\n技能「冥想」恢复 3 MP，「疗伤」恢复 3 HP。\n击败全部敌人获胜，也可选择逃跑返回探索。"));
	AddButton(*Guide, TEXT("BackButton"), LOCTEXT("Back", "返回"))->OnClicked().AddUObject(this, &UAdventureMenu::ShowMainPage);
}

#undef LOCTEXT_NAMESPACE
