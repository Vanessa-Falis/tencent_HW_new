// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "TimerManager.h"
#include "tencent_HW_newCharacter.h"
#include "ShooterWeaponHolder.h"
#include "ShooterCharacter.generated.h"

class AShooterWeapon;
class UInputAction;
class UInputComponent;
class UPawnNoiseEmitterComponent;
class UMaterialInterface;
class USoundBase;
class UAnimMontage;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FBulletCountUpdatedDelegate, int32, MagazineSize, int32, Bullets);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDamagedDelegate, float, LifePercent);

/**
 * A player controllable first person shooter character
 * Manages a weapon inventory through the IShooterWeaponHolder interface
 * Manages health and death
 *
 * Modified:
 * - Left mouse button uses camera line trace instead of visible projectile actor.
 * - Hit walls spawn bullet hole decals.
 * - R key reloads manually.
 * - Empty magazine can auto reload.
 * - Holding left mouse button supports automatic fire.
 * - Short bullet tracer is shown instead of a long debug laser.
 * - Fire sound / fire animation / reload animation are supported.
 * - Manual recoil is applied because the projectile weapon firing system is bypassed.
 */
UCLASS(abstract)
class TENCENT_HW_NEW_API AShooterCharacter : public Atencent_HW_newCharacter, public IShooterWeaponHolder
{
	GENERATED_BODY()

	/** AI Noise emitter component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	UPawnNoiseEmitterComponent* PawnNoiseEmitter;

protected:

	/** Fire weapon input action */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* FireAction;

	/** Reload weapon input action */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* ReloadAction;

	/** Switch weapon input action */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* SwitchWeaponAction;

	/** Optional aim input action. Right mouse button is also bound in C++ as a fallback. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* AimAction;

	/** Weapon given to this character automatically when the game starts */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapons")
	TSubclassOf<AShooterWeapon> DefaultWeaponClass;

	/** Name of the first person mesh weapon socket */
	UPROPERTY(EditAnywhere, Category = "Weapons")
	FName FirstPersonWeaponSocket = FName("HandGrip_R");

	/** First person weapon mesh offset after attaching to socket.
	 *  Use this to move the first person gun lower / higher on screen.
	 *  If the gun is too high, try lowering Z first.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapons")
	FVector FirstPersonWeaponMeshOffset = FVector(0.0f, 0.0f, -40.0f);

	/** Additional first person weapon offset while aiming down sights. Tune this in BP_ShooterCharacter. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapons|Aim")
	FVector AimWeaponMeshOffset = FVector(8.0f, -3.0f, 5.0f);

	/** Temporary first person weapon offset used during weapon switching. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapons|Switch")
	FVector WeaponSwitchDropOffset = FVector(-8.0f, 0.0f, -30.0f);

	/** Camera field of view while aiming down sights. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapons|Aim", meta = (ClampMin = 30.0f, ClampMax = 100.0f, Units = "Degrees"))
	float AimCameraFOV = 62.0f;

	/** First person mesh field of view while aiming down sights. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapons|Aim", meta = (ClampMin = 30.0f, ClampMax = 100.0f, Units = "Degrees"))
	float AimFirstPersonFOV = 58.0f;

	/** How quickly the camera and weapon move into / out of ADS. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapons|Aim", meta = (ClampMin = 1.0f, ClampMax = 30.0f))
	float AimInterpSpeed = 12.0f;

	/** Mouse sensitivity multiplier while aiming. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapons|Aim", meta = (ClampMin = 0.1f, ClampMax = 1.0f))
	float AimSensitivityScale = 0.55f;

	/** How long the simple C++ weapon switch animation takes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapons|Switch", meta = (ClampMin = 0.05f, ClampMax = 1.0f, Units = "s"))
	float WeaponSwitchDuration = 0.28f;

	/** Name of the third person mesh weapon socket */
	UPROPERTY(EditAnywhere, Category = "Weapons")
	FName ThirdPersonWeaponSocket = FName("HandGrip_R");

