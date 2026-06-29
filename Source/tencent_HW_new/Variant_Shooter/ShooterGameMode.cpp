// Copyright Epic Games, Inc. All Rights Reserved.


#include "Variant_Shooter/ShooterGameMode.h"
#include "EnemyCharacter.h"
#include "ShooterCharacter.h"
#include "ShooterGameState.h"
#include "ShooterHUD.h"
#include "ShooterPlayerController.h"
#include "ShooterUI.h"
#include "Variant_Shooter/AI/ShooterNPC.h"
#include "Variant_Shooter/AI/ShooterNPCSpawner.h"
#include "AIController.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

namespace
{
	void StopAICharacter(ACharacter* Character)
	{
		if (!Character)
		{
			return;
		}

		if (AAIController* AIController = Cast<AAIController>(Character->GetController()))
		{
			AIController->StopMovement();
		}

		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			Movement->StopMovementImmediately();
		}
	}

	void DisableAIActorForInactiveMode(AActor* Actor)
	{
		if (!Actor)
		{
			return;
		}

		if (ACharacter* Character = Cast<ACharacter>(Actor))
		{
			StopAICharacter(Character);

			if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
			{
				Movement->DisableMovement();
				Movement->SetComponentTickEnabled(false);
			}
		}

		Actor->SetActorHiddenInGame(true);
		Actor->SetActorEnableCollision(false);
		Actor->SetActorTickEnabled(false);
	}

	void StopEnemiesUntilRoundRestart(UWorld* World)
	{
		if (!World)
		{
			return;
		}

		TArray<AActor*> EnemyActors;
		UGameplayStatics::GetAllActorsOfClass(World, AEnemyCharacter::StaticClass(), EnemyActors);
		for (AActor* Actor : EnemyActors)
		{
			if (AEnemyCharacter* EnemyCharacter = Cast<AEnemyCharacter>(Actor))
			{
				StopAICharacter(EnemyCharacter);
				EnemyCharacter->SetActorTickEnabled(false);
			}
		}

		TArray<AActor*> NPCActors;
		UGameplayStatics::GetAllActorsOfClass(World, AShooterNPC::StaticClass(), NPCActors);
		for (AActor* Actor : NPCActors)
		{
			if (ACharacter* NPCCharacter = Cast<ACharacter>(Actor))
			{
				StopAICharacter(NPCCharacter);
				NPCCharacter->SetActorTickEnabled(false);
			}
		}
	}

	uint8 GetScoringTeamForController(UWorld* World, AController* Controller)
	{
		if (!World || !Controller)
		{
			return 1;
		}

		int32 PlayerIndex = 0;
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (It->Get() == Controller)
			{
				return PlayerIndex == 0 ? 0 : 1;
			}

			++PlayerIndex;
		}

		return 1;
	}
}

AShooterGameMode::AShooterGameMode()
{
	GameStateClass = AShooterGameState::StaticClass();
	HUDClass = AShooterHUD::StaticClass();
}

void AShooterGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	const FString ModeOption = UGameplayStatics::ParseOption(Options, TEXT("Mode")).ToLower();
	if (ModeOption == TEXT("ai")
		|| ModeOption == TEXT("humanvsai")
		|| ModeOption == TEXT("singleplayer"))
	{
		CurrentMatchMode = EShooterMatchMode::HumanVsAI;
	}
	else if (ModeOption == TEXT("pvp")
		|| ModeOption == TEXT("multiplayer")
		|| ModeOption == TEXT("online"))
	{
		CurrentMatchMode = EShooterMatchMode::Multiplayer;
	}
	else
	{
		CurrentMatchMode = EShooterMatchMode::MainMenu;
	}
}

void AShooterGameMode::BeginPlay()
{
	Super::BeginPlay();

	ApplyMatchModeToWorld();

	if (GetWorld() && !IsHumanVsAIMode())
	{
		GetWorld()->GetTimerManager().SetTimerForNextTick(
			FTimerDelegate::CreateUObject(this, &AShooterGameMode::ApplyMatchModeToWorld)
		);
	}
}

