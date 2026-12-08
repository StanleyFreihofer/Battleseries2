#include "Core/Weapons/Projectiles/Projectile_Base.h"
#include "Data/Items/Weapons/Data_Projectile.h"
#include "Utilities/DataManagerSubsystem.h"
#include "Utilities/GameInstance_Base.h"
#include "Utilities/ProjectilePoolSubsystem.h"
#include "Utilities/BS2FunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"

AProjectile_Base::AProjectile_Base()
{
	MunitionMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ProjectileMeshComponent"));
	ProjectileMovementComponent = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovementComponent"));
	PointLightComponent = CreateDefaultSubobject<UPointLightComponent>(TEXT("PointLight"));
	NiagaraComponent = CreateDefaultSubobject<UNiagaraComponent>(TEXT("RocketExhaustComponent"));
	NiagaraComponent->SetupAttachment(MunitionMeshComponent);
	ProjectileMovementComponent->SetAutoActivate(false);				//<---should this really be in the constructor????
	NiagaraComponent->SetAutoActivate(false);
	RootComponent = MunitionMeshComponent;
	MunitionMeshComponent->SetNotifyRigidBodyCollision(true);
	ProjectileMovementComponent->bRotationFollowsVelocity = true;
	ProjectileMovementComponent->bInitialVelocityInLocalSpace = true;
	//MunitionMeshComponent->SetCollisionResponseToAllChannels(ECR_Ignore);
	//MunitionMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);

}

void AProjectile_Base::BeginPlay()
{
	Super::BeginPlay();
}

void AProjectile_Base::SetMunitionAndInit(FName InputProjectileID, bool ActivateImmediately)
{
	ProjectileState.BaseMunitionState.MunitionID = InputProjectileID;
	Init_MunitionData();
}

void AProjectile_Base::Init_MunitionData()
{
	const FMunitionData* ProjectileRow = UBS2FunctionLibrary::GetDataSubsystem(this)->GetMunitionDataRow(ProjectileState.BaseMunitionState.MunitionID);
	ProjectileData = ProjectileRow;

	TArray<FSoftObjectPath> AssetsToLoad;
	AssetsToLoad.Add(ProjectileData->MunitionVisualData.MunitionMesh.ToSoftObjectPath());
	AssetsToLoad.Add(ProjectileData->MunitionVisualData.RocketExhaust.ToSoftObjectPath());

	FStreamableManager* StreamableManager = Cast<UGameInstance_Base>(UGameplayStatics::GetGameInstance(this))->GetStreamableManager();
	StreamableManager->RequestAsyncLoad(AssetsToLoad, FStreamableDelegate::CreateUObject(this, &AProjectile_Base::Init_Projectile));
}

void AProjectile_Base::Init_Projectile()
{
	Init_MunitionMesh(ProjectileData->MunitionVisualData.MunitionMesh.Get());
	Init_RocketExhaustVFX();
	//Init_ProjectileFlightData();
}

void AProjectile_Base::Init_MunitionMesh(UStaticMesh* LoadedProjectileMesh)
{
	MunitionMeshComponent->SetStaticMesh(LoadedProjectileMesh);
	MunitionMeshComponent->SetSimulatePhysics(false);				//how are we handling physics sims for projectiles in general? (prototype in bp i guess)

}

void AProjectile_Base::Init_RocketExhaustVFX()
{
	UNiagaraSystem* ExhaustAsset = ProjectileData->MunitionVisualData.RocketExhaust.Get();
	if (ExhaustAsset != nullptr)
	{
		NiagaraComponent->SetAsset(ExhaustAsset);
		NiagaraComponent->SetRelativeLocation(ProjectileData->MunitionVisualData.ExhaustLocationOffset);
	}
}

