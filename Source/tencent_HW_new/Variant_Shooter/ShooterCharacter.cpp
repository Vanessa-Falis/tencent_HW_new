// Copyright Epic Games, Inc. All Rights Reserved.

#include "ShooterCharacter.h"
#include "EnemyCharacter.h"
#include "ShooterWeapon.h"
#include "EnhancedInputComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/PawnNoiseEmitterComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/DamageType.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Camera/CameraComponent.h"
#include "InputCoreTypes.h"
#include "TimerManager.h"
#include "ShooterGameMode.h"
#include "ShooterPlayerController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "DrawDebugHelpers.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float EnemyHeadshotMinRelativeZ = 130.0f;
	constexpr float EnemyHeadshotDamageMultiplier = 3.0f;
	constexpr float PlayerShortTracerSegmentLength = 260.0f;
	constexpr float PlayerShortTracerMaxLifeTime = 0.055f;
	constexpr float PlayerShortTracerMaxThickness = 0.85f;

	UAnimSequenceBase* GetPlayerDeathAnimation()
	{
		static UAnimSequenceBase* DeathAnimation = LoadObject<UAnimSequenceBase>(
			nullptr,
			TEXT("/Game/Characters/Mannequins/Anims/Death/MM_Death_Front_01.MM_Death_Front_01")
		);
		return DeathAnimation;
	}

	bool PlaySingleDeathAnimation(USkeletalMeshComponent* MeshComponent, UAnimSequenceBase* Animation)
	{
		if (!MeshComponent || !Animation)
		{
			return false;
		}

		MeshComponent->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		MeshComponent->PlayAnimation(Animation, false);
		return true;
	}
}

AShooterCharacter::AShooterCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);

	// Create the noise emitter component
	PawnNoiseEmitter = CreateDefaultSubobject<UPawnNoiseEmitterComponent>(TEXT("Pawn Noise Emitter"));

	// Configure movement
	bUseControllerRotationYaw = true;
	GetCharacterMovement()->bOrientRotationToMovement = false;
	GetCharacterMovement()->bUseControllerDesiredRotation = false;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 600.0f, 0.0f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	// Default fire sound.
	// You can still override this in BP_ShooterCharacter Class Defaults.
	static ConstructorHelpers::FObjectFinder<USoundBase> FireSoundFinder(
		TEXT("/Game/Weapons/GrenadeLauncher/Audio/FirstPersonTemplateWeaponFire02.FirstPersonTemplateWeaponFire02")
	);

	if (FireSoundFinder.Succeeded())
	{
		FireSound = FireSoundFinder.Object;
	}
}

void AShooterCharacter::BeginPlay()
{
	Super::BeginPlay();

	InitialTransform = GetActorTransform();

	if (GetFirstPersonCameraComponent())
	{
		DefaultCameraFOV = GetFirstPersonCameraComponent()->FieldOfView;
		DefaultFirstPersonFOV = GetFirstPersonCameraComponent()->FirstPersonFieldOfView;
	}

	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	MagazineSize = FMath::Max(1, MagazineSize);
	FireInterval = FMath::Max(0.02f, FireInterval);
	ReloadTime = FMath::Max(0.01f, ReloadTime);

	if (HasAuthority())
	{
		CurrentHP = MaxHP;
		CurrentAmmoInMagazine = FMath::Clamp(CurrentAmmoInMagazine, 0, MagazineSize);
		ReserveAmmo = FMath::Max(0, ReserveAmmo);
	}

	// Update the HUD
	OnDamaged.Broadcast(1.0f);
	OnBulletCountUpdated.Broadcast(MagazineSize, CurrentAmmoInMagazine);

	// Give this character a default weapon at game start.
	// Do NOT add weapon blueprints as Child Actor Components.
	if (HasAuthority() && DefaultWeaponClass)
	{
		AddWeaponClass(DefaultWeaponClass);
	}
	else if (HasAuthority())
	{
		UE_LOG(LogTemp, Warning, TEXT("%s has no DefaultWeaponClass. Please set it in BP_ShooterCharacter Class Defaults."), *GetNameSafe(this));
	}

	if (!FireSound)
	{
		FireSound = LoadObject<USoundBase>(
			nullptr,
			TEXT("/Game/Weapons/GrenadeLauncher/Audio/FirstPersonTemplateWeaponFire02.FirstPersonTemplateWeaponFire02")
		);
	}

	UpdateFirstPersonComponentVisibility();
}

void AShooterCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateFirstPersonComponentVisibility();

	if (IsLocallyControlled())
	{
		UpdateFirstPersonWeaponVisuals(DeltaSeconds);
	}
}

void AShooterCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AShooterCharacter, CurrentHP);
	DOREPLIFETIME(AShooterCharacter, CurrentAmmoInMagazine);
	DOREPLIFETIME(AShooterCharacter, ReserveAmmo);
	DOREPLIFETIME(AShooterCharacter, bIsReloading);
	DOREPLIFETIME(AShooterCharacter, CurrentWeapon);
	DOREPLIFETIME(AShooterCharacter, CurrentScore);
}

void AShooterCharacter::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RespawnTimer);
		World->GetTimerManager().ClearTimer(ReloadTimer);
		World->GetTimerManager().ClearTimer(AutoFireTimer);
	}
}

void AShooterCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Base class handles move, aim and jump inputs
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// Firing
		if (FireAction)
		{
			EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Started, this, &AShooterCharacter::DoStartFiring);
			EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Completed, this, &AShooterCharacter::DoStopFiring);
			EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Canceled, this, &AShooterCharacter::DoStopFiring);
		}

		// Reload
		if (ReloadAction)
		{
			EnhancedInputComponent->BindAction(ReloadAction, ETriggerEvent::Started, this, &AShooterCharacter::DoReload);
		}

		// Switch weapon
		if (SwitchWeaponAction)
		{
			EnhancedInputComponent->BindAction(SwitchWeaponAction, ETriggerEvent::Started, this, &AShooterCharacter::DoSwitchWeapon);
		}

		if (AimAction)
		{
			EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Started, this, &AShooterCharacter::DoStartAiming);
			EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Completed, this, &AShooterCharacter::DoStopAiming);
			EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Canceled, this, &AShooterCharacter::DoStopAiming);
		}
	}

	PlayerInputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &AShooterCharacter::DoStartAiming);
	PlayerInputComponent->BindKey(EKeys::RightMouseButton, IE_Released, this, &AShooterCharacter::DoStopAiming);
}

float AShooterCharacter::TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority())
	{
		return 0.0f;
	}

	// Ignore if already dead
	if (CurrentHP <= 0.0f)
	{
		return 0.0f;
	}

	// Reduce HP
	CurrentHP = FMath::Clamp(CurrentHP - Damage, 0.0f, MaxHP);

	const float LifePercent = GetLifePercent();

	// Update the HUD on the server/listen host and explicitly on the owning client.
	OnDamaged.Broadcast(LifePercent);

	AShooterPlayerController* ShooterController = Cast<AShooterPlayerController>(GetController());
	if (!ShooterController && GetWorld())
	{
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			AShooterPlayerController* CandidateController = Cast<AShooterPlayerController>(It->Get());
			if (CandidateController && CandidateController->GetPawn() == this)
			{
				ShooterController = CandidateController;
				break;
			}
		}
	}

	if (ShooterController)
	{
		ShooterController->ClientUpdateHealth(LifePercent);
	}

	// Have we depleted HP?
	if (CurrentHP <= 0.0f)
	{
		Die(EventInstigator);
	}

	return Damage;
}

void AShooterCharacter::DoAim(float Yaw, float Pitch)
{
	// Only route inputs if the character is not dead
	if (!IsDead())
	{
		const float Sensitivity = FMath::Lerp(1.0f, AimSensitivityScale, AimAlpha);
		Super::DoAim(Yaw * Sensitivity, Pitch * Sensitivity);
	}
}

void AShooterCharacter::DoMove(float Right, float Forward)
{
	// Only route inputs if the character is not dead
	if (!IsDead())
	{
		Super::DoMove(Right, Forward);
	}
}

void AShooterCharacter::DoJumpStart()
{
	// Only route inputs if the character is not dead
	if (!IsDead())
	{
		Super::DoJumpStart();
	}
}

void AShooterCharacter::DoJumpEnd()
{
	// Only route inputs if the character is not dead
	if (!IsDead())
	{
		Super::DoJumpEnd();
	}
}

void AShooterCharacter::DoStartFiring()
{
	if (IsDead() || bIsSwitchingWeapon)
	{
		return;
	}

	if (!HasAuthority())
	{
		bWantsToFire = true;
		ServerStartFiring();
		return;
	}

	bWantsToFire = true;

	// Shoot immediately once, so holding the button does not feel delayed.
	FireHitscanShot();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// If FireHitscanShot started reload, do not start auto fire timer now.
	if (bIsReloading)
	{
		return;
	}

	World->GetTimerManager().ClearTimer(AutoFireTimer);

	World->GetTimerManager().SetTimer(
		AutoFireTimer,
		this,
		&AShooterCharacter::FireHitscanShot,
		FireInterval,
		true
	);
}

void AShooterCharacter::DoStopFiring()
{
	bWantsToFire = false;

	if (!HasAuthority())
	{
		ServerStopFiring();
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AutoFireTimer);
	}

	if (CurrentWeapon && !IsDead())
	{
		CurrentWeapon->StopFiring();
	}
}

void AShooterCharacter::DoReload()
{
	if (IsDead() || bIsSwitchingWeapon)
	{
		return;
	}

	if (!HasAuthority())
	{
		ServerReload();
		return;
	}

	if (bIsReloading)
	{
		return;
	}

	if (CurrentAmmoInMagazine >= MagazineSize)
	{
		UE_LOG(LogTemp, Warning, TEXT("Magazine already full."));
		return;
	}

	if (ReserveAmmo <= 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("No reserve ammo."));
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	bIsReloading = true;
	DoStopAiming();

	// Reloading pauses automatic fire, but does not clear bWantsToFire.
	// If the player keeps holding left mouse, firing will continue after reload.
	World->GetTimerManager().ClearTimer(AutoFireTimer);

	if (CurrentWeapon)
	{
		CurrentWeapon->StopFiring();
	}

	// Play reload animation if assigned in Blueprint.
	if (ReloadAnimation && GetFirstPersonMesh())
	{
		UAnimInstance* AnimInstance = GetFirstPersonMesh()->GetAnimInstance();

		if (AnimInstance)
		{
			AnimInstance->Montage_Play(ReloadAnimation, 1.0f);
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("ReloadAnimation is empty. Set Reload Animation in BP_ShooterCharacter Class Defaults."));
	}

	UE_LOG(LogTemp, Warning, TEXT("Reload started."));

	World->GetTimerManager().SetTimer(
		ReloadTimer,
		this,
		&AShooterCharacter::FinishReload,
		ReloadTime,
		false
	);
}

