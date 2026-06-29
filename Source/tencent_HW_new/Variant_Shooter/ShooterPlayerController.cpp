// Copyright Epic Games, Inc. All Rights Reserved.


#include "Variant_Shooter/ShooterPlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerStart.h"
#include "ShooterCharacter.h"
#include "ShooterGameState.h"
#include "ShooterHUD.h"
#include "ShooterMenuLibrary.h"
#include "ShooterBulletCounterUI.h"
#include "ShooterMainMenuWidget.h"
#include "ShooterUI.h"
#include "DamageOverlayWidget.h"
#include "tencent_HW_new.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/EditableText.h"
#include "Components/EditableTextBox.h"
#include "Components/Image.h"
#include "Components/MultiLineEditableText.h"
#include "Components/MultiLineEditableTextBox.h"
#include "Components/ProgressBar.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SVirtualJoystick.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/Anchors.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	TMap<AShooterPlayerController*, TWeakObjectPtr<UDamageOverlayWidget>> DamageOverlayWidgets;

	bool IsYellowish(const FLinearColor& Color)
	{
		return Color.A > 0.05f && Color.R > 0.55f && Color.G > 0.38f && Color.B < 0.22f;
	}

	UDamageOverlayWidget* EnsureDamageOverlay(AShooterPlayerController* Controller)
	{
		if (TWeakObjectPtr<UDamageOverlayWidget>* ExistingWidget = DamageOverlayWidgets.Find(Controller))
		{
			if (ExistingWidget->IsValid())
			{
				return ExistingWidget->Get();
			}
		}

		UDamageOverlayWidget* Widget = CreateWidget<UDamageOverlayWidget>(
			Controller,
			UDamageOverlayWidget::StaticClass(),
			FName(TEXT("RuntimeDamageOverlay"))
		);

		if (Widget)
		{
			Widget->AddToPlayerScreen(80);
			Widget->SetAnchorsInViewport(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
			Widget->SetAlignmentInViewport(FVector2D::ZeroVector);
			DamageOverlayWidgets.Add(Controller, Widget);
		}

		return Widget;
	}

	void TriggerDamageOverlay(AShooterPlayerController* Controller, float LifePercent)
	{
		if (!Controller || !Controller->IsLocalPlayerController())
		{
			return;
		}

		if (UDamageOverlayWidget* Widget = EnsureDamageOverlay(Controller))
		{
			Widget->ShowDamage(LifePercent);
		}
	}

	void RestyleLegacyDamageFlash(UShooterBulletCounterUI* BulletCounterUI)
	{
		if (!BulletCounterUI || !BulletCounterUI->WidgetTree)
		{
			return;
		}

		BulletCounterUI->WidgetTree->ForEachWidget(
			[](UWidget* Widget)
			{
				if (UImage* Image = Cast<UImage>(Widget))
				{
					const FLinearColor Color = Image->GetColorAndOpacity();
					if (IsYellowish(Color))
					{
						Image->SetColorAndOpacity(FLinearColor(0.75f, 0.02f, 0.0f, FMath::Min(Color.A, 0.18f)));
					}
				}
				else if (UBorder* Border = Cast<UBorder>(Widget))
				{
					const FLinearColor Color = Border->GetBrushColor();
					if (IsYellowish(Color))
					{
						Border->SetBrushColor(FLinearColor(0.75f, 0.02f, 0.0f, FMath::Min(Color.A, 0.18f)));
					}
				}
			}
		);
	}

	void SuppressLegacyDamageFlash(UShooterBulletCounterUI* BulletCounterUI)
	{
		if (!BulletCounterUI || !BulletCounterUI->WidgetTree)
		{
			return;
		}

		BulletCounterUI->WidgetTree->ForEachWidget(
			[](UWidget* Widget)
			{
				if (UImage* Image = Cast<UImage>(Widget))
				{
					if (IsYellowish(Image->GetColorAndOpacity()))
					{
						Image->SetColorAndOpacity(FLinearColor(0.75f, 0.02f, 0.0f, 0.0f));
						Image->SetVisibility(ESlateVisibility::Collapsed);
					}
				}
				else if (UBorder* Border = Cast<UBorder>(Widget))
				{
					if (IsYellowish(Border->GetBrushColor()))
					{
						Border->SetBrushColor(FLinearColor(0.75f, 0.02f, 0.0f, 0.0f));
						Border->SetVisibility(ESlateVisibility::Collapsed);
					}
				}
			}
		);
	}

	void UpdateHealthProgressBars(UShooterBulletCounterUI* BulletCounterUI, float LifePercent)
	{
		if (!BulletCounterUI || !BulletCounterUI->WidgetTree)
		{
			return;
		}

		const float ClampedLifePercent = FMath::Clamp(LifePercent, 0.0f, 1.0f);

		BulletCounterUI->WidgetTree->ForEachWidget(
			[ClampedLifePercent](UWidget* Widget)
			{
				if (UProgressBar* ProgressBar = Cast<UProgressBar>(Widget))
				{
					const FString WidgetName = ProgressBar->GetName();
					const bool bLooksLikeHealth =
						WidgetName.Contains(TEXT("Health"))
						|| WidgetName.Contains(TEXT("HP"))
						|| WidgetName.Contains(TEXT("Life"))
						|| WidgetName.Contains(TEXT("血"));

					// This HUD usually only has one progress bar. If the name is generic,
					// still update it so health does not freeze after disabling BP_Damaged.
					if (bLooksLikeHealth || WidgetName.Contains(TEXT("Progress")))
					{
						ProgressBar->SetPercent(ClampedLifePercent);
					}
				}
			}
		);
	}

	void LockEditableGameplayText(UUserWidget* InWidget)
	{
		if (!InWidget || !InWidget->WidgetTree)
		{
			return;
		}

		InWidget->WidgetTree->ForEachWidget(
			[](UWidget* Widget)
			{
				if (!Widget)
				{
					return;
				}

				if (UEditableTextBox* EditableTextBox = Cast<UEditableTextBox>(Widget))
				{
					EditableTextBox->SetIsReadOnly(true);
					EditableTextBox->SetVisibility(ESlateVisibility::HitTestInvisible);
				}
				else if (UEditableText* EditableText = Cast<UEditableText>(Widget))
				{
					EditableText->SetIsReadOnly(true);
					EditableText->SetVisibility(ESlateVisibility::HitTestInvisible);
				}
				else if (UMultiLineEditableTextBox* MultiLineEditableTextBox = Cast<UMultiLineEditableTextBox>(Widget))
				{
					MultiLineEditableTextBox->SetIsReadOnly(true);
					MultiLineEditableTextBox->SetVisibility(ESlateVisibility::HitTestInvisible);
				}
				else if (UMultiLineEditableText* MultiLineEditableText = Cast<UMultiLineEditableText>(Widget))
				{
					MultiLineEditableText->SetIsReadOnly(true);
					MultiLineEditableText->SetVisibility(ESlateVisibility::HitTestInvisible);
				}
			}
		);
	}

	TSharedRef<SWidget> MakeMobileLabel(const FText& Text)
	{
		return SNew(SBorder)
			.Visibility(EVisibility::HitTestInvisible)
			.BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
			.BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.38f))
			.Padding(FMargin(10.0f, 4.0f))
			[
				SNew(STextBlock)
				.Text(Text)
				.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 15))
				.ColorAndOpacity(FLinearColor::White)
				.ShadowOffset(FVector2D(1.0f, 1.0f))
				.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.9f))
			];
	}

	TSharedRef<SWidget> MakeMobileActionButton(const FText& Text, const FLinearColor& BackgroundColor = FLinearColor(0.02f, 0.02f, 0.02f, 0.58f))
	{
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
			.BorderBackgroundColor(BackgroundColor)
			.Padding(FMargin(4.0f))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text(Text)
				.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 16))
				.ColorAndOpacity(FLinearColor::White)
				.Justification(ETextJustify::Center)
				.ShadowOffset(FVector2D(1.0f, 1.0f))
				.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.9f))
			];
	}

	FString ResolveTravelMap(const UObject* WorldContextObject, const FString& RequestedMap)
	{
		return RequestedMap.IsEmpty()
			? UGameplayStatics::GetCurrentLevelName(WorldContextObject, true)
			: RequestedMap;
	}

	FString BuildShooterModeTravelOptions(const FString& ModeOption, bool bListen)
	{
		constexpr const TCHAR* ShooterGameModeUrlOption = TEXT("game=/Game/Variant_Shooter/Blueprints/BP_ShooterGameMode.BP_ShooterGameMode_C");
		return bListen
			? FString::Printf(TEXT("listen?Mode=%s?%s"), *ModeOption, ShooterGameModeUrlOption)
			: FString::Printf(TEXT("Mode=%s?%s"), *ModeOption, ShooterGameModeUrlOption);
	}

	void PinWidgetToFullViewport(UUserWidget* Widget)
	{
		if (!Widget)
		{
			return;
		}

		Widget->SetAnchorsInViewport(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		Widget->SetAlignmentInViewport(FVector2D::ZeroVector);
		Widget->SetPositionInViewport(FVector2D::ZeroVector, false);
	}

	uint8 GetLocalScoreTeamByte(const AShooterPlayerController* Controller)
	{
		const UWorld* World = Controller ? Controller->GetWorld() : nullptr;
		if (World && World->GetNetMode() == NM_Client)
		{
			return 1;
		}

		return 0;
	}

	uint8 MapScoreTeamForLocalView(const AShooterPlayerController* Controller, uint8 TeamByte)
	{
		const uint8 LocalTeamByte = GetLocalScoreTeamByte(Controller);
		if (LocalTeamByte == 0)
		{
			return TeamByte == 0 ? 0 : 1;
		}

		return TeamByte == LocalTeamByte ? 0 : 1;
	}

	void SuppressLegacyCrosshair(UShooterUI* InShooterUI)
	{
		if (!InShooterUI || !InShooterUI->WidgetTree)
		{
			return;
		}

		InShooterUI->WidgetTree->ForEachWidget(
			[](UWidget* Widget)
			{
				if (!Widget)
				{
					return;
				}

				const FString WidgetName = Widget->GetName();
				const bool bNamedLikeCrosshair =
					WidgetName.Contains(TEXT("Crosshair"))
					|| WidgetName.Contains(TEXT("Reticle"))
					|| WidgetName.Contains(TEXT("Center"))
					|| WidgetName.Contains(TEXT("Aim"))
					|| WidgetName.Contains(TEXT("Dot"))
					|| WidgetName.Contains(TEXT("zhunxing"))
					|| WidgetName.Contains(TEXT("ZhunXing"))
					|| WidgetName.Contains(TEXT("\u51c6\u661f"));

				if (bNamedLikeCrosshair && Cast<UImage>(Widget))
				{
					Widget->SetVisibility(ESlateVisibility::Collapsed);
				}
			}
		);
	}

}

