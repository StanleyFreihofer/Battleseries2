#include "Core/Weapons/Projectiles/Projectile_Base.h"
#include "Data/Items/Weapons/Data_Projectile.h"
#include "Utilities/DataManagerSubsystem.h"
#include "Utilities/ProjectilePoolSubsystem.h"
#include "Utilities/BS2FunctionLibrary.h"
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
	MunitionMeshComponent->SetCollisionProfileName(TEXT("NoCollision"));		// fresh and reused pool entries start identical
}

void AProjectile_Base::BeginPlay()
{
	Super::BeginPlay();
}

void AProjectile_Base::SetMunitionAndInit(FName InputProjectileID, bool ActivateImmediately)
{
	MunitionState.BaseMunitionState.MunitionID = InputProjectileID;
	Init_MunitionData();
}

void AProjectile_Base::Init_MunitionData()
{
	MunitionData = UBS2FunctionLibrary::GetDataSubsystem(this)->GetMunitionDataRow(MunitionState.BaseMunitionState.MunitionID);

	TArray<FSoftObjectPath> AssetsToLoad = UBS2FunctionLibrary::GatherPaths(MunitionData->MunitionVisualData.MunitionMesh, MunitionData->MunitionVisualData.RocketExhaust);
	UBS2FunctionLibrary::GetStreamableManager(this)->RequestAsyncLoad(AssetsToLoad, FStreamableDelegate::CreateUObject(this, &AProjectile_Base::Init_Munition));
}

void AProjectile_Base::Init_Munition()
{
	Init_MunitionMesh(MunitionData->MunitionVisualData.MunitionMesh.Get());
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
	UNiagaraSystem* ExhaustAsset = MunitionData->MunitionVisualData.RocketExhaust.Get();
	if (ExhaustAsset != nullptr)
	{
		NiagaraComponent->SetAsset(ExhaustAsset);
		NiagaraComponent->SetRelativeLocation(MunitionData->MunitionVisualData.ExhaustLocationOffset);
	}
}

void AProjectile_Base::SetPreflightContext(UPrimitiveComponent* AttachComponent, FName AttachSocket)
{
	if (!AttachComponent)
	{
		MunitionState.PreFlightContext.AttachedComponent = nullptr;
		MunitionState.PreFlightContext.AttachSocket = NAME_None;
		return;
	}

	MunitionState.PreFlightContext.AttachedComponent = AttachComponent;
	MunitionState.PreFlightContext.AttachSocket = AttachSocket;

	// No collision while on the hardpoint
	SetMunitionCollision(false);

	FAttachmentTransformRules AttachmentRules(EAttachmentRule::SnapToTarget, EAttachmentRule::SnapToTarget, EAttachmentRule::SnapToTarget, false);
	AttachToComponent(AttachComponent, AttachmentRules, AttachSocket);

	SetFirer(AttachComponent->GetOwner(), {});
}

void AProjectile_Base::EjectFromPylon()
{
	//FVector VehicleVelocity = GetVelocity();					//FVector VehicleVelocity = GetAttachParentActor()->GetVelocity();
	FVector DownVector = -GetAttachParentActor()->GetRootComponent()->GetUpVector();
	//FVector EjectionImpulse = DownVector * 850000.0f; // Scale to weapon mass
	//FVector FrontPistonLoc = MunitionMeshComponent->GetCenterOfMass() + (GetAttachParentActor()->GetRootComponent()->GetForwardVector() * 25.0f);

	UE_LOG(LogTemp, Warning, TEXT("[Projectile_Base::EjectFromPylon] DetachFromActor"));
	GetRootComponent()->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
}

void AProjectile_Base::FireMunition(FVector AimDirection)
{
	if (MunitionState.PreFlightContext.AttachedComponent || GetParentComponent() != nullptr)
	{
		EjectFromPylon();
	}

	MunitionState.BaseMunitionState.FireOrigin = AimDirection;

	SetMunitionCollision(true);
	if (MunitionData->ActorMunitionData.MunitionFlightPlan.Num() == 0)	{	return;	}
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
	ProjectileMovementComponent->Velocity = MunitionState.BaseMunitionState.FireOrigin * MunitionData->ActorMunitionData.MunitionFlightPlan[0].GuidanceParams.InitialSpeed;
	ProjectileMovementComponent->Activate();
	NiagaraComponent->Activate();
}

