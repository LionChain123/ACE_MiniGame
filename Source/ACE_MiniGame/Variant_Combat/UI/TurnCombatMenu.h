#pragma once

#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "TurnCombatMenu.generated.h"

class ATurnBasedCombatPlayerController;
class UCommonButtonBase;
class UTurnCombatMenuComponent;
class UWidgetSwitcher;

// The values match the order of MenuSwitcher children.
UENUM(BlueprintType)
enum class ETurnCombatMenuPage : uint8
{
	Main,
	Attack,
	Items
};

UCLASS(Blueprintable)
class UTurnCombatMenu : public UCommonUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "Combat Menu")
	ETurnCombatMenuPage GetCurrentPage() const { return CurrentPage; }

	UFUNCTION(BlueprintCallable, Category = "Combat Menu")
	void ReturnToMainMenu();

	void SetMenuComponent(UTurnCombatMenuComponent* InComponent);

protected:
	virtual void NativeOnInitialized() override;

	// Children are ordered main, attack options, then item options.
	UPROPERTY(BlueprintReadOnly, Category = "Combat Menu", meta = (BindWidget))
	TObjectPtr<UWidgetSwitcher> MenuSwitcher;

	UPROPERTY(BlueprintReadOnly, Category = "Combat Menu", meta = (BindWidget))
	TObjectPtr<UCommonButtonBase> AttackButton;

	UPROPERTY(BlueprintReadOnly, Category = "Combat Menu", meta = (BindWidget))
	TObjectPtr<UCommonButtonBase> ItemsButton;

	UPROPERTY(BlueprintReadOnly, Category = "Combat Menu", meta = (BindWidget))
	TObjectPtr<UCommonButtonBase> EscapeButton;

	UPROPERTY(BlueprintReadOnly, Category = "Combat Menu", meta = (BindWidget))
	TObjectPtr<UCommonButtonBase> Option1Button;

	UPROPERTY(BlueprintReadOnly, Category = "Combat Menu", meta = (BindWidget))
	TObjectPtr<UCommonButtonBase> Option2Button;

	UPROPERTY(BlueprintReadOnly, Category = "Combat Menu", meta = (BindWidget))
	TObjectPtr<UCommonButtonBase> Option3Button;

	UPROPERTY(BlueprintReadOnly, Category = "Combat Menu", meta = (BindWidgetOptional))
	TObjectPtr<UCommonButtonBase> ItemOption1Button;

	UPROPERTY(BlueprintReadOnly, Category = "Combat Menu", meta = (BindWidgetOptional))
	TObjectPtr<UCommonButtonBase> ItemOption2Button;

	UPROPERTY(BlueprintReadOnly, Category = "Combat Menu", meta = (BindWidgetOptional))
	TObjectPtr<UCommonButtonBase> ItemOption3Button;

	UFUNCTION(BlueprintImplementableEvent, Category = "Combat Menu")
	void OnMenuPageChanged(ETurnCombatMenuPage Page);

	// OptionNumber is one-based and corresponds to the named option buttons.
	UFUNCTION(BlueprintImplementableEvent, Category = "Combat Menu")
	void OnOptionSelected(ETurnCombatMenuPage Page, int32 OptionNumber);

	UFUNCTION(BlueprintImplementableEvent, Category = "Combat Menu")
	void OnEscapeClicked();

private:
	void BuildDefaultLayout();
	void SetPage(ETurnCombatMenuPage Page);
	void SelectOption(int32 OptionNumber);
	ATurnBasedCombatPlayerController* GetBattleController() const;
	bool CanAcceptMenuInput() const;

	ETurnCombatMenuPage CurrentPage = ETurnCombatMenuPage::Main;
	TWeakObjectPtr<AActor> Combatant;
	TWeakObjectPtr<UTurnCombatMenuComponent> MenuComponent;
};
