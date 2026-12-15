#include "UI/SInteractionPrompt.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "UI/AdventurePalette.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	constexpr float IntroSeconds = 0.2f;

	TSharedRef<SWidget> Diamond(float Side, FLinearColor Color)
	{
		return SNew(SBox)
			.WidthOverride(Side).HeightOverride(Side)
			.RenderTransformPivot(FVector2D(0.5, 0.5))
			.RenderTransform(FSlateRenderTransform(FQuat2D(UE_PI * 0.25f)))
			[
				SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush")).ColorAndOpacity(Color)
			];
	}
}

TSharedPtr<SInteractionPrompt> SInteractionPrompt::Attach(UWidgetComponent& Component, const UStaticMeshComponent& Subject, const FKey& Key)
{
	if (Component.GetWidgetClass())
	{
		return nullptr;
	}

	TSharedRef<SInteractionPrompt> Prompt = SNew(SInteractionPrompt).KeyLabel(Key.GetDisplayName());
	// Keep the authored horizontal position. Small pickups and tall entrances need different heights.
	if (Subject.GetStaticMesh())
	{
		constexpr double MarkerClearance = 14.0;
		FVector Anchor = Component.GetComponentLocation();
		Anchor.Z = Subject.Bounds.Origin.Z + Subject.Bounds.BoxExtent.Z + MarkerClearance;
		Component.SetWorldLocation(Anchor);
	}
	Component.SetPivot(FVector2D(0.5, 1.0));
	Component.SetSlateWidget(Prompt);
	return Prompt;
}

void SInteractionPrompt::Construct(const FArguments& InArgs)
{
	using namespace AdventureStyle;
	static const FSlateRoundedBoxBrush Panel(Ink, 7.0f, Gold, 2.0f);
	static const FSlateRoundedBoxBrush Crest(Ink, 2.0f, Gold, 1.5f);

	SetVisibility(EVisibility::HitTestInvisible);
	SetRenderTransformPivot(FVector2D(0.5, 1.0));
	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SOverlay)
			+ SOverlay::Slot().Padding(0, 9, 0, 0)
			[
				SNew(SBorder).BorderImage(&Panel).Padding(16, 12)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SBox).WidthOverride(46).HeightOverride(44)
						[
							SAssignNew(KeyCap, SBorder).Padding(0)
							.HAlign(HAlign_Center).VAlign(VAlign_Center)
							[
								SNew(STextBlock).Text(InArgs._KeyLabel)
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 23))
								.ColorAndOpacity(Ink)
							]
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14, 0, 4, 0)
					[
						SNew(SBox).MinDesiredWidth(90).HAlign(HAlign_Center)
						[
							SAssignNew(Label, STextBlock)
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 24))
							.ColorAndOpacity(Paper)
						]
					]
				]
			]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top)
			[
				SNew(SBorder).BorderImage(&Crest).Padding(9, 5)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Diamond(4, Gold)]
					+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0)[Diamond(10, Gold)]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Diamond(4, Gold)]
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 11, 0, 7)
		[
			SAssignNew(Marker, SBox)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()[Diamond(18, Ink)]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Diamond(14, Gold)]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Diamond(7, Ink)]
			]
		]
	];
	PlayIntro();
}

void SInteractionPrompt::SetAction(const FText& Text, bool bAvailable)
{
	using namespace AdventureStyle;
	static const FSlateRoundedBoxBrush Active(Gold, 5.0f, Paper, 1.5f);
	static const FSlateRoundedBoxBrush Locked(Muted, 5.0f);
	KeyCap->SetBorderImage(bAvailable ? &Active : &Locked);
	Label->SetText(Text);
}

void SInteractionPrompt::PlayIntro()
{
	Elapsed = 0.0f;
	SetRenderOpacity(0.0f);
}

void SInteractionPrompt::Tick(const FGeometry& Geometry, double CurrentTime, float DeltaTime)
{
	SCompoundWidget::Tick(Geometry, CurrentTime, DeltaTime);
	const bool bEntering = Elapsed < IntroSeconds;
	Elapsed += DeltaTime;
	if (bEntering)
	{
		const float Alpha = FMath::SmoothStep(0.0f, IntroSeconds, Elapsed);
		SetRenderOpacity(Alpha);
		SetRenderTransform(FSlateRenderTransform(FScale2D(FMath::Lerp(0.9f, 1.0f, Alpha))));
	}
	const float Offset = 3.0f * FMath::Sin(Elapsed * UE_TWO_PI / 1.8f);
	Marker->SetRenderTransform(FSlateRenderTransform(FVector2f(0.0f, Offset)));
}