int32 AShooterGameMode::IncrementTeamScore(uint8 TeamByte)
{
	int32 Score = 0;
	if (AShooterGameState* ShooterGameState = GetGameState<AShooterGameState>())
	{
		ShooterGameState->IncrementTeamScore(TeamByte);
		Score = ShooterGameState->GetTeamScore(TeamByte);
	}
	else
	{
		// Fallback for unusual test worlds without the custom GameState.
		if (int32* FoundScore = TeamScores.Find(TeamByte))
		{
			Score = *FoundScore;
		}
		++Score;
		TeamScores.Add(TeamByte, Score);
	}

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			1.0f,
			TeamByte == 0 ? FColor::Green : FColor::Red,
			FString::Printf(TEXT("Score Team %d: %d"), TeamByte, Score)
		);
	}

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (AShooterPlayerController* ShooterController = Cast<AShooterPlayerController>(It->Get()))
		{
			ShooterController->ClientUpdateScore(TeamByte, Score);
		}
	}

	return Score;
}

void AShooterGameMode::HandleEnemyKilled(AController* KillerController, int32 ScoreValue)
{
	if (!IsHumanVsAIMode() || bMatchRestartPending)
	{
		return;
	}

	if (!bRoundRestartPending)
	{
		const int32 NewScore = IncrementTeamScore(0);
		if (TryFinishMatch(0, NewScore))
		{
			return;
		}
	}

	ScheduleRoundRestart();
}

void AShooterGameMode::HandlePlayerKilled(AController* KillerController)
{
	if (IsMainMenuMode() || bMatchRestartPending)
	{
		return;
	}

	if (IsHumanVsAIMode())
	{
		StopEnemiesUntilRoundRestart(GetWorld());
	}

	if (!bRoundRestartPending)
	{
		const uint8 ScoringTeam = IsMultiplayerMode() ? GetScoringTeamForController(GetWorld(), KillerController) : 1;
		const int32 NewScore = IncrementTeamScore(ScoringTeam);
		if (TryFinishMatch(ScoringTeam, NewScore))
		{
			return;
		}
	}

	ScheduleRoundRestart();
}

void AShooterGameMode::ApplyMatchModeToWorld()
{
	if (!GetWorld() || IsHumanVsAIMode())
	{
		return;
	}

	TArray<AActor*> EnemyActors;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AEnemyCharacter::StaticClass(), EnemyActors);
	for (AActor* Actor : EnemyActors)
	{
		DisableAIActorForInactiveMode(Actor);
		Actor->Destroy();
	}

	TArray<AActor*> NPCActors;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AShooterNPC::StaticClass(), NPCActors);
	for (AActor* Actor : NPCActors)
	{
		DisableAIActorForInactiveMode(Actor);
		Actor->Destroy();
	}

	TArray<AActor*> SpawnerActors;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AShooterNPCSpawner::StaticClass(), SpawnerActors);
	for (AActor* Actor : SpawnerActors)
	{
		if (Actor)
		{
			Actor->Destroy();
		}
	}
}

void AShooterGameMode::ScheduleRoundRestart()
{
	if (!GetWorld() || bMatchRestartPending)
	{
		return;
	}

	bRoundRestartPending = true;
	GetWorld()->GetTimerManager().ClearTimer(RoundRestartTimer);

	GetWorld()->GetTimerManager().SetTimer(
		RoundRestartTimer,
		this,
		&AShooterGameMode::RestartRound,
		RoundRestartDelay,
		false
	);
}

