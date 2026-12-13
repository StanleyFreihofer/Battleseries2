#include "Utilities/ProjectilePoolSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraSystem.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Utilities/BS2FunctionLibrary.h"
#include "Utilities/DataManagerSubsystem.h"
#include "Core/Weapons/Projectiles/Projectile_Base.h"
#include "Data/Items/Weapons/Data_Projectile.h"

void UProjectilePoolSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	//
	//THIS FUNCTION HAPPENS TOO EARLY TO SPAWN PROJECTILES HERE
}

void UProjectilePoolSubsystem::Tick(float DeltaTime)
{
	UpdateSimulatedProjectiles(DeltaTime);
}

TStatId UProjectilePoolSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UProjectilePoolSubsystem, STATGROUP_Tickables);
}

#pragma region ObjectMunitionPool

void UProjectilePoolSubsystem::SpawnPoolofMunition(FName MunitionID, int32 PoolSize)
{
	FProjectilePoolEntry PoolEntry;

	const FMunitionData* ProjectileData = UBS2FunctionLibrary::GetDataSubsystem(this)->GetMunitionDataRow(MunitionID);

	//Preload Munition assets
	//preload this munition's impact assets (before the sim early-return so sim munitions get them too)
	//1. gather the paths
	TArray<FSoftObjectPath> AssetsToLoad = UBS2FunctionLibrary::GatherPaths(ProjectileData->MunitionVisualData.ImpactVFX);
	//2. request the load and KEEP the handle, holding the handle is what stops GC from unloading them
	if (!AssetsToLoad.IsEmpty())
	{
		MunitionAssetHandles.Add(UBS2FunctionLibrary::GetStreamableManager(this)->RequestAsyncLoad(AssetsToLoad));
	}
	//3. at use time: ProjectileData->MunitionVisualData.ImpactVFX.Get()

	if (ProjectileData->MunitionType == EMunitionType::SimProjectile)
	{
		return;
	}

	for (int32 i = 0; i < PoolSize; i++)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ProjectilePoolSubsystem::Initialize] Projectile ID = %s"), *MunitionID.ToString());

		AProjectile_Base* NewProjectile = GetWorld()->SpawnActor<AProjectile_Base>(AProjectile_Base::StaticClass());
		UE_LOG(LogTemp, Warning, TEXT("[ProjectilePoolSubsystem::Initialize] Projectile ActorName: %s"), *NewProjectile->GetName());
		NewProjectile->SetMunitionAndInit(MunitionID, false);
		NewProjectile->SetActorHiddenInGame(true);
		//Projectile->GetRootComponent()->SetActive(false);
		PoolEntry.PooledProjectiles.Add(NewProjectile);
		//Projectile->RuntimeContext = nullptr; // Clear runtime context
	}
	ProjectileObjectPools.Add(MunitionID, PoolEntry);
}

TWeakObjectPtr<AProjectile_Base> UProjectilePoolSubsystem::AcquireMunitionFromPool(FName MunitionID)
{
	if (!ProjectileObjectPools.Contains(MunitionID))
	{
		UE_LOG(LogTemp, Error, TEXT("[ProjectilePoolSubsystem::AcquireProjectileFromPool] Invalid ProjectileID: %s"), *MunitionID.ToString());
		return nullptr;
	}

	FProjectilePoolEntry& Pool = ProjectileObjectPools[MunitionID];
	TWeakObjectPtr<AProjectile_Base> NewProjectile = nullptr;

	if (Pool.PooledProjectiles.Num() > 0)
	{
		NewProjectile = Pool.PooledProjectiles[0];
		Pool.PooledProjectiles.RemoveAt(0);
	}

	if (!NewProjectile.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("[ProjectilePoolSubsystem::AcquireProjectileFromPool] Pool empty for: %s"), *MunitionID.ToString());
		return nullptr;
	}

	NewProjectile->SetActorHiddenInGame(false);
	NewProjectile->SetActorTickEnabled(true);
	NewProjectile->ProjectileMovementComponent->SetComponentTickEnabled(true);
	return NewProjectile; 
}

