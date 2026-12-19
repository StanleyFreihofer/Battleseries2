// coding in UE almost makes me wish for a nuclear winter


#include "Core/Vehicles/CharacterVehicleManager.h"
#include "Data/Vehicles/VehicleTypes.h"
#include "Data/Vehicles/VehicleDefaults.h"
#include "Data/Characters/CharacterDefaults.h"
#include "Character_Base.h"
#include "Vehicle_Base.h"
#include "Core/Weapons/LoadoutManager.h"
#include "Core/Weapons/VehicleLoadoutManager.h"
#include "Core/UI/VehicleHUDs/UW_HUD_Vehicle_Base.h"
#include "Utilities/HUDSubsystem.h"
#include "Utilities/DataManagerSubsystem.h"
#include "Utilities/BS2FunctionLibrary.h"
#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

// Sets default values for this component's properties
UCharacterVehicleManager::UCharacterVehicleManager()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = true;

	// ...
}



// Called when the game starts
void UCharacterVehicleManager::BeginPlay()
{
	Super::BeginPlay();

	// ...
	
}


// Called every frame
void UCharacterVehicleManager::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// ...
}

void UCharacterVehicleManager::ManageinVehicleStatus(AVehicle_Base* Vehicle, bool In_Vehicle)
{
	CharacterVehicleState.CurrentVehicle = Vehicle;
	if (CharacterVehicleState.CurrentVehicle)
	{
		CharacterEnterVehicle();
	}
	else
	{
		CharacterExitVehicle();
	}
}

#pragma region EnterExitVehicle

#pragma region EnterVehicle

void UCharacterVehicleManager::AttemptEnterVehicle(AVehicle_Base* Vehicle)
{
	if (!Vehicle)	{ return; }
	if (Vehicle->GetIsVehicleDestroyed())	{return; }
	int32 SI = Vehicle->FindNextEmptySeat(GetCSI());
	if (SI != INDEX_NONE)
	{
		StartEnterVehicle(Vehicle, SI);
	}
}

void UCharacterVehicleManager::StartEnterVehicle(AVehicle_Base* Vehicle, int32 SeatIndex)
{
	UpdateCSI(SeatIndex);
	ManageinVehicleStatus(Vehicle, true);
	StartEnterSeat();
}

void UCharacterVehicleManager::CharacterEnterVehicle()
{
	//if Vehicle RC Data does actually become a thing, certain things here need to be blocked based on that new property's value
	if (!GetCurrentVehicle()->VehicleData->bCanRemoteControl)
	{
		PhysicallyEnterVehicle();
	}

	GetOwnerCharacter()->ManageIMC(UBS2FunctionLibrary::GetDataSubsystem(this)->GetCharacterDefaults()->DefaultGameplayIMC.Get(), nullptr, -1);
	if (GetOwnerCharacter()->IsLocalHuman())
	{
		EnterVehicle_LocalPlayer();
	}
}

void UCharacterVehicleManager::EnterVehicle_LocalPlayer()
{
	GetCurrentVehicle()->VehicleHealthComponent->OnVehicleHealthChanged.AddDynamic(this, &UCharacterVehicleManager::OnVehicleHealthChanged);
	UBS2FunctionLibrary::GetHUDSubsystem(this)->UpdateStatusHUD_VehicleHealth(GetCurrentVehicle()->GetVehicleHealth());
	UBS2FunctionLibrary::GetHUDSubsystem(this)->UpdateStatusHUD_VehicleStatusVisibility(false);
}

void UCharacterVehicleManager::PhysicallyEnterVehicle()
{
	ACharacter_Base* Character = GetOwnerCharacter();
	Character->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);
	Character->GetMesh()->SetCollisionResponseToChannel(ECollisionChannel::ECC_Vehicle, ECollisionResponse::ECR_Ignore);
	Character->FPArms->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);
	Character->FPLegs->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);
	Character->FPLegs->SetHiddenInGame(true);
	for (int32 i = 0; i < GetOwnerCharacter()->LoadoutManager->GetNumWeapons(); i++)
	{
		Character->LoadoutManager->UpdateWeaponCollision(ECC_Vehicle, ECR_Ignore, i);
	}
	Character->LoadoutManager->UpdateCurrentItemVisibility(true);		//weapon OR gadget, whichever is held
	for (int32 G = 0; G < GetOwnerCharacter()->LoadoutManager->GetNumGadgets(); G++)
	{
		Character->LoadoutManager->UpdateGadgetCollision(ECC_Vehicle, ECR_Ignore, G);
	}
	Character->GetCharacterMovement()->SetMovementMode(MOVE_None);
	Character->AttachToActor(GetCurrentVehicle(), FAttachmentTransformRules::KeepRelativeTransform);
		
	Character->FPArmsSpringArm->bUsePawnControlRotation = false;
	Character->FPArmsSpringArm->bInheritRoll = true;
	Character->FPArmsSpringArm->bEnableCameraLag = false;
	Character->FPCamera->bUsePawnControlRotation = false;
	Character->FPCamera->SetRelativeRotation(FRotator());
	Character->bUseControllerRotationYaw = false;
	
	UAnimInstance* AnimInstance = GetOwnerCharacter()->FPArms->GetAnimInstance();
	IAnims::Execute_OnUpdateHeadRotation(AnimInstance, UBS2FunctionLibrary::GetDataSubsystem(this)->GetVehicleDefaults()->DefaultHeadRotation);
}

