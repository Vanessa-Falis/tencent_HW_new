#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "EnemyCharacter.generated.h"

UENUM(BlueprintType)
enum class EEnemyAIState : uint8
{
	Idle,
	Chasing,
	Attacking,
	Searching,
	Returning
};

class USceneComponent;
class USoundBase;
class UAnimMontage;
class UBoxComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;

UCLASS()
class TENCENT_HW_NEW_API AEnemyCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AEnemyCharacter();

	virtual void Tick(float DeltaTime) override;

	virtual float TakeDamage(
		float DamageAmount,
		struct FDamageEvent const& DamageEvent,
		class AController* EventInstigator,
		AActor* DamageCauser
	) override;

protected:
	virtual void BeginPlay() override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy|Combat")
	UBoxComponent* HitBox;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy|Visual")
	UStaticMeshComponent* GunMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy|Visual")
	USkeletalMeshComponent* RifleMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy")
	USceneComponent* MuzzlePoint;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Health")
	float MaxHealth = 100.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy|Health")
	float CurrentHealth = 100.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy|Health")
	bool bIsDead = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy|AI")
	EEnemyAIState AIState = EEnemyAIState::Idle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|AI")
	float DetectRange = 3000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|AI")
	float StopDistance = 900.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|AI")
	float FacingYawOffset = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|AI")
	float LoseTargetDelay = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|AI")
	float SearchDuration = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|AI")
	float ReturnToSpawnDistance = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|AI")
	float RepathInterval = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|AI")
	float AttackStrafeInterval = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|AI")
	float AttackStrafeDistance = 260.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Visual")
	float MeshYawOffset = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Combat")
	float FireRange = 1200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Combat")
	float FireInterval = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Combat")
	float DamagePerShot = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Combat")
	int32 KillScore = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Combat")
	bool bShowDebugTrace = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Combat")
	float DebugTraceDuration = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Visual")
	float BodyVisualYawOffset = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Visual")
	FVector DefaultGunLocation = FVector(70.0f, 24.0f, 72.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Visual")
	FRotator DefaultGunRotation = FRotator(0.0f, -90.0f, 0.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Visual")
	FVector DefaultGunScale = FVector(1.0f, 1.0f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Visual")
	FVector DefaultMuzzleLocation = FVector(85.0f, 0.0f, 4.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|Debug")
	bool bShowHitFeedback = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|FX")
	USoundBase* FireSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy|FX")
	UAnimMontage* FireMontage;

private:
	float LastFireTime = -100.0f;
	float LastSeenPlayerTime = -100.0f;
	float SearchStartTime = -100.0f;
	float LastMoveRequestTime = -100.0f;
	float LastStrafeTime = -100.0f;
	FTransform InitialTransform;
	FVector SpawnLocation = FVector::ZeroVector;
	FVector LastKnownPlayerLocation = FVector::ZeroVector;

	UPROPERTY()
	AActor* TargetPlayer;

private:
	void UpdateEnemyAI();
	void SetEnemyAIState(EEnemyAIState NewState);
	void UpdateChasing(float DistanceToPlayer);
	void UpdateAttacking(float DistanceToPlayer);
	void UpdateSearching();
	void UpdateReturning();
	void RequestMoveToActor(float AcceptanceRadius);
	void RequestMoveToLocation(const FVector& Location, float AcceptanceRadius);
	void FaceToPlayer();
	bool HasClearShotToPlayer() const;
	bool IsObstacleAhead() const;
	void TrySmartJump();
	void FireAtPlayer();
	void ApplyVisualSetup();
	void Die(AController* KillerController);

public:
	void ResetForNewRound();
};