AShooterPlayerController::AShooterPlayerController()
{
	MainMenuUIClass = UShooterMainMenuWidget::StaticClass();

	static ConstructorHelpers::FClassFinder<UShooterBulletCounterUI> BulletCounterWidgetFinder(TEXT("/Game/Variant_Shooter/UI/UI_ShooterBulletCounter"));
	if (BulletCounterWidgetFinder.Succeeded())
	{
		BulletCounterUIClass = BulletCounterWidgetFinder.Class;
	}

	static ConstructorHelpers::FClassFinder<UShooterUI> ShooterUIWidgetFinder(TEXT("/Game/Variant_Shooter/UI/UI_Shooter"));
	if (ShooterUIWidgetFinder.Succeeded())
	{
		ShooterUIClass = ShooterUIWidgetFinder.Class;
	}
}

void AShooterPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		ClientSetHUD(AShooterHUD::StaticClass());
	}

	// only spawn touch controls on local player controllers
	if (IsLocalPlayerController())
	{
		if (ShouldUseTouchControls())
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

		if (!UShooterMenuLibrary::MenuShouldShowMainMenu(this))
		{
			EnsureShooterHUD();
		}
		else
		{
			UShooterMenuLibrary::ShowMainMenuIfNeeded(this, UShooterMainMenuWidget::StaticClass());
		}
		
	}

	if (IsLocalPlayerController() && GetWorld())
	{
		HudRetryAttempts = 0;
		GetWorld()->GetTimerManager().SetTimer(
			HudRetryTimer,
			this,
			&AShooterPlayerController::RetryEnsureShooterHUD,
			0.2f,
			true
		);
	}

	BindShooterPawn(GetPawn());

	if (IsLocalPlayerController() && GetWorld())
	{
		TWeakObjectPtr<AShooterPlayerController> WeakThis(this);
		FTimerHandle CloseMenuTimer;
		GetWorld()->GetTimerManager().SetTimer(
			CloseMenuTimer,
			FTimerDelegate::CreateLambda(
				[WeakThis]()
				{
					if (AShooterPlayerController* Controller = WeakThis.Get())
					{
						UShooterMenuLibrary::MenuCloseMainMenuIfPlaying(Controller);
						if (!UShooterMenuLibrary::MenuShouldShowMainMenu(Controller))
						{
							Controller->EnsureShooterHUD();
						}
					}
				}
			),
			0.15f,
			false
		);
	}
}

void AShooterPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GEngine && GEngine->GameViewport)
	{
		if (ULocalPlayer* LocalPlayer = GetLocalPlayer())
		{
			if (HitMarkerSlateWidget.IsValid())
			{
				GEngine->GameViewport->RemoveViewportWidgetForPlayer(LocalPlayer, HitMarkerSlateWidget.ToSharedRef());
			}

			if (DamageFlashSlateWidget.IsValid())
			{
				GEngine->GameViewport->RemoveViewportWidgetForPlayer(LocalPlayer, DamageFlashSlateWidget.ToSharedRef());
			}

			if (MatchMessageSlateWidget.IsValid())
			{
				GEngine->GameViewport->RemoveViewportWidgetForPlayer(LocalPlayer, MatchMessageSlateWidget.ToSharedRef());
			}

			if (MobileTouchOverlaySlateWidget.IsValid())
			{
				GEngine->GameViewport->RemoveViewportWidgetForPlayer(LocalPlayer, MobileTouchOverlaySlateWidget.ToSharedRef());
			}
		}
	}

	HitMarkerSlateWidget.Reset();
	HitMarkerPanel.Reset();
	HitMarkerText.Reset();
	DamageFlashSlateWidget.Reset();
	DamageFlashTop.Reset();
	DamageFlashBottom.Reset();
	DamageFlashLeft.Reset();
	DamageFlashRight.Reset();
	MatchMessageSlateWidget.Reset();
	MatchMessagePanel.Reset();
	MatchMessageText.Reset();
	MobileTouchOverlaySlateWidget.Reset();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HitMarkerTimer);
		World->GetTimerManager().ClearTimer(DamageFlashTimer);
		World->GetTimerManager().ClearTimer(MatchMessageTimer);
		World->GetTimerManager().ClearTimer(HudRetryTimer);
	}

	Super::EndPlay(EndPlayReason);
}