#pragma endregion

#pragma region ExitVehicle

void UCharacterVehicleManager::CharacterExitVehicle()
{
	if (!GetCurrentVehicle())	{ return; }
	
	StartExitSeat(GetCSI());
	
	if (!GetCurrentVehicle()->VehicleData->bCanRemoteControl)
	{
		PhysicallyExitVehicle();
	}

	GetOwnerCharacter()->UpdateViewTarget(GetOwnerCharacter(), GetOwnerCharacter()->FPCamera);

	GetOwnerCharacter()->ManageIMC(nullptr, UBS2FunctionLibrary::GetDataSubsystem(this)->GetCharacterDefaults()->DefaultGameplayIMC.Get(), 1);

	if (GetOwnerCharacter()->IsLocalHuman())
	{
		ExitVehicle_LocalPlayer();
	}
	
	CharacterVehicleState = FCharacterVehicleState();
}

void UCharacterVehicleManager::ExitVehicle_LocalPlayer()
{
	GetCurrentVehicle()->VehicleHealthComponent->OnVehicleHealthChanged.RemoveDynamic(this, &UCharacterVehicleManager::OnVehicleHealthChanged);
	if (GetOwnerCharacter()->LoadoutManager->GetIsCurrentSlotActuallyWeapon())
	{
		FWeaponState& CurrentWeapon = *GetOwnerCharacter()->LoadoutManager->GetCurrentWeaponBaseState();
		UBS2FunctionLibrary::GetHUDSubsystem(this)->UpdateStatusHUD_CAMCount(CurrentWeapon.CurrentAmmoinMag);
		UBS2FunctionLibrary::GetHUDSubsystem(this)->UpdateStatusHUD_CRACount(CurrentWeapon.CurrentReserveAmmo);
		UBS2FunctionLibrary::GetHUDSubsystem(this)->UpdateStatusHUD_VehicleStatusVisibility(true);
	}
}

void UCharacterVehicleManager::PhysicallyExitVehicle()
{
	ACharacter_Base* Character = GetOwnerCharacter();
	//Character->DetachFromActor(FDetachmentTransformRules::KeepRelativeTransform);
	Character->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);

	const FVector ExitLocation = CalculateSafeExitLocation(GetCurrentVehicle());
	const FRotator ExitRot(0.f, Character->GetControlRotation().Yaw, 0.f);
	Character->SetActorLocationAndRotation(ExitLocation, ExitRot, false, nullptr, ETeleportType::TeleportPhysics);


	//Character->HandleUpdateStance(ECharacterStance::Standing);
	Character->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Block);
	Character->GetMesh()->SetCollisionResponseToChannel(ECollisionChannel::ECC_Vehicle, ECollisionResponse::ECR_Block);
	Character->FPLegs->SetHiddenInGame(false);
	Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);		//make this more dynamic (are we falling out of ejecting from a jet for example)
	Character->LoadoutManager->UpdateCurrentItemVisibility(false);		//weapon OR gadget, whichever is held
	Character->FPCamera->bUsePawnControlRotation = true;
	Character->bUseControllerRotationYaw = true;
	Character->FPArmsSpringArm->bUsePawnControlRotation = true;
	Character->FPArmsSpringArm->bInheritRoll = false;
	Character->FPArmsSpringArm->bEnableCameraLag = true;
	
	UAnimInstance* AnimInstance = GetOwnerCharacter()->FPArms->GetAnimInstance();
	IAnims::Execute_OnUpdateHeadRotation(AnimInstance, FRotator());
}

#pragma endregion

#pragma region EnterSeat

void UCharacterVehicleManager::StartEnterSeat()
{
	AVehicle_Base* Vehicle = GetCurrentVehicle();
	const FSeatData& SeatData = GetCurrentSeatData();
	
	Vehicle->SetupNewSeat(GetCSI(), GetOwnerCharacter()->IsLocalHuman());
	switch (GetCurrentSeatDefinition().SeatRole)
	{
		case ESeatRole::DriverGunner:
		case ESeatRole::Gunner:
			if (SeatData.ViewMethod == E_ViewMethod::Windowed)
			{
				Vehicle->VehicleLoadoutManager->WindowedRangefinder.AddDynamic(this, &UCharacterVehicleManager::UpdateRangefinder_WindowedVehicle);
			}
			break;
	}
	HandleViewMethod(GetCSI());
	CharacterEnterSeat(SeatData.DefaultCharacterContext);
}


