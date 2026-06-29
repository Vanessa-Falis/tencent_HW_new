// Copyright Epic Games, Inc. All Rights Reserved.

#include "ShooterMenuWorldSubsystem.h"

#include "Blueprint/UserWidget.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "ShooterMainMenuWidget.h"
#include "ShooterMenuLibrary.h"

void UShooterMenuWorldSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (InWorld.IsPreviewWorld() || InWorld.GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	AttemptCount = 0;
	PostDisplayCleanupCount = 0;
	bMenuWasDisplayed = false;
	TryShowMenu();

	InWorld.GetTimerManager().SetTimer(
		MenuAttemptTimer,
		this,
		&UShooterMenuWorldSubsystem::TryShowMenu,
		0.25f,
		true
	);
}

void UShooterMenuWorldSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(MenuAttemptTimer);
	}

	Super::Deinitialize();
}

void UShooterMenuWorldSubsystem::TryShowMenu()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	++AttemptCount;

	if (!UShooterMenuLibrary::MenuShouldShowMainMenu(World))
	{
		World->GetTimerManager().ClearTimer(MenuAttemptTimer);
		return;
	}

	APlayerController* PlayerController = UGameplayStatics::GetPlayerController(World, 0);
	if (!PlayerController || !PlayerController->IsLocalPlayerController())
	{
		if (AttemptCount >= 40)
		{
			World->GetTimerManager().ClearTimer(MenuAttemptTimer);
			UE_LOG(LogTemp, Warning, TEXT("Shooter menu subsystem stopped: no local PlayerController."));
		}
		return;
	}

	if (UUserWidget* Menu = UShooterMenuLibrary::ShowMainMenuIfNeeded(World, UShooterMainMenuWidget::StaticClass()))
	{
		if (!bMenuWasDisplayed)
		{
			bMenuWasDisplayed = true;
			UE_LOG(LogTemp, Warning, TEXT("Shooter menu subsystem displayed the main menu."));

			if (GEngine)
			{
				GEngine->AddOnScreenDebugMessage(
					-1,
					4.0f,
					FColor::Green,
					TEXT("Shooter menu subsystem displayed the main menu")
				);
			}
		}

		Menu->SetFocus();

		++PostDisplayCleanupCount;
		if (PostDisplayCleanupCount >= 12)
		{
			World->GetTimerManager().ClearTimer(MenuAttemptTimer);
		}
	}
	else if (AttemptCount >= 40)
	{
		World->GetTimerManager().ClearTimer(MenuAttemptTimer);
		UE_LOG(LogTemp, Warning, TEXT("Shooter menu subsystem stopped: menu was not created."));
	}
}
