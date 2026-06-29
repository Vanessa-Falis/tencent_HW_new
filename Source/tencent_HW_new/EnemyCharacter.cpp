#include "EnemyCharacter.h"

#include "AIController.h"
#include "ShooterCharacter.h"
#include "ShooterGameMode.h"
#include "Components/ActorComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float EnemyFullAutoFireInterval = 0.18f;
	constexpr float EnemyDamagePerShot = 12.0f;
	constexpr float EnemyJumpInterval = 5.0f;
	constexpr float EnemyObstacleJumpTraceDistance = 150.0f;
	constexpr float EnemyObstacleJumpTraceHeight = 55.0f;
	constexpr float EnemyJumpWhenPlayerHigherZ = 110.0f;
	constexpr float EnemyTracerStartOffset = 45.0f;
	constexpr float EnemyTracerSegmentLength = 320.0f;
	constexpr float EnemyTracerLifeTime = 0.09f;
	constexpr float EnemyTracerThickness = 1.25f;
	constexpr float EnemyHitPauseDuration = 0.14f;
	constexpr float EnemyHitPulseDuration = 0.08f;
	constexpr float EnemyHitPulseScale = 1.08f;
	constexpr float EnemyDeathHideDelay = 1.35f;
	const FName EnemyWeaponSocketName(TEXT("HandGrip_R"));
	const FName EnemyMuzzleSocketName(TEXT("Muzzle"));
	const FRotator EnemyRifleHandRotationOffset(-12.0f, 0.0f, 0.0f);
	const FName EnemyFeedbackAnimationSlotName(TEXT("DefaultSlot"));
	TMap<const AEnemyCharacter*, float> EnemyLastJumpTimes;
	TMap<const AEnemyCharacter*, float> EnemyHitPauseEndTimes;
	TMap<AEnemyCharacter*, FTimerHandle> EnemyHitPulseTimers;
	TMap<AEnemyCharacter*, FTimerHandle> EnemyDeathHideTimers;

	bool IsPlayerTargetAlive(const AActor* Target)
	{
		if (!IsValid(Target) || Target->IsActorBeingDestroyed() || Target->IsHidden())
		{
			return false;
		}

		const AShooterCharacter* ShooterCharacter = Cast<AShooterCharacter>(Target);
		return ShooterCharacter && !ShooterCharacter->IsDead() && ShooterCharacter->IsPlayerControlled();
	}

	bool IsHitPlayerTarget(const FHitResult& Hit, const AActor* Target)
	{
		if (!IsValid(Target))
		{
			return false;
		}

		const AActor* HitActor = Hit.GetActor();
		const UActorComponent* HitComponent = Hit.GetComponent();
		const AActor* ComponentOwner = HitComponent ? HitComponent->GetOwner() : nullptr;

		return HitActor == Target
			|| (HitActor && HitActor->GetOwner() == Target)
			|| ComponentOwner == Target;
	}

	UAnimSequenceBase* LoadEnemyFeedbackAnimation(const TCHAR* AssetPath)
	{
		return LoadObject<UAnimSequenceBase>(nullptr, AssetPath);
	}

	UAnimSequenceBase* GetEnemyHitReactAnimation()
	{
		static UAnimSequenceBase* HitReactAnimation = LoadEnemyFeedbackAnimation(
			TEXT("/Game/Characters/Mannequins/Anims/Rifle/HitReact/MM_HitReact_Front_Lgt_01.MM_HitReact_Front_Lgt_01")
		);
		return HitReactAnimation;
	}

	UAnimSequenceBase* GetEnemyDeathAnimation()
	{
		static UAnimSequenceBase* DeathAnimation = LoadEnemyFeedbackAnimation(
			TEXT("/Game/Characters/Mannequins/Anims/Death/MM_Death_Front_01.MM_Death_Front_01")
		);
		return DeathAnimation;
	}

	TSubclassOf<UAnimInstance> GetEnemyRifleAnimClass()
	{
		static TSubclassOf<UAnimInstance> RifleAnimClass = LoadClass<UAnimInstance>(
			nullptr,
			TEXT("/Game/Variant_Shooter/Anims/ABP_TP_Rifle.ABP_TP_Rifle_C")
		);
		return RifleAnimClass;
	}

	bool PlayEnemySingleAnimation(AEnemyCharacter* Enemy, UAnimSequenceBase* Animation)
	{
		if (!Enemy || !Animation || !Enemy->GetMesh())
		{
			return false;
		}

		USkeletalMeshComponent* BodyMesh = Enemy->GetMesh();
		BodyMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		BodyMesh->PlayAnimation(Animation, false);
		return true;
	}

	bool PlayEnemyFeedbackAnimation(AEnemyCharacter* Enemy, UAnimSequenceBase* Animation, float PlayRate)
	{
		if (!Enemy || !Animation || !Enemy->GetMesh())
		{
			return false;
		}

		UAnimInstance* AnimInstance = Enemy->GetMesh()->GetAnimInstance();
		if (!AnimInstance)
		{
			return false;
		}

		return AnimInstance->PlaySlotAnimationAsDynamicMontage(
			Animation,
			EnemyFeedbackAnimationSlotName,
			0.04f,
			0.10f,
			PlayRate,
			1
		) != nullptr;
	}
}