void UCharacterVehicleManager::CharacterEnterSeat(const FCharacterSeatContext& SeatContext)
{
	//if Vehicle RC Data does actually become a thing, Character transform should not be set (block switch behind if)
	if (!GetCurrentVehicle()->VehicleData->bCanRemoteControl)
	{
		switch (GetCurrentSeatDefinition().SeatRole)
		{
			case ESeatRole::Driver:
			case ESeatRole::Passenger:
				{
					FString FormattedString = FString::Printf(TEXT("CharacterAttach_%02d"), GetCSI());
					GetOwnerCharacter()->AttachToComponent(GetCurrentVehicle()->GetRootComponent(), FAttachmentTransformRules::SnapToTargetIncludingScale, FName(*FormattedString));
					//GetOwnerCharacter()->SetActorRelativeTransform(SeatContext.SeatTransform);
					break;
				}
			case ESeatRole::DriverGunner:
			case ESeatRole::Gunner:
				HandleEnterSeat_Gunner(SeatContext);
				break;
		}

		if (GetCurrentSeatData().DefaultCharacterContext.SeatABP_3P)
		{
			GetOwnerCharacter()->GetMesh()->GetAnimInstance()->LinkAnimClassLayers(GetCurrentSeatData().DefaultCharacterContext.SeatABP_3P);
		}
		if (GetCurrentSeatData().DefaultCharacterContext.SeatABP_FP)
		{
			GetOwnerCharacter()->FPArms->GetAnimInstance()->LinkAnimClassLayers(GetCurrentSeatData().DefaultCharacterContext.SeatABP_FP);
		}
		GetOwnerCharacter()->UpdateCharacterMeshVisibility(SeatContext.bIsCharacterVisible);
	}
	
	GetOwnerCharacter()->ManageIMC(nullptr, GetCurrentSeatDefinition().InputMappingContext, 1);

	if (GetOwnerCharacter()->IsLocalHuman())
	{
		if (SeatContext.SeatHMD)
		{
			UpdateVehicleHUD(SeatContext.SeatHMD);
		}

		UpdateUI_EnterSeat();
	}
}

void UCharacterVehicleManager::HandleEnterSeat_Gunner(const FCharacterSeatContext& SeatContext)
{
	TObjectPtr<UVehicleLoadoutManager> VWLC = GetCurrentVehicle()->VehicleLoadoutManager;
	const FVehicleWeaponInstanceData& VWID = VWLC->GetVWID(GetCSI(), VWLC->GetCWIForSeat(GetCSI()), VWLC->GetEquippedWeaponIDInSeat(GetCSI()));
	if (VWID.AttachmentInstanceData.bAttachCharacter)
	{
		TWeakObjectPtr<USkeletalMeshComponent> WeaponMesh = VWLC->VehicleWeaponSystem.Find(GetCSI())->SeatWeaponSystemState.WeaponSystemMesh;
		FAttachmentTransformRules AttachmentRules(EAttachmentRule::SnapToTarget, false);
		GetOwnerCharacter()->GetRootComponent()->AttachToComponent(WeaponMesh.Get(), AttachmentRules, FName("Test"));
		//GetOwnerCharacter()->SetActorRelativeTransform(VWID.AttachmentInstanceData.CharacterTransform);
	}
	else
	{
		//GetOwnerCharacter()->SetActorRelativeTransform(SeatContext.SeatTransform);
		FString FormattedString = FString::Printf(TEXT("CharacterAttach_%02d"), GetCSI());
		GetOwnerCharacter()->AttachToComponent(GetCurrentVehicle()->GetRootComponent(), FAttachmentTransformRules::SnapToTargetIncludingScale, FName(*FormattedString));
	}
}

#pragma endregion

void UCharacterVehicleManager::StartExitSeat(int32 SeatIndex)
{
	const FSeatData& SeatData = GetCurrentVehicle()->GetSeatData(SeatIndex);
	CharacterExitSeat(SeatIndex);
	GetCurrentVehicle()->DropSeat(SeatIndex);
	switch (GetCurrentVehicle()->GetVehicleTypeSeatDefinition(SeatIndex).SeatRole)
	{
		case ESeatRole::DriverGunner:
		case ESeatRole::Gunner:
			if (SeatData.ViewMethod == E_ViewMethod::Windowed)
			{
				GetCurrentVehicle()->VehicleLoadoutManager->WindowedRangefinder.RemoveDynamic(this, &UCharacterVehicleManager::UpdateRangefinder_WindowedVehicle);
			}
			break;
	}
}