void AShooterCharacter::FinishReload()
{
	const int32 AmmoNeeded = MagazineSize - CurrentAmmoInMagazine;
	const int32 AmmoToReload = FMath::Min(AmmoNeeded, ReserveAmmo);

	CurrentAmmoInMagazine += AmmoToReload;
	ReserveAmmo -= AmmoToReload;

	bIsReloading = false;

	OnBulletCountUpdated.Broadcast(MagazineSize, CurrentAmmoInMagazine);

	UE_LOG(LogTemp, Warning, TEXT("Reload finished. Ammo: %d / %d, Reserve: %d"), CurrentAmmoInMagazine, MagazineSize, ReserveAmmo);

	// If the player is still holding left mouse, continue firing after reload.
	if (bWantsToFire && CurrentAmmoInMagazine > 0 && !IsDead())
	{
		FireHitscanShot();

		if (UWorld* World = GetWorld())
		{
			if (!bIsReloading)
			{
				World->GetTimerManager().ClearTimer(AutoFireTimer);

				World->GetTimerManager().SetTimer(
					AutoFireTimer,
					this,
					&AShooterCharacter::FireHitscanShot,
					FireInterval,
					true
				);
			}
		}
	}
}

void AShooterCharacter::FireHitscanShot()
{
	if (!HasAuthority())
	{
		ServerStartFiring();
		return;
	}

	if (IsDead() || bIsSwitchingWeapon)
	{
		return;
	}

	if (bIsReloading)
	{
		UE_LOG(LogTemp, Warning, TEXT("Cannot fire while reloading."));
		return;
	}

	if (CurrentAmmoInMagazine <= 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("Magazine empty."));

		OnBulletCountUpdated.Broadcast(MagazineSize, CurrentAmmoInMagazine);

		if (bAutoReloadWhenEmpty && ReserveAmmo > 0)
		{
			DoReload();
		}

		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	APlayerController* PlayerController = Cast<APlayerController>(GetController());
	if (!PlayerController)
	{
		return;
	}

	// Consume one bullet. No instant refill.
	CurrentAmmoInMagazine--;
	OnBulletCountUpdated.Broadcast(MagazineSize, CurrentAmmoInMagazine);

	// Get camera viewpoint. This makes the shot follow the screen center.
	FVector ViewLocation;
	FRotator ViewRotation;
	PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);

	const FVector TraceStart = ViewLocation;
	const FVector TraceEnd = TraceStart + ViewRotation.Vector() * MaxAimDistance;

	FHitResult HitResult;

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);
	QueryParams.bTraceComplex = false;

	if (CurrentWeapon)
	{
		QueryParams.AddIgnoredActor(CurrentWeapon);
	}

	bool bHit = World->LineTraceSingleByChannel(
		HitResult,
		TraceStart,
		TraceEnd,
		ECC_Visibility,
		QueryParams
	);

	const float MaxDamageTime = bHit ? HitResult.Time : 1.0f;

	TArray<FHitResult> EnemyHits;
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);

	const bool bEnemySweepHit = World->SweepMultiByObjectType(
		EnemyHits,
		TraceStart,
		TraceEnd,
		FQuat::Identity,
		ObjectParams,
		FCollisionShape::MakeSphere(EnemyHitSweepRadius),
		QueryParams
	);

	if (bEnemySweepHit)
	{
		EnemyHits.Sort([](const FHitResult& Left, const FHitResult& Right)
		{
			return Left.Time < Right.Time;
		});

		for (const FHitResult& EnemyHit : EnemyHits)
		{
			AEnemyCharacter* HitEnemy = Cast<AEnemyCharacter>(EnemyHit.GetActor());

			if (!HitEnemy)
			{
				continue;
			}

			if (EnemyHit.Time <= MaxDamageTime + KINDA_SMALL_NUMBER)
			{
				HitResult = EnemyHit;
				bHit = true;
				break;
			}
		}
	}

	const FVector TraceTarget = bHit ? HitResult.ImpactPoint : TraceEnd;
	FVector TracerStartForFX = ViewLocation;
	FVector TracerEndForFX = TraceTarget;
	bool bDrawTracerFX = false;

	// Short bullet tracer. This replaces the long red debug laser.
	if (bShowBulletTracer)
	{
		const FRotationMatrix ViewMatrix(ViewRotation);

		const FVector TracerStart =
			ViewLocation
			+ ViewRotation.Vector() * TracerStartForwardOffset
			+ ViewMatrix.GetScaledAxis(EAxis::Y) * TracerStartRightOffset
			+ ViewMatrix.GetScaledAxis(EAxis::Z) * TracerStartUpOffset;

		const FVector TracerDirection = (TraceTarget - TracerStart).GetSafeNormal();
		if (!TracerDirection.IsNearlyZero())
		{
			const float TargetDistance = FVector::Dist(TracerStart, TraceTarget);
			const float SegmentLength = FMath::Min(PlayerShortTracerSegmentLength, TargetDistance);
			const FVector TracerEnd = TracerStart + TracerDirection * SegmentLength;

			TracerStartForFX = TracerStart;
			TracerEndForFX = TracerEnd;
			bDrawTracerFX = true;
		}
	}

	if (bHit)
	{
		if (AActor* HitActor = HitResult.GetActor())
		{
			AActor* DamageTarget = HitActor;
			if (AActor* HitOwner = HitActor->GetOwner())
			{
				if (Cast<AShooterCharacter>(HitOwner) || Cast<AEnemyCharacter>(HitOwner))
				{
					DamageTarget = HitOwner;
				}
			}

			float DamageToApply = HitscanDamage;
			bool bHeadshot = false;
			bool bShowHitFeedback = false;

			if (AEnemyCharacter* HitEnemy = Cast<AEnemyCharacter>(DamageTarget))
			{
				const FVector ShotPointOnTrace = TraceStart + (TraceEnd - TraceStart) * HitResult.Time;
				const float RelativeHitZ = ShotPointOnTrace.Z - HitEnemy->GetActorLocation().Z;
				bHeadshot = RelativeHitZ >= EnemyHeadshotMinRelativeZ;
				DamageToApply *= bHeadshot ? EnemyHeadshotDamageMultiplier : 1.0f;
				bShowHitFeedback = true;

				const FColor HitFeedbackColor = bHeadshot ? FColor::Yellow : FColor::Green;
				const float HitMarkerSize = bHeadshot ? 18.0f : 12.0f;
				const float HitMarkerLifeTime = bHeadshot ? 0.38f : 0.28f;
				const FRotationMatrix HitViewMatrix(ViewRotation);
				const FVector HitMarkerRight = HitViewMatrix.GetScaledAxis(EAxis::Y);
				const FVector HitMarkerUp = HitViewMatrix.GetScaledAxis(EAxis::Z);

				DrawDebugSphere(
					World,
					HitResult.ImpactPoint,
					bHeadshot ? 11.0f : 8.0f,
					8,
					HitFeedbackColor,
					false,
					HitMarkerLifeTime,
					0,
					bHeadshot ? 2.4f : 1.6f
				);

				DrawDebugLine(
					World,
					HitResult.ImpactPoint - HitMarkerRight * HitMarkerSize,
					HitResult.ImpactPoint + HitMarkerRight * HitMarkerSize,
					HitFeedbackColor,
					false,
					HitMarkerLifeTime,
					0,
					bHeadshot ? 2.2f : 1.4f
				);

				DrawDebugLine(
					World,
					HitResult.ImpactPoint - HitMarkerUp * HitMarkerSize,
					HitResult.ImpactPoint + HitMarkerUp * HitMarkerSize,
					HitFeedbackColor,
					false,
					HitMarkerLifeTime,
					0,
					bHeadshot ? 2.2f : 1.4f
				);

				DrawDebugString(
					World,
					HitResult.ImpactPoint + FVector(0.0f, 0.0f, bHeadshot ? 28.0f : 18.0f),
					bHeadshot ? TEXT("爆头") : TEXT("命中"),
					nullptr,
					HitFeedbackColor,
					HitMarkerLifeTime,
					true
				);

				if (GEngine)
				{
					GEngine->AddOnScreenDebugMessage(
						-1,
						bHeadshot ? 0.75f : 0.55f,
						HitFeedbackColor,
						FString::Printf(
							TEXT("%s  -%.0f"),
							bHeadshot ? TEXT("爆头") : TEXT("命中"),
							DamageToApply
						)
					);
				}
			}
			else if (AShooterCharacter* HitShooterCharacter = Cast<AShooterCharacter>(DamageTarget))
			{
				if (HitShooterCharacter != this && !HitShooterCharacter->IsDead())
				{
					const FVector ShotPointOnTrace = TraceStart + (TraceEnd - TraceStart) * HitResult.Time;
					const float RelativeHitZ = ShotPointOnTrace.Z - HitShooterCharacter->GetActorLocation().Z;
					bHeadshot = RelativeHitZ >= EnemyHeadshotMinRelativeZ;
					DamageToApply *= bHeadshot ? EnemyHeadshotDamageMultiplier : 1.0f;
					bShowHitFeedback = true;
				}
			}

			const float AppliedDamage = UGameplayStatics::ApplyDamage(
				DamageTarget,
				DamageToApply,
				PlayerController,
				this,
				UDamageType::StaticClass()
			);

			if (bShowHitFeedback && AppliedDamage > 0.0f)
			{
				if (AShooterPlayerController* ShooterController = Cast<AShooterPlayerController>(PlayerController))
				{
					ShooterController->ClientShowHitFeedback(bHeadshot, AppliedDamage);
				}
			}
		}

		if (BulletHoleDecal)
		{
			const FVector DecalLocation = HitResult.ImpactPoint + HitResult.ImpactNormal * 1.0f;

			// Use -ImpactNormal so the decal projects into the hit surface.
			// If your bullet hole disappears after this change, switch this line back to:
			// FRotator DecalRotation = HitResult.ImpactNormal.Rotation();
			FRotator DecalRotation = (-HitResult.ImpactNormal).Rotation();

			// Random roll makes bullet holes look less repeated.
			DecalRotation.Roll = FMath::RandRange(0.0f, 360.0f);

			UGameplayStatics::SpawnDecalAtLocation(
				World,
				BulletHoleDecal,
				BulletHoleDecalSize,
				DecalLocation,
				DecalRotation,
				BulletHoleLifeSpan
			);
		}
	}

	MulticastFireEffects(TracerStartForFX, TracerEndForFX, bDrawTracerFX);

	// Manual recoil.
	// We no longer call CurrentWeapon->StartFiring(), so the original weapon recoil will not run automatically.
	if (!FMath::IsNearlyZero(FireRecoilPitch))
	{
		AddControllerPitchInput(FireRecoilPitch);
	}

	if (!FMath::IsNearlyZero(FireRecoilYawRange))
	{
		const float RandomYaw = FMath::RandRange(-FireRecoilYawRange, FireRecoilYawRange);
		AddControllerYawInput(RandomYaw);
	}

	if (PawnNoiseEmitter)
	{
		PawnNoiseEmitter->MakeNoise(this, 1.0f, GetActorLocation());
	}

	// After firing the last bullet, automatically reload if reserve ammo exists.
	if (CurrentAmmoInMagazine <= 0 && bAutoReloadWhenEmpty && ReserveAmmo > 0)
	{
		DoReload();
	}

	UE_LOG(LogTemp, Warning, TEXT("Fire hitscan. Ammo: %d / %d, Reserve: %d"), CurrentAmmoInMagazine, MagazineSize, ReserveAmmo);
}