	/** Max distance to use for aim traces */
	UPROPERTY(EditAnywhere, Category = "Aim", meta = (ClampMin = 0, ClampMax = 100000, Units = "cm"))
	float MaxAimDistance = 10000.0f;

	/** Damage applied by each camera line trace shot */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Damage", meta = (ClampMin = 0, ClampMax = 1000))
	float HitscanDamage = 34.0f;

	/** Small sweep radius used to make enemy hit boxes easier to register */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Damage", meta = (ClampMin = 0, ClampMax = 200, Units = "cm"))
	float EnemyHitSweepRadius = 45.0f;

protected:

	/** Bullet hole decal material. Set this to M_BulletHole in BP_ShooterCharacter Class Defaults. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Decal")
	UMaterialInterface* BulletHoleDecal;

	/** Decal size. X is projection depth, Y/Z are decal width and height. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Decal")
	FVector BulletHoleDecalSize = FVector(6.0f, 18.0f, 18.0f);

	/** Bullet hole life span in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Decal")
	float BulletHoleLifeSpan = 20.0f;

protected:

	/** Whether to show a short bullet tracer when firing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Tracer")
	bool bShowBulletTracer = true;

	/** Tracer life time. Keep this very short or it will look like a laser. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Tracer", meta = (ClampMin = 0.01f, ClampMax = 1.0f, Units = "s"))
	float BulletTracerLifeTime = 0.06f;

	/** Tracer line thickness */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Tracer", meta = (ClampMin = 0.1f, ClampMax = 10.0f))
	float BulletTracerThickness = 1.2f;

	/** Tracer color */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Tracer")
	FLinearColor BulletTracerColor = FLinearColor(1.0f, 0.82f, 0.15f, 1.0f);

	/** Fake tracer start offset from camera forward direction */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Tracer")
	float TracerStartForwardOffset = 60.0f;

	/** Fake tracer start offset from camera right direction */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Tracer")
	float TracerStartRightOffset = 18.0f;

	/** Fake tracer start offset from camera up direction */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Tracer")
	float TracerStartUpOffset = -12.0f;

protected:

	/** Fire sound. A default sound is loaded in C++ constructor. You can override it in Blueprint. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Effects")
	USoundBase* FireSound;

	/** Fire animation montage. Optional. Set it in BP_ShooterCharacter Class Defaults. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Effects")
	UAnimMontage* FireAnimation;

	/** Reload animation montage. Optional. Set it in BP_ShooterCharacter Class Defaults. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Effects")
	UAnimMontage* ReloadAnimation;

protected:

	/** Fire interval for automatic fire. Smaller value means faster firing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Fire", meta = (ClampMin = 0.02f, ClampMax = 2.0f, Units = "s"))
	float FireInterval = 0.12f;

	/** Whether the player is currently holding the fire button. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon|Fire")
	bool bWantsToFire = false;

	/** Timer for automatic fire. */
	FTimerHandle AutoFireTimer;

protected:

	/** Pitch recoil applied on every shot. If the camera moves downward, change this value to positive. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Recoil")
	float FireRecoilPitch = -1.2f;

	/** Random yaw recoil range applied on every shot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Recoil")
	float FireRecoilYawRange = 0.25f;

protected:

	/** Magazine size. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Ammo")
	int32 MagazineSize = 30;

	/** Current ammo in magazine. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, ReplicatedUsing = OnRep_Ammo, Category = "Weapon|Ammo")
	int32 CurrentAmmoInMagazine = 30;

	/** Reserve ammo. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, ReplicatedUsing = OnRep_Ammo, Category = "Weapon|Ammo")
	int32 ReserveAmmo = 90;

	/** Reload time in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Ammo")
	float ReloadTime = 1.5f;

	/** Auto reload when magazine is empty and reserve ammo is available. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon|Ammo")
	bool bAutoReloadWhenEmpty = true;

	/** Is currently reloading. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Ammo, Category = "Weapon|Ammo")
	bool bIsReloading = false;

	/** Reload timer. */
	FTimerHandle ReloadTimer;

protected:

