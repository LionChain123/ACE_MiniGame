#pragma once

#include "CoreMinimal.h"
#include "CommonButtonBase.h"
#include "CommonUserWidget.h"
#include "AdventureMenu.generated.h"

class UBorder;
class UCommonTextBlock;
class UEnhancedInputComponent;
class UInputAction;
class UInputMappingContext;
class UVerticalBox;
class UWidgetSwitcher;

UCLASS()
class UAdventureMenuButtonStyle : public UCommonButtonStyle
{
	GENERATED_BODY()

public:
	UAdventureMenuButtonStyle();
};

UCLASS()
class UAdventureMenuButton : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	void SetLabel(const FText& Text);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeOnHovered() override;
	virtual void NativeOnUnhovered() override;

private:
	void SetHighlight(bool bHighlight);

	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> Label;
};

/** A local player's title screen and non-pausing in-game menu. */
UCLASS()
class UAdventureMenu : public UCommonUserWidget
{
	GENERATED_BODY()

public:
	UAdventureMenu(const FObjectInitializer& ObjectInitializer);
	static UAdventureMenu* Install(APlayerController& Player, bool bCombat);
	void Uninstall();
	bool IsOpen() const { return IsVisible(); }
	FSimpleDelegate OnGameStarted;

protected:
	virtual void NativeOnInitialized() override;

private:
	void BuildLayout();
	UAdventureMenuButton* AddButton(UVerticalBox& Column, FName Name, const FText& Text);
	void Toggle();
	void Show();
	void StartGame();
	void ShowHelp();
	void ShowMainPage();
	void QuitGame();
	void UpdateFade();
	void HideImmediately();

	UPROPERTY(Transient)
	TObjectPtr<UEnhancedInputComponent> MenuInput;
	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> CombatMapping;
	UPROPERTY()
	TObjectPtr<UInputAction> MenuAction;
	UPROPERTY(Transient)
	TObjectPtr<UWidgetSwitcher> Pages;
	UPROPERTY(Transient)
	TObjectPtr<UAdventureMenuButton> StartButton;
	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> Heading;
	UPROPERTY(Transient)
	TObjectPtr<UCommonTextBlock> Hint;
	UPROPERTY(Transient)
	TObjectPtr<UBorder> Panel;

	FTimerHandle FadeTimer;
	float FadeProgress = 0.0f;
	bool bInCombat = false;
	bool bAtTitle = false;
	bool bClosing = false;
};