void AShooterCharacter::DoSwitchWeapon()
{
	if (!HasAuthority())
	{
		ServerSwitchWeapon();
		return;
	}

	// Ensure we have at least two weapons to switch between
	if (OwnedWeapons.Num() > 1 && CurrentWeapon && !IsDead() && !bIsSwitchingWeapon)
	{
		// Find the index of the current weapon in the owned list
		int32 WeaponIndex = OwnedWeapons.Find(CurrentWeapon);

		// Is this the last weapon?
		if (WeaponIndex == OwnedWeapons.Num() - 1)
		{
			// Loop back to the beginning of the array
			WeaponIndex = 0;
		}
		else
		{
			// Select the next weapon index
			++WeaponIndex;
		}

		PendingWeapon = OwnedWeapons.IsValidIndex(WeaponIndex) ? OwnedWeapons[WeaponIndex] : nullptr;
		if (!PendingWeapon || PendingWeapon == CurrentWeapon)
		{
			return;
		}

		DoStopFiring();
		DoStopAiming();

		bIsSwitchingWeapon = true;
		bWeaponSwitchSwapped = false;
		WeaponSwitchElapsed = 0.0f;
	}
}

void AShooterCharacter::DoStartAiming()
{
	if (IsDead() || bIsReloading || bIsSwitchingWeapon)
	{
		return;
	}

	bWantsToAim = true;
}