AEnemyCharacter::AEnemyCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);

	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	bUseControllerRotationYaw = false;

	GetCharacterMovement()->bOrientRotationToMovement = false;
	GetCharacterMovement()->bUseControllerDesiredRotation = false;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);
	GetCharacterMovement()->MaxWalkSpeed = 350.0f;
	GetCharacterMovement()->JumpZVelocity = 520.0f;
	GetCharacterMovement()->AirControl = 0.45f;
	GetCharacterMovement()->NavAgentProps.bCanJump = true;

	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -96.0f));
	GetMesh()->SetRelativeRotation(FRotator(0.0f, MeshYawOffset, 0.0f));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetOwnerNoSee(false);

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> BodyMeshFinder(
		TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")
	);
	if (BodyMeshFinder.Succeeded())
	{
		GetMesh()->SetSkeletalMesh(BodyMeshFinder.Object);
	}

	static ConstructorHelpers::FClassFinder<UAnimInstance> RifleAnimFinder(
		TEXT("/Game/Variant_Shooter/Anims/ABP_TP_Rifle")
	);
	if (RifleAnimFinder.Succeeded())
	{
		GetMesh()->SetAnimInstanceClass(RifleAnimFinder.Class);
	}

	HitBox = CreateDefaultSubobject<UBoxComponent>(TEXT("EnemyHitBox"));
	HitBox->SetupAttachment(GetRootComponent());
	HitBox->SetRelativeLocation(FVector(0.0f, 0.0f, 85.0f));
	HitBox->SetBoxExtent(FVector(55.0f, 55.0f, 90.0f));
	HitBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HitBox->SetCollisionObjectType(ECC_WorldDynamic);
	HitBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	HitBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	HitBox->SetHiddenInGame(true);

	GunMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EnemyGun"));
	GunMesh->SetupAttachment(GetRootComponent());
	GunMesh->SetRelativeLocation(DefaultGunLocation);
	GunMesh->SetRelativeRotation(DefaultGunRotation);
	GunMesh->SetRelativeScale3D(DefaultGunScale);
	GunMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GunMesh->SetHiddenInGame(true);
	GunMesh->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> RifleStaticMeshFinder(
		TEXT("/Game/Weapons/Rifle/Meshes/SM_Rifle.SM_Rifle")
	);
	if (RifleStaticMeshFinder.Succeeded())
	{
		GunMesh->SetStaticMesh(RifleStaticMeshFinder.Object);
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> FireSoundFinder(
		TEXT("/Game/Weapons/GrenadeLauncher/Audio/FirstPersonTemplateWeaponFire02.FirstPersonTemplateWeaponFire02")
	);
	if (FireSoundFinder.Succeeded())
	{
		FireSound = FireSoundFinder.Object;
	}

	RifleMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("EnemyRifle"));
	RifleMesh->SetupAttachment(GetMesh(), EnemyWeaponSocketName);
	RifleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RifleMesh->SetOwnerNoSee(false);
	RifleMesh->SetHiddenInGame(false);
	RifleMesh->SetVisibility(true);

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> RifleMeshFinder(
		TEXT("/Game/Weapons/Rifle/Meshes/SKM_Rifle.SKM_Rifle")
	);
	if (RifleMeshFinder.Succeeded())
	{
		RifleMesh->SetSkeletalMesh(RifleMeshFinder.Object);
	}

	MuzzlePoint = CreateDefaultSubobject<USceneComponent>(TEXT("MuzzlePoint"));
	MuzzlePoint->SetupAttachment(RifleMesh);
	MuzzlePoint->SetRelativeLocation(DefaultMuzzleLocation);
}

void AEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();

	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	if (HitBox)
	{
		HitBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		HitBox->SetCollisionResponseToAllChannels(ECR_Ignore);
		HitBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}

	ApplyVisualSetup();

	InitialTransform = GetActorTransform();
	SpawnLocation = GetActorLocation();

	CurrentHealth = MaxHealth;
	TargetPlayer = UGameplayStatics::GetPlayerPawn(this, 0);
	FireInterval = EnemyFullAutoFireInterval;
	DamagePerShot = EnemyDamagePerShot;

	if (!FireSound)
	{
		FireSound = LoadObject<USoundBase>(
			nullptr,
			TEXT("/Game/Weapons/GrenadeLauncher/Audio/FirstPersonTemplateWeaponFire02.FirstPersonTemplateWeaponFire02")
		);
	}
}

void AEnemyCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bIsDead)
	{
		if (const float* HitPauseEndTime = EnemyHitPauseEndTimes.Find(this))
		{
			if (GetWorld() && GetWorld()->GetTimeSeconds() < *HitPauseEndTime)
			{
				return;
			}

			EnemyHitPauseEndTimes.Remove(this);
		}

		UpdateEnemyAI();
	}
}

void AEnemyCharacter::UpdateEnemyAI()
{
	if (!GetWorld())
	{
		return;
	}

	if (!TargetPlayer)
	{
		TargetPlayer = UGameplayStatics::GetPlayerPawn(this, 0);
	}

	if (!TargetPlayer)
	{
		SetEnemyAIState(EEnemyAIState::Returning);
		return;
	}

	if (!IsPlayerTargetAlive(TargetPlayer))
	{
		if (AAIController* AIController = Cast<AAIController>(GetController()))
		{
			AIController->StopMovement();
		}

		SetEnemyAIState(EEnemyAIState::Idle);
		TargetPlayer = nullptr;
		return;
	}

	const float DistanceToPlayer = FVector::Dist(GetActorLocation(), TargetPlayer->GetActorLocation());
	const float CurrentTime = GetWorld()->GetTimeSeconds();
	const bool bPlayerInDetectRange = DistanceToPlayer <= DetectRange;
	const bool bHasClearShotToPlayer = bPlayerInDetectRange && HasClearShotToPlayer();

	if (bPlayerInDetectRange)
	{
		LastKnownPlayerLocation = TargetPlayer->GetActorLocation();
		LastSeenPlayerTime = CurrentTime;
	}

	if (bHasClearShotToPlayer)
	{
		SetEnemyAIState(EEnemyAIState::Attacking);
	}
	else if (bPlayerInDetectRange)
	{
		SetEnemyAIState(EEnemyAIState::Chasing);
	}
	else if (CurrentTime - LastSeenPlayerTime <= LoseTargetDelay + SearchDuration)
	{
		SetEnemyAIState(EEnemyAIState::Searching);
	}
	else if (FVector::DistSquared(GetActorLocation(), SpawnLocation) > FMath::Square(ReturnToSpawnDistance))
	{
		SetEnemyAIState(EEnemyAIState::Returning);
	}
	else
	{
		SetEnemyAIState(EEnemyAIState::Idle);
	}

	switch (AIState)
	{
	case EEnemyAIState::Chasing:
		UpdateChasing(DistanceToPlayer);
		return;

	case EEnemyAIState::Attacking:
		UpdateAttacking(DistanceToPlayer);
		return;

	case EEnemyAIState::Searching:
		UpdateSearching();
		return;

	case EEnemyAIState::Returning:
		UpdateReturning();
		return;

	case EEnemyAIState::Idle:
	default:
		if (AAIController* AIController = Cast<AAIController>(GetController()))
		{
			AIController->StopMovement();
		}
		return;
	}
}

