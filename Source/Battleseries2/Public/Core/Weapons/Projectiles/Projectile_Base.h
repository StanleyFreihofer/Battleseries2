#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Components/PointLightComponent.h"
#include "Data/Items/Weapons/ProjectileTypes.h"
#include "Projectile_Base.generated.h"

struct FMunitionData;
struct FMunitionProjectile_Runtime;

UCLASS()
class BATTLESERIES2_API AProjectile_Base : public APawn
{
	GENERATED_BODY()

public:
	AProjectile_Base();
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Components")
	UStaticMeshComponent* MunitionMeshComponent;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Components")
	UPointLightComponent* PointLightComponent;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Components")
	UNiagaraComponent* NiagaraComponent;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Components")
	UProjectileMovementComponent* ProjectileMovementComponent;


	const FMunitionData* MunitionData;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	FMunitionProjectile_Runtime MunitionState;
	
	//actor projectile runtime stuff
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	FHitResult StuckHit = FHitResult();
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	TObjectPtr<UNiagaraSystem> ImpactVFX = nullptr;


	UFUNCTION(BlueprintCallable)
	void SetMunitionAndInit(FName InputProjectileID, bool ActivateImmediately);

	UFUNCTION(BlueprintCallable)
	void Init_MunitionData();

	UFUNCTION(BlueprintCallable)
	void Init_Munition();

	UFUNCTION(BlueprintCallable)
	void Init_MunitionMesh(UStaticMesh* LoadedProjectileMesh);
	UFUNCTION(BlueprintCallable)
	void Init_RocketExhaustVFX();

	UFUNCTION(BlueprintCallable)
	void SetPreflightContext(UPrimitiveComponent* AttachComponent, FName AttachSocket);
	UFUNCTION(BlueprintCallable)
	void EjectFromPylon();
	UFUNCTION(BlueprintCallable)
	void FireMunition(FVector AimDirection);
	UFUNCTION(BlueprintCallable)
	void StartFlightPlan();
	// Collision has two states: NoCollision (pooled/racked) or the QueryOnly "Munition" profile (live).
	// Munitions are never physics bodies, so they can't push simulating vehicles.
	UFUNCTION(BlueprintCallable)
	void SetMunitionCollision(bool bLive);
	// Sets owner/instigator once and makes this munition's sweep ignore the firer,
	// its attached actors, and the actor it's attached to (e.g. the vehicle a soldier sits in).
	UFUNCTION(BlueprintCallable)
	void SetFirer(AActor* Firer, const TArray<AActor*>& ExtraIgnores);
	UFUNCTION(BlueprintCallable)
	void ClearFirer();
	UFUNCTION(BlueprintCallable)
	void UpdateFlightPlan(int32 FlightStageIndex);
	UFUNCTION(BlueprintCallable)
	void HandleFlightStageTransition(const FMunitionFlightStage& FlightStage);
	UFUNCTION(BlueprintCallable)
	void AdvanceFlightStage();
	UFUNCTION(BlueprintCallable)
	void HandleTransition_LimitedRange();
	UFUNCTION(BlueprintCallable)
	void HandleTransition_RangeToTarget();
	UFUNCTION(BlueprintCallable)
	void HandleTransition_Proximity2D();
	UFUNCTION(BlueprintCallable)
	FVector CalculateHomingToPoint(FVector TargetPoint);
	UFUNCTION(BlueprintCallable)
	void UpdateHomingPoint(FVector HomingPoint);
	UFUNCTION(BlueprintCallable)
	void UpdateManualHoming(FVector TargetPoint);
	UFUNCTION(BlueprintCallable)
	void UpdateManualHoming_GPS();
	UFUNCTION(BlueprintCallable)
	void StartGPSGuidance();
	UFUNCTION(BlueprintCallable)
	void Detonate(AActor* OtherActor, const FHitResult& Hit);
	UFUNCTION(BlueprintCallable)
	void RemoteDetonate();
	UFUNCTION()
	void OnHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);
	
	UFUNCTION(BlueprintCallable, BlueprintPure)
	const FMunitionFlightStage& GetCurrentFlightStage();


protected:


	FTimerHandle StageTimerHandle;
	FTimerHandle ManualGuidanceTimerHandle;

};