void AShooterPlayerController::EnsureShooterHUD()
{
	if (!IsLocalPlayerController() || UShooterMenuLibrary::MenuShouldShowMainMenu(this))
	{
		return;
	}

	if (!BulletCounterUIClass)
	{
		BulletCounterUIClass = LoadClass<UShooterBulletCounterUI>(
			nullptr,
			TEXT("/Game/Variant_Shooter/UI/UI_ShooterBulletCounter.UI_ShooterBulletCounter_C")
		);
	}

	if (!ShooterUIClass)
	{
		ShooterUIClass = LoadClass<UShooterUI>(
			nullptr,
			TEXT("/Game/Variant_Shooter/UI/UI_Shooter.UI_Shooter_C")
		);
	}

	if (!IsValid(BulletCounterUI) && BulletCounterUIClass)
	{
		BulletCounterUI = CreateWidget<UShooterBulletCounterUI>(this, BulletCounterUIClass);
	}

	if (BulletCounterUI)
	{
		if (!BulletCounterUI->IsInViewport())
		{
			BulletCounterUI->AddToPlayerScreen(0);
		}

		SuppressLegacyDamageFlash(BulletCounterUI);
		LockEditableGameplayText(BulletCounterUI);
	}
	else if (!BulletCounterUIClass)
	{
		UE_LOG(Logtencent_HW_new, Error, TEXT("BulletCounterUIClass is not set on BP_ShooterPlayerController."));
	}

	if (!IsValid(ShooterUI) && ShooterUIClass)
	{
		ShooterUI = CreateWidget<UShooterUI>(this, ShooterUIClass);
	}

	if (ShooterUI)
	{
		if (!ShooterUI->IsInViewport())
		{
			ShooterUI->AddToPlayerScreen(1);
		}
		ShooterUI->SetVisibility(ESlateVisibility::HitTestInvisible);
		SuppressLegacyCrosshair(ShooterUI);
		LockEditableGameplayText(ShooterUI);

		if (const AShooterGameState* ShooterGameState = GetWorld() ? GetWorld()->GetGameState<AShooterGameState>() : nullptr)
		{
			UpdateScoreForLocalView(0, ShooterGameState->GetTeamScore(0));
			UpdateScoreForLocalView(1, ShooterGameState->GetTeamScore(1));
		}
	}
	else if (!ShooterUIClass)
	{
		UE_LOG(Logtencent_HW_new, Error, TEXT("ShooterUIClass is not set on BP_ShooterPlayerController."));
	}

	EnsureViewportHitMarker();
	EnsureViewportDamageFlash();
	EnsureMobileTouchOverlay();
}

void AShooterPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// add the input mapping contexts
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

void AShooterPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	BindShooterPawn(InPawn);
	EnsureShooterHUD();
}

void AShooterPlayerController::AcknowledgePossession(APawn* InPawn)
{
	Super::AcknowledgePossession(InPawn);

	BindShooterPawn(InPawn);
	EnsureShooterHUD();
}

void AShooterPlayerController::BindShooterPawn(APawn* InPawn)
{
	if (!InPawn)
	{
		return;
	}

	// subscribe to the pawn's OnDestroyed delegate
	InPawn->OnDestroyed.RemoveDynamic(this, &AShooterPlayerController::OnPawnDestroyed);
	InPawn->OnDestroyed.AddDynamic(this, &AShooterPlayerController::OnPawnDestroyed);

	// is this a shooter character?
	if (AShooterCharacter* ShooterCharacter = Cast<AShooterCharacter>(InPawn))
	{
		bSuppressNextDamageEffects = true;

		// add the player tag
		ShooterCharacter->Tags.Add(PlayerPawnTag);

		// subscribe to the pawn's delegates
		ShooterCharacter->OnBulletCountUpdated.RemoveDynamic(this, &AShooterPlayerController::OnBulletCountUpdated);
		ShooterCharacter->OnBulletCountUpdated.AddDynamic(this, &AShooterPlayerController::OnBulletCountUpdated);

		ShooterCharacter->OnDamaged.RemoveDynamic(this, &AShooterPlayerController::OnPawnDamaged);
		ShooterCharacter->OnDamaged.AddDynamic(this, &AShooterPlayerController::OnPawnDamaged);

		// force update the life bar
		ShooterCharacter->OnDamaged.Broadcast(ShooterCharacter->GetLifePercent());
	}
}

