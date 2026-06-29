// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TimerManager.h"
#include "ShooterGameMode.generated.h"

class UShooterUI;
class AController;

UENUM(BlueprintType)
enum class EShooterMatchMode : uint8
{
	MainMenu UMETA(DisplayName = "主菜单"),
	HumanVsAI UMETA(DisplayName = "人机"),
	Multiplayer UMETA(DisplayName = "联机")
};

/**
 *  Simple GameMode for a first person shooter game
 *  Manages game UI
 *  Keeps track of team scores
 */
UCLASS(abstract)
class TENCENT_HW_NEW_API AShooterGameMode : public AGameModeBase
{
	GENERATED_BODY()
	
protected:

	/** Type of UI widget to spawn */
	UPROPERTY(EditAnywhere, Category="Shooter")
	TSubclassOf<UShooterUI> ShooterUIClass;

	/** Pointer to the UI widget */
	TObjectPtr<UShooterUI> ShooterUI;

	/** Map of scores by team ID */
	TMap<uint8, int32> TeamScores;

	UPROPERTY(EditAnywhere, Category = "Round", meta = (ClampMin = 0, Units = "s"))
	float RoundRestartDelay = 2.0f;

	UPROPERTY(EditAnywhere, Category = "Scoring", meta = (ClampMin = 1))
	int32 WinningScore = 5;

	UPROPERTY(EditAnywhere, Category = "Scoring", meta = (ClampMin = 0, Units = "s"))
	float MatchRestartDelay = 3.0f;

	FTimerHandle RoundRestartTimer;
	FTimerHandle MatchRestartTimer;

	bool bRoundRestartPending = false;
	bool bMatchRestartPending = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shooter|Mode")
	EShooterMatchMode CurrentMatchMode = EShooterMatchMode::MainMenu;

protected:

	/** Reads map travel options such as ?Mode=AI or ?Mode=PVP */
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;

	/** Gameplay initialization */
	virtual void BeginPlay() override;

public:
	AShooterGameMode();

	/** Increases the score for the given team */
	int32 IncrementTeamScore(uint8 TeamByte);

	void HandleEnemyKilled(AController* KillerController, int32 ScoreValue);
	void HandlePlayerKilled(AController* KillerController);

	UFUNCTION(BlueprintPure, Category = "Shooter|Mode")
	bool IsHumanVsAIMode() const { return CurrentMatchMode == EShooterMatchMode::HumanVsAI; }

	UFUNCTION(BlueprintPure, Category = "Shooter|Mode")
	bool IsMultiplayerMode() const { return CurrentMatchMode == EShooterMatchMode::Multiplayer; }

	UFUNCTION(BlueprintPure, Category = "Shooter|Mode")
	bool IsMainMenuMode() const { return CurrentMatchMode == EShooterMatchMode::MainMenu; }

protected:
	void ApplyMatchModeToWorld();
	void ScheduleRoundRestart();
	void RestartRound();
	bool TryFinishMatch(uint8 WinningTeamByte, int32 WinningTeamScore);
	void RestartMatchAfterVictory();
	void BroadcastScoreReset();
};