void AProjectile_Base::SetPreflightContext(UPrimitiveComponent* AttachComponent, FName AttachSocket)
{
	if (!AttachComponent)
	{
		ProjectileState.PreFlightContext.AttachedComponent = nullptr;
		ProjectileState.PreFlightContext.AttachSocket = NAME_None;
		return;
	}

	ProjectileState.PreFlightContext.AttachedComponent = AttachComponent;
	ProjectileState.PreFlightContext.AttachSocket = AttachSocket;

	// Turn off physics/collision while attached to hardpoint
	MunitionMeshComponent->SetSimulatePhysics(false);
	//ProjectileMeshComponent->SetCollisionResponseToAllChannels(ECR_Ignore);
	//ProjectileMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	FAttachmentTransformRules AttachmentRules(EAttachmentRule::SnapToTarget, EAttachmentRule::SnapToTarget, EAttachmentRule::SnapToTarget, false);
	AttachToComponent(AttachComponent, AttachmentRules, AttachSocket);

	AActor* FiringVehicleOrPawn = AttachComponent->GetOwner();
	if (FiringVehicleOrPawn)
	{
		UpdateCollisionIgnores(FiringVehicleOrPawn);
	}
}

void AProjectile_Base::EjectFromPylon()
{
	FVector VehicleVelocity = GetVelocity();					//FVector VehicleVelocity = GetAttachParentActor()->GetVelocity();
	FVector DownVector = -GetAttachParentActor()->GetRootComponent()->GetUpVector();
	FVector EjectionImpulse = DownVector * 850000.0f; // Scale to weapon mass
	FVector FrontPistonLoc = MunitionMeshComponent->GetCenterOfMass() + (GetAttachParentActor()->GetRootComponent()->GetForwardVector() * 25.0f);

	UE_LOG(LogTemp, Warning, TEXT("[Projectile_Base::EjectFromPylon] DetachFromActor"));
	GetRootComponent()->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	//GetWorldTimerManager().SetTimer(CollisionTimerHandle, this, &AProjectile_Base::EnableCollision, 0.5f, false);
}

void AProjectile_Base::FireMunition(FVector AimDirection)
{
	if (ProjectileState.PreFlightContext.AttachedComponent || GetParentComponent() != nullptr)
	{
		EjectFromPylon();
	}
	//GetWorldTimerManager().SetTimer(CollisionTimerHandle, this, &AProjectile_Base::EnableCollision, 0.5f, false);
	ImpactVFX = ProjectileData->MunitionVisualData.ImpactVFX.LoadSynchronous();	

	ProjectileState.BaseMunitionState.FireOrigin = AimDirection;

	//GetWorldTimerManager().SetTimer(CollisionTimerHandle, this, &AProjectile_Base::EnableCollision, .01f, false);
	EnableCollision();
	if (ProjectileData->ActorMunitionData.MunitionFlightPlan.Num() == 0)	{	return;	}
	StartFlightPlan();
	UpdateFlightPlan(0);
}

void AProjectile_Base::StartFlightPlan()
{
	if (MunitionMeshComponent->IsSimulatingPhysics())
	{
		MunitionMeshComponent->SetSimulatePhysics(false);
	}
	MunitionMeshComponent->OnComponentHit.AddDynamic(this, &AProjectile_Base::OnHit);		//should not explode if not in use yet (hanging on rack for example)
	ProjectileMovementComponent->Velocity = ProjectileState.BaseMunitionState.FireOrigin * ProjectileData->ActorMunitionData.MunitionFlightPlan[0].GuidanceParams.InitialSpeed;
	ProjectileMovementComponent->Activate();
	NiagaraComponent->Activate();
}

void AProjectile_Base::EnableCollision()
{
	MunitionMeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	MunitionMeshComponent->SetCollisionResponseToAllChannels(ECR_Block);
	SetActorEnableCollision(true);
}

