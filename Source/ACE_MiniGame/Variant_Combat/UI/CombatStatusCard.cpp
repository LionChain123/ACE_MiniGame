#include "CombatStatusCard.h"

#include "AbilitySystemGlobals.h"
#include "Blueprint/WidgetTree.h"
#include "CombatCharacter.h"
#include "CombatLifeBar.h"
#include "CombatManaBar.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Gameplay/CombatAttributeSet.h"
#include "Styling/CoreStyle.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "CombatStatusCard"

namespace
{
	const FLinearColor HealthColor(0.63f, 0.038f, 0.055f);

	const auto& GetStatusAttributes()
	{
		static const FGameplayAttribute Attributes[] = {
			UCombatAttributeSet::GetHealthAttribute(), UCombatAttributeSet::GetMaxHealthAttribute(),
			UCombatAttributeSet::GetManaAttribute(), UCombatAttributeSet::GetMaxManaAttribute()
		};
		return Attributes;
	}

	float AsPercent(float Current, float Maximum)
	{
		return Maximum > 0.0f ? FMath::Clamp(Current / Maximum, 0.0f, 1.0f) : 0.0f;
	}

	FText FormatResource(const FText& Pattern, float Current, float Maximum)
	{
		FNumberFormattingOptions Numbers;
		Numbers.MaximumFractionalDigits = 1;
		return FText::Format(Pattern, FText::AsNumber(Current, &Numbers), FText::AsNumber(Maximum, &Numbers));
	}
}

UCombatStatusCard::UCombatStatusCard(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	static const ConstructorHelpers::FClassFinder<UCombatLifeBar> LifeBarWidgetClass(
		TEXT("/Game/Variant_Combat/UI/UI_LifeBar"));
	LifeBarClass = LifeBarWidgetClass.Class;

	static const ConstructorHelpers::FObjectFinder<UTexture2D> PortraitTexture(
		TEXT("/Game/Variant_Combat/UI/T_CombatPortrait_Default.T_CombatPortrait_Default"));
	DefaultPortrait = PortraitTexture.Object;
}

void UCombatStatusCard::SetCombatant(AActor& InCombatant)
{
	Combatant = &InCombatant;
}

void UCombatStatusCard::NativeOnInitialized()
{
	SetVisibility(ESlateVisibility::HitTestInvisible);
	SetIsFocusable(false);
	if (!WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	Super::NativeOnInitialized();
}

void UCombatStatusCard::NativeConstruct()
{
	const ACombatCharacter* Character = Cast<ACombatCharacter>(Combatant.Get());
	UTexture2D* CharacterPortrait = Character ? Character->GetBattlePortrait() : nullptr;
	if (Portrait)
	{
		Portrait->SetBrushFromTexture(CharacterPortrait ? CharacterPortrait : DefaultPortrait.Get());
	}
	if (LifeBar)
	{
		LifeBar->SetBarColor(HealthColor);
	}

	AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Combatant.Get());
	if (UAbilitySystemComponent* System = AbilitySystem.Get())
	{
		for (const FGameplayAttribute& Attribute : GetStatusAttributes())
		{
			System->GetGameplayAttributeValueChangeDelegate(Attribute)
				.AddUObject(this, &UCombatStatusCard::OnAttributeChanged);
		}
	}
	RefreshValues();
	Super::NativeConstruct();
}

void UCombatStatusCard::NativeDestruct()
{
	if (UAbilitySystemComponent* System = AbilitySystem.Get())
	{
		for (const FGameplayAttribute& Attribute : GetStatusAttributes())
		{
			System->GetGameplayAttributeValueChangeDelegate(Attribute).RemoveAll(this);
		}
	}
	AbilitySystem.Reset();
	Super::NativeDestruct();
}