void UCharacterVehicleManager::CharacterExitSeat(int32 SeatIndex)
{
	if (!GetCurrentVehicle()->VehicleData->bCanRemoteControl)
	{
		if (GetOwnerCharacter()->GetAttachParentActor()->GetRootComponent() != GetOwnerCharacter()->GetRootComponent()->GetAttachParent())
		{
			GetOwnerCharacter()->GetRootComponent()->DetachFromComponent(FDetachmentTransformRules::KeepRelativeTransform);
			GetOwnerCharacter()->AttachToActor(GetCurrentVehicle(), FAttachmentTransformRules::KeepRelativeTransform);
		}
	}
	
	GetOwnerCharacter()->GetMesh()->GetAnimInstance()->LinkAnimClassLayers(nullptr);
	GetOwnerCharacter()->FPArms->GetAnimInstance()->LinkAnimClassLayers(nullptr);

	if (GetOwnerCharacter()->IsLocalHuman())
	{
		UpdateVehicleHUD(nullptr);
	}

	GetOwnerCharacter()->ManageIMC(GetCurrentVehicle()->VehicleTypeDefintion->SeatDefinitions[SeatIndex].InputMappingContext, nullptr, 0);
}

FVector UCharacterVehicleManager::CalculateSafeExitLocation(AVehicle_Base* Vehicle)
{
	ACharacter_Base* Character = GetOwnerCharacter();
	UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	const FCollisionShape Shape = Capsule->GetCollisionShape();
	const float HalfH = Capsule->GetScaledCapsuleHalfHeight();
	const float Gap = 10.f;

	UPrimitiveComponent* Hull = Vehicle->VehicleMeshComponent;

	const FVector VehLoc = Vehicle->GetActorLocation();
	const float SeatZ = Character->GetActorLocation().Z;
	const FRotator YawOnly(0.f, Vehicle->GetActorRotation().Yaw, 0.f);
	const FVector Fwd = YawOnly.Vector();
	const FVector Right = FRotationMatrix(YawOnly).GetUnitAxis(EAxis::Y);
	const FVector Dirs[] = { Right, -Right, -Fwd, Fwd };

	FCollisionQueryParams GroundParams(SCENE_QUERY_STAT(ExitGround), false, Character);
	GroundParams.AddIgnoredActor(Vehicle);
	FCollisionQueryParams FitParams(SCENE_QUERY_STAT(ExitFit), false, Character);

	// sweep a capsule from far out toward the vehicle at height Z; returns the spot just off the hull
	auto HullEdgeAt = [&](const FVector& Dir, float Z, FVector& Out) -> bool
	{
		const FVector Center(VehLoc.X, VehLoc.Y, Z);
		FHitResult HullHit;
		if (Hull->SweepComponent(HullHit, Center + Dir * 1500.f, Center, FQuat::Identity, Shape))
		{
			Out = HullHit.Location + Dir * Gap;
			return true;
		}
		return false;
	};

	for (const FVector& Dir : Dirs)
	{
		// pass 1: at seat height, just to find where the ground is next to the vehicle
		FVector Rough;
		if (!HullEdgeAt(Dir, SeatZ, Rough))
		{
			UE_LOG(LogTemp, Warning, TEXT("[Exit] %s: hull sweep missed at seat height"), *Dir.ToString());
			continue;
		}

		FHitResult Ground;
		if (!GetWorld()->LineTraceSingleByChannel(Ground, Rough + FVector(0, 0, HalfH), Rough - FVector(0, 0, 1000.f), ECC_Visibility, GroundParams))
		{
			if (!GetWorld()->OverlapBlockingTestByChannel(Rough, FQuat::Identity, ECC_Pawn, Shape, FitParams)) { return Rough; } // airborne
			continue;
		}
		const float StandZ = Ground.ImpactPoint.Z + HalfH + 2.f;

		// pass 2: measure the hull again at standing height (wheels/tracks/skirts stick out further down here)
		FVector Candidate;
		if (!HullEdgeAt(Dir, StandZ, Candidate))
		{
			Candidate = FVector(Rough.X, Rough.Y, StandZ);   // no hull at foot level (e.g. under a heli body): pass-1 spot is fine
		}

		if (!GetWorld()->OverlapBlockingTestByChannel(Candidate, FQuat::Identity, ECC_Pawn, Shape, FitParams))
		{
			return Candidate;
		}
		UE_LOG(LogTemp, Warning, TEXT("[Exit] %s: blocked at standing height"), *Dir.ToString());
	}

	UE_LOG(LogTemp, Warning, TEXT("[Exit] all sides failed, using roof"));
	FVector Origin, Extent;
	Vehicle->GetActorBounds(true, Origin, Extent);
	return FVector(Origin.X, Origin.Y, Origin.Z + Extent.Z + HalfH + 20.f);
}