void AProjectile_Base::UpdateCollisionIgnores(AActor* ActorToIgnore)
{
	if (!ActorToIgnore)		{return; }
	SetOwner(ActorToIgnore);
	SetInstigator(Cast<APawn>(ActorToIgnore));

	MoveIgnoreActorAdd(ActorToIgnore);
	MunitionMeshComponent->IgnoreActorWhenMoving(ActorToIgnore, true);
	Cast<APawn>(ActorToIgnore)->MoveIgnoreActorAdd(this);

	// If firing actor is a weapon or sub-component, also ignore its outer vehicle
	if (APawn* VehicleOwner = Cast<APawn>(ActorToIgnore->GetOwner()))
	{
		MoveIgnoreActorAdd(VehicleOwner);
		MunitionMeshComponent->IgnoreActorWhenMoving(VehicleOwner, true);
		VehicleOwner->MoveIgnoreActorAdd(Cast<APawn>(this));
	}
}

void AProjectile_Base::UpdateFlightPlan(int32 FlightStageIndex)
{
	const FMunitionFlightStage& FlightStage = ProjectileData->ActorMunitionData.MunitionFlightPlan[FlightStageIndex];

	//undo stuff from previous stage
	if (FlightStageIndex > 0)
	{
		const FMunitionFlightStage& PreviousFlightStage = ProjectileData->ActorMunitionData.MunitionFlightPlan[FlightStageIndex - 1];
		switch (PreviousFlightStage.BehaviorType)
		{
			case EMunitionBehavior::GuideToTarget:
				ProjectileMovementComponent->bIsHomingProjectile = false;
				break;
			case EMunitionBehavior::AutoGuideToPoint:
				GetWorld()->GetTimerManager().ClearTimer(ManualGuidanceTimerHandle);
				break;
			case EMunitionBehavior::Drop:
				MunitionMeshComponent->SetSimulatePhysics(false);
				break;
		}
	}

	//guidance params
	ProjectileMovementComponent->InitialSpeed = FlightStage.GuidanceParams.InitialSpeed;
	ProjectileMovementComponent->MaxSpeed = FlightStage.GuidanceParams.MaxSpeed;
	ProjectileMovementComponent->ProjectileGravityScale = FlightStage.GuidanceParams.GravityScale;
	if (FlightStage.ImpactResponse == EImpactResponse::Bounce)
	{
		ProjectileMovementComponent->bShouldBounce = true;
	}
	else if (ProjectileMovementComponent->bShouldBounce)
	{
		ProjectileMovementComponent->bShouldBounce = false;
	}

	//behavior
	switch (FlightStage.BehaviorType)
	{
		case EMunitionBehavior::BallisticTrajectory:
			ProjectileMovementComponent->Velocity = ProjectileState.BaseMunitionState.FireOrigin * FlightStage.GuidanceParams.InitialSpeed;
			break;
		case EMunitionBehavior::PitchToAltitude:
		{
			const float Speed = ProjectileMovementComponent->Velocity.Size();
			const FRotator CurrentHeading = ProjectileMovementComponent->Velocity.Rotation();
			const FRotator ClimbRotation(FlightStage.GuidanceParams.PitchForce, CurrentHeading.Yaw, 0.f); // preserve heading, set pitch explicitly
			ProjectileMovementComponent->Velocity = ClimbRotation.Vector() * Speed;
			//FVector UpwardPitch = FVector::UpVector * FlightStage.GuidanceParams.PitchForce;
			//ProjectileMovementComponent->Velocity += UpwardPitch;
			break;
		}
		case EMunitionBehavior::ManualGuideToPoint:	
			ProjectileMovementComponent->bIsHomingProjectile = false;		//does not guide toward an actor/component (uses custom function to guide towards a point)
			ProjectileMovementComponent->HomingAccelerationMagnitude = FlightStage.GuidanceParams.Acceleration;
			break;
		case EMunitionBehavior::AutoGuideToPoint:
			ProjectileMovementComponent->bIsHomingProjectile = false;
			ProjectileMovementComponent->HomingAccelerationMagnitude = FlightStage.GuidanceParams.Acceleration;
			StartGPSGuidance();
			break;
		case EMunitionBehavior::GuideToTarget:
			ProjectileMovementComponent->bIsHomingProjectile = true;
			ProjectileMovementComponent->HomingAccelerationMagnitude = FlightStage.GuidanceParams.Acceleration;
			break;
		case EMunitionBehavior::Drop:
			MunitionMeshComponent->SetSimulatePhysics(true);
			break;
		case EMunitionBehavior::Detonate:
			//manual detonation/finish
			Detonate(nullptr, FHitResult());
			return;
	}

	HandleFlightStageTransition(FlightStage);
}

