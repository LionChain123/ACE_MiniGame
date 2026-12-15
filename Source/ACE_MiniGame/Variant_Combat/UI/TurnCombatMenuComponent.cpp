#include "TurnCombatMenuComponent.h"
#include "TurnCombatMenu.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"

UTurnCombatMenuComponent::UTurnCombatMenuComponent()
{
	SetWidgetSpace(EWidgetSpace::World);
	SetBlendMode(EWidgetBlendMode::Transparent);
	SetBackgroundColor(FLinearColor::Transparent);
	SetPivot(FVector2D(0.0, 0.5));
	SetDrawSize(FVector2D(256.0, 192.0));
	SetRelativeScale3D(FVector(0.25));

	// Use the widget component's hardware hit tester for direct mouse clicks.
	bReceiveHardwareInput = true;
	SetWindowFocusable(false);
	SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SetCollisionResponseToAllChannels(ECR_Ignore);
	SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	SetGenerateOverlapEvents(false);
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UTurnCombatMenuComponent::InitWidget()
{
	Super::InitWidget();
	if (UTurnCombatMenu* Menu = Cast<UTurnCombatMenu>(GetUserWidgetObject()))
	{
		Menu->SetMenuComponent(this);
	}
}

void UTurnCombatMenuComponent::ApplyPageTransition(float Alpha)
{
	bUsePageTransform = true;
	const FVector Location = FMath::Lerp(FVector(0.0, 30.0, 50.0), FVector(0.0, -40.0, 50.0), Alpha);
	// The menu turns with the same clockwise yaw as the camera, ending at zero.
	const double Yaw = FRotator::NormalizeAxis(180.0 + 180.0 * Alpha);
	SetRelativeLocationAndRotation(Location, FRotator(0.0, Yaw, 0.0));
}

void UTurnCombatMenuComponent::RestoreMainPage()
{
	ApplyPageTransition(0.0f);
	bUsePageTransform = false;
	if (UTurnCombatMenu* Menu = Cast<UTurnCombatMenu>(GetUserWidgetObject()))
	{
		Menu->ReturnToMainMenu();
	}
}

void UTurnCombatMenuComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	if (!bUsePageTransform)
	{
		const ULocalPlayer* LocalPlayer = GetOwnerPlayer();
		const APlayerController* Controller = LocalPlayer ? LocalPlayer->GetPlayerController(GetWorld()) : nullptr;
		if (Controller && Controller->PlayerCameraManager)
		{
			SetWorldRotation((-Controller->PlayerCameraManager->GetCameraRotation().Vector()).Rotation());
		}
	}

	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}
