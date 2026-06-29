// Copyright Epic Games, Inc. All Rights Reserved.


#include "tencent_HW_newPlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "tencent_HW_newCameraManager.h"
#include "Blueprint/UserWidget.h"
#include "ShooterMainMenuWidget.h"
#include "ShooterMenuLibrary.h"
#include "tencent_HW_new.h"
#include "Widgets/Input/SVirtualJoystick.h"

Atencent_HW_newPlayerController::Atencent_HW_newPlayerController()
{
	// set the player camera manager class
	PlayerCameraManagerClass = Atencent_HW_newCameraManager::StaticClass();
}

void Atencent_HW_newPlayerController::BeginPlay()
{
	Super::BeginPlay();

	
	// only spawn touch controls on local player controllers
	if (ShouldUseTouchControls() && IsLocalPlayerController())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);

		} else {

			UE_LOG(Logtencent_HW_new, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}

	if (IsLocalPlayerController() && UShooterMenuLibrary::MenuShouldShowMainMenu(this))
	{
		UShooterMenuLibrary::ShowMainMenuIfNeeded(this, UShooterMainMenuWidget::StaticClass());
	}
}

void Atencent_HW_newPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Context
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}
	}
	
}

bool Atencent_HW_newPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}