#pragma region HandleStageTransition

void AProjectile_Base::HandleFlightStageTransition(const FMunitionFlightStage& FlightStage)
{
	switch (FlightStage.PrimaryTransitionCondition)
	{
		case ETransitionCondition::LimitedTime:
			GetWorld()->GetTimerManager().SetTimer(StageTimerHandle, this, &AProjectile_Base::AdvanceFlightStage, FlightStage.RequiredValue, false);
			break;
		case ETransitionCondition::LimitedRange:
			ProjectileState.InitialLocation = GetActorLocation();
			GetWorld()->GetTimerManager().SetTimer(StageTimerHandle, this, &AProjectile_Base::HandleTransition_LimitedRange, GetWorld()->GetDeltaSeconds(), true);
			break;
		case ETransitionCondition::Proximity2D:
			GetWorld()->GetTimerManager().SetTimer(StageTimerHandle, this, &AProjectile_Base::HandleTransition_Proximity2D, GetWorld()->GetDeltaSeconds(), true);
			break;
		case ETransitionCondition::RangeToTarget:
			GetWorld()->GetTimerManager().SetTimer(StageTimerHandle, this, &AProjectile_Base::HandleTransition_RangeToTarget, GetWorld()->GetDeltaSeconds(), true);
			break;
	}
}

void AProjectile_Base::AdvanceFlightStage()
{
	int32& CurrentFlightStage = ProjectileState.FlightStageIndex;
	CurrentFlightStage = (CurrentFlightStage + 1) % ProjectileData->ActorMunitionData.MunitionFlightPlan.Num();
	UpdateFlightPlan(CurrentFlightStage);
}

void AProjectile_Base::HandleTransition_LimitedRange()
{
	FVector EndPoint = GetActorLocation();
	float Distance = FVector::Dist(ProjectileState.InitialLocation, EndPoint);
	if (Distance >= ProjectileData->ActorMunitionData.MunitionFlightPlan[ProjectileState.FlightStageIndex].RequiredValue)
	{
		GetWorld()->GetTimerManager().ClearTimer(StageTimerHandle);
		ProjectileState.InitialLocation = FVector();
		AdvanceFlightStage();
	}
}

void AProjectile_Base::HandleTransition_RangeToTarget()
{
	if (!ProjectileMovementComponent->HomingTargetComponent.Get())
	{
		return;		//do whatever missed target
	}
	FVector TargetLocation = ProjectileMovementComponent->HomingTargetComponent->GetComponentLocation();
	float Distance = FVector::Dist(GetActorLocation(), TargetLocation);
	if (Distance <= ProjectileData->ActorMunitionData.MunitionFlightPlan[ProjectileState.FlightStageIndex].RequiredValue)
	{
		GetWorld()->GetTimerManager().ClearTimer(StageTimerHandle);
		AdvanceFlightStage();
	}
}

void AProjectile_Base::HandleTransition_Proximity2D()
{
	FVector TargetLocation = ProjectileMovementComponent->HomingTargetComponent->GetComponentLocation();
	float DistanceXY = FVector::Dist2D(GetActorLocation(), TargetLocation);
	if (DistanceXY <= ProjectileData->ActorMunitionData.MunitionFlightPlan[ProjectileState.FlightStageIndex].RequiredValue)		//if directly above
	{
		GetWorld()->GetTimerManager().ClearTimer(StageTimerHandle);
		AdvanceFlightStage();
	}
}

#pragma endregion

