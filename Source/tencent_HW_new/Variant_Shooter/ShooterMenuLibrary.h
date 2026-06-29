// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ShooterMenuLibrary.generated.h"

class UUserWidget;

UCLASS()
class TENCENT_HW_NEW_API UShooterMenuLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Shooter|Menu", meta = (WorldContext = "WorldContextObject", DisplayName = "菜单-开始人机模式"))
	static void MenuStartAIGame(const UObject* WorldContextObject, const FString& MapName = TEXT(""));

	UFUNCTION(BlueprintCallable, Category = "Shooter|Menu", meta = (WorldContext = "WorldContextObject", DisplayName = "菜单-创建联机房间"))
	static void MenuHostMultiplayerGame(const UObject* WorldContextObject, const FString& MapName = TEXT(""));

	UFUNCTION(BlueprintCallable, Category = "Shooter|Menu", meta = (WorldContext = "WorldContextObject", DisplayName = "菜单-加入联机房间"))
	static void MenuJoinServer(const UObject* WorldContextObject, const FString& Address);

	UFUNCTION(BlueprintCallable, Category = "Shooter|Menu", meta = (WorldContext = "WorldContextObject", DisplayName = "菜单-显示鼠标并暂停背景"))
	static void MenuEnableMouseAndPause(const UObject* WorldContextObject, bool bPauseGame = true);

	UFUNCTION(BlueprintPure, Category = "Shooter|Menu", meta = (WorldContext = "WorldContextObject", DisplayName = "菜单-当前是否应该显示主菜单"))
	static bool MenuShouldShowMainMenu(const UObject* WorldContextObject);

	UFUNCTION(BlueprintPure, Category = "Shooter|Menu", meta = (WorldContext = "WorldContextObject", DisplayName = "Should Show Main Menu"))
	static bool ShouldShowMainMenu(const UObject* WorldContextObject);

	UFUNCTION(BlueprintCallable, Category = "Shooter|Menu", meta = (WorldContext = "WorldContextObject", DisplayName = "Show Main Menu If Needed"))
	static UUserWidget* ShowMainMenuIfNeeded(const UObject* WorldContextObject, TSubclassOf<UUserWidget> MainMenuClass);

	UFUNCTION(BlueprintCallable, Category = "Shooter|Menu", meta = (WorldContext = "WorldContextObject", DisplayName = "菜单-如果已进入游戏则关闭主菜单"))
	static void MenuCloseMainMenuIfPlaying(const UObject* WorldContextObject);

private:
	static FString ResolveTravelMap(const UObject* WorldContextObject, const FString& RequestedMap);
	static FString GetCurrentModeOption(const UObject* WorldContextObject);
	static void ShowMenuMessage(const UObject* WorldContextObject, const FString& Message, const FColor& Color);
	static void RemoveMainMenuWidgets(const UObject* WorldContextObject);
	static void CloseMenusAndReturnToGameInput(const UObject* WorldContextObject);
};
