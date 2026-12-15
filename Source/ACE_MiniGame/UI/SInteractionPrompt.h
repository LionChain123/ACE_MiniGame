#pragma once

#include "Widgets/SCompoundWidget.h"

class UStaticMeshComponent;
class UWidgetComponent;
struct FKey;

/** Screen-space prompt. Only the visible Slate widget animates, never the world actor. */
class SInteractionPrompt : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SInteractionPrompt) {}
		SLATE_ARGUMENT(FText, KeyLabel)
	SLATE_END_ARGS()

	static TSharedPtr<SInteractionPrompt> Attach(UWidgetComponent& Component, const UStaticMeshComponent& Subject, const FKey& Key);
	void Construct(const FArguments& InArgs);
	void SetAction(const FText& Text, bool bAvailable = true);
	void PlayIntro();
	virtual void Tick(const FGeometry& Geometry, double CurrentTime, float DeltaTime) override;

private:
	TSharedPtr<class SBorder> KeyCap;
	TSharedPtr<class STextBlock> Label;
	TSharedPtr<class SBox> Marker;
	float Elapsed = 0.0f;
};