void AEnemyCharacter::SetEnemyAIState(EEnemyAIState NewState)
{
	if (AIState == NewState)
	{
		return;
	}

	AIState = NewState;

	if (AIState == EEnemyAIState::Searching && GetWorld())
	{
		SearchStartTime = GetWorld()->GetTimeSeconds();
	}
}

void AEnemyCharacter::UpdateChasing(float DistanceToPlayer)
{
	FaceToPlayer();
	TrySmartJump();

	if (DistanceToPlayer > StopDistance)
	{
		RequestMoveToActor(FMath::Max(5.0f, StopDistance - 80.0f));
	}
	else
	{
		if (AAIController* AIController = Cast<AAIController>(GetController()))
		{
			AIController->StopMovement();
		}
	}
}

void AEnemyCharacter::UpdateAttacking(float DistanceToPlayer)
{
	FaceToPlayer();
	TrySmartJump();

	if (DistanceToPlayer > StopDistance * 1.15f)
	{
		RequestMoveToActor(FMath::Max(5.0f, StopDistance - 80.0f));
	}
	else if (GetWorld() && GetWorld()->GetTimeSeconds() - LastStrafeTime >= AttackStrafeInterval)
	{
		LastStrafeTime = GetWorld()->GetTimeSeconds();

		const FVector ToPlayer = (TargetPlayer->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		const FVector Side = FVector::CrossProduct(FVector::UpVector, ToPlayer).GetSafeNormal();
		const float DirectionSign = FMath::RandBool() ? 1.0f : -1.0f;
		const FVector StrafeLocation = GetActorLocation() + Side * DirectionSign * AttackStrafeDistance;

		RequestMoveToLocation(StrafeLocation, 80.0f);
	}

	FireAtPlayer();
}

void AEnemyCharacter::UpdateSearching()
{
	if (!GetWorld())
	{
		return;
	}

	if (GetWorld()->GetTimeSeconds() - SearchStartTime > SearchDuration)
	{
		SetEnemyAIState(EEnemyAIState::Returning);
		return;
	}

	const FVector Direction = LastKnownPlayerLocation - GetActorLocation();
	if (!Direction.IsNearlyZero())
	{
		FRotator NewRotation = Direction.Rotation();
		NewRotation.Yaw += FacingYawOffset;
		SetActorRotation(NewRotation);
	}

	RequestMoveToLocation(LastKnownPlayerLocation, 120.0f);
	TrySmartJump();
}

void AEnemyCharacter::UpdateReturning()
{
	const FVector Direction = SpawnLocation - GetActorLocation();
	if (!Direction.IsNearlyZero())
	{
		FRotator NewRotation = Direction.Rotation();
		NewRotation.Yaw += FacingYawOffset;
		SetActorRotation(NewRotation);
	}

	RequestMoveToLocation(SpawnLocation, ReturnToSpawnDistance);
}

void AEnemyCharacter::RequestMoveToActor(float AcceptanceRadius)
{
	if (!TargetPlayer || !GetWorld() || !IsPlayerTargetAlive(TargetPlayer))
	{
		return;
	}

	if (GetWorld()->GetTimeSeconds() - LastMoveRequestTime < RepathInterval)
	{
		return;
	}

	LastMoveRequestTime = GetWorld()->GetTimeSeconds();

	if (AAIController* AIController = Cast<AAIController>(GetController()))
	{
		AIController->MoveToActor(TargetPlayer, AcceptanceRadius);
	}
}

void AEnemyCharacter::RequestMoveToLocation(const FVector& Location, float AcceptanceRadius)
{
	if (!GetWorld())
	{
		return;
	}

	if (GetWorld()->GetTimeSeconds() - LastMoveRequestTime < RepathInterval)
	{
		return;
	}

	LastMoveRequestTime = GetWorld()->GetTimeSeconds();

	if (AAIController* AIController = Cast<AAIController>(GetController()))
	{
		AIController->MoveToLocation(Location, AcceptanceRadius);
	}
}

void AEnemyCharacter::FaceToPlayer()
{
	if (!TargetPlayer || !IsPlayerTargetAlive(TargetPlayer))
	{
		return;
	}

	FVector Direction = TargetPlayer->GetActorLocation() - GetActorLocation();
	Direction.Z = 0.0f;

	if (!Direction.IsNearlyZero())
	{
		FRotator NewRotation = Direction.Rotation();
		NewRotation.Yaw += FacingYawOffset;
		SetActorRotation(NewRotation);
	}
}

bool AEnemyCharacter::HasClearShotToPlayer() const
{
	if (!TargetPlayer || !GetWorld() || !MuzzlePoint || !IsPlayerTargetAlive(TargetPlayer))
	{
		return false;
	}

	const FVector Start = MuzzlePoint->GetComponentLocation();
	const FVector End = TargetPlayer->GetActorLocation() + FVector(0.0f, 0.0f, 60.0f);

	FHitResult Hit;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);
	Params.bTraceComplex = false;

	const bool bHit = GetWorld()->LineTraceSingleByChannel(
		Hit,
		Start,
		End,
		ECC_Visibility,
		Params
	);

	const bool bCanSeePlayer = bHit && IsHitPlayerTarget(Hit, TargetPlayer);

	return bCanSeePlayer;
}

