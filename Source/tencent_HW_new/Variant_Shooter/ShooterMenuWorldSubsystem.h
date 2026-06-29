// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TimerManager.h"
#include "ShooterMenuWorldSubsystem.generated.h"

UCLASS()
class TENCENT_HW_NEW_API UShooterMenuWorldSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

private:
	FTimerHandle MenuAttemptTimer;
	int32 AttemptCount = 0;
	int32 PostDisplayCleanupCount = 0;
	bool bMenuWasDisplayed = false;

private:
	void TryShowMenu();
};
