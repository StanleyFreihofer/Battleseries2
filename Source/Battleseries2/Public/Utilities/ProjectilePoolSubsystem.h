#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Engine/StreamableManager.h"
#include "ProjectilePoolSubsystem.generated.h"

class AProjectile_Base;
class UNiagaraSystem;
struct FSimMunition_Runtime;

/**
* ROLES:
* 1. Updates and calculates "simulated"/non-object projectiles from creation to impact on tick
* 2. Handles pooling and lifetime of projectile objects
**/

USTRUCT(BlueprintType)
struct FProjectilePoolEntry
{
    GENERATED_BODY()

    // The actual pooled projectiles ACTORS
    UPROPERTY(EditAnywhere)
    TArray<TWeakObjectPtr<AProjectile_Base>> PooledProjectiles;
};

UCLASS(Blueprintable, BlueprintType)
class BATTLESERIES2_API UProjectilePoolSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:

    //map of projectile ID -> pool entry
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    TMap<FName, FProjectilePoolEntry> ProjectileObjectPools;

    //default pool size per projectile type
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 DefaultPoolSize = 100;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    TArray<FSimMunition_Runtime> SimulatedProjectiles;
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool Debug = false;

    //keeps each munition type's impact assets loaded for as long as this subsystem lives (one handle per SpawnPoolofMunition call)
    //access the assets through the data row's soft pointers (.Get()), not through these handles
    TArray<TSharedPtr<FStreamableHandle>> MunitionAssetHandles;

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    virtual void Tick(float DeltaTime);

    virtual TStatId GetStatId() const override;
  
    UFUNCTION(BlueprintCallable)
    void SpawnPoolofMunition(FName MunitionID, int32 PoolSize);

    //use this NOT TO FIRE OR MOUNT a projectile but to simply get/acquire it
    UFUNCTION()
    TWeakObjectPtr<AProjectile_Base> AcquireMunitionFromPool(FName MunitionID);

    UFUNCTION()
    void ReturnMunitionToPool(TWeakObjectPtr<AProjectile_Base> Projectile);

    UFUNCTION(BlueprintCallable)
    void AddNewSimProjectile(const FSimMunition_Runtime& NewProjectileSim);

    UFUNCTION(BlueprintCallable)
    void UpdateSimulatedProjectiles(float DeltaSeconds);
    UFUNCTION(BlueprintCallable)
    void HandleSimProjectileHit(FSimMunition_Runtime& SimProjectile, FHitResult& Hit, FVector NewLocation, int32 Index);

    //move to function library!!!!!!!!!!!!!!!!!!!!!!!!!
    UFUNCTION(BlueprintCallable)
    FVector CalculateDrop(FVector Velocity, float Gravity, float DeltaSeconds);

private:

};