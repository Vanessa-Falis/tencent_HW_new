// Copyright Epic Games, Inc. All Rights Reserved.

#include "DamageOverlayWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "Rendering/DrawElements.h"
#include "Styling/SlateBrush.h"

namespace
{
	constexpr float DamageOverlayFadeDuration = 0.46f;
	constexpr float DamageOverlayTickInterval = 0.016f;
	constexpr int32 DamageVignetteTextureSize = 512;

	UTexture2D* RuntimeDamageVignetteTexture = nullptr;

	float SmoothStep(float Edge0, float Edge1, float Value)
	{
		const float T = FMath::Clamp((Value - Edge0) / FMath::Max(Edge1 - Edge0, KINDA_SMALL_NUMBER), 0.0f, 1.0f);
		return T * T * (3.0f - 2.0f * T);
	}

	float TextureNoise(float X, float Y)
	{
		return FMath::Frac(FMath::Sin(X * 12.9898f + Y * 78.233f) * 43758.5453f);
	}

	UTexture2D* GetDamageVignetteTexture()
	{
		if (RuntimeDamageVignetteTexture)
		{
			return RuntimeDamageVignetteTexture;
		}

		TArray64<uint8> ImageData;
		ImageData.SetNumZeroed(DamageVignetteTextureSize * DamageVignetteTextureSize * 4);

		for (int32 Y = 0; Y < DamageVignetteTextureSize; ++Y)
		{
			for (int32 X = 0; X < DamageVignetteTextureSize; ++X)
			{
				const float U = (static_cast<float>(X) + 0.5f) / static_cast<float>(DamageVignetteTextureSize);
				const float V = (static_cast<float>(Y) + 0.5f) / static_cast<float>(DamageVignetteTextureSize);
				const float CenterX = FMath::Abs(U - 0.5f) * 2.0f;
				const float CenterY = FMath::Abs(V - 0.5f) * 2.0f;
				const float EdgeAmount = FMath::Max(CenterX, CenterY);
				const float CornerAmount = FMath::Pow(FMath::Clamp(CenterX * CenterY, 0.0f, 1.0f), 0.45f);
				const float EdgeFade = SmoothStep(0.42f, 1.0f, EdgeAmount);
				const float CornerFade = SmoothStep(0.18f, 1.0f, CornerAmount);
				const float Noise = FMath::Lerp(0.92f, 1.08f, TextureNoise(U * 19.0f, V * 23.0f));
				const float Alpha = FMath::Clamp((EdgeFade * 0.18f + CornerFade * 0.16f) * Noise, 0.0f, 0.34f);

				const int32 PixelIndex = (Y * DamageVignetteTextureSize + X) * 4;
				ImageData[PixelIndex + 0] = 0;
				ImageData[PixelIndex + 1] = 0;
				ImageData[PixelIndex + 2] = 164;
				ImageData[PixelIndex + 3] = static_cast<uint8>(FMath::RoundToInt(Alpha * 255.0f));
			}
		}

		RuntimeDamageVignetteTexture = UTexture2D::CreateTransient(
			DamageVignetteTextureSize,
			DamageVignetteTextureSize,
			PF_B8G8R8A8,
			FName(TEXT("RuntimeDamageVignette")),
			ImageData
		);

		if (RuntimeDamageVignetteTexture)
		{
			RuntimeDamageVignetteTexture->SRGB = true;
			RuntimeDamageVignetteTexture->AddToRoot();
			RuntimeDamageVignetteTexture->UpdateResource();
		}

		return RuntimeDamageVignetteTexture;
	}
}

void UDamageOverlayWidget::NativeConstruct()
{
	Super::NativeConstruct();

	BuildOverlay();
	HideDamage();
}

void UDamageOverlayWidget::ShowDamage(float LifePercent)
{
	BuildOverlay();

	if (LifePercent >= 0.999f)
	{
		HideDamage();
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const float MissingLife = FMath::Clamp(1.0f - LifePercent, 0.0f, 1.0f);
	FadeStartOpacityScale = FMath::Clamp(0.68f + MissingLife * 0.42f, 0.68f, 1.0f);
	FadeStartTime = World->GetTimeSeconds();

	SetOverlayOpacity(FadeStartOpacityScale);

	World->GetTimerManager().ClearTimer(FadeTimer);
	World->GetTimerManager().SetTimer(
		FadeTimer,
		this,
		&UDamageOverlayWidget::TickFade,
		DamageOverlayTickInterval,
		true
	);
}

void UDamageOverlayWidget::HideDamage()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FadeTimer);
	}

	SetOverlayOpacity(0.0f);
	SetVisibility(ESlateVisibility::Collapsed);
}