bool AEnemyCharacter::IsObstacleAhead() const
{
	if (!GetWorld())
	{
		return false;
	}

	const FVector Start = GetActorLocation() + FVector(0.0f, 0.0f, EnemyObstacleJumpTraceHeight);
	const FVector End = Start + GetActorForwardVector() * EnemyObstacleJumpTraceDistance;

	FHitResult Hit;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);
	if (TargetPlayer)
	{
		Params.AddIgnoredActor(TargetPlayer);
	}
	Params.bTraceComplex = false;

	const bool bHit = GetWorld()->LineTraceSingleByChannel(
		Hit,
		Start,
		End,
		ECC_Visibility,
		Params
	);

	return bHit;
}

void AEnemyCharacter::TrySmartJump()
{
	if (!GetWorld() || !GetCharacterMovement()->IsMovingOnGround() || !IsPlayerTargetAlive(TargetPlayer))
	{
		return;
	}

	const float CurrentTime = GetWorld()->GetTimeSeconds();
	const float* LastJumpTimePtr = EnemyLastJumpTimes.Find(this);
	const float LastJumpTime = LastJumpTimePtr ? *LastJumpTimePtr : -100.0f;
	if (CurrentTime - LastJumpTime < EnemyJumpInterval)
	{
		return;
	}

	const bool bPlayerHigher =
		TargetPlayer
		&& TargetPlayer->GetActorLocation().Z - GetActorLocation().Z >= EnemyJumpWhenPlayerHigherZ;
	const bool bObstacleAhead = IsObstacleAhead();

	if (bPlayerHigher || bObstacleAhead)
	{
		Jump();
		EnemyLastJumpTimes.Add(this, CurrentTime);
	}
}

