// Copyright Epic Games, Inc. All Rights Reserved.

#include "ShooterMenuLibrary.h"

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/UserWidget.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "ShooterMainMenuWidget.h"
#include "Widgets/Layout/Anchors.h"

namespace
{
	constexpr const TCHAR* ShooterGameModeUrlOption = TEXT("game=/Game/Variant_Shooter/Blueprints/BP_ShooterGameMode.BP_ShooterGameMode_C");

	FString BuildModeTravelOptions(const FString& ModeOption, bool bListen)
	{
		return bListen
			? FString::Printf(TEXT("listen?Mode=%s?%s"), *ModeOption, ShooterGameModeUrlOption)
			: FString::Printf(TEXT("Mode=%s?%s"), *ModeOption, ShooterGameModeUrlOption);
	}

	bool IsMainMenuWidget(const UUserWidget* Widget, const UClass* ExpectedMenuClass)
	{
		if (!Widget)
		{
			return false;
		}

		if (ExpectedMenuClass && Widget->IsA(ExpectedMenuClass))
		{
			return true;
		}

		if (Widget->IsA(UShooterMainMenuWidget::StaticClass()))
		{
			return true;
		}

		const FString WidgetName = Widget->GetName();
		const FString ClassName = Widget->GetClass() ? Widget->GetClass()->GetName() : FString();
		return WidgetName.Contains(TEXT("MainMenu"))
			|| WidgetName.Contains(TEXT("ShooterMainMenu"))
			|| WidgetName.Contains(TEXT("UI_MainMenu"))
			|| ClassName.Contains(TEXT("MainMenu"))
			|| ClassName.Contains(TEXT("ShooterMainMenu"))
			|| ClassName.Contains(TEXT("UI_MainMenu"));
	}

	void RemoveNonMenuWidgets(const UObject* WorldContextObject, const UClass* ExpectedMenuClass)
	{
		if (!WorldContextObject)
		{
			return;
		}

		TArray<UUserWidget*> Widgets;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(WorldContextObject, Widgets, UUserWidget::StaticClass(), false);
		for (UUserWidget* Widget : Widgets)
		{
			if (Widget && !IsMainMenuWidget(Widget, ExpectedMenuClass))
			{
				Widget->RemoveFromParent();
			}
		}
	}
}

FString UShooterMenuLibrary::ResolveTravelMap(const UObject* WorldContextObject, const FString& RequestedMap)
{
	return RequestedMap.IsEmpty()
		? UGameplayStatics::GetCurrentLevelName(WorldContextObject, true)
		: RequestedMap;
}

FString UShooterMenuLibrary::GetCurrentModeOption(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		return FString();
	}

	return FString(World->URL.GetOption(TEXT("Mode="), TEXT(""))).ToLower();
}

void UShooterMenuLibrary::ShowMenuMessage(const UObject* WorldContextObject, const FString& Message, const FColor& Color)
{
	UE_LOG(LogTemp, Warning, TEXT("%s"), *Message);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.0f, Color, Message);
	}
}

void UShooterMenuLibrary::RemoveMainMenuWidgets(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return;
	}

	TArray<UUserWidget*> Widgets;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(WorldContextObject, Widgets, UUserWidget::StaticClass(), false);
	for (UUserWidget* Widget : Widgets)
	{
		if (!Widget)
		{
			continue;
		}

		const FString WidgetName = Widget->GetName();
		const FString ClassName = Widget->GetClass() ? Widget->GetClass()->GetName() : FString();
		if (WidgetName.Contains(TEXT("MainMenu"))
			|| WidgetName.Contains(TEXT("UI_MainMenu"))
			|| ClassName.Contains(TEXT("MainMenu"))
			|| ClassName.Contains(TEXT("UI_MainMenu")))
		{
			Widget->RemoveFromParent();
		}
	}
}

void UShooterMenuLibrary::CloseMenusAndReturnToGameInput(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return;
	}

	TArray<UUserWidget*> Widgets;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(WorldContextObject, Widgets, UUserWidget::StaticClass(), false);
	for (UUserWidget* Widget : Widgets)
	{
		if (Widget)
		{
			Widget->RemoveFromParent();
		}
	}
	UGameplayStatics::SetGamePaused(WorldContextObject, false);

	if (APlayerController* PlayerController = UGameplayStatics::GetPlayerController(WorldContextObject, 0))
	{
		PlayerController->SetInputMode(FInputModeGameOnly());
		PlayerController->bShowMouseCursor = false;
	}
}

bool UShooterMenuLibrary::MenuShouldShowMainMenu(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (World && World->GetNetMode() == NM_Client)
	{
		return false;
	}

	return GetCurrentModeOption(WorldContextObject).IsEmpty();
}

bool UShooterMenuLibrary::ShouldShowMainMenu(const UObject* WorldContextObject)
{
	return MenuShouldShowMainMenu(WorldContextObject);
}