void AShooterPlayerController::OnPawnDestroyed(AActor* DestroyedActor)
{
	if (!HasAuthority())
	{
		return;
	}

	// reset the bullet counter HUD
	if (IsValid(BulletCounterUI))
	{
		BulletCounterUI->BP_UpdateBulletCounter(0, 0);
	}

	// find the player start
	TArray<AActor*> ActorList;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), APlayerStart::StaticClass(), ActorList);

	if (ActorList.Num() > 0)
	{
		// select a random player start
		AActor* RandomPlayerStart = ActorList[FMath::RandRange(0, ActorList.Num() - 1)];

		// spawn a character at the player start
		const FTransform SpawnTransform = RandomPlayerStart->GetActorTransform();

		if (AShooterCharacter* RespawnedCharacter = GetWorld()->SpawnActor<AShooterCharacter>(CharacterClass, SpawnTransform))
		{
			// possess the character
			Possess(RespawnedCharacter);
		}
	}
}

void AShooterPlayerController::OnBulletCountUpdated(int32 MagazineSize, int32 Bullets)
{
	EnsureShooterHUD();

	// update the UI
	if (BulletCounterUI)
	{
		BulletCounterUI->BP_UpdateBulletCounter(MagazineSize, Bullets);
		LockEditableGameplayText(BulletCounterUI);
	}
}

void AShooterPlayerController::OnPawnDamaged(float LifePercent)
{
	EnsureShooterHUD();

	const float ClampedLifePercent = FMath::Clamp(LifePercent, 0.0f, 1.0f);
	const bool bTookDamage = !bSuppressNextDamageEffects && ClampedLifePercent < LastDisplayedLifePercent - 0.001f;
	if (bSuppressNextDamageEffects)
	{
		LastDisplayedLifePercent = FMath::Max(LastDisplayedLifePercent, ClampedLifePercent);
		bSuppressNextDamageEffects = false;
	}
	else
	{
		LastDisplayedLifePercent = ClampedLifePercent;
	}

	if (IsValid(BulletCounterUI))
	{
		UpdateHealthProgressBars(BulletCounterUI, ClampedLifePercent);
		SuppressLegacyDamageFlash(BulletCounterUI);
	}

	if (bTookDamage)
	{
		TriggerDamageOverlay(this, ClampedLifePercent);
		ShowViewportDamageFlash(ClampedLifePercent);
	}
}

bool AShooterPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

AShooterCharacter* AShooterPlayerController::GetShooterCharacter() const
{
	return Cast<AShooterCharacter>(GetPawn());
}

void AShooterPlayerController::HandleMobileFirePressed()
{
	if (AShooterCharacter* ShooterCharacter = GetShooterCharacter())
	{
		ShooterCharacter->DoStartFiring();
	}
}

void AShooterPlayerController::HandleMobileFireReleased()
{
	if (AShooterCharacter* ShooterCharacter = GetShooterCharacter())
	{
		ShooterCharacter->DoStopFiring();
	}
}

void AShooterPlayerController::HandleMobileAimPressed()
{
	if (AShooterCharacter* ShooterCharacter = GetShooterCharacter())
	{
		ShooterCharacter->DoStartAiming();
	}
}

void AShooterPlayerController::HandleMobileAimReleased()
{
	if (AShooterCharacter* ShooterCharacter = GetShooterCharacter())
	{
		ShooterCharacter->DoStopAiming();
	}
}

void AShooterPlayerController::HandleMobileJumpPressed()
{
	if (AShooterCharacter* ShooterCharacter = GetShooterCharacter())
	{
		ShooterCharacter->DoJumpStart();
	}
}

void AShooterPlayerController::HandleMobileJumpReleased()
{
	if (AShooterCharacter* ShooterCharacter = GetShooterCharacter())
	{
		ShooterCharacter->DoJumpEnd();
	}
}

FReply AShooterPlayerController::HandleMobileReloadClicked()
{
	if (AShooterCharacter* ShooterCharacter = GetShooterCharacter())
	{
		ShooterCharacter->DoReload();
	}

	return FReply::Handled();
}

FReply AShooterPlayerController::HandleMobileSwitchWeaponClicked()
{
	if (AShooterCharacter* ShooterCharacter = GetShooterCharacter())
	{
		ShooterCharacter->DoSwitchWeapon();
	}

	return FReply::Handled();
}

void AShooterPlayerController::UpdateScoreForLocalView(uint8 TeamByte, int32 Score)
{
	if (ShooterUI)
	{
		ShooterUI->BP_UpdateScore(MapScoreTeamForLocalView(this, TeamByte), Score);
	}
}