void AProjectile_Base::SetMunitionCollision(bool bLive)
{
	MunitionMeshComponent->SetSimulatePhysics(false);
	MunitionMeshComponent->SetCollisionProfileName(bLive ? TEXT("Munition") : TEXT("NoCollision"));
}

void AProjectile_Base::SetFirer(AActor* Firer, const TArray<AActor*>& ExtraIgnores)
{
	ClearFirer();
	if (!Firer)		{ return; }

	SetOwner(Firer);
	SetInstigator(Cast<APawn>(Firer));

	TArray<AActor*> Ignore = ExtraIgnores;
	Ignore.Add(Firer);
	Firer->GetAttachedActors(Ignore, false, true);								// seated characters, turrets, etc.
	if (AActor* Parent = Firer->GetAttachParentActor())	{ Ignore.Add(Parent); }	// character sitting in a vehicle

	for (AActor* Actor : Ignore)
	{
		if (Actor && Actor != this)
		{
			MunitionMeshComponent->IgnoreActorWhenMoving(Actor, true);
		}
	}
}

void AProjectile_Base::ClearFirer()
{
	MunitionMeshComponent->ClearMoveIgnoreActors();
	SetOwner(nullptr);
	SetInstigator(nullptr);
}

void AProjectile_Base::ShutdownMunition()
{
	GetWorldTimerManager().ClearTimer(StageTimerHandle);
	GetWorldTimerManager().ClearTimer(ManualGuidanceTimerHandle);
	ProjectileMovementComponent->HomingTargetComponent = nullptr;
	ProjectileMovementComponent->bIsHomingProjectile = false;
	SetPreflightContext(nullptr, NAME_None);
	MunitionState.FlightStageIndex = 0;
	StuckHit = FHitResult();
	SetActorHiddenInGame(true);
	SetActorTickEnabled(false);
	ProjectileMovementComponent->SetComponentTickEnabled(false);
	ClearFirer();
	SetMunitionCollision(false);
}

void AProjectile_Base::UpdateFlightPlan(int32 FlightStageIndex)
{
	const FMunitionFlightStage& FlightStage = MunitionData->ActorMunitionData.MunitionFlightPlan[FlightStageIndex];

	//undo stuff from previous stage
	if (FlightStageIndex > 0)
	{
		const FMunitionFlightStage& PreviousFlightStage = MunitionData->ActorMunitionData.MunitionFlightPlan[FlightStageIndex - 1];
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
			ProjectileMovementComponent->Velocity = MunitionState.BaseMunitionState.FireOrigin * FlightStage.GuidanceParams.InitialSpeed;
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
			MunitionState.InitialLocation = GetActorLocation();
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
	int32& CurrentFlightStage = MunitionState.FlightStageIndex;
	CurrentFlightStage = (CurrentFlightStage + 1) % MunitionData->ActorMunitionData.MunitionFlightPlan.Num();
	UpdateFlightPlan(CurrentFlightStage);
}

void AProjectile_Base::HandleTransition_LimitedRange()
{
	FVector EndPoint = GetActorLocation();
	float Distance = FVector::Dist(MunitionState.InitialLocation, EndPoint);
	if (Distance >= GetCurrentFlightStage().RequiredValue)
	{
		GetWorld()->GetTimerManager().ClearTimer(StageTimerHandle);
		MunitionState.InitialLocation = FVector();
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
	if (Distance <= GetCurrentFlightStage().RequiredValue)
	{
		GetWorld()->GetTimerManager().ClearTimer(StageTimerHandle);
		AdvanceFlightStage();
	}
}

void AProjectile_Base::HandleTransition_Proximity2D()
{
	FVector TargetLocation = ProjectileMovementComponent->HomingTargetComponent->GetComponentLocation();
	float DistanceXY = FVector::Dist2D(GetActorLocation(), TargetLocation);
	if (DistanceXY <= GetCurrentFlightStage().RequiredValue)		//if directly above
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
	MunitionState.HomingTargetPoint = HomingPoint;
}

void AProjectile_Base::UpdateManualHoming(FVector TargetPoint)
{
	UpdateHomingPoint(TargetPoint);
	//FVector DesiredDirection = (MunitionState.HomingTargetPoint - GetActorLocation()).GetSafeNormal();
	FVector DeltaVelocity = CalculateHomingToPoint(TargetPoint);
	ProjectileMovementComponent->Velocity += DeltaVelocity * GetWorld()->GetDeltaSeconds();		//delta velocity
	ProjectileMovementComponent->Velocity = ProjectileMovementComponent->Velocity.GetSafeNormal() * ProjectileMovementComponent->MaxSpeed;
	SetActorRotation(ProjectileMovementComponent->Velocity.Rotation());
}

void AProjectile_Base::UpdateManualHoming_GPS()
{
	UpdateManualHoming(MunitionState.HomingTargetPoint);
}

void AProjectile_Base::StartGPSGuidance()
{
	GetWorldTimerManager().SetTimer(ManualGuidanceTimerHandle, this, &AProjectile_Base::UpdateManualHoming_GPS, GetWorld()->GetDeltaSeconds(), true);
}

#pragma endregion

void AProjectile_Base::Detonate(AActor* OtherActor, const FHitResult& Hit)
{
	//already loaded by the pool's handle, .Get() just finds it in memory (null if it isn't loaded yet)
	if (UNiagaraSystem* ImpactVFX = MunitionData ? MunitionData->MunitionVisualData.ImpactVFX.Get() : nullptr)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), ImpactVFX, Hit.ImpactPoint, Hit.ImpactNormal.Rotation());
	}
	
	UBS2FunctionLibrary::HandleApplyMunitionDamage(GetWorld(), MunitionState.BaseMunitionState, GetActorLocation(), Hit);		//ballistics, explosives, etc all covered here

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
	}

	MunitionMeshComponent->OnComponentHit.RemoveDynamic(this, &AProjectile_Base::OnHit);
	if (GetWorld()->GetTimerManager().IsTimerActive(ManualGuidanceTimerHandle))
	{
		GetWorld()->GetTimerManager().ClearTimer(ManualGuidanceTimerHandle);
	}
	MunitionState.FlightStageIndex = 0;
	ProjectileMovementComponent->Deactivate();
	NiagaraComponent->Deactivate();
	UBS2FunctionLibrary::GetProjectileSystem(this)->ReturnMunitionToPool(this);
}

