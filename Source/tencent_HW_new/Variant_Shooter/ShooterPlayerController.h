// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Input/Reply.h"
#include "TimerManager.h"
#include "ShooterPlayerController.generated.h"

class UInputMappingContext;
class AShooterCharacter;
class SBorder;
class STextBlock;
class SWidget;
class UShooterBulletCounterUI;
class UShooterUI;

/**
 *  Simple PlayerController for a first person shooter game
 *  Manages input mappings
 *  Respawns the player pawn when it's destroyed
 */
UCLASS(abstract, config="Game")
class TENCENT_HW_NEW_API AShooterPlayerController : public APlayerController
{
	GENERATED_BODY()
	
protected:

	/** Input mapping contexts for this player */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	/** Mobile controls widget to spawn */
	UPROPERTY(EditAnywhere, Category="Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	/** Pointer to the mobile controls widget */
	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	/** If true, the player will use UMG touch controls even if not playing on mobile platforms */
	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	/** Character class to respawn when the possessed pawn is destroyed */
	UPROPERTY(EditAnywhere, Category="Shooter|Respawn")
	TSubclassOf<AShooterCharacter> CharacterClass;

	/** Type of bullet counter UI widget to spawn */
	UPROPERTY(EditAnywhere, Category="Shooter|UI")
	TSubclassOf<UShooterBulletCounterUI> BulletCounterUIClass;

	/** Type of score UI widget to spawn locally for multiplayer clients */
	UPROPERTY(EditAnywhere, Category="Shooter|UI")
	TSubclassOf<UShooterUI> ShooterUIClass;

	/** Type of main menu widget to spawn when opening the map without a Mode option */
	UPROPERTY(EditAnywhere, Category="Shooter|Menu")
	TSubclassOf<UUserWidget> MainMenuUIClass;

	/** Tag to grant the possessed pawn to flag it as the player */
	UPROPERTY(EditAnywhere, Category="Shooter|Player")
	FName PlayerPawnTag = FName("Player");

	/** Pointer to the bullet counter UI widget */
	UPROPERTY()
	TObjectPtr<UShooterBulletCounterUI> BulletCounterUI;

	UPROPERTY()
	TObjectPtr<UShooterUI> ShooterUI;

	TSharedPtr<SWidget> HitMarkerSlateWidget;
	TSharedPtr<SBorder> HitMarkerPanel;
	TSharedPtr<STextBlock> HitMarkerText;
	TSharedPtr<SWidget> DamageFlashSlateWidget;
	TSharedPtr<SBorder> DamageFlashTop;
	TSharedPtr<SBorder> DamageFlashBottom;
	TSharedPtr<SBorder> DamageFlashLeft;
	TSharedPtr<SBorder> DamageFlashRight;
	TSharedPtr<SWidget> MatchMessageSlateWidget;
	TSharedPtr<SBorder> MatchMessagePanel;
	TSharedPtr<STextBlock> MatchMessageText;
	TSharedPtr<SWidget> MobileTouchOverlaySlateWidget;
	FTimerHandle HitMarkerTimer;
	FTimerHandle DamageFlashTimer;
	FTimerHandle MatchMessageTimer;
	FTimerHandle HudRetryTimer;
	int32 HudRetryAttempts = 0;
	float LastDisplayedLifePercent = 1.0f;
	bool bSuppressNextDamageEffects = false;

protected:

	/** Gameplay Initialization */
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Initialize input bindings */
	virtual void SetupInputComponent() override;

	/** Pawn initialization */
	virtual void OnPossess(APawn* InPawn) override;

	/** Client-side pawn initialization after network possession is acknowledged */
	virtual void AcknowledgePossession(APawn* InPawn) override;

	/** Called if the possessed pawn is destroyed */
	UFUNCTION()
	void OnPawnDestroyed(AActor* DestroyedActor);

	/** Called when the bullet count on the possessed pawn is updated */
	UFUNCTION()
	void OnBulletCountUpdated(int32 MagazineSize, int32 Bullets);

	/** Called when the possessed pawn is damaged */
	UFUNCTION()
	void OnPawnDamaged(float LifePercent);

	/** Returns true if the player should use UMG touch controls */
	bool ShouldUseTouchControls() const;

	void EnsureShooterHUD();

	void BindShooterPawn(APawn* InPawn);

	void UpdateScoreForLocalView(uint8 TeamByte, int32 Score);
	void EnsureViewportHitMarker();
	void EnsureViewportDamageFlash();
	void EnsureViewportMatchMessage();
	void EnsureMobileTouchOverlay();
	void ShowViewportDamageFlash(float LifePercent);
	void HideViewportHitMarker();
	void HideViewportDamageFlash();
	void HideViewportMatchMessage();
	void RetryEnsureShooterHUD();
	AShooterCharacter* GetShooterCharacter() const;
	void HandleMobileFirePressed();
	void HandleMobileFireReleased();
	void HandleMobileAimPressed();
	void HandleMobileAimReleased();
	void HandleMobileJumpPressed();
	void HandleMobileJumpReleased();
	FReply HandleMobileReloadClicked();
	FReply HandleMobileSwitchWeaponClicked();

public:
	AShooterPlayerController();

	UFUNCTION(Client, Reliable)
	void ClientUpdateScore(uint8 TeamByte, int32 Score);

	UFUNCTION(Client, Reliable)
	void ClientUpdateHealth(float LifePercent);

	UFUNCTION(Client, Unreliable)
	void ClientShowHitFeedback(bool bHeadshot, float DamageAmount);

	UFUNCTION(Client, Reliable)
	void ClientShowMatchMessage(const FString& Message, FLinearColor MessageColor, float Duration);

	UFUNCTION(Client, Reliable)
	void ClientResetAfterRound(AShooterCharacter* RoundPawn);

	UFUNCTION(BlueprintCallable, Exec, Category = "Shooter|Menu", meta = (DisplayName = "开始人机模式"))
	void StartAIGame(const FString& MapName = TEXT(""));

	UFUNCTION(BlueprintCallable, Exec, Category = "Shooter|Menu", meta = (DisplayName = "创建联机房间"))
	void HostMultiplayerGame(const FString& MapName = TEXT(""));

	UFUNCTION(BlueprintCallable, Exec, Category = "Shooter|Menu", meta = (DisplayName = "创建监听服务器"))
	void HostListenServer(const FString& MapName = TEXT(""));

	UFUNCTION(BlueprintCallable, Exec, Category = "Shooter|Menu", meta = (DisplayName = "加入联机房间"))
	void JoinServer(const FString& Address);
};