void AShooterPlayerController::EnsureViewportHitMarker()
{
	if (!IsLocalPlayerController() || HitMarkerSlateWidget.IsValid())
	{
		return;
	}

	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	if (!LocalPlayer || !GEngine || !GEngine->GameViewport)
	{
		return;
	}

	HitMarkerSlateWidget =
		SNew(SOverlay)
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SAssignNew(HitMarkerPanel, SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
			.BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.30f))
			.Padding(FMargin(10.0f, 4.0f))
			.Visibility(EVisibility::Collapsed)
			[
				SAssignNew(HitMarkerText, STextBlock)
				.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 16))
				.ColorAndOpacity(FLinearColor(0.1f, 1.0f, 0.35f, 1.0f))
				.Text(FText::GetEmpty())
				.ShadowOffset(FVector2D(1.0f, 1.0f))
				.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.85f))
			]
		];

	GEngine->GameViewport->AddViewportWidgetForPlayer(LocalPlayer, HitMarkerSlateWidget.ToSharedRef(), 210);
}

void AShooterPlayerController::EnsureViewportDamageFlash()
{
	if (!IsLocalPlayerController() || DamageFlashSlateWidget.IsValid())
	{
		return;
	}

	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	if (!LocalPlayer || !GEngine || !GEngine->GameViewport)
	{
		return;
	}

	const FLinearColor HiddenColor(1.0f, 0.0f, 0.0f, 0.0f);

	DamageFlashSlateWidget =
		SNew(SOverlay)

		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Top)
		[
			SNew(SBox)
			.HeightOverride(100.0f)
			[
				SAssignNew(DamageFlashTop, SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
				.BorderBackgroundColor(HiddenColor)
				.Visibility(EVisibility::Collapsed)
			]
		]

		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Bottom)
		[
			SNew(SBox)
			.HeightOverride(120.0f)
			[
				SAssignNew(DamageFlashBottom, SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
				.BorderBackgroundColor(HiddenColor)
				.Visibility(EVisibility::Collapsed)
			]
		]

		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Fill)
		[
			SNew(SBox)
			.WidthOverride(110.0f)
			[
				SAssignNew(DamageFlashLeft, SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
				.BorderBackgroundColor(HiddenColor)
				.Visibility(EVisibility::Collapsed)
			]
		]

		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Fill)
		[
			SNew(SBox)
			.WidthOverride(110.0f)
			[
				SAssignNew(DamageFlashRight, SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
				.BorderBackgroundColor(HiddenColor)
				.Visibility(EVisibility::Collapsed)
			]
		];

	GEngine->GameViewport->AddViewportWidgetForPlayer(LocalPlayer, DamageFlashSlateWidget.ToSharedRef(), 205);
}

void AShooterPlayerController::EnsureViewportMatchMessage()
{
	if (!IsLocalPlayerController() || MatchMessageSlateWidget.IsValid())
	{
		return;
	}

	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	if (!LocalPlayer || !GEngine || !GEngine->GameViewport)
	{
		return;
	}

	MatchMessageSlateWidget =
		SNew(SOverlay)
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SAssignNew(MatchMessagePanel, SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
			.BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.62f))
			.Padding(FMargin(36.0f, 22.0f))
			.Visibility(EVisibility::Collapsed)
			[
				SAssignNew(MatchMessageText, STextBlock)
				.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 30))
				.ColorAndOpacity(FLinearColor::White)
				.Text(FText::GetEmpty())
				.Justification(ETextJustify::Center)
				.ShadowOffset(FVector2D(2.0f, 2.0f))
				.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.9f))
			]
		];

	GEngine->GameViewport->AddViewportWidgetForPlayer(LocalPlayer, MatchMessageSlateWidget.ToSharedRef(), 300);
}