void UDamageOverlayWidget::BuildOverlay()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, FName(TEXT("DamageOverlayTree")));
	}

	if (WidgetTree->RootWidget)
	{
		return;
	}

	WidgetTree->RootWidget = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), FName(TEXT("DamageOverlayRoot")));

	if (UCanvasPanel* RootPanel = Cast<UCanvasPanel>(WidgetTree->RootWidget))
	{
		AddOverlayLayer(
			RootPanel,
			FName(TEXT("DamageVignetteImage")),
			FAnchors(0.0f, 0.0f, 1.0f, 1.0f),
			FMargin(0.0f),
			1.0f,
			0
		);
	}
}

void UDamageOverlayWidget::AddOverlayLayer(UCanvasPanel* RootPanel, FName Name, const FAnchors& Anchors, const FMargin& Offsets, float BaseAlpha, int32 ZOrder)
{
	if (!RootPanel)
	{
		return;
	}

	UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), Name);
	if (!Image)
	{
		return;
	}

	FSlateBrush Brush;
	Brush.SetResourceObject(GetDamageVignetteTexture());
	Brush.DrawAs = ESlateBrushDrawType::Image;
	Image->SetBrush(Brush);
	Image->SetVisibility(ESlateVisibility::HitTestInvisible);
	Image->SetColorAndOpacity(FLinearColor(1.0f, 1.0f, 1.0f, CurrentOpacityScale * BaseAlpha));

	if (UCanvasPanelSlot* CanvasSlot = RootPanel->AddChildToCanvas(Image))
	{
		CanvasSlot->SetAnchors(Anchors);
		CanvasSlot->SetOffsets(Offsets);
		CanvasSlot->SetAlignment(FVector2D::ZeroVector);
		CanvasSlot->SetZOrder(ZOrder);
	}

	OverlayImages.Add(Image);
	OverlayBaseAlphas.Add(BaseAlpha);
}

void UDamageOverlayWidget::SetOverlayOpacity(float OpacityScale)
{
	CurrentOpacityScale = FMath::Max(0.0f, OpacityScale);

	for (int32 Index = 0; Index < OverlayImages.Num(); ++Index)
	{
		if (UImage* Image = OverlayImages[Index])
		{
			const float BaseAlpha = OverlayBaseAlphas.IsValidIndex(Index) ? OverlayBaseAlphas[Index] : 1.0f;
			Image->SetColorAndOpacity(FLinearColor(1.0f, 1.0f, 1.0f, CurrentOpacityScale * BaseAlpha));
			Image->SetVisibility(CurrentOpacityScale > KINDA_SMALL_NUMBER ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
	}

	SetVisibility(OpacityScale > KINDA_SMALL_NUMBER ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	InvalidateLayoutAndVolatility();
}

void UDamageOverlayWidget::TickFade()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const float Elapsed = World->GetTimeSeconds() - FadeStartTime;
	const float Alpha = FMath::Clamp(1.0f - Elapsed / DamageOverlayFadeDuration, 0.0f, 1.0f);
	SetOverlayOpacity(FadeStartOpacityScale * Alpha);

	if (Alpha <= KINDA_SMALL_NUMBER)
	{
		World->GetTimerManager().ClearTimer(FadeTimer);
	}
}

int32 UDamageOverlayWidget::NativePaint(
	const FPaintArgs& Args,
	const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FWidgetStyle& InWidgetStyle,
	bool bParentEnabled
) const
{
	const int32 BaseLayer = Super::NativePaint(
		Args,
		AllottedGeometry,
		MyCullingRect,
		OutDrawElements,
		LayerId,
		InWidgetStyle,
		bParentEnabled
	);

	if (CurrentOpacityScale <= KINDA_SMALL_NUMBER)
	{
		return BaseLayer;
	}

	if (OverlayImages.Num() > 0)
	{
		return BaseLayer;
	}

	const FVector2D LocalSize = AllottedGeometry.GetLocalSize();
	if (LocalSize.X <= KINDA_SMALL_NUMBER || LocalSize.Y <= KINDA_SMALL_NUMBER)
	{
		return BaseLayer;
	}

	UTexture2D* VignetteTexture = GetDamageVignetteTexture();
	if (!VignetteTexture)
	{
		return BaseLayer;
	}

	FSlateBrush VignetteBrush;
	VignetteBrush.SetResourceObject(VignetteTexture);
	VignetteBrush.ImageSize = LocalSize;
	VignetteBrush.DrawAs = ESlateBrushDrawType::Image;

	FSlateDrawElement::MakeBox(
		OutDrawElements,
		BaseLayer + 1,
		AllottedGeometry.ToPaintGeometry(),
		&VignetteBrush,
		ESlateDrawEffect::None,
		FLinearColor(1.0f, 1.0f, 1.0f, CurrentOpacityScale)
	);

	return BaseLayer + 1;
}