void AShooterGameMode::RestartRound()
{
	bRoundRestartPending = false;

	TArray<AActor*> PlayerActors;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AShooterCharacter::StaticClass(), PlayerActors);
	AShooterCharacter* FallbackPlayerCharacter = nullptr;
	for (AActor* Actor : PlayerActors)
	{
		if (AShooterCharacter* ShooterCharacter = Cast<AShooterCharacter>(Actor))
		{
			if (!FallbackPlayerCharacter)
			{
				FallbackPlayerCharacter = ShooterCharacter;
			}
		}
	}

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PlayerController = It->Get();
		if (!PlayerController)
		{
			continue;
		}

		AShooterCharacter* ControlledShooter = Cast<AShooterCharacter>(PlayerController->GetPawn());
		if (!ControlledShooter && FallbackPlayerCharacter && IsHumanVsAIMode())
		{
			PlayerController->Possess(FallbackPlayerCharacter);
			ControlledShooter = FallbackPlayerCharacter;
		}

		if (!ControlledShooter)
		{
			RestartPlayer(PlayerController);
			ControlledShooter = Cast<AShooterCharacter>(PlayerController->GetPawn());
		}

		if (ControlledShooter)
		{
			ControlledShooter->ResetForNewRound();
			PlayerController->ResetIgnoreMoveInput();
			PlayerController->ResetIgnoreLookInput();
			PlayerController->SetInputMode(FInputModeGameOnly());
			PlayerController->SetViewTargetWithBlend(ControlledShooter, 0.0f);

			if (AShooterPlayerController* ShooterController = Cast<AShooterPlayerController>(PlayerController))
			{
				ShooterController->ClientResetAfterRound(ControlledShooter);
			}
		}
	}

	if (IsHumanVsAIMode())
	{
		TArray<AActor*> EnemyActors;
		UGameplayStatics::GetAllActorsOfClass(GetWorld(), AEnemyCharacter::StaticClass(), EnemyActors);
		for (AActor* Actor : EnemyActors)
		{
			if (AEnemyCharacter* EnemyCharacter = Cast<AEnemyCharacter>(Actor))
			{
				EnemyCharacter->ResetForNewRound();
			}
		}
	}
}

bool AShooterGameMode::TryFinishMatch(uint8 WinningTeamByte, int32 WinningTeamScore)
{
	if (!GetWorld() || WinningScore <= 0 || WinningTeamScore < WinningScore || bMatchRestartPending)
	{
		return false;
	}

	bMatchRestartPending = true;
	bRoundRestartPending = false;
	GetWorld()->GetTimerManager().ClearTimer(RoundRestartTimer);

	const int32 Team0Score = GetGameState<AShooterGameState>() ? GetGameState<AShooterGameState>()->GetTeamScore(0) : 0;
	const int32 Team1Score = GetGameState<AShooterGameState>() ? GetGameState<AShooterGameState>()->GetTeamScore(1) : 0;

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (AShooterPlayerController* ShooterController = Cast<AShooterPlayerController>(It->Get()))
		{
			const uint8 LocalTeam = IsMultiplayerMode() ? GetScoringTeamForController(GetWorld(), ShooterController) : 0;
			const bool bLocalWon = LocalTeam == WinningTeamByte;
			const FString ResultText = bLocalWon ? TEXT("\u80dc\u5229\uff01") : TEXT("\u5931\u8d25\uff01");
			const FString NextText = TEXT("\u5373\u5c06\u5f00\u59cb\u65b0\u5c40");
			const FString Message = FString::Printf(TEXT("%s\n%d : %d\n%s"), *ResultText, Team0Score, Team1Score, *NextText);
			const FLinearColor MessageColor = bLocalWon
				? FLinearColor(0.10f, 1.0f, 0.36f, 1.0f)
				: FLinearColor(1.0f, 0.20f, 0.12f, 1.0f);

			ShooterController->ClientShowMatchMessage(Message, MessageColor, MatchRestartDelay);
		}
	}

	GetWorld()->GetTimerManager().SetTimer(
		MatchRestartTimer,
		this,
		&AShooterGameMode::RestartMatchAfterVictory,
		MatchRestartDelay,
		false
	);

	return true;
}

void AShooterGameMode::RestartMatchAfterVictory()
{
	bMatchRestartPending = false;
	bRoundRestartPending = false;

	if (AShooterGameState* ShooterGameState = GetGameState<AShooterGameState>())
	{
		ShooterGameState->ResetTeamScores();
	}
	TeamScores.Empty();
	BroadcastScoreReset();
	RestartRound();
}

void AShooterGameMode::BroadcastScoreReset()
{
	if (!GetWorld())
	{
		return;
	}

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (AShooterPlayerController* ShooterController = Cast<AShooterPlayerController>(It->Get()))
		{
			ShooterController->ClientUpdateScore(0, 0);
			ShooterController->ClientUpdateScore(1, 0);
		}
	}
}