	/** Max HP this character can have */
	UPROPERTY(EditAnywhere, Category = "Health")
	float MaxHP = 500.0f;

	/** Current HP remaining to this character */
	UPROPERTY(ReplicatedUsing = OnRep_Health)
	float CurrentHP = 0.0f;

	/** Team ID for this character */
	UPROPERTY(EditAnywhere, Category = "Team")
	uint8 TeamByte = 0;

	/** Actor tag to grant this character when it dies */
	UPROPERTY(EditAnywhere, Category = "Team")
	FName DeathTag = FName("Dead");

	/** List of weapons picked up by the character */
	TArray<AShooterWeapon*> OwnedWeapons;

	/** Weapon currently equipped and ready to shoot with */
	UPROPERTY(ReplicatedUsing = OnRep_CurrentWeapon)
	TObjectPtr<AShooterWeapon> CurrentWeapon;

	UPROPERTY()
	TObjectPtr<AShooterWeapon> PendingWeapon;

	float AimAlpha = 0.0f;
	float DefaultCameraFOV = 90.0f;
	float DefaultFirstPersonFOV = 70.0f;
	float WeaponSwitchElapsed = 0.0f;
	bool bWantsToAim = false;
	bool bIsSwitchingWeapon = false;
	bool bWeaponSwitchSwapped = false;

	UPROPERTY(EditAnywhere, Category = "Destruction", meta = (ClampMin = 0, ClampMax = 10, Units = "s"))
	float RespawnTime = 5.0f;

	FTimerHandle RespawnTimer;
	FTransform InitialTransform;

public:

	/** Bullet count updated delegate */
	FBulletCountUpdatedDelegate OnBulletCountUpdated;

	/** Damaged delegate */
	FDamagedDelegate OnDamaged;

public:

	/** Constructor */
	AShooterCharacter();

protected:

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Update first person weapon feel */
	virtual void Tick(float DeltaSeconds) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Gameplay cleanup */
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

	/** Set up input action bindings */
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;

public:

	/** Handle incoming damage */
	virtual float TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

public:

	/** Handles aim inputs from either controls or UI interfaces */
	virtual void DoAim(float Yaw, float Pitch) override;

	/** Handles move inputs from either controls or UI interfaces */
	virtual void DoMove(float Right, float Forward) override;

	/** Handles jump start inputs from either controls or UI interfaces */
	virtual void DoJumpStart() override;

	/** Handles jump end inputs from either controls or UI interfaces */
	virtual void DoJumpEnd() override;

	/** Handles start firing input */
	UFUNCTION(BlueprintCallable, Category = "Input")
	void DoStartFiring();

	/** Handles stop firing input */
	UFUNCTION(BlueprintCallable, Category = "Input")
	void DoStopFiring();

	/** Handles reload input */
	UFUNCTION(BlueprintCallable, Category = "Input")
	void DoReload();

	/** Handles switch weapon input */
	UFUNCTION(BlueprintCallable, Category = "Input")
	void DoSwitchWeapon();

	/** Handles aim input start */
	UFUNCTION(BlueprintCallable, Category = "Input")
	void DoStartAiming();

	/** Handles aim input end */
	UFUNCTION(BlueprintCallable, Category = "Input")
	void DoStopAiming();

	UFUNCTION(Server, Reliable)
	void ServerStartFiring();

	UFUNCTION(Server, Reliable)
	void ServerStopFiring();

	UFUNCTION(Server, Reliable)
	void ServerReload();

	UFUNCTION(Server, Reliable)
	void ServerSwitchWeapon();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastFireEffects(FVector TracerStart, FVector TracerEnd, bool bDrawTracer);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastPlayDeathEffects();