void AEnemyCharacter::FireAtPlayer()
{
	if (!TargetPlayer || !GetWorld() || !MuzzlePoint || !IsPlayerTargetAlive(TargetPlayer))
	{
		return;
	}

	const float CurrentTime = GetWorld()->GetTimeSeconds();
	const float EffectiveFireInterval = EnemyFullAutoFireInterval;

	if (CurrentTime - LastFireTime < EffectiveFireInterval)
	{
		return;
	}

	LastFireTime = CurrentTime;

	const FVector Start = MuzzlePoint->GetComponentLocation();
	const FVector End = TargetPlayer->GetActorLocation() + FVector(0.0f, 0.0f, 60.0f);

	FHitResult Hit;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);
	Params.bTraceComplex = false;

	const bool bHit = GetWorld()->LineTraceSingleByChannel(
		Hit,
		Start,
		End,
		ECC_Visibility,
		Params
	);

	const bool bCanDamagePlayer = bHit && IsHitPlayerTarget(Hit, TargetPlayer);

	const FVector ShotDirection = (End - Start).GetSafeNormal();
	if (!ShotDirection.IsNearlyZero())
	{
		const float AimDistance = FVector::Dist(Start, End);
		const float SegmentLength = FMath::Min(
			EnemyTracerSegmentLength,
			FMath::Max(0.0f, AimDistance - EnemyTracerStartOffset)
		);

		if (SegmentLength > KINDA_SMALL_NUMBER)
		{
			const FVector TracerStart = Start + ShotDirection * EnemyTracerStartOffset;
			const FVector TracerEnd = TracerStart + ShotDirection * SegmentLength;

			DrawDebugLine(
				GetWorld(),
				TracerStart,
				TracerEnd,
				FColor(255, 245, 120),
				false,
				EnemyTracerLifeTime,
				0,
				EnemyTracerThickness
			);
		}
	}

	if (FireSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, FireSound, Start);
	}

	if (FireMontage)
	{
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			AnimInstance->Montage_Play(FireMontage, 1.0f);
		}
	}

	if (bCanDamagePlayer)
	{
		AShooterCharacter* ShooterTarget = Cast<AShooterCharacter>(TargetPlayer);
		if (!ShooterTarget || ShooterTarget->IsDead() || !ShooterTarget->IsPlayerControlled())
		{
			return;
		}

		UGameplayStatics::ApplyDamage(
			TargetPlayer,
			EnemyDamagePerShot,
			GetController(),
			this,
			UDamageType::StaticClass()
		);

		if (ShooterTarget->IsDead())
		{
			if (AShooterGameMode* GameMode = GetWorld()->GetAuthGameMode<AShooterGameMode>())
			{
				GameMode->HandlePlayerKilled(GetController());
			}

			if (AAIController* AIController = Cast<AAIController>(GetController()))
			{
				AIController->StopMovement();
			}

			SetEnemyAIState(EEnemyAIState::Idle);
			TargetPlayer = nullptr;
		}
	}
}