void AShooterCharacter::DoStopAiming()
{
	bWantsToAim = false;
}

void AShooterCharacter::ServerStartFiring_Implementation()
{
	DoStartFiring();
}

void AShooterCharacter::ServerStopFiring_Implementation()
{
	DoStopFiring();
}

void AShooterCharacter::ServerReload_Implementation()
{
	DoReload();
}

void AShooterCharacter::ServerSwitchWeapon_Implementation()
{
	DoSwitchWeapon();
}

void AShooterCharacter::MulticastFireEffects_Implementation(FVector TracerStart, FVector TracerEnd, bool bDrawTracer)
{
	if (bDrawTracer && GetWorld())
	{
		DrawDebugLine(
			GetWorld(),
			TracerStart,
			TracerEnd,
			BulletTracerColor.ToFColor(true),
			false,
			FMath::Min(BulletTracerLifeTime, PlayerShortTracerMaxLifeTime),
			0,
			FMath::Min(BulletTracerThickness, PlayerShortTracerMaxThickness)
		);
	}

	if (FireSound)
	{
		if (IsLocallyControlled())
		{
			UGameplayStatics::PlaySound2D(this, FireSound);
		}
		else
		{
			UGameplayStatics::PlaySoundAtLocation(this, FireSound, GetActorLocation());
		}
	}

	if (FireAnimation && GetFirstPersonMesh())
	{
		if (IsLocallyControlled())
		{
			if (UAnimInstance* AnimInstance = GetFirstPersonMesh()->GetAnimInstance())
			{
				AnimInstance->Montage_Play(FireAnimation, 1.0f);
			}
		}
	}
}

void AShooterCharacter::MulticastPlayDeathEffects_Implementation()
{
	if (UAnimSequenceBase* DeathAnimation = GetPlayerDeathAnimation())
	{
		if (GetMesh())
		{
			GetMesh()->SetOwnerNoSee(false);
			GetMesh()->SetHiddenInGame(false);
			GetMesh()->SetVisibility(true);
			PlaySingleDeathAnimation(GetMesh(), DeathAnimation);
		}

		if (IsLocallyControlled() && GetFirstPersonMesh())
		{
			GetFirstPersonMesh()->SetHiddenInGame(false);
			GetFirstPersonMesh()->SetVisibility(true);
			PlaySingleDeathAnimation(GetFirstPersonMesh(), DeathAnimation);
		}
	}
}

void AShooterCharacter::MulticastResetRoundVisuals_Implementation()
{
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	Tags.Remove(DeathTag);

	if (GetMesh())
	{
		GetMesh()->SetSimulatePhysics(false);
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GetMesh()->SetOwnerNoSee(true);
		GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		GetMesh()->SetHiddenInGame(false);
		GetMesh()->SetVisibility(true);
	}

	if (GetFirstPersonMesh())
	{
		GetFirstPersonMesh()->SetSimulatePhysics(false);
		GetFirstPersonMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GetFirstPersonMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		GetFirstPersonMesh()->SetHiddenInGame(false);
		GetFirstPersonMesh()->SetVisibility(true);
	}

	if (GetFirstPersonCameraComponent())
	{
		GetFirstPersonCameraComponent()->SetActive(true);
		GetFirstPersonCameraComponent()->SetFieldOfView(DefaultCameraFOV);
		GetFirstPersonCameraComponent()->FirstPersonFieldOfView = DefaultFirstPersonFOV;
	}

	if (IsValid(CurrentWeapon))
	{
		CurrentWeapon->SetActorHiddenInGame(false);

		if (CurrentWeapon->GetFirstPersonMesh())
		{
			CurrentWeapon->GetFirstPersonMesh()->SetHiddenInGame(false);
			CurrentWeapon->GetFirstPersonMesh()->SetVisibility(true);
		}

		if (CurrentWeapon->GetThirdPersonMesh())
		{
			CurrentWeapon->GetThirdPersonMesh()->SetHiddenInGame(false);
			CurrentWeapon->GetThirdPersonMesh()->SetVisibility(true);
		}

		AttachWeaponMeshes(CurrentWeapon);
		OnWeaponActivated(CurrentWeapon);
	}

	UpdateFirstPersonWeaponVisuals(1.0f);
	UpdateFirstPersonComponentVisibility();
}

