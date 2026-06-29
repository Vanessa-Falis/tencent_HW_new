// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "ShooterGameState.generated.h"

UCLASS()
class TENCENT_HW_NEW_API AShooterGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	AShooterGameState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	void IncrementTeamScore(uint8 TeamByte);
	void ResetTeamScores();
	int32 GetTeamScore(uint8 TeamByte) const;

protected:
	UPROPERTY(ReplicatedUsing = OnRep_Scores, BlueprintReadOnly, Category = "战斗")
	int32 PlayerTeamScore = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Scores, BlueprintReadOnly, Category = "战斗")
	int32 EnemyTeamScore = 0;

	UFUNCTION()
	void OnRep_Scores();
};