#pragma region Manual/GPSHoming

FVector AProjectile_Base::CalculateHomingToPoint(FVector TargetPoint)
{
	//home/guide to a POINT (no actor/component needed)
	//useful wire guided or designated point type projectiles
	return (TargetPoint - GetActorLocation()).GetSafeNormal() * ProjectileMovementComponent->HomingAccelerationMagnitude;
}

void AProjectile_Base::UpdateHomingPoint(FVector HomingPoint)
{
	ProjectileState.HomingTargetPoint = HomingPoint;
}

void AProjectile_Base::UpdateManualHoming(FVector TargetPoint)
{
	UpdateHomingPoint(TargetPoint);
	FVector DesiredDirection = (ProjectileState.HomingTargetPoint - GetActorLocation()).GetSafeNormal();
	FVector DeltaVelocity = CalculateHomingToPoint(TargetPoint);
	ProjectileMovementComponent->Velocity += DeltaVelocity * GetWorld()->GetDeltaSeconds();		//delta velocity
	ProjectileMovementComponent->Velocity = ProjectileMovementComponent->Velocity.GetSafeNormal() * ProjectileMovementComponent->MaxSpeed;
	SetActorRotation(ProjectileMovementComponent->Velocity.Rotation());
}

void AProjectile_Base::UpdateManualHoming_GPS()
{
	UpdateManualHoming(ProjectileState.HomingTargetPoint);
}

void AProjectile_Base::StartGPSGuidance()
{
	GetWorldTimerManager().SetTimer(ManualGuidanceTimerHandle, this, &AProjectile_Base::UpdateManualHoming_GPS, GetWorld()->GetDeltaSeconds(), true);
}

#pragma endregion

void AProjectile_Base::Detonate(AActor* OtherActor, const FHitResult& Hit)
{
	if (ImpactVFX)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), ImpactVFX, Hit.ImpactPoint, Hit.ImpactNormal.Rotation());
	}

	if (OtherActor && OtherActor != this)
	{
		FString HitActorName = OtherActor->GetActorNameOrLabel();
		
		UE_LOG(LogTemp, Log, TEXT("[Projectile Hit] Collided with: %s"), *HitActorName);
		
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				-1,
				5.0f,
				FColor::Cyan,
				FString::Printf(TEXT("Projectile Hit Target: %s"), *HitActorName)
			);
		}
		
		UBS2FunctionLibrary::HandleApplyMunitionDamage(GetWorld(), ProjectileState.BaseMunitionState, GetActorLocation(), Hit);
	}

	MunitionMeshComponent->ClearMoveIgnoreActors();
	MunitionMeshComponent->OnComponentHit.RemoveDynamic(this, &AProjectile_Base::OnHit);
	if (GetWorld()->GetTimerManager().IsTimerActive(ManualGuidanceTimerHandle))
	{
		GetWorld()->GetTimerManager().ClearTimer(ManualGuidanceTimerHandle);
	}
	ProjectileState.FlightStageIndex = 0;
	ProjectileMovementComponent->Deactivate();
	NiagaraComponent->Deactivate();
	UBS2FunctionLibrary::GetProjectileSystem(this)->ReturnProjectileToPool(this);
}

void AProjectile_Base::OnHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	//do sticky logic here? (c4, semtex?)
	if (OtherActor && (OtherActor == GetOwner() || OtherActor == GetInstigator()))
	{
		return; // Safety guard: ignore firing entity
	}
	
	switch (ProjectileData->ActorMunitionData.MunitionFlightPlan[ProjectileState.FlightStageIndex].ImpactResponse)
	{
		case EImpactResponse::Detonate:
			Detonate(OtherActor, Hit);
			break;
		case EImpactResponse::Bounce:
			break;
	}
	
	//void UBS2FunctionLibrary::ApplyExplosion(UObject* WorldContext, FName MunitionID, FVector Origin, AController* InstigatorController, AActor* DamageCauser, AActor* DirectHitActor);

}