void UCharacterVehicleManager::AttemptChangeSeat()
{
	if (!GetInVehicle())		{ return;}
	int32 SI = GetCurrentVehicle()->FindNextEmptySeat(GetCSI());
	if (SI != INDEX_NONE)
	{
		ChangeSeat(SI);
	}
}

void UCharacterVehicleManager::ChangeSeat(int32 SeatIndex)
{
	int32 LSI = GetCSI();
	UpdateCSI(SeatIndex);
	StartExitSeat(LSI);
	StartEnterSeat();
}

#pragma endregion

void UCharacterVehicleManager::UpdateCSI(int32 NewCSI)
{
	CharacterVehicleState.CSI = NewCSI;
}

void UCharacterVehicleManager::UpdateVehicleHUD(TSubclassOf<UUserWidget> HUDClass)
{
	if (TObjectPtr<UHUDSubsystem> HUDSub = UBS2FunctionLibrary::GetHUDSubsystem(this))
	{
		if (!HUDSub->CurrentVehicleHMD && HUDClass)
		{
			HUDSub->SpawnVehicleSeatHUD(HUDClass);
		}
		else if (!HUDClass && HUDSub->CurrentVehicleHMD)
		{
			HUDSub->CurrentVehicleHMD->RemoveFromParent();
			HUDSub->CurrentVehicleHMD = nullptr;
		}
	}
}

void UCharacterVehicleManager::UpdateUI_EnterSeat()
{
	//sync vehicle states for hud
	switch (GetCurrentVehicle()->VehicleTypeDefintion->SeatDefinitions[GetCSI()].SeatRole)
	{
		case ESeatRole::Driver:
			UBS2FunctionLibrary::GetHUDSubsystem(this)->UpdateSpeedHUD_Vehicle(GetCurrentVehicle()->GetCurrentSpeed());
			break;
		case ESeatRole::Gunner:
			UpdateUI_EnterSeat_Turrets();
			break;
		case ESeatRole::DriverGunner:
			//HUD
			UBS2FunctionLibrary::GetHUDSubsystem(this)->UpdateSpeedHUD_Vehicle(GetCurrentVehicle()->GetCurrentSpeed());
			UpdateUI_EnterSeat_Turrets();
			break;
	}
}

void UCharacterVehicleManager::UpdateUI_EnterSeat_Turrets()
{
	//turrets/heading
	if (UCameraComponent* ActiveCam = GetCurrentVehicle()->GetRemoteActiveCam(GetCSI()))
	{
		UBS2FunctionLibrary::GetHUDSubsystem(this)->UpdateCompassHUD_Vehicle(ActiveCam->GetComponentRotation().Yaw);		
		UBS2FunctionLibrary::GetHUDSubsystem(this)->HandleTurretRotationUpdate(ActiveCam->GetComponentRotation().Yaw, 0.f);		//update relativeyaw this
	}
	if (GetCurrentSeatDefinition().ControlledTurretIndexes.Num())
	{
		const int32& CTI = GetCurrentVehicle()->GetControlledTurret(GetCSI());
				
		float MinPitch, MaxPitch, CurrentPitch;
		GetCurrentVehicle()->GetTurretPitchRange(CTI, MinPitch, MaxPitch, CurrentPitch);

		UBS2FunctionLibrary::GetHUDSubsystem(this)->HandleTurretPitchUpdate(MinPitch, MaxPitch, CurrentPitch);
	}
}

void UCharacterVehicleManager::OnVehicleHealthChanged()
{
	if (GetOwnerCharacter()->IsLocalHuman())
	{
		UBS2FunctionLibrary::GetHUDSubsystem(this)->UpdateStatusHUD_VehicleHealth(GetCurrentVehicle()->GetVehicleHealth());
	}
}

