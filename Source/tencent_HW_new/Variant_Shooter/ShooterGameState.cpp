// Copyright Epic Games, Inc. All Rights Reserved.

#include "ShooterGameState.h"

#include "Net/UnrealNetwork.h"

AShooterGameState::AShooterGameState()
{
	bReplicates = true;
}

void AShooterGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AShooterGameState, PlayerTeamScore);
	DOREPLIFETIME(AShooterGameState, EnemyTeamScore);
}

void AShooterGameState::IncrementTeamScore(uint8 TeamByte)
{
	if (TeamByte == 0)
	{
		++PlayerTeamScore;
	}
	else
	{
		++EnemyTeamScore;
	}

	OnRep_Scores();
}

void AShooterGameState::ResetTeamScores()
{
	PlayerTeamScore = 0;
	EnemyTeamScore = 0;

	OnRep_Scores();
}

int32 AShooterGameState::GetTeamScore(uint8 TeamByte) const
{
	return TeamByte == 0 ? PlayerTeamScore : EnemyTeamScore;
}

void AShooterGameState::OnRep_Scores()
{
	// PlayerControllers pull these replicated values when their local UI is ready.
}