void AProjectile_Base::RemoteDetonate()
{
	Detonate(nullptr, StuckHit);
}

void AProjectile_Base::OnHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (OtherActor && (OtherActor == GetOwner() || OtherActor == GetInstigator()))
	{
		return; // Safety guard: ignore firing entity
	}
	
	switch (GetCurrentFlightStage().ImpactResponse)
	{
		case EImpactResponse::Detonate:
			Detonate(OtherActor, Hit);
			break;
		case EImpactResponse::Bounce:
			break;
		case EImpactResponse::Stick:
			//StickToSurface(const FHitResult& Hit)
			UPrimitiveComponent* HitComp = Hit.GetComponent();
			if (!HitComp) { return; }

			// stop moving and stop reacting to further hits
			MunitionMeshComponent->OnComponentHit.RemoveDynamic(this, &AProjectile_Base::OnHit);
			ProjectileMovementComponent->StopMovementImmediately();
			ProjectileMovementComponent->Deactivate();
		
			//StickMath
			const FVector Up = Hit.ImpactNormal;
			FVector Forward = FVector::VectorPlaneProject(Hit.TraceEnd - Hit.TraceStart, Up).GetSafeNormal();	//direction/vector perfectly aligned/parallel with the surface hit
			if (Forward.IsNearlyZero())		// hit dead-on: pick any forward on the surface
			{
				Forward = FVector::VectorPlaneProject(GetActorForwardVector(), Up).GetSafeNormal();		
			}
			const FRotator StuckRot = FRotationMatrix::MakeFromZX(Up, Forward).Rotator();	//make a rotation where Z points along Up and X points along Forward
			SetActorLocationAndRotation(Hit.ImpactPoint, StuckRot);
		
			AttachToComponent(HitComp, FAttachmentTransformRules(EAttachmentRule::KeepWorld, EAttachmentRule::KeepWorld, EAttachmentRule::KeepWorld, false), Hit.BoneName);
			StuckHit = Hit;
			break;
	}
}

const FMunitionFlightStage& AProjectile_Base::GetCurrentFlightStage()
{
	return MunitionData->ActorMunitionData.MunitionFlightPlan[MunitionState.FlightStageIndex];
}