void UCharacterVehicleManager::UpdateRangefinder_WindowedVehicle()
{
	//free looking? (make sure its correctly managed this time)
	if (!GetInVehicle()|| !GetCurrentVehicle())
	{
		return;
	}

	const FSeatData& OccupiedSeatData = GetCurrentSeatData();
	if (OccupiedSeatData.ViewMethod != E_ViewMethod::Windowed)
	{
		return;
	}

	TWeakObjectPtr<UVehicleLoadoutManager> VWLC = GetCurrentVehicle()->VehicleLoadoutManager;
	FVehicleWeapon_Runtime& CurrentWeapon = VWLC->GetEquippedWeaponInSeat(GetCSI());
	TArray<AActor*> IgnoreActors = {GetCurrentVehicle(), GetOwner() };
	FTransform TraceTransform;
	FVector PlayerEyePos;

	switch (CurrentWeapon.VehicleWeaponInstanceData.WindowedAimAnchor)
	{
		case EWindowedAimAnchor::FreeAim:
			TraceTransform = GetOwnerCharacter()->FPCamera->GetComponentTransform();
			PlayerEyePos = TraceTransform.GetLocation();
			break;
		case EWindowedAimAnchor::FixedHead:
		{
			FVector StartLocation = GetOwnerCharacter()->FPArms->GetSocketLocation(FName("FixedCamera"));
			TraceTransform = FTransform(GetOwner()->GetActorQuat(), StartLocation);
			PlayerEyePos = StartLocation;
			break;
		}
		case EWindowedAimAnchor::FixedPoint:
		{
			FString SocketString = FString::Printf(TEXT("SC_%02d"), GetCSI());
			FName SocketName = FName(*SocketString);
			FVector StartLocation = GetCurrentVehicle()->VehicleMeshComponent->GetSocketLocation(SocketName);
			TraceTransform = FTransform(GetCurrentVehicle()->GetActorQuat(), StartLocation);
			PlayerEyePos = StartLocation;
			break;
		}
		case EWindowedAimAnchor::Hull:
		{
			FVector HullStart = GetCurrentVehicle()->GetActorLocation() + (GetCurrentVehicle()->GetActorUpVector() * 100.0f);
			TraceTransform = FTransform(GetCurrentVehicle()->GetActorQuat(), HullStart);
			PlayerEyePos = HullStart;
			break;
		}
	}

	VWLC->UpdateSeatRangefinder(GetCSI(), TraceTransform, IgnoreActors);

	if (!GetOwnerCharacter()->IsLocalHuman())
	{
		return;
	}

	UWidgetComponent* SeatHUDComp = GetCurrentVehicle()->GetReticleSeatHUDComp(GetCSI());
	if (!SeatHUDComp)
	{
		return;
	}

	// Retrieve Hit and Component Data
	auto* WeaponSystem = VWLC->VehicleWeaponSystem.Find(GetCSI());

	FHitResult& HitResult = WeaponSystem->SeatWeaponSystemState.EquippedWeaponState.RaycastData.RangefinderData;
	TObjectPtr<UStaticMeshComponent> Quad = WeaponSystem->SeatWeaponSystemState.ReticleQuad.Get();

	FString SocketString = FString::Printf(TEXT("SC_%02d"), GetCSI());
	FName SocketName = FName(*SocketString);
	FVector StartLocation = GetCurrentVehicle()->VehicleMeshComponent->GetSocketLocation(SocketName);

	/**
	if (Quad)
	{
		FVector EyePos = StartLocation;	//FPCamera->GetComponentLocation();
		FVector TargetPos = HitResult.bBlockingHit ? HitResult.ImpactPoint : TraceTransform.GetLocation() + (TraceTransform.GetUnitAxis(EAxis::X) * 100000.0f);

		// Calculate where the eye-to-target line hits the HUD glass plane
		FVector IntersectionPoint = FMath::LinePlaneIntersection(EyePos, TargetPos, SeatHUDComp->GetComponentLocation(), SeatHUDComp->GetForwardVector());

		Quad->SetWorldLocation(IntersectionPoint);
	}
	**/
	FPlane HUDPlane = FPlane(SeatHUDComp->GetComponentLocation(), SeatHUDComp->GetForwardVector());
	if (Quad)
	{
		// 3. FIX PARALLAX: Determine what the eye point actually is for the player
		// If FreeAim, the player is look-controlling the camera. For others, they are looking through the fixed seat glass.


		// 4. FIX CONVERGENCE POINT: Establish exactly where the physical system hits
		FVector TargetImpactPos;
		if (HitResult.bBlockingHit)
		{
			TargetImpactPos = HitResult.ImpactPoint;
		}
		else
		{
			// Fallback if looking at the open sky: project out 1000 meters along the directional anchor axis
			TargetImpactPos = TraceTransform.GetLocation() + (TraceTransform.GetUnitAxis(EAxis::X) * 100000.0f);
		}

		// 5. PROJECT LINE UNTO HUD GLASS: Raycast from the actual player eye to the true impact point
		FVector IntersectionPoint;
		bool bIntersects = FMath::SegmentPlaneIntersection(
			PlayerEyePos,
			TargetImpactPos,
			HUDPlane,
			IntersectionPoint
		);

		if (bIntersects)
		{
			Quad->SetWorldLocation(IntersectionPoint);

			// Optional Quality of Life: Orient the quad face flat against the HUD glass plane
			//Quad->SetWorldRotation(SeatHUDComp->GetComponentRotation());

			// Ensure it stays visible when tracking cleanly
			if (!Quad->IsVisible())
			{
				Quad->SetVisibility(true);
			}
		}
		else
		{
			// If the trajectory convergence point falls entirely outside the viewport plane bounds, hide it
			Quad->SetVisibility(false);
		}
	}
}

