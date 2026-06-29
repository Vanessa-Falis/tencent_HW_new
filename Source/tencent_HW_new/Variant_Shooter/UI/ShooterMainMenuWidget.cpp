// Copyright Epic Games, Inc. All Rights Reserved.

#include "ShooterMainMenuWidget.h"

#include "ShooterMenuLibrary.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	FText MenuText(const TCHAR* Text)
	{
		return FText::FromString(FString(Text));
	}
}

void UShooterMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	SetVisibility(ESlateVisibility::Visible);
}

TSharedRef<SWidget> UShooterMainMenuWidget::RebuildWidget()
{
	const FSlateFontInfo TitleFont = FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 36);
	const FSlateFontInfo SubtitleFont = FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 17);
	const FSlateFontInfo LabelFont = FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 14);
	const FSlateFontInfo ButtonFont = FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 19);
	const FSlateFontInfo InputFont = FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 16);
	const FLinearColor PanelColor(0.035f, 0.041f, 0.052f, 0.96f);
	const FLinearColor PanelInnerColor(0.055f, 0.064f, 0.078f, 0.96f);
	const FLinearColor AccentBlue(0.10f, 0.38f, 0.78f, 1.0f);
	const FLinearColor AccentGreen(0.08f, 0.46f, 0.36f, 1.0f);
	const FLinearColor TextColor(0.93f, 0.96f, 1.0f, 1.0f);
	const FLinearColor MutedTextColor(0.66f, 0.72f, 0.80f, 1.0f);

	const auto MakeMenuButton = [this, ButtonFont, TextColor](const TCHAR* Label, const FLinearColor& ButtonColor, FReply (UShooterMainMenuWidget::*ClickedHandler)())
	{
		return SNew(SBox)
			.HeightOverride(50.0f)
			[
				SNew(SButton)
				.ButtonColorAndOpacity(ButtonColor)
				.ContentPadding(FMargin(16.0f, 8.0f))
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				.OnClicked(FOnClicked::CreateUObject(this, ClickedHandler))
				[
					SNew(STextBlock)
					.Text(MenuText(Label))
					.Font(ButtonFont)
					.ColorAndOpacity(TextColor)
					.Justification(ETextJustify::Center)
				]
			];
	};

	return SNew(SOverlay)
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			SNew(SBorder)
			.BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.56f))
			.Padding(0.0f)
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(460.0f)
			[
				SNew(SBorder)
				.BorderBackgroundColor(PanelColor)
				.Padding(2.0f)
				[
					SNew(SBorder)
					.BorderBackgroundColor(PanelInnerColor)
					.Padding(FMargin(34.0f, 30.0f))
					[
						SNew(SVerticalBox)

						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(FMargin(0.0f, 0.0f, 0.0f, 6.0f))
						.HAlign(HAlign_Center)
						[
							SNew(STextBlock)
							.Text(MenuText(TEXT("\u6218\u6597\u8bad\u7ec3\u573a")))
							.Font(TitleFont)
							.ColorAndOpacity(TextColor)
							.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.8f))
							.ShadowOffset(FVector2D(1.5f, 1.5f))
						]

						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(FMargin(0.0f, 0.0f, 0.0f, 26.0f))
						.HAlign(HAlign_Center)
						[
							SNew(STextBlock)
							.Text(MenuText(TEXT("\u9009\u62e9\u5bf9\u6218\u6a21\u5f0f")))
							.Font(SubtitleFont)
							.ColorAndOpacity(MutedTextColor)
							.Justification(ETextJustify::Center)
						]

						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(FMargin(0.0f, 0.0f, 0.0f, 12.0f))
						[
							MakeMenuButton(TEXT("\u4eba\u673a\u6a21\u5f0f"), AccentBlue, &UShooterMainMenuWidget::HandleStartAIClicked)
						]

						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(FMargin(0.0f, 0.0f, 0.0f, 22.0f))
						[
							MakeMenuButton(TEXT("\u521b\u5efa\u8054\u673a\u623f\u95f4"), AccentGreen, &UShooterMainMenuWidget::HandleHostMultiplayerClicked)
						]

						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(FMargin(0.0f, 0.0f, 0.0f, 8.0f))
						[
							SNew(STextBlock)
							.Text(MenuText(TEXT("\u4e3b\u673a IP")))
							.Font(LabelFont)
							.ColorAndOpacity(MutedTextColor)
						]

						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(FMargin(0.0f, 0.0f, 0.0f, 12.0f))
						[
							SNew(SBox)
							.HeightOverride(42.0f)
							[
								SAssignNew(AddressTextBox, SEditableTextBox)
								.Text(FText::FromString(TEXT("127.0.0.1:7777")))
								.HintText(MenuText(TEXT("\u8f93\u5165\u4e3b\u673aIP\uff0c\u4f8b\u5982 192.168.1.23:7777")))
								.Font(InputFont)
								.MinDesiredWidth(360.0f)
								.SelectAllTextWhenFocused(true)
							]
						]

						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							MakeMenuButton(TEXT("\u52a0\u5165\u8054\u673a\u623f\u95f4"), FLinearColor(0.14f, 0.17f, 0.22f, 1.0f), &UShooterMainMenuWidget::HandleJoinServerClicked)
						]
					]
				]
			]
		];
}

void UShooterMainMenuWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	AddressTextBox.Reset();
}

FReply UShooterMainMenuWidget::HandleStartAIClicked()
{
	UShooterMenuLibrary::MenuStartAIGame(this);
	return FReply::Handled();
}

FReply UShooterMainMenuWidget::HandleHostMultiplayerClicked()
{
	UShooterMenuLibrary::MenuHostMultiplayerGame(this);
	return FReply::Handled();
}

FReply UShooterMainMenuWidget::HandleJoinServerClicked()
{
	FString Address = GetAddressText().ToString();
	Address.TrimStartAndEndInline();

	if (Address.IsEmpty())
	{
		Address = TEXT("127.0.0.1:7777");
	}

	UShooterMenuLibrary::MenuJoinServer(this, Address);
	return FReply::Handled();
}

FText UShooterMainMenuWidget::GetAddressText() const
{
	return AddressTextBox.IsValid()
		? AddressTextBox->GetText()
		: FText::FromString(TEXT("127.0.0.1:7777"));
}