void AShooterCharacter::OnRep_Health()
{
	OnDamaged.Broadcast(FMath::Clamp(CurrentHP / FMath::Max(MaxHP, KINDA_SMALL_NUMBER), 0.0f, 1.0f));
}

void AShooterCharacter::OnRep_Ammo()
{
	OnBulletCountUpdated.Broadcast(MagazineSize, CurrentAmmoInMagazine);
}

void AShooterCharacter::OnRep_CurrentWeapon()
{
	if (CurrentWeapon)
	{
		AttachWeaponMeshes(CurrentWeapon);
		OnWeaponActivated(CurrentWeapon);
		UpdateFirstPersonWeaponVisuals(1.0f);
		UpdateFirstPersonComponentVisibility();
	}
}

void AShooterCharacter::OnRep_CurrentScore()
{
	// Kept for Blueprint/UI hooks. The replicated value is available through CurrentScore.
}

void AShooterCharacter::UpdateFirstPersonWeaponVisuals(float DeltaSeconds)
{
	const bool bCanAim = bWantsToAim && !bIsReloading && !bIsSwitchingWeapon && !IsDead();
	const float TargetAimAlpha = bCanAim ? 1.0f : 0.0f;
	AimAlpha = FMath::FInterpTo(AimAlpha, TargetAimAlpha, DeltaSeconds, AimInterpSpeed);

	float SwitchDropAlpha = 0.0f;
	if (bIsSwitchingWeapon)
	{
		const float SafeSwitchDuration = FMath::Max(WeaponSwitchDuration, 0.05f);
		WeaponSwitchElapsed += DeltaSeconds;

		const float SwitchProgress = FMath::Clamp(WeaponSwitchElapsed / SafeSwitchDuration, 0.0f, 1.0f);
		SwitchDropAlpha = SwitchProgress < 0.5f
			? FMath::InterpEaseInOut(0.0f, 1.0f, SwitchProgress * 2.0f, 2.0f)
			: FMath::InterpEaseInOut(1.0f, 0.0f, (SwitchProgress - 0.5f) * 2.0f, 2.0f);

		if (!bWeaponSwitchSwapped && SwitchProgress >= 0.5f)
		{
			if (CurrentWeapon)
			{
				CurrentWeapon->DeactivateWeapon();
			}

			CurrentWeapon = PendingWeapon;
			PendingWeapon = nullptr;

			if (CurrentWeapon)
			{
				CurrentWeapon->ActivateWeapon();
			}

			bWeaponSwitchSwapped = true;
		}

		if (SwitchProgress >= 1.0f)
		{
			bIsSwitchingWeapon = false;
			bWeaponSwitchSwapped = false;
			WeaponSwitchElapsed = 0.0f;
			SwitchDropAlpha = 0.0f;
		}
	}

	if (UCameraComponent* CameraComponent = GetFirstPersonCameraComponent())
	{
		const float TargetCameraFOV = FMath::Lerp(DefaultCameraFOV, AimCameraFOV, AimAlpha);
		const float TargetFirstPersonFOV = FMath::Lerp(DefaultFirstPersonFOV, AimFirstPersonFOV, AimAlpha);
		CameraComponent->SetFieldOfView(FMath::FInterpTo(CameraComponent->FieldOfView, TargetCameraFOV, DeltaSeconds, AimInterpSpeed));
		CameraComponent->FirstPersonFieldOfView = FMath::FInterpTo(CameraComponent->FirstPersonFieldOfView, TargetFirstPersonFOV, DeltaSeconds, AimInterpSpeed);
	}

	if (CurrentWeapon && CurrentWeapon->GetFirstPersonMesh())
	{
		const FVector TargetOffset =
			FirstPersonWeaponMeshOffset
			+ AimWeaponMeshOffset * AimAlpha
			+ WeaponSwitchDropOffset * SwitchDropAlpha;

		CurrentWeapon->GetFirstPersonMesh()->SetRelativeLocation(
			FMath::VInterpTo(CurrentWeapon->GetFirstPersonMesh()->GetRelativeLocation(), TargetOffset, DeltaSeconds, AimInterpSpeed)
		);
	}
}

void AShooterCharacter::UpdateFirstPersonComponentVisibility()
{
	const bool bUseFirstPerson = IsLocallyControlled();

	const auto ConfigureFirstPersonMesh = [bUseFirstPerson](USkeletalMeshComponent* MeshComponent)
	{
		if (!MeshComponent)
		{
			return;
		}

		MeshComponent->SetOnlyOwnerSee(true);
		MeshComponent->SetHiddenInGame(!bUseFirstPerson);
		MeshComponent->SetVisibility(bUseFirstPerson, true);
		MeshComponent->SetComponentTickEnabled(bUseFirstPerson);
		MeshComponent->bPauseAnims = !bUseFirstPerson;
		MeshComponent->VisibilityBasedAnimTickOption = bUseFirstPerson
			? EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones
			: EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	};

	ConfigureFirstPersonMesh(GetFirstPersonMesh());

	if (CurrentWeapon)
	{
		ConfigureFirstPersonMesh(CurrentWeapon->GetFirstPersonMesh());
	}
}