void UCharacterVehicleManager::HandleViewMethod(int32 SeatIndex)
{
	if (!GetOwnerCharacter()->IsLocalHuman())		{ return; }
	const FVehicleTypeSeatDefinition& SeatTypeData = GetCurrentVehicle()->GetVehicleTypeSeatDefinition(SeatIndex);
	if (SeatTypeData.SeatRole != ESeatRole::DriverGunner && SeatTypeData.SeatRole != ESeatRole::Gunner)
	{
		HandleViewMethod_Default(SeatIndex);
		return;
	}

	GetCurrentVehicle()->SyncActiveCameraForSeat(SeatIndex);
	
	UCameraComponent* WeaponCam = GetCurrentVehicle()->GetSeatWeaponCam(SeatIndex);
	if (!WeaponCam)
	{
		HandleViewMethod_Default(SeatIndex);
		return;
	}
	
	TWeakObjectPtr<AActor> ViewTarget = GetCurrentVehicle()->VehicleLoadoutManager->GetCurrentViewTargetAtSeatIndex(SeatIndex);
	GetOwnerCharacter()->UpdateViewTarget(ViewTarget, WeaponCam);
}

void UCharacterVehicleManager::HandleViewMethod_Default(int32 SeatIndex)
{
	const FSeatData& SeatData = GetCurrentVehicle()->VehicleData->Seats[SeatIndex];
	switch (SeatData.ViewMethod)
	{
		case E_ViewMethod::Windowed:
			GetOwnerCharacter()->UpdateViewTarget(GetOwnerCharacter(), GetOwnerCharacter()->FPCamera);
			break;
		case E_ViewMethod::Remote:
		{
			GetCurrentVehicle()->SyncActiveCameraForSeat(SeatIndex);
			GetOwnerCharacter()->UpdateViewTarget(GetCurrentVehicle(), GetCurrentVehicle()->VehicleCurrentState.SeatStates[SeatIndex].DefaultCamera);
			break;
		}
	}
}

void UCharacterVehicleManager::ToggleCurrentViewMode()
{
	//it is assumed that if this is called this is a local human
	if (!GetInVehicle())	{ return; }
	if (GetCurrentSeatDefinition().ThirdPersonDefinition.AlternateViewType == EAlternateViewType::None)	{ return; }
	
	switch (GetCurrentSeatDefinition().ThirdPersonDefinition.AlternateViewType)
	{
		case EAlternateViewType::ThirdPerson:
		{
			switch (GetCurrentSeatData().ViewMethod)
			{
				case E_ViewMethod::Windowed:
					if (GetOwnerCharacter()->FPCamera->IsActive())
					{
						//FP --> TP
						//GetOwnerCharacter()->FPCamera->Deactivate();
						GetOwnerCharacter()->UpdateViewTarget(GetCurrentVehicle(), GetCurrentVehicle()->VehicleCurrentState.SeatStates[GetCSI()].TPCamera);
					}
					else 
					{
						//TP --> FP
						if (UCameraComponent* TPCam = GetCurrentVehicle()->VehicleCurrentState.SeatStates[GetCSI()].TPCamera)
						{
							TPCam->Deactivate();
						}
						GetOwnerCharacter()->UpdateViewTarget(GetOwnerCharacter(), GetOwnerCharacter()->FPCamera);
					}
					break;
				case E_ViewMethod::Remote:
					//in this case the toggling is done on vehicle side
					GetCurrentVehicle()->ToggleRemoteViewMode(GetCSI());	
					break;
			}
			break;
		}
		case EAlternateViewType::FirstPerson:
		{
			switch (GetCurrentSeatData().ViewMethod)
			{
				case E_ViewMethod::Remote:
					if (GetOwnerCharacter()->FPCamera->IsActive())
					{
						//FP --> Vehicle Remote Cam 
						//GetOwnerCharacter()->FPCamera->Deactivate();
						GetOwnerCharacter()->UpdateViewTarget(GetCurrentVehicle(), GetCurrentVehicle()->VehicleCurrentState.SeatStates[GetCSI()].DefaultCamera);
					}
					else
					{
						GetOwnerCharacter()->UpdateViewTarget(GetOwnerCharacter(), GetOwnerCharacter()->FPCamera);
					}
			}
			break;
		}
	}
	
	GetCurrentVehicle()->RefreshOccupantAudio();
}

#pragma region Getters

AVehicle_Base* UCharacterVehicleManager::GetCurrentVehicle()
{
	if (CharacterVehicleState.CurrentVehicle)
	{
		return CharacterVehicleState.CurrentVehicle;
	}
	else
	{
		return nullptr;
	}
}