	UFUNCTION(NetMulticast, Reliable)
	void MulticastResetRoundVisuals();

public:

	//~Begin IShooterWeaponHolder interface

	/** Attaches a weapon's meshes to the owner */
	virtual void AttachWeaponMeshes(AShooterWeapon* Weapon) override;

	/** Plays the firing montage for the weapon */
	virtual void PlayFiringMontage(UAnimMontage* Montage) override;

	/** Applies weapon recoil to the owner */
	virtual void AddWeaponRecoil(float Recoil) override;

	/** Updates the weapon's HUD with the current ammo count */
	virtual void UpdateWeaponHUD(int32 CurrentAmmo, int32 MagazineSize) override;

	/** Calculates and returns the aim location for the weapon */
	virtual FVector GetWeaponTargetLocation() override;

	/** Gives a weapon of this class to the owner */
	virtual void AddWeaponClass(const TSubclassOf<AShooterWeapon>& WeaponClass) override;

	/** Activates the passed weapon */
	virtual void OnWeaponActivated(AShooterWeapon* Weapon) override;

	/** Deactivates the passed weapon */
	virtual void OnWeaponDeactivated(AShooterWeapon* Weapon) override;

	/** Notifies the owner that the weapon cooldown has expired and it's ready to shoot again */
	virtual void OnSemiWeaponRefire() override;

	//~End IShooterWeaponHolder interface

protected:

	/** Fire one hitscan shot and spawn a bullet hole decal if a surface is hit */
	void FireHitscanShot();

	/** Called when reload timer finishes */
	void FinishReload();

	/** Returns true if the character already owns a weapon of the given class */
	AShooterWeapon* FindWeaponOfType(TSubclassOf<AShooterWeapon> WeaponClass) const;

	/** Called when this character's HP is depleted */
	void Die(AController* KillerController);

	/** Called to allow Blueprint code to react to this character's death */
	UFUNCTION(BlueprintImplementableEvent, Category = "Shooter", meta = (DisplayName = "On Death"))
	void BP_OnDeath();

	UFUNCTION()
	void OnRep_Health();

	UFUNCTION()
	void OnRep_Ammo();

	UFUNCTION()
	void OnRep_CurrentWeapon();

	UFUNCTION()
	void OnRep_CurrentScore();

	/** Applies ADS / switch offsets to the active first person weapon and camera. */
	void UpdateFirstPersonWeaponVisuals(float DeltaSeconds);

	/** Keeps first-person-only meshes and animation blueprints active only for the owning local player. */
	void UpdateFirstPersonComponentVisibility();

	/** Called from the respawn timer to destroy this character and force the PC to respawn */
	void OnRespawn();

public:

	/** Returns true if the character is dead */
	bool IsDead() const;

	UFUNCTION(BlueprintPure, Category = "Health")
	float GetLifePercent() const { return FMath::Clamp(CurrentHP / FMath::Max(MaxHP, KINDA_SMALL_NUMBER), 0.0f, 1.0f); }

	/** Returns current ammo in magazine */
	UFUNCTION(BlueprintCallable, Category = "Weapon|Ammo")
	int32 GetCurrentAmmoInMagazine() const { return CurrentAmmoInMagazine; }

	/** Returns reserve ammo */
	UFUNCTION(BlueprintCallable, Category = "Weapon|Ammo")
	int32 GetReserveAmmo() const { return ReserveAmmo; }

	/** Returns whether character is reloading */
	UFUNCTION(BlueprintCallable, Category = "Weapon|Ammo")
	bool IsReloading() const { return bIsReloading; }

public:
	// 当前比分
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_CurrentScore, Category = "战斗")
	int32 CurrentScore = 0;

	// 增加分数并更新UI
	UFUNCTION(BlueprintCallable, Category = "战斗")
	void AddScore(int32 Score);

	void ResetForNewRound();
};