void AShooterCharacter::AttachWeaponMeshes(AShooterWeapon* Weapon)
{
	if (!Weapon)
	{
		return;
	}

	const FAttachmentTransformRules AttachmentRule(EAttachmentRule::SnapToTarget, true);

	// Attach the weapon actor to the character
	Weapon->AttachToActor(this, AttachmentRule);

	// Attach the first person weapon mesh to the first person character mesh
	if (Weapon->GetFirstPersonMesh() && GetFirstPersonMesh())
	{
		Weapon->GetFirstPersonMesh()->AttachToComponent(
			GetFirstPersonMesh(),
			AttachmentRule,
			FirstPersonWeaponSocket
		);

		// Apply first person weapon offset after snapping to the socket.
		// This fixes the gun being too high in the first person view.
		Weapon->GetFirstPersonMesh()->SetRelativeLocation(FirstPersonWeaponMeshOffset);
	}

	// Attach the third person weapon mesh to the third person character mesh
	if (Weapon->GetThirdPersonMesh() && GetMesh())
	{
		Weapon->GetThirdPersonMesh()->AttachToComponent(
			GetMesh(),
			AttachmentRule,
			ThirdPersonWeaponSocket
		);
	}

	UpdateFirstPersonComponentVisibility();
}

void AShooterCharacter::PlayFiringMontage(UAnimMontage* Montage)
{
	if (!Montage || !GetFirstPersonMesh())
	{
		return;
	}

	UAnimInstance* AnimInstance = GetFirstPersonMesh()->GetAnimInstance();

	if (AnimInstance)
	{
		AnimInstance->Montage_Play(Montage, 1.0f);
	}
}

void AShooterCharacter::AddWeaponRecoil(float Recoil)
{
	// Apply the recoil as pitch input
	AddControllerPitchInput(Recoil);
}

void AShooterCharacter::UpdateWeaponHUD(int32 CurrentAmmo, int32 InMagazineSize)
{
	// Use our manual ammo system instead of the weapon projectile ammo system.
	OnBulletCountUpdated.Broadcast(MagazineSize, CurrentAmmoInMagazine);
}

FVector AShooterCharacter::GetWeaponTargetLocation()
{
	// Trace ahead from the camera viewpoint
	FHitResult OutHit;

	const FVector Start = GetFirstPersonCameraComponent()->GetComponentLocation();
	const FVector End = Start + (GetFirstPersonCameraComponent()->GetForwardVector() * MaxAimDistance);

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);

	if (CurrentWeapon)
	{
		QueryParams.AddIgnoredActor(CurrentWeapon);
	}

	GetWorld()->LineTraceSingleByChannel(OutHit, Start, End, ECC_Visibility, QueryParams);

	// Return either the impact point or the trace end
	return OutHit.bBlockingHit ? OutHit.ImpactPoint : OutHit.TraceEnd;
}

void AShooterCharacter::AddWeaponClass(const TSubclassOf<AShooterWeapon>& WeaponClass)
{
	if (!HasAuthority())
	{
		return;
	}

	if (!WeaponClass)
	{
		return;
	}

	// Do we already own this weapon?
	AShooterWeapon* OwnedWeapon = FindWeaponOfType(WeaponClass);

	if (!OwnedWeapon)
	{
		// Spawn the new weapon
		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = this;
		SpawnParams.Instigator = this;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		SpawnParams.TransformScaleMethod = ESpawnActorScaleMethod::MultiplyWithRoot;

		AShooterWeapon* AddedWeapon = GetWorld()->SpawnActor<AShooterWeapon>(WeaponClass, GetActorTransform(), SpawnParams);

		if (AddedWeapon)
		{
			// Add the weapon to the owned list
			OwnedWeapons.Add(AddedWeapon);

			// If we have an existing weapon, deactivate it
			if (CurrentWeapon)
			{
				CurrentWeapon->DeactivateWeapon();
			}

			// Switch to the new weapon
			CurrentWeapon = AddedWeapon;
			CurrentWeapon->ActivateWeapon();
		}
	}
	else
	{
		if (CurrentWeapon)
		{
			CurrentWeapon->DeactivateWeapon();
		}

		CurrentWeapon = OwnedWeapon;
		CurrentWeapon->ActivateWeapon();
	}
}

void AShooterCharacter::OnWeaponActivated(AShooterWeapon* Weapon)
{
	if (!Weapon)
	{
		return;
	}

	// Update the bullet counter using our manual ammo system.
	OnBulletCountUpdated.Broadcast(MagazineSize, CurrentAmmoInMagazine);

	// Set the character mesh AnimInstances
	if (GetFirstPersonMesh())
	{
		GetFirstPersonMesh()->SetAnimInstanceClass(Weapon->GetFirstPersonAnimInstanceClass());
	}

	if (GetMesh())
	{
		GetMesh()->SetAnimInstanceClass(Weapon->GetThirdPersonAnimInstanceClass());
	}

	UpdateFirstPersonComponentVisibility();
}

void AShooterCharacter::OnWeaponDeactivated(AShooterWeapon* Weapon)
{
	// Unused
}

