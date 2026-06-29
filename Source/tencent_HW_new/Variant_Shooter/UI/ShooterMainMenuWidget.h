// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ShooterMainMenuWidget.generated.h"

class SEditableTextBox;
class SWidget;

UCLASS()
class TENCENT_HW_NEW_API UShooterMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	TSharedPtr<SEditableTextBox> AddressTextBox;

private:
	FReply HandleStartAIClicked();
	FReply HandleHostMultiplayerClicked();
	FReply HandleJoinServerClicked();

	FText GetAddressText() const;
};
