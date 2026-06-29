// Copyright Epic Games, Inc. All Rights Reserved.

#include "ShooterCrosshairWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Styling/CoreStyle.h"

namespace
{
	void AddCrosshairLine(UWidgetTree* WidgetTree, UCanvasPanel* RootPanel, FName Name, const FVector2D& Size, const FVector2D& Position)
	{
		if (!WidgetTree || !RootPanel)
		{
			return;
		}

		UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), Name);
		if (!Image)
		{
			return;
		}

		FSlateBrush Brush = *FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
		Brush.ImageSize = Size;
		Image->SetBrush(Brush);
		Image->SetColorAndOpacity(FLinearColor(0.08f, 1.0f, 0.36f, 0.98f));
		Image->SetVisibility(ESlateVisibility::HitTestInvisible);

		if (UCanvasPanelSlot* CanvasSlot = RootPanel->AddChildToCanvas(Image))
		{
			CanvasSlot->SetAnchors(FAnchors(0.0f, 0.0f));
			CanvasSlot->SetAlignment(FVector2D::ZeroVector);
			CanvasSlot->SetPosition(Position);
			CanvasSlot->SetSize(Size);
			CanvasSlot->SetZOrder(0);
		}
	}
}

UShooterCrosshairWidget::UShooterCrosshairWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(false);
}

TSharedRef<SWidget> UShooterCrosshairWidget::RebuildWidget()
{
	BuildCrosshair();
	return Super::RebuildWidget();
}

void UShooterCrosshairWidget::NativeConstruct()
{
	Super::NativeConstruct();

	BuildCrosshair();
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UShooterCrosshairWidget::BuildCrosshair()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, FName(TEXT("RuntimeCrosshairTree")));
	}

	if (WidgetTree->RootWidget)
	{
		return;
	}

	UCanvasPanel* RootPanel = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), FName(TEXT("RuntimeCrosshairRoot")));
	WidgetTree->RootWidget = RootPanel;

	constexpr float Center = 32.0f;
	constexpr float Gap = 7.0f;
	constexpr float Length = 12.0f;
	constexpr float Thickness = 2.0f;

	AddCrosshairLine(WidgetTree, RootPanel, FName(TEXT("CrosshairLeft")), FVector2D(Length, Thickness), FVector2D(Center - Gap - Length, Center - Thickness * 0.5f));
	AddCrosshairLine(WidgetTree, RootPanel, FName(TEXT("CrosshairRight")), FVector2D(Length, Thickness), FVector2D(Center + Gap, Center - Thickness * 0.5f));
	AddCrosshairLine(WidgetTree, RootPanel, FName(TEXT("CrosshairTop")), FVector2D(Thickness, Length), FVector2D(Center - Thickness * 0.5f, Center - Gap - Length));
	AddCrosshairLine(WidgetTree, RootPanel, FName(TEXT("CrosshairBottom")), FVector2D(Thickness, Length), FVector2D(Center - Thickness * 0.5f, Center + Gap));
}
