#include "TurnCombatMenu.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemGlobals.h"
#include "Blueprint/WidgetTree.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "EscapeGameplayAbility.h"
#include "PropsGameplayAbility.h"
#include "TurnCombatMenuButton.h"
#include "TurnCombatMenuComponent.h"
#include "TurnBasedCombatPlayerController.h"

#define LOCTEXT_NAMESPACE "TurnCombatMenu"

void UTurnCombatMenu::NativeOnInitialized()
{
	if (!WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}

	const int32 PageCount = MenuSwitcher ? MenuSwitcher->GetNumWidgets() : 0;
	const bool bHasItemOptionsPage = PageCount == 3;
	if (ensure((PageCount == 2 || bHasItemOptionsPage) && AttackButton && ItemsButton && EscapeButton
		&& Option1Button && Option2Button && Option3Button
		&& (!bHasItemOptionsPage || (ItemOption1Button && ItemOption2Button && ItemOption3Button))))
	{
		MenuSwitcher->SetActiveWidgetIndex(static_cast<int32>(ETurnCombatMenuPage::Main));
		// Complete clicks in the world-space hit path without capturing the viewport pointer.
		for (UCommonButtonBase* Button : { AttackButton.Get(), ItemsButton.Get(), EscapeButton.Get() })
		{
			Button->SetClickMethod(EButtonClickMethod::PreciseClick);
		}

		AttackButton->OnClicked().AddUObject(this, &UTurnCombatMenu::SetPage, ETurnCombatMenuPage::Attack);
		ItemsButton->OnClicked().AddUObject(this, &UTurnCombatMenu::SetPage, ETurnCombatMenuPage::Items);
		EscapeButton->OnClicked().AddWeakLambda(this, [this]()
		{
			if (CanAcceptMenuInput())
			{
				if (UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Combatant.Get()))
				{
					AbilitySystem->TryActivateAbilityByClass(UEscapeGameplayAbility::StaticClass());
				}
				OnEscapeClicked();
			}
		});

		const auto BindOption = [this](UCommonButtonBase* Button, int32 OptionNumber)
		{
			Button->SetClickMethod(EButtonClickMethod::PreciseClick);
			Button->OnClicked().AddUObject(this, &UTurnCombatMenu::SelectOption, OptionNumber);
		};
		BindOption(Option1Button, 1);
		BindOption(Option2Button, 2);
		BindOption(Option3Button, 3);
		if (bHasItemOptionsPage)
		{
			BindOption(ItemOption1Button, 1);
			BindOption(ItemOption2Button, 2);
			BindOption(ItemOption3Button, 3);
		}
	}

	Super::NativeOnInitialized();
}

void UTurnCombatMenu::ReturnToMainMenu()
{
	SetPage(ETurnCombatMenuPage::Main);
}

void UTurnCombatMenu::SetMenuComponent(UTurnCombatMenuComponent* InComponent)
{
	MenuComponent = InComponent;
	Combatant = InComponent ? InComponent->GetOwner() : nullptr;
}

void UTurnCombatMenu::SetPage(ETurnCombatMenuPage Page)
{
	if (MenuSwitcher && CurrentPage != Page && (Page == ETurnCombatMenuPage::Main || CanAcceptMenuInput()))
	{
		CurrentPage = Page;
		// Existing two-page menu blueprints still share their options view.
		const ETurnCombatMenuPage VisiblePage = Page == ETurnCombatMenuPage::Items && MenuSwitcher->GetNumWidgets() == 2
			? ETurnCombatMenuPage::Attack : Page;
		MenuSwitcher->SetActiveWidgetIndex(static_cast<int32>(VisiblePage));
		if (ATurnBasedCombatPlayerController* Controller = GetBattleController())
		{
			Controller->SetCombatMenuSecondaryPage(MenuComponent.Get(), Page != ETurnCombatMenuPage::Main);
		}
		OnMenuPageChanged(Page);
	}
}

