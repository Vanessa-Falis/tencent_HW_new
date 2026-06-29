// Copyright Epic Games, Inc. All Rights Reserved.

#include "ShooterHUD.h"
#include "ShooterMenuLibrary.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"

void AShooterHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas || !PlayerOwner || !PlayerOwner->IsLocalController())
	{
		return;
	}

	if (UShooterMenuLibrary::MenuShouldShowMainMenu(PlayerOwner) || !PlayerOwner->GetPawn())
	{
		return;
	}

	const float CenterX = Canvas->ClipX * 0.5f;
	const float CenterY = Canvas->ClipY * 0.5f;
	constexpr float Gap = 7.0f;
	constexpr float Length = 11.0f;
	constexpr float Thickness = 2.0f;
	const FLinearColor CrosshairColor(0.08f, 1.0f, 0.35f, 0.96f);

	DrawLine(CenterX - Gap - Length, CenterY, CenterX - Gap, CenterY, CrosshairColor, Thickness);
	DrawLine(CenterX + Gap, CenterY, CenterX + Gap + Length, CenterY, CrosshairColor, Thickness);
	DrawLine(CenterX, CenterY - Gap - Length, CenterX, CenterY - Gap, CrosshairColor, Thickness);
	DrawLine(CenterX, CenterY + Gap, CenterX, CenterY + Gap + Length, CrosshairColor, Thickness);
}