int32& UCharacterVehicleManager::GetCSI()
{
	return CharacterVehicleState.CSI;
}

bool UCharacterVehicleManager::GetInVehicle()
{
	bool inVehicle = GetCurrentVehicle() != nullptr && GetCSI() != INDEX_NONE;
	return inVehicle;
}

const FVehicleTypeSeatDefinition& UCharacterVehicleManager::GetCurrentSeatDefinition()
{
	return GetCurrentVehicle()->GetVehicleTypeSeatDefinition(GetCSI());
}

const FSeatData& UCharacterVehicleManager::GetCurrentSeatData()
{
	return GetCurrentVehicle()->GetSeatData(GetCSI());
}

FSeatWeaponSystemState& UCharacterVehicleManager::GetCurrentSeatWeaponSystem()
{
	//assumes in a vehicle in a gunner seat
	return GetCurrentVehicle()->VehicleLoadoutManager->VehicleWeaponSystem.Find(GetCSI())->SeatWeaponSystemState;
}

USkeletalMeshComponent* UCharacterVehicleManager::GetActiveCharacterAttachTarget()
{
	if (GetCurrentSeatDefinition().SeatRole != ESeatRole::DriverGunner && GetCurrentSeatDefinition().SeatRole != ESeatRole::Gunner)
	{
		return GetCurrentVehicle()->VehicleMeshComponent;	//default
	}
	
	const FVehicleWeaponInstanceData& VWID = GetCurrentVehicle()->VehicleLoadoutManager->GetVWID(GetCSI(), GetCurrentVehicle()->VehicleLoadoutManager->GetCWIForSeat(GetCSI()), GetCurrentVehicle()->VehicleLoadoutManager->GetEquippedWeaponIDInSeat(GetCSI()));
	if (VWID.AttachmentInstanceData.bAttachCharacter && GetCurrentSeatData().ViewMethod  == E_ViewMethod::Windowed)
	{
		return GetCurrentSeatWeaponSystem().WeaponSystemMesh.Get();
	}
	
	return GetCurrentVehicle()->VehicleMeshComponent;
}

FName UCharacterVehicleManager::GetIKAttachSocket(bool Foot, bool Left)
{
	FString Bone = Foot ? FString("Foot") : FString("Hand");
	FString Side = Left ? FString("Left") : FString("Right");
	FString InitalString = FString::Printf(TEXT("%s_%s"), *Bone, *Side);
	FName IKAttachSocket = FName(*InitalString);
	
	if (GetCurrentSeatDefinition().SeatRole == ESeatRole::Gunner || GetCurrentSeatDefinition().SeatRole == ESeatRole::DriverGunner)
	{
		const FVehicleWeaponInstanceData& VWID  = GetCurrentVehicle()->VehicleLoadoutManager->GetVWID(GetCSI(), GetCurrentVehicle()->VehicleLoadoutManager->GetCWIForSeat(GetCSI()), GetCurrentVehicle()->VehicleLoadoutManager->GetEquippedWeaponIDInSeat(GetCSI()));
		USkeletalMeshComponent* WeaponSystemMesh = GetCurrentSeatWeaponSystem().WeaponSystemMesh.Get();
		if (VWID.AttachmentInstanceData.bAttachCharacter && WeaponSystemMesh)
		{
			return IKAttachSocket;	
		}
	}

	InitalString = FString::Printf(TEXT("%s_%s_%02d"), *Bone, *Side, GetCSI());
	return FName(*InitalString);
}

FTransform UCharacterVehicleManager::GetIKTransform(bool Foot, bool Left)
{
	FName IKAttachSocket = GetIKAttachSocket(Foot, Left);
	FTransform IKTransform = UBS2FunctionLibrary::CalculateIKTargetInVehicle(IKAttachSocket, GetActiveCharacterAttachTarget(), GetOwnerCharacter()->GetMesh());
	return IKTransform;
}

EAlternateViewType UCharacterVehicleManager::GetCurrentViewMode()
{
	//is only applicable when in a vehicle
	if (!GetCurrentVehicle())	{ return EAlternateViewType::None; }
	if (GetOwnerCharacter()->FPCamera->IsActive() || GetCurrentVehicle()->VehicleCurrentState.SeatStates[GetCSI()].DefaultCamera->IsActive())
	{
		return EAlternateViewType::FirstPerson;
	}
	if (GetCurrentVehicle()->VehicleCurrentState.SeatStates[GetCSI()].TPCamera->IsActive())
	{
		return EAlternateViewType::ThirdPerson;
	}
	return EAlternateViewType::None;
}

ACharacter_Base* UCharacterVehicleManager::GetOwnerCharacter()
{
	return Cast<ACharacter_Base>(GetOwner());
}

#pragma endregion


