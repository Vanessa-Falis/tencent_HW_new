// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TimerManager.h"
#include "Widgets/Layout/Anchors.h"
#include "DamageOverlayWidget.generated.h"

class UCanvasPanel;
class UImage;

UCLASS()
class TENCENT_HW_NEW_API UDamageOverlayWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void ShowDamage(float LifePercent);
	void HideDamage();

protected:
	virtual void NativeConstruct() override;
	virtual int32 NativePaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled
	) const override;

private:
	UPROPERTY()
	TArray<TObjectPtr<UImage>> OverlayImages;

	UPROPERTY()
	TArray<float> OverlayBaseAlphas;

	FTimerHandle FadeTimer;
	float FadeStartTime = 0.0f;
	float FadeStartOpacityScale = 0.0f;
	float CurrentOpacityScale = 0.0f;

private:
	void BuildOverlay();
	void AddOverlayLayer(UCanvasPanel* RootPanel, FName Name, const struct FAnchors& Anchors, const FMargin& Offsets, float BaseAlpha, int32 ZOrder);
	void SetOverlayOpacity(float OpacityScale);
	void TickFade();
};
