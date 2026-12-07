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

void UProjectilePoolSubsystem::SpawnPoolofProjectile(FName MunitionID, int32 PoolSize)
{
	FProjectilePoolEntry PoolEntry;

	const FProjectileData* ProjectileData = UBS2FunctionLibrary::GetDataSubsystem(this)->GetProjectileDataRow(MunitionID);
	
	if (ProjectileData->MunitionType == EMunitionType::SimProjectile)
	{
		return;
	}

	for (int32 i = 0; i < PoolSize; i++)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ProjectilePoolSubsystem::Initialize] Projectile ID = %s"), *MunitionID.ToString());

		AProjectile_Base* NewProjectile = GetWorld()->SpawnActor<AProjectile_Base>(AProjectile_Base::StaticClass());
		UE_LOG(LogTemp, Warning, TEXT("[ProjectilePoolSubsystem::Initialize] Projectile ActorName: %s"), *NewProjectile->GetName());
		NewProjectile->SetProjectileAndInit(MunitionID, false);
		NewProjectile->SetActorHiddenInGame(true);
		NewProjectile->SetActorEnableCollision(false);
		//Projectile->GetRootComponent()->SetActive(false);
		PoolEntry.PooledProjectiles.Add(NewProjectile);
		//Projectile->RuntimeContext = nullptr; // Clear runtime context
	}
	ProjectileObjectPools.Add(MunitionID, PoolEntry);
}

TWeakObjectPtr<AProjectile_Base> UProjectilePoolSubsystem::AcquireProjectileFromPool(FName MunitionID)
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

 	NewProjectile->SetActorHiddenInGame(false);
	NewProjectile->SetActorEnableCollision(true);
	NewProjectile->SetActorTickEnabled(true);
	NewProjectile->ProjectileMovementComponent->SetComponentTickEnabled(true);
	return NewProjectile; 
}

void UProjectilePoolSubsystem::ReturnProjectileToPool(TWeakObjectPtr<AProjectile_Base> Projectile)
{
	//attach or Detach based on runtime context
	if (Projectile->ProjectileState.PreFlightContext.AttachedComponent || Projectile->GetParentComponent() != nullptr)
	{   
		UE_LOG(LogTemp, Warning, TEXT("[ProjectilePoolSubsystem::ReturnProjectileToPool] DetachFromActor"));
		Projectile->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	}

	Projectile->SetActorHiddenInGame(true);
	Projectile->SetActorEnableCollision(false);
	Projectile->SetActorTickEnabled(false);
	Projectile->ProjectileMovementComponent->SetComponentTickEnabled(false);
	Projectile->ProjectileMeshComponent->SetCollisionResponseToAllChannels(ECR_Ignore);
	Projectile->ProjectileMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	FName& MunitionID = Projectile->ProjectileState.BaseProjectileState.MunitionID;
	ProjectileObjectPools.FindOrAdd(MunitionID).PooledProjectiles.Add(Projectile);

	Projectile->SetActorLocation(FVector::ZeroVector);
}

void UProjectilePoolSubsystem::AddNewSimProjectile(const FSimProjectile_Runtime& NewProjectileSim)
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
		FSimProjectile_Runtime& Sim = SimulatedProjectiles[i];

		NewVelocity = CalculateDrop(Sim.CurrentVelocity, Sim.GravityScale, DeltaSeconds);
		NewLocation = Sim.CurrentLocation + (NewVelocity * DeltaSeconds);

		bool bDidHit = GetWorld()->LineTraceSingleByChannel(OutHit, Sim.CurrentLocation, NewLocation, ECC_GameTraceChannel1, Params);

		// 2. Only update the struct if we AREN'T about to delete it
		if (!bDidHit)
		{
			Sim.CurrentLocation = NewLocation;
			Sim.CurrentVelocity = NewVelocity;

			if (Sim.ProjectileMesh.IsValid())
			{
				Sim.ProjectileMesh->SetActorLocation(NewLocation);
			}
			DrawDebugLine(GetWorld(), Sim.CurrentLocation, NewLocation, FColor::Red, true, 30.f, 0, 1.f);
		}
		else
		{
			HandleSimProjectileHit(Sim, OutHit, NewLocation, i);
		}
	}
}

void UProjectilePoolSubsystem::HandleSimProjectileHit(FSimProjectile_Runtime& SimProjectile, FHitResult Hit, FVector NewLocation, int32 index)
{
	DrawDebugLine(GetWorld(), SimProjectile.CurrentLocation, NewLocation, FColor::Yellow, false, 30.f, 0, 1.f);
	
	if (Hit.GetActor() != nullptr)
	{
		for (AActor* IgnoredActor : SimProjectile.BaseProjectileState.IgnoredActors)
		{
			if (Hit.GetActor() == IgnoredActor)
			{
				//does projectile keep moving or go through hit object?
				return;
			}
		}
	}

	UBS2FunctionLibrary::HandleApplyMunitionDamage(GetWorld(), SimProjectile.BaseProjectileState, SimProjectile.CurrentLocation, Hit);
	
	UE_LOG(LogTemp, Warning, TEXT("Projectile Hit: %s"), *SimProjectile.BaseProjectileState.MunitionID.ToString());
	
	TSoftObjectPtr<UNiagaraSystem> ImpactVFX = UBS2FunctionLibrary::GetDataSubsystem(this)->GetProjectileDataRow(SimProjectile.BaseProjectileState.MunitionID)->MunitionVisualData.ImpactVFX;
	if (!ImpactVFX.IsNull())
	{
		ImpactVFX.LoadSynchronous();
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), ImpactVFX.Get(), Hit.ImpactPoint, Hit.ImpactNormal.Rotation());
	}
	
	SimulatedProjectiles.RemoveAt(index);
}

FVector UProjectilePoolSubsystem::CalculateDrop(FVector Velocity, float Gravity, float DeltaSeconds)
{
	FVector NewVelocity;
	NewVelocity = FVector(Velocity.X, Velocity.Y, Gravity * DeltaSeconds + Velocity.Z);
	return NewVelocity;
}