void AShooterCharacter::OnSemiWeaponRefire()
{
	// Unused
}

AShooterWeapon* AShooterCharacter::FindWeaponOfType(TSubclassOf<AShooterWeapon> WeaponClass) const
{
	if (!WeaponClass)
	{
		return nullptr;
	}

	// Check each owned weapon
	for (AShooterWeapon* Weapon : OwnedWeapons)
	{
		if (Weapon && Weapon->IsA(WeaponClass))
		{
			return Weapon;
		}
	}

	// Weapon not found
	return nullptr;
}

void AShooterCharacter::Die(AController* KillerController)
{
	DoStopFiring();
	DoStopAiming();
	bIsSwitchingWeapon = false;
	bWeaponSwitchSwapped = false;
	PendingWeapon = nullptr;
	WeaponSwitchElapsed = 0.0f;

	// Deactivate the weapon
	if (IsValid(CurrentWeapon))
	{
		CurrentWeapon->DeactivateWeapon();
	}

	if (AShooterGameMode* GM = Cast<AShooterGameMode>(GetWorld()->GetAuthGameMode()))
	{
		GM->HandlePlayerKilled(KillerController);
	}

	// Grant the death tag to the character
	Tags.Add(DeathTag);

	// Stop character movement
	GetCharacterMovement()->StopMovementImmediately();

	MulticastPlayDeathEffects();

	// Reset the bullet counter UI
	OnBulletCountUpdated.Broadcast(0, 0);

	// Round respawn is now handled in C++; avoid Blueprint death cameras/ragdoll
	// leaving the possessed pawn stuck on the old body.

	GetWorld()->GetTimerManager().ClearTimer(RespawnTimer);
}

void AShooterCharacter::OnRespawn()
{
	// Destroy the character to force the PC to respawn
	Destroy();
}

bool AShooterCharacter::IsDead() const
{
	// The character is dead if their current HP drops to zero
	return CurrentHP <= 0.0f;
}
void AShooterCharacter::AddScore(int32 Score)
{
	if (!HasAuthority())
	{
		return;
	}

	CurrentScore += Score;
	OnRep_CurrentScore();
}

void AShooterCharacter::ResetForNewRound()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RespawnTimer);
		World->GetTimerManager().ClearTimer(ReloadTimer);
		World->GetTimerManager().ClearTimer(AutoFireTimer);
	}

	SetLifeSpan(0.0f);
	SetActorTransform(InitialTransform);
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	Tags.Remove(DeathTag);

	CurrentHP = MaxHP;
	CurrentAmmoInMagazine = MagazineSize;
	bIsReloading = false;
	bWantsToFire = false;
	bWantsToAim = false;
	bIsSwitchingWeapon = false;
	bWeaponSwitchSwapped = false;
	PendingWeapon = nullptr;
	WeaponSwitchElapsed = 0.0f;
	AimAlpha = 0.0f;

	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	GetCharacterMovement()->SetActive(true);
	GetCharacterMovement()->SetComponentTickEnabled(true);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	GetCharacterMovement()->StopMovementImmediately();

	if (GetMesh())
	{
		GetMesh()->SetSimulatePhysics(false);
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GetMesh()->SetOwnerNoSee(true);
		GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		GetMesh()->SetHiddenInGame(false);
		GetMesh()->SetVisibility(true);
	}

	if (GetFirstPersonMesh())
	{
		GetFirstPersonMesh()->SetSimulatePhysics(false);
		GetFirstPersonMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GetFirstPersonMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		GetFirstPersonMesh()->SetHiddenInGame(false);
		GetFirstPersonMesh()->SetVisibility(true);
	}

	if (GetFirstPersonCameraComponent())
	{
		TArray<UCameraComponent*> CameraComponents;
		GetComponents<UCameraComponent>(CameraComponents);
		for (UCameraComponent* CameraComponent : CameraComponents)
		{
			if (CameraComponent && CameraComponent != GetFirstPersonCameraComponent())
			{
				CameraComponent->SetActive(false);
			}
		}

		GetFirstPersonCameraComponent()->SetActive(true);
		GetFirstPersonCameraComponent()->SetFieldOfView(DefaultCameraFOV);
		GetFirstPersonCameraComponent()->FirstPersonFieldOfView = DefaultFirstPersonFOV;
	}

	if (IsValid(CurrentWeapon))
	{
		CurrentWeapon->SetActorHiddenInGame(false);
		if (CurrentWeapon->GetFirstPersonMesh())
		{
			CurrentWeapon->GetFirstPersonMesh()->SetHiddenInGame(false);
			CurrentWeapon->GetFirstPersonMesh()->SetVisibility(true);
		}
		if (CurrentWeapon->GetThirdPersonMesh())
		{
			CurrentWeapon->GetThirdPersonMesh()->SetHiddenInGame(false);
			CurrentWeapon->GetThirdPersonMesh()->SetVisibility(true);
		}

		CurrentWeapon->ActivateWeapon();
	}

	UpdateFirstPersonWeaponVisuals(1.0f);
	UpdateFirstPersonComponentVisibility();
	MulticastResetRoundVisuals();

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (PC->GetPawn() != this)
		{
			PC->Possess(this);
		}

		PC->ResetIgnoreMoveInput();
		PC->ResetIgnoreLookInput();
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetViewTargetWithBlend(this, 0.0f);
		EnableInput(PC);
	}

	OnDamaged.Broadcast(1.0f);
	OnBulletCountUpdated.Broadcast(MagazineSize, CurrentAmmoInMagazine);
}