UUserWidget* UShooterMenuLibrary::ShowMainMenuIfNeeded(const UObject* WorldContextObject, TSubclassOf<UUserWidget> MainMenuClass)
{
	if (!WorldContextObject || !MenuShouldShowMainMenu(WorldContextObject))
	{
		return nullptr;
	}

	TSubclassOf<UUserWidget> EffectiveMainMenuClass = MainMenuClass;
	if (!EffectiveMainMenuClass)
	{
		EffectiveMainMenuClass = UShooterMainMenuWidget::StaticClass();
	}

	APlayerController* PlayerController = UGameplayStatics::GetPlayerController(WorldContextObject, 0);
	if (!PlayerController || !PlayerController->IsLocalPlayerController())
	{
		return nullptr;
	}

	RemoveNonMenuWidgets(WorldContextObject, EffectiveMainMenuClass.Get());

	TArray<UUserWidget*> ExistingWidgets;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(WorldContextObject, ExistingWidgets, UUserWidget::StaticClass(), false);
	for (UUserWidget* ExistingWidget : ExistingWidgets)
	{
		if (IsMainMenuWidget(ExistingWidget, EffectiveMainMenuClass.Get()))
		{
			return ExistingWidget;
		}
	}

	UUserWidget* MainMenu = CreateWidget<UUserWidget>(PlayerController, EffectiveMainMenuClass);
	if (!MainMenu)
	{
		ShowMenuMessage(WorldContextObject, TEXT("Main menu create widget failed."), FColor::Red);
		return nullptr;
	}

	MainMenu->AddToPlayerScreen(100);
	MainMenu->SetAnchorsInViewport(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	MainMenu->SetAlignmentInViewport(FVector2D::ZeroVector);
	PlayerController->bShowMouseCursor = true;
	PlayerController->SetInputMode(FInputModeUIOnly());
	ShowMenuMessage(WorldContextObject, TEXT("\u4e3b\u83dc\u5355\u5df2\u663e\u793a"), FColor::Green);
	return MainMenu;
}

void UShooterMenuLibrary::MenuCloseMainMenuIfPlaying(const UObject* WorldContextObject)
{
	if (MenuShouldShowMainMenu(WorldContextObject))
	{
		return;
	}

	RemoveMainMenuWidgets(WorldContextObject);

	if (APlayerController* PlayerController = UGameplayStatics::GetPlayerController(WorldContextObject, 0))
	{
		PlayerController->SetInputMode(FInputModeGameOnly());
		PlayerController->bShowMouseCursor = false;
	}
}

void UShooterMenuLibrary::MenuStartAIGame(const UObject* WorldContextObject, const FString& MapName)
{
	if (!WorldContextObject)
	{
		return;
	}

	const FString TargetMap = ResolveTravelMap(WorldContextObject, MapName);
	if (TargetMap.IsEmpty())
	{
		ShowMenuMessage(WorldContextObject, TEXT("人机模式启动失败：地图名为空"), FColor::Red);
		return;
	}

	CloseMenusAndReturnToGameInput(WorldContextObject);
	ShowMenuMessage(WorldContextObject, FString::Printf(TEXT("进入人机模式：%s"), *TargetMap), FColor::Green);
	UGameplayStatics::OpenLevel(WorldContextObject, FName(*TargetMap), true, BuildModeTravelOptions(TEXT("AI"), false));
}

void UShooterMenuLibrary::MenuHostMultiplayerGame(const UObject* WorldContextObject, const FString& MapName)
{
	if (!WorldContextObject)
	{
		return;
	}

	const FString TargetMap = ResolveTravelMap(WorldContextObject, MapName);
	if (TargetMap.IsEmpty())
	{
		ShowMenuMessage(WorldContextObject, TEXT("联机房间创建失败：地图名为空"), FColor::Red);
		return;
	}

	CloseMenusAndReturnToGameInput(WorldContextObject);
	ShowMenuMessage(WorldContextObject, FString::Printf(TEXT("创建联机房间：%s"), *TargetMap), FColor::Cyan);
	UGameplayStatics::OpenLevel(WorldContextObject, FName(*TargetMap), true, BuildModeTravelOptions(TEXT("PVP"), true));
}

void UShooterMenuLibrary::MenuJoinServer(const UObject* WorldContextObject, const FString& Address)
{
	if (!WorldContextObject)
	{
		return;
	}

	FString TargetAddress = Address;
	TargetAddress.TrimStartAndEndInline();
	if (TargetAddress.IsEmpty())
	{
		TargetAddress = TEXT("127.0.0.1:7777");
		ShowMenuMessage(WorldContextObject, TEXT("IP 地址为空，默认尝试加入 127.0.0.1:7777"), FColor::Yellow);
	}

	APlayerController* PlayerController = UGameplayStatics::GetPlayerController(WorldContextObject, 0);
	if (!PlayerController)
	{
		ShowMenuMessage(WorldContextObject, TEXT("加入失败：没有找到 PlayerController"), FColor::Red);
		return;
	}

	CloseMenusAndReturnToGameInput(WorldContextObject);
	ShowMenuMessage(WorldContextObject, FString::Printf(TEXT("加入联机房间：%s"), *TargetAddress), FColor::Cyan);
	PlayerController->ClientTravel(TargetAddress, TRAVEL_Absolute);
}

void UShooterMenuLibrary::MenuEnableMouseAndPause(const UObject* WorldContextObject, bool bPauseGame)
{
	if (!WorldContextObject)
	{
		return;
	}

	APlayerController* PlayerController = UGameplayStatics::GetPlayerController(WorldContextObject, 0);
	if (!PlayerController)
	{
		ShowMenuMessage(WorldContextObject, TEXT("菜单输入设置失败：没有找到 PlayerController"), FColor::Red);
		return;
	}

	PlayerController->bShowMouseCursor = true;
	PlayerController->SetInputMode(FInputModeUIOnly());

	// Main menu mode already disables AI, so pausing is unnecessary there and can make
	// the camera background look overly soft with temporal effects.
	const bool bShouldActuallyPause = bPauseGame && !MenuShouldShowMainMenu(WorldContextObject);
	UGameplayStatics::SetGamePaused(WorldContextObject, bShouldActuallyPause);
}