void UCombatStatusCard::BuildDefaultLayout()
{
	USizeBox* Card = WidgetTree->ConstructWidget<USizeBox>();
	Card->SetWidthOverride(144.0f);
	WidgetTree->RootWidget = Card;
	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>();
	Card->SetContent(Content);

	USizeBox* PortraitSize = WidgetTree->ConstructWidget<USizeBox>();
	PortraitSize->SetWidthOverride(72.0f);
	PortraitSize->SetHeightOverride(72.0f);
	Portrait = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Portrait"));
	PortraitSize->SetContent(Portrait);
	UVerticalBoxSlot* PortraitSlot = Content->AddChildToVerticalBox(PortraitSize);
	PortraitSlot->SetHorizontalAlignment(HAlign_Left);
	PortraitSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 5.0f));

	const auto AddResource = [this, Content](UWidget* Bar, FName ValueName)
	{
		USizeBox* BarSize = WidgetTree->ConstructWidget<USizeBox>();
		BarSize->SetHeightOverride(18.0f);
		Content->AddChildToVerticalBox(BarSize)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 3.0f));
		UOverlay* BarOverlay = WidgetTree->ConstructWidget<UOverlay>();
		BarSize->SetContent(BarOverlay);
		if (Bar)
		{
			UOverlaySlot* BarSlot = BarOverlay->AddChildToOverlay(Bar);
			BarSlot->SetHorizontalAlignment(HAlign_Fill);
			BarSlot->SetVerticalAlignment(VAlign_Fill);
		}

		UTextBlock* Value = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), ValueName);
		Value->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 10));
		Value->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		Value->SetShadowColorAndOpacity(FLinearColor::Black);
		Value->SetShadowOffset(FVector2D(1.0, 1.0));
		UOverlaySlot* ValueSlot = BarOverlay->AddChildToOverlay(Value);
		ValueSlot->SetHorizontalAlignment(HAlign_Right);
		ValueSlot->SetVerticalAlignment(VAlign_Center);
		ValueSlot->SetPadding(FMargin(0.0f, 0.0f, 5.0f, 0.0f));
		return Value;
	};

	if (LifeBarClass)
	{
		LifeBar = WidgetTree->ConstructWidget<UCombatLifeBar>(LifeBarClass, TEXT("LifeBar"));
	}
	LifeValue = AddResource(LifeBar, TEXT("LifeValue"));
	ManaBar = WidgetTree->ConstructWidget<UCombatManaBar>(UCombatManaBar::StaticClass(), TEXT("ManaBar"));
	ManaValue = AddResource(ManaBar, TEXT("ManaValue"));
}

void UCombatStatusCard::OnAttributeChanged(const FOnAttributeChangeData&)
{
	RefreshValues();
}

void UCombatStatusCard::RefreshValues()
{
	const UAbilitySystemComponent* System = AbilitySystem.Get();
	const float MaximumHealth = System ? System->GetNumericAttribute(UCombatAttributeSet::GetMaxHealthAttribute()) : 0.0f;
	const float Health = System ? System->GetNumericAttribute(UCombatAttributeSet::GetHealthAttribute()) : 0.0f;
	const float MaximumMana = System ? System->GetNumericAttribute(UCombatAttributeSet::GetMaxManaAttribute()) : 0.0f;
	const float Mana = System ? System->GetNumericAttribute(UCombatAttributeSet::GetManaAttribute()) : 0.0f;

	if (LifeBar)
	{
		LifeBar->SetLifePercentage(AsPercent(Health, MaximumHealth));
	}
	if (ManaBar)
	{
		ManaBar->SetManaPercentage(AsPercent(Mana, MaximumMana));
	}
	if (LifeValue)
	{
		LifeValue->SetText(FormatResource(LOCTEXT("LifeValue", "HP {0} / {1}"), Health, MaximumHealth));
	}
	if (ManaValue)
	{
		ManaValue->SetText(FormatResource(LOCTEXT("ManaValue", "MP {0} / {1}"), Mana, MaximumMana));
	}
}

#undef LOCTEXT_NAMESPACE