void UTurnCombatMenu::SelectOption(int32 OptionNumber)
{
	if (CurrentPage != ETurnCombatMenuPage::Main && CanAcceptMenuInput())
	{
		const ETurnCombatMenuPage SelectedPage = CurrentPage;
		ReturnToMainMenu();
		if (SelectedPage == ETurnCombatMenuPage::Attack && (OptionNumber == 1 || OptionNumber == 2))
		{
			if (ATurnBasedCombatPlayerController* Controller = GetBattleController())
			{
				const ETurnCombatAttackType AttackType = OptionNumber == 1
					? ETurnCombatAttackType::Light : ETurnCombatAttackType::Heavy;
				Controller->BeginAttackSelection(Combatant.Get(), AttackType);
			}
		}
		else if (SelectedPage == ETurnCombatMenuPage::Items && (OptionNumber == 1 || OptionNumber == 2))
		{
			AActor* Caster = Combatant.Get();
			FGameplayEventData Event;
			Event.EventTag = OptionNumber == 1 ? TAG_CombatMeditate : TAG_CombatHeal;
			Event.Instigator = Caster;
			Event.Target = Caster;
			UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Caster, Event.EventTag, Event);
		}
		OnOptionSelected(SelectedPage, OptionNumber);
	}
}

ATurnBasedCombatPlayerController* UTurnCombatMenu::GetBattleController() const
{
	if (auto* Controller = GetOwningPlayer<ATurnBasedCombatPlayerController>())
	{
		return Controller;
	}
	return GetWorld() ? Cast<ATurnBasedCombatPlayerController>(GetWorld()->GetFirstPlayerController()) : nullptr;
}

bool UTurnCombatMenu::CanAcceptMenuInput() const
{
	const auto* Controller = GetBattleController();
	return !Controller || (!Controller->IsAdventureMenuOpen() && Controller->CanShowCombatantUI(Combatant.Get()));
}

void UTurnCombatMenu::BuildDefaultLayout()
{
	MenuSwitcher = WidgetTree->ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass(), TEXT("MenuSwitcher"));
	WidgetTree->RootWidget = MenuSwitcher;
	UVerticalBox* MainPage = WidgetTree->ConstructWidget<UVerticalBox>();
	UVerticalBox* OptionsPage = WidgetTree->ConstructWidget<UVerticalBox>();
	UVerticalBox* ItemOptionsPage = WidgetTree->ConstructWidget<UVerticalBox>();
	MenuSwitcher->AddChild(MainPage);
	MenuSwitcher->AddChild(OptionsPage);
	MenuSwitcher->AddChild(ItemOptionsPage);

	const auto AddButton = [this](UVerticalBox& Page, FName Name, const FText& Text)
	{
		UTurnCombatMenuButton* Button = WidgetTree->ConstructWidget<UTurnCombatMenuButton>(
			UTurnCombatMenuButton::StaticClass(), Name);
		Button->SetLabel(Text);
		UVerticalBoxSlot* ButtonSlot = Page.AddChildToVerticalBox(Button);
		ButtonSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		ButtonSlot->SetPadding(FMargin(0.0f, 2.0f));
		return Button;
	};

	AttackButton = AddButton(*MainPage, TEXT("AttackButton"), LOCTEXT("Attack", "攻击"));
	ItemsButton = AddButton(*MainPage, TEXT("ItemsButton"), LOCTEXT("Skills", "技能"));
	EscapeButton = AddButton(*MainPage, TEXT("EscapeButton"), LOCTEXT("Escape", "逃跑"));
	Option1Button = AddButton(*OptionsPage, TEXT("Option1Button"), LOCTEXT("Option1", "选项 1"));
	Option2Button = AddButton(*OptionsPage, TEXT("Option2Button"), LOCTEXT("Option2", "选项 2"));
	Option3Button = AddButton(*OptionsPage, TEXT("Option3Button"), LOCTEXT("Option3", "选项 3"));
	ItemOption1Button = AddButton(*ItemOptionsPage, TEXT("ItemOption1Button"), LOCTEXT("Meditate", "冥想"));
	ItemOption2Button = AddButton(*ItemOptionsPage, TEXT("ItemOption2Button"), LOCTEXT("Heal", "疗伤"));
	ItemOption3Button = AddButton(*ItemOptionsPage, TEXT("ItemOption3Button"), LOCTEXT("Back", "返回"));
}

#undef LOCTEXT_NAMESPACE