void AEnemyCharacter::ApplyVisualSetup()
{
	GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -96.0f));
	GetMesh()->SetRelativeRotation(FRotator(0.0f, MeshYawOffset, 0.0f));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetHiddenInGame(false);
	GetMesh()->SetVisibility(true);
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	if (TSubclassOf<UAnimInstance> RifleAnimClass = GetEnemyRifleAnimClass())
	{
		GetMesh()->SetAnimInstanceClass(RifleAnimClass);
	}

	if (GunMesh)
	{
		GunMesh->SetHiddenInGame(true);
		GunMesh->SetVisibility(false);
		GunMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	if (RifleMesh)
	{
		RifleMesh->AttachToComponent(
			GetMesh(),
			FAttachmentTransformRules::SnapToTargetNotIncludingScale,
			EnemyWeaponSocketName
		);
		RifleMesh->SetRelativeLocation(FVector::ZeroVector);
		RifleMesh->SetRelativeRotation(EnemyRifleHandRotationOffset);
		RifleMesh->SetRelativeScale3D(FVector::OneVector);
		RifleMesh->SetHiddenInGame(false);
		RifleMesh->SetVisibility(true);
		RifleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	if (MuzzlePoint)
	{
		if (RifleMesh && RifleMesh->DoesSocketExist(EnemyMuzzleSocketName))
		{
			MuzzlePoint->AttachToComponent(
				RifleMesh,
				FAttachmentTransformRules::SnapToTargetNotIncludingScale,
				EnemyMuzzleSocketName
			);
			MuzzlePoint->SetRelativeLocation(FVector::ZeroVector);
			MuzzlePoint->SetRelativeRotation(FRotator::ZeroRotator);
		}
		else if (RifleMesh)
		{
			MuzzlePoint->AttachToComponent(RifleMesh, FAttachmentTransformRules::KeepRelativeTransform);
			const FVector MuzzleLocalLocation =
				DefaultMuzzleLocation.Size() > 120.0f ? FVector(85.0f, 0.0f, 4.0f) : DefaultMuzzleLocation;
			MuzzlePoint->SetRelativeLocation(MuzzleLocalLocation);
			MuzzlePoint->SetRelativeRotation(FRotator::ZeroRotator);
		}
	}

	TArray<UStaticMeshComponent*> StaticMeshComponents;
	GetComponents<UStaticMeshComponent>(StaticMeshComponents);

	for (UStaticMeshComponent* StaticMeshComponent : StaticMeshComponents)
	{
		if (!StaticMeshComponent || StaticMeshComponent == GunMesh)
		{
			continue;
		}

		if (StaticMeshComponent->GetName().Contains(TEXT("EnemyBody")))
		{
			StaticMeshComponent->SetHiddenInGame(true);
			StaticMeshComponent->SetVisibility(false);
			StaticMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
}

float AEnemyCharacter::TakeDamage(
	float DamageAmount,
	FDamageEvent const& DamageEvent,
	AController* EventInstigator,
	AActor* DamageCauser
)
{
	if (bIsDead)
	{
		return 0.0f;
	}

	const float ActualDamage = Super::TakeDamage(
		DamageAmount,
		DamageEvent,
		EventInstigator,
		DamageCauser
	);

	const float FinalDamage = ActualDamage > 0.0f ? ActualDamage : DamageAmount;
	const bool bWillDie = CurrentHealth - FinalDamage <= 0.0f;

	CurrentHealth = FMath::Clamp(CurrentHealth - FinalDamage, 0.0f, MaxHealth);

	if (!bWillDie && bShowHitFeedback && GetWorld())
	{
		DrawDebugSphere(
			GetWorld(),
			GetActorLocation() + FVector(0.0f, 0.0f, 90.0f),
			12.0f,
			8,
			FColor::Green,
			false,
			0.25f,
			0,
			1.8f
		);

		DrawDebugString(
			GetWorld(),
			GetActorLocation() + FVector(0.0f, 0.0f, 145.0f),
			FString::Printf(TEXT("命中 %.0f / HP %.0f"), FinalDamage, CurrentHealth),
			nullptr,
			FColor::Green,
			0.55f,
			true
		);
	}

	if (!bWillDie && GetWorld())
	{
		EnemyHitPauseEndTimes.Add(this, GetWorld()->GetTimeSeconds() + EnemyHitPauseDuration);

		if (AAIController* AIController = Cast<AAIController>(GetController()))
		{
			AIController->StopMovement();
		}

		GetCharacterMovement()->StopMovementImmediately();

		if (GetMesh())
		{
			GetMesh()->SetRelativeScale3D(FVector(EnemyHitPulseScale));
		}

		if (RifleMesh)
		{
			RifleMesh->SetRelativeScale3D(FVector(EnemyHitPulseScale));
		}

		FTimerHandle& PulseTimer = EnemyHitPulseTimers.FindOrAdd(this);
		GetWorld()->GetTimerManager().ClearTimer(PulseTimer);

		TWeakObjectPtr<AEnemyCharacter> WeakEnemy(this);
		GetWorld()->GetTimerManager().SetTimer(
			PulseTimer,
			[WeakEnemy]()
			{
				if (AEnemyCharacter* Enemy = WeakEnemy.Get())
				{
					TArray<USkeletalMeshComponent*> SkeletalMeshComponents;
					Enemy->GetComponents<USkeletalMeshComponent>(SkeletalMeshComponents);

					for (USkeletalMeshComponent* SkeletalMeshComponent : SkeletalMeshComponents)
					{
						if (SkeletalMeshComponent)
						{
							SkeletalMeshComponent->SetRelativeScale3D(FVector::OneVector);
						}
					}

					EnemyHitPulseTimers.Remove(Enemy);
				}
			},
			EnemyHitPulseDuration,
			false
		);

		PlayEnemyFeedbackAnimation(this, GetEnemyHitReactAnimation(), 1.25f);
	}

	if (CurrentHealth <= 0.0f)
	{
		Die(EventInstigator);
	}

	return FinalDamage;
}

void AEnemyCharacter::Die(AController* KillerController)
{
	if (bIsDead)
	{
		return;
	}

	bIsDead = true;
	EnemyLastJumpTimes.Remove(this);
	EnemyHitPauseEndTimes.Remove(this);

	if (UWorld* World = GetWorld())
	{
		if (FTimerHandle* PulseTimer = EnemyHitPulseTimers.Find(this))
		{
			World->GetTimerManager().ClearTimer(*PulseTimer);
			EnemyHitPulseTimers.Remove(this);
		}
	}

	if (GetMesh())
	{
		GetMesh()->SetRelativeScale3D(FVector::OneVector);
	}

	if (RifleMesh)
	{
		RifleMesh->SetRelativeScale3D(FVector::OneVector);
	}

	if (AAIController* AIController = Cast<AAIController>(GetController()))
	{
		AIController->StopMovement();
	}

	if (KillerController)
	{
		if (AShooterCharacter* Player = Cast<AShooterCharacter>(KillerController->GetPawn()))
		{
			Player->AddScore(KillScore);
		}
	}

	if (AShooterGameMode* GameMode = GetWorld()->GetAuthGameMode<AShooterGameMode>())
	{
		GameMode->HandleEnemyKilled(KillerController, KillScore);
	}

	PlayEnemySingleAnimation(this, GetEnemyDeathAnimation());

	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (HitBox)
	{
		HitBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	GetCharacterMovement()->StopMovementImmediately();
	SetActorEnableCollision(false);
	SetActorHiddenInGame(false);
	SetActorTickEnabled(true);

	if (UWorld* World = GetWorld())
	{
		FTimerHandle& HideTimer = EnemyDeathHideTimers.FindOrAdd(this);
		World->GetTimerManager().ClearTimer(HideTimer);

		TWeakObjectPtr<AEnemyCharacter> WeakEnemy(this);
		World->GetTimerManager().SetTimer(
			HideTimer,
			[WeakEnemy]()
			{
				if (AEnemyCharacter* Enemy = WeakEnemy.Get())
				{
					Enemy->SetActorHiddenInGame(true);
					Enemy->SetActorTickEnabled(false);

					EnemyDeathHideTimers.Remove(Enemy);
				}
			},
			EnemyDeathHideDelay,
			false
		);
	}
	else
	{
		SetActorHiddenInGame(true);
		SetActorTickEnabled(false);
	}
}

void AEnemyCharacter::ResetForNewRound()
{
	if (UWorld* World = GetWorld())
	{
		if (FTimerHandle* PulseTimer = EnemyHitPulseTimers.Find(this))
		{
			World->GetTimerManager().ClearTimer(*PulseTimer);
		}

		if (FTimerHandle* DeathHideTimer = EnemyDeathHideTimers.Find(this))
		{
			World->GetTimerManager().ClearTimer(*DeathHideTimer);
		}
	}

	EnemyHitPauseEndTimes.Remove(this);
	EnemyHitPulseTimers.Remove(this);
	EnemyDeathHideTimers.Remove(this);

	SetLifeSpan(0.0f);
	SetActorTransform(InitialTransform);

	bIsDead = false;
	AIState = EEnemyAIState::Idle;
	CurrentHealth = MaxHealth;
	LastFireTime = -100.0f;
	LastSeenPlayerTime = -100.0f;
	SearchStartTime = -100.0f;
	LastMoveRequestTime = -100.0f;
	LastStrafeTime = -100.0f;
	EnemyLastJumpTimes.Remove(this);
	TargetPlayer = UGameplayStatics::GetPlayerPawn(this, 0);
	FireInterval = EnemyFullAutoFireInterval;
	DamagePerShot = EnemyDamagePerShot;
	StopJumping();

	if (GetMesh())
	{
		GetMesh()->SetRelativeScale3D(FVector::OneVector);
	}

	if (RifleMesh)
	{
		RifleMesh->SetRelativeScale3D(FVector::OneVector);
	}

	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	SetActorTickEnabled(true);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	if (HitBox)
	{
		HitBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		HitBox->SetCollisionResponseToAllChannels(ECR_Ignore);
		HitBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}

	if (AAIController* AIController = Cast<AAIController>(GetController()))
	{
		AIController->StopMovement();
	}

	ApplyVisualSetup();
}