void AShooterPlayerController::EnsureMobileTouchOverlay()
{
	if (!IsLocalPlayerController()
		|| MobileTouchOverlaySlateWidget.IsValid()
		|| !ShouldUseTouchControls()
		|| UShooterMenuLibrary::MenuShouldShowMainMenu(this))
	{
		return;
	}

	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	if (!LocalPlayer || !GEngine || !GEngine->GameViewport)
	{
		return;
	}

	constexpr float FireButtonSize = 104.0f;
	constexpr float MainButtonSize = 78.0f;
	constexpr float SmallButtonWidth = 74.0f;
	constexpr float SmallButtonHeight = 50.0f;

	MobileTouchOverlaySlateWidget =
		SNew(SOverlay)

		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(76.0f, 0.0f, 0.0f, 96.0f))
		[
			MakeMobileLabel(FText::FromString(TEXT("\u79fb\u52a8")))
		]

		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(0.0f, 0.0f, 34.0f, 232.0f))
		[
			SNew(SBox)
			.WidthOverride(FireButtonSize)
			.HeightOverride(FireButtonSize)
			[
				SNew(SButton)
				.ContentPadding(FMargin(0.0f))
				.ButtonColorAndOpacity(FLinearColor(0.32f, 0.02f, 0.02f, 0.86f))
				.OnPressed(FSimpleDelegate::CreateUObject(this, &AShooterPlayerController::HandleMobileFirePressed))
				.OnReleased(FSimpleDelegate::CreateUObject(this, &AShooterPlayerController::HandleMobileFireReleased))
				[
					MakeMobileActionButton(FText::FromString(TEXT("\u5f00\u706b")), FLinearColor(0.24f, 0.02f, 0.02f, 0.72f))
				]
			]
		]

		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(0.0f, 0.0f, 42.0f, 360.0f))
		[
			SNew(SBox)
			.WidthOverride(MainButtonSize)
			.HeightOverride(MainButtonSize)
			[
				SNew(SButton)
				.ContentPadding(FMargin(0.0f))
				.ButtonColorAndOpacity(FLinearColor(0.08f, 0.08f, 0.08f, 0.78f))
				.OnPressed(FSimpleDelegate::CreateUObject(this, &AShooterPlayerController::HandleMobileJumpPressed))
				.OnReleased(FSimpleDelegate::CreateUObject(this, &AShooterPlayerController::HandleMobileJumpReleased))
				[
					MakeMobileActionButton(FText::FromString(TEXT("\u8df3\u8dc3")))
				]
			]
		]

		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(0.0f, 0.0f, 36.0f, 44.0f))
		[
			SNew(SBox)
			.WidthOverride(MainButtonSize)
			.HeightOverride(MainButtonSize)
			[
				SNew(SButton)
				.ContentPadding(FMargin(0.0f))
				.ButtonColorAndOpacity(FLinearColor(0.08f, 0.08f, 0.08f, 0.78f))
				.OnClicked(FOnClicked::CreateUObject(this, &AShooterPlayerController::HandleMobileReloadClicked))
				[
					MakeMobileActionButton(FText::FromString(TEXT("\u6362\u5f39")))
				]
			]
		]

		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(0.0f, 0.0f, 126.0f, 44.0f))
		[
			SNew(SBox)
			.WidthOverride(SmallButtonWidth)
			.HeightOverride(SmallButtonHeight)
			[
				SNew(SButton)
				.ContentPadding(FMargin(0.0f))
				.ButtonColorAndOpacity(FLinearColor(0.08f, 0.08f, 0.08f, 0.76f))
				.OnPressed(FSimpleDelegate::CreateUObject(this, &AShooterPlayerController::HandleMobileAimPressed))
				.OnReleased(FSimpleDelegate::CreateUObject(this, &AShooterPlayerController::HandleMobileAimReleased))
				[
					MakeMobileActionButton(FText::FromString(TEXT("\u5f00\u955c")))
				]
			]
		]

		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(0.0f, 0.0f, 126.0f, 104.0f))
		[
			SNew(SBox)
			.WidthOverride(SmallButtonWidth)
			.HeightOverride(SmallButtonHeight)
			[
				SNew(SButton)
				.ContentPadding(FMargin(0.0f))
				.ButtonColorAndOpacity(FLinearColor(0.08f, 0.08f, 0.08f, 0.76f))
				.OnClicked(FOnClicked::CreateUObject(this, &AShooterPlayerController::HandleMobileSwitchWeaponClicked))
				[
					MakeMobileActionButton(FText::FromString(TEXT("\u5207\u67aa")))
				]
			]
		];

	GEngine->GameViewport->AddViewportWidgetForPlayer(LocalPlayer, MobileTouchOverlaySlateWidget.ToSharedRef(), 260);
}

void AShooterPlayerController::ShowViewportDamageFlash(float LifePercent)
{
	if (LifePercent >= 0.999f)
	{
		return;
	}

	EnsureViewportDamageFlash();

	const float MissingLife = FMath::Clamp(1.0f - LifePercent, 0.0f, 1.0f);
	const float Alpha = FMath::Clamp(0.20f + MissingLife * 0.20f, 0.20f, 0.40f);
	const FLinearColor FlashColor(1.0f, 0.02f, 0.0f, Alpha);

	const auto ShowEdge = [FlashColor](const TSharedPtr<SBorder>& Edge)
	{
		if (Edge.IsValid())
		{
			Edge->SetBorderBackgroundColor(FlashColor);
			Edge->SetVisibility(EVisibility::HitTestInvisible);
		}
	};

	ShowEdge(DamageFlashTop);
	ShowEdge(DamageFlashBottom);
	ShowEdge(DamageFlashLeft);
	ShowEdge(DamageFlashRight);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DamageFlashTimer);
		World->GetTimerManager().SetTimer(
			DamageFlashTimer,
			this,
			&AShooterPlayerController::HideViewportDamageFlash,
			0.32f,
			false
		);
	}
}

void AShooterPlayerController::HideViewportHitMarker()
{
	if (HitMarkerPanel.IsValid())
	{
		HitMarkerPanel->SetVisibility(EVisibility::Collapsed);
	}
}

void AShooterPlayerController::HideViewportDamageFlash()
{
	const auto HideEdge = [](const TSharedPtr<SBorder>& Edge)
	{
		if (Edge.IsValid())
		{
			Edge->SetVisibility(EVisibility::Collapsed);
		}
	};

	HideEdge(DamageFlashTop);
	HideEdge(DamageFlashBottom);
	HideEdge(DamageFlashLeft);
	HideEdge(DamageFlashRight);
}

