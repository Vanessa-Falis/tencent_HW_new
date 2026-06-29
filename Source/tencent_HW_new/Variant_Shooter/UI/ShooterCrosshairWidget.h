// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ShooterCrosshairWidget.generated.h"

UCLASS()
class TENCENT_HW_NEW_API UShooterCrosshairWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UShooterCrosshairWidget(const FObjectInitializer& ObjectInitializer);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

private:
	void BuildCrosshair();
};