void UProjectilePoolSubsystem::ReturnMunitionToPool(TWeakObjectPtr<AProjectile_Base> Projectile)
{
	//attach or Detach based on runtime context
	if (Projectile->MunitionState.PreFlightContext.AttachedComponent || Projectile->GetParentComponent() != nullptr)
	{   
		UE_LOG(LogTemp, Warning, TEXT("[ProjectilePoolSubsystem::ReturnProjectileToPool] DetachFromActor"));
		Projectile->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	}

	Projectile->StuckHit = FHitResult();
	Projectile->SetActorHiddenInGame(true);
	Projectile->SetActorTickEnabled(false);
	Projectile->ProjectileMovementComponent->SetComponentTickEnabled(false);
	Projectile->ClearFirer();
	Projectile->SetMunitionCollision(false);

	FName& MunitionID = Projectile->MunitionState.BaseMunitionState.MunitionID;
	ProjectileObjectPools.FindOrAdd(MunitionID).PooledProjectiles.Add(Projectile);

	Projectile->SetActorLocation(FVector::ZeroVector);
}

#pragma endregion

#pragma region SimMunitions

void UProjectilePoolSubsystem::AddNewSimProjectile(const FSimMunition_Runtime& NewProjectileSim)
{
	SimulatedProjectiles.Add(NewProjectileSim);
}

void UProjectilePoolSubsystem::UpdateSimulatedProjectiles(float DeltaSeconds)
{
	FVector NewLocation;
	FVector NewVelocity;
	FCollisionQueryParams Params;
	FHitResult OutHit;
	Params.bTraceComplex = true;

	for (int32 i = SimulatedProjectiles.Num() - 1; i >= 0; i--)
	{
		FSimMunition_Runtime& Sim = SimulatedProjectiles[i];

		NewVelocity = CalculateDrop(Sim.CurrentVelocity, Sim.GravityScale, DeltaSeconds);
		NewLocation = Sim.CurrentLocation + (NewVelocity * DeltaSeconds);

		FCollisionQueryParams SimParams = Params;
		SimParams.AddIgnoredActors(Sim.BaseMunitionState.IgnoredActors);
		bool bDidHit = GetWorld()->LineTraceSingleByChannel(OutHit, Sim.CurrentLocation, NewLocation, ECC_GameTraceChannel1, SimParams);

		// 2. Only update the struct if we AREN'T about to delete it
		if (!bDidHit)
		{
			Sim.CurrentLocation = NewLocation;
			Sim.CurrentVelocity = NewVelocity;

			if (Sim.MunitionMesh.IsValid())
			{
				Sim.MunitionMesh->SetActorLocation(NewLocation);
			}
			DrawDebugLine(GetWorld(), Sim.CurrentLocation, NewLocation, FColor::Red, true, 30.f, 0, 1.f);
		}
		else
		{
			HandleSimProjectileHit(Sim, OutHit, NewLocation, i);
		}
	}
}

void UProjectilePoolSubsystem::HandleSimProjectileHit(FSimMunition_Runtime& SimProjectile, FHitResult Hit, FVector NewLocation, int32 index)
{
	DrawDebugLine(GetWorld(), SimProjectile.CurrentLocation, NewLocation, FColor::Yellow, false, 30.f, 0, 1.f);
	
	if (Hit.GetActor() != nullptr)
	{
		for (AActor* IgnoredActor : SimProjectile.BaseMunitionState.IgnoredActors)
		{
			if (Hit.GetActor() == IgnoredActor)
			{
				//does projectile keep moving or go through hit object?
				return;
			}
		}
	}

	UBS2FunctionLibrary::HandleApplyMunitionDamage(GetWorld(), SimProjectile.BaseMunitionState, SimProjectile.CurrentLocation, Hit);
	
	UE_LOG(LogTemp, Warning, TEXT("Projectile Hit: %s"), *SimProjectile.BaseMunitionState.MunitionID.ToString());
	
	//already loaded by SpawnPoolofMunition's handle, .Get() just finds it in memory (null if it isn't loaded yet)
	if (const FMunitionData* MunitionRow = UBS2FunctionLibrary::GetDataSubsystem(this)->GetMunitionDataRow(SimProjectile.BaseMunitionState.MunitionID))
	{
		if (UNiagaraSystem* ImpactVFX = MunitionRow->MunitionVisualData.ImpactVFX.Get())
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), ImpactVFX, Hit.ImpactPoint, Hit.ImpactNormal.Rotation());
		}
	}
	
	SimulatedProjectiles.RemoveAt(index);
}

#pragma endregion

FVector UProjectilePoolSubsystem::CalculateDrop(FVector Velocity, float Gravity, float DeltaSeconds)
{
	//move to function library
	FVector NewVelocity;
	NewVelocity = FVector(Velocity.X, Velocity.Y, Gravity * DeltaSeconds + Velocity.Z);
	return NewVelocity;
}