void AShooterPlayerController::HideViewportMatchMessage()
{
	if (MatchMessagePanel.IsValid())
	{
		MatchMessagePanel->SetVisibility(EVisibility::Collapsed);
	}
}

void AShooterPlayerController::RetryEnsureShooterHUD()
{
	++HudRetryAttempts;

	if (!UShooterMenuLibrary::MenuShouldShowMainMenu(this))
	{
		EnsureShooterHUD();
	}

	if ((HitMarkerSlateWidget.IsValid() && DamageFlashSlateWidget.IsValid()) || HudRetryAttempts >= 30)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(HudRetryTimer);
		}
	}
}

void AShooterPlayerController::ClientUpdateScore_Implementation(uint8 TeamByte, int32 Score)
{
	EnsureShooterHUD();

	UpdateScoreForLocalView(TeamByte, Score);
}

void AShooterPlayerController::ClientUpdateHealth_Implementation(float LifePercent)
{
	OnPawnDamaged(LifePercent);
}

void AShooterPlayerController::ClientShowHitFeedback_Implementation(bool bHeadshot, float DamageAmount)
{
	EnsureShooterHUD();
	EnsureViewportHitMarker();

	if (!HitMarkerPanel.IsValid() || !HitMarkerText.IsValid())
	{
		return;
	}

	const FLinearColor FeedbackColor = bHeadshot
		? FLinearColor(1.0f, 0.82f, 0.08f, 1.0f)
		: FLinearColor(0.10f, 1.0f, 0.36f, 1.0f);

	HitMarkerText->SetColorAndOpacity(FeedbackColor);
	HitMarkerText->SetText(FText::FromString(
		FString::Printf(TEXT("%s  -%.0f"), bHeadshot ? TEXT("\u7206\u5934") : TEXT("\u547d\u4e2d"), DamageAmount)
	));
	HitMarkerPanel->SetVisibility(EVisibility::HitTestInvisible);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HitMarkerTimer);
		World->GetTimerManager().SetTimer(
			HitMarkerTimer,
			this,
			&AShooterPlayerController::HideViewportHitMarker,
			bHeadshot ? 0.42f : 0.32f,
			false
		);
	}
}

void AShooterPlayerController::ClientShowMatchMessage_Implementation(const FString& Message, FLinearColor MessageColor, float Duration)
{
	EnsureShooterHUD();
	EnsureViewportMatchMessage();

	if (!MatchMessagePanel.IsValid() || !MatchMessageText.IsValid())
	{
		return;
	}

	MatchMessageText->SetText(FText::FromString(Message));
	MatchMessageText->SetColorAndOpacity(MessageColor);
	MatchMessagePanel->SetVisibility(EVisibility::HitTestInvisible);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(MatchMessageTimer);
		World->GetTimerManager().SetTimer(
			MatchMessageTimer,
			this,
			&AShooterPlayerController::HideViewportMatchMessage,
			FMath::Max(Duration, 0.1f),
			false
		);
	}
}

void AShooterPlayerController::ClientResetAfterRound_Implementation(AShooterCharacter* RoundPawn)
{
	APawn* PawnToBind = nullptr;
	if (RoundPawn)
	{
		PawnToBind = RoundPawn;
	}
	else
	{
		PawnToBind = GetPawn();
	}

	BindShooterPawn(PawnToBind);

	ResetIgnoreMoveInput();
	ResetIgnoreLookInput();
	SetInputMode(FInputModeGameOnly());

	if (RoundPawn)
	{
		SetViewTargetWithBlend(RoundPawn, 0.0f);
	}

	LastDisplayedLifePercent = 1.0f;
	bSuppressNextDamageEffects = true;
	OnPawnDamaged(1.0f);
}

void AShooterPlayerController::StartAIGame(const FString& MapName)
{
	const FString TargetMap = ResolveTravelMap(this, MapName);

	if (!TargetMap.IsEmpty())
	{
		UGameplayStatics::OpenLevel(this, FName(*TargetMap), true, BuildShooterModeTravelOptions(TEXT("AI"), false));
	}
}

void AShooterPlayerController::HostMultiplayerGame(const FString& MapName)
{
	const FString TargetMap = ResolveTravelMap(this, MapName);

	if (!TargetMap.IsEmpty())
	{
		UGameplayStatics::OpenLevel(this, FName(*TargetMap), true, BuildShooterModeTravelOptions(TEXT("PVP"), true));
	}
}

void AShooterPlayerController::HostListenServer(const FString& MapName)
{
	HostMultiplayerGame(MapName);
}

void AShooterPlayerController::JoinServer(const FString& Address)
{
	if (!Address.IsEmpty())
	{
		ClientTravel(Address, TRAVEL_Absolute);
	}
}
