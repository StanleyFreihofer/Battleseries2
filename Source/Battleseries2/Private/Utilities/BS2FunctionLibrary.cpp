#include "Utilities/BS2FunctionLibrary.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/OverlapResult.h"
#include "Kismet/GameplayStatics.h"
#include "Blueprint/UserWidget.h"
#include "Components/SceneCaptureComponent2D.h"
#include "DrawDebugHelpers.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Data/Items/Weapons/WeaponDefaults.h"
#include "Data/Items/Weapons/WeaponTypes.h"
#include "Data/Items/Weapons/ProjectileTypes.h"
#include "Utilities/BS2FunctionLibrary.h"

#include "Vehicle_Base.h"
#include "Utilities/DataManagerSubsystem.h"
#include "Utilities/ProjectilePoolSubsystem.h"
#include "Utilities/HUDSubsystem.h"
#include "Save/SaveSubsystem.h"
#include "Utilities/I_VehicleDataAccessor.h"
#include "Components/AudioComponent.h"
#include "Camera/CameraComponent.h"
#include "Core/Weapons/I_LockOnTarget.h"
#include "Core/Weapons/VehicleLoadoutManager.h"
#include "Core/Weapons/Projectiles/Projectile_Base.h"
#include "Data/Data_Optics.h"
#include "Data/Items/Gadgets/GadgetTypes.h"
#include "Data/Items/Weapons/Data_Projectile.h"
#include "Data/Vehicles/VehicleDefaults.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/KismetMathLibrary.h"
#include "Utilities/I_Damageable.h"
#include "VerseVM/VVMJson.h"

bool UBS2FunctionLibrary::PerformSphereTraceMulti(const UObject* WorldContextObject, const FTransform StartTransform, TArray<FHitResult>& OutHits, TArray<AActor*> ActorsToIgnore, float Radius, float Distance, bool Debug)
{
	UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
	FVector Startpoint = StartTransform.GetLocation();
	FVector GetRotationXVector = StartTransform.GetRotation().Rotator().Vector();
	FVector Endpoint = GetRotationXVector * Distance + Startpoint;

	FCollisionQueryParams Params;
	FCollisionShape SphereShape = FCollisionShape::MakeSphere(Radius);
	Params.AddIgnoredActors(ActorsToIgnore);
	EDrawDebugTrace::Type DebugTrace = Debug ? EDrawDebugTrace::ForOneFrame : EDrawDebugTrace::None;					//<--namespaced enum

	return UKismetSystemLibrary::SphereTraceMulti(
		WorldContextObject,
		Startpoint,
		Endpoint,
		Radius,
		UEngineTypes::ConvertToTraceType(ECC_Visibility),
		false,              // bTraceComplex
		ActorsToIgnore,
		DebugTrace,
		OutHits,
		true,               // bIgnoreSelf
		FLinearColor::Red,  // Trace Color
		FLinearColor::Green,// Hit Color
		0.0f                // Draw Time
	);
	return false;
}

bool UBS2FunctionLibrary::PerformLineTrace(const UObject* WorldContextObject, const FTransform& StartTransform, FHitResult& OutHit, TArray<AActor*> ActorsToIgnore, bool Debug)
{
	//if calling from any actor, WorldContextObject = this/self
	UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
	FVector Startpoint = StartTransform.GetLocation();
	FVector GetRotationXVector = StartTransform.GetRotation().Rotator().Vector();
	FVector Endpoint = GetRotationXVector * 50000.0f + Startpoint;

	FCollisionQueryParams Params;
	Params.AddIgnoredActors(ActorsToIgnore);
	bool bDidHit = World->LineTraceSingleByChannel(OutHit, Startpoint, Endpoint, ECC_Visibility, Params);
	if (Debug)
	{
		DrawDebugLine(World, Startpoint, Endpoint, bDidHit ? FColor::Green : FColor::Red, false, 0.1f, 0, 0.02f);
	}

	return bDidHit;
}

float UBS2FunctionLibrary::GetDesiredAnimMontagePlayRate(UAnimMontage* AnimMontage, float DesiredAnimDuration)
{
	if (DesiredAnimDuration <= 0.f) { return 1.0f; }
	float AnimPlayRate = AnimMontage->GetPlayLength() / DesiredAnimDuration;
	return AnimPlayRate;
}

void UBS2FunctionLibrary::PlayAnimMontageAtDesiredDuration(UAnimInstance* AnimInstance, UAnimMontage* AnimMontage, float DesiredAnimDuration)
{
	float AnimPlayRate = GetDesiredAnimMontagePlayRate(AnimMontage, DesiredAnimDuration);
	AnimInstance->Montage_Play(AnimMontage, AnimPlayRate);
}

float UBS2FunctionLibrary::GetDesiredAnimSequencePlayRate(UAnimSequence* AnimSequence, float DesiredAnimDuration)
{
	if (DesiredAnimDuration <= 0.f) { return 1.0f; }
	return AnimSequence->GetPlayLength() / DesiredAnimDuration;
}

void UBS2FunctionLibrary::PlayAnimSequenceAtDesiredDuration(USkeletalMeshComponent* MeshComp, UAnimSequence* AnimSequence, float DesiredAnimDuration, bool bLooping)
{
	MeshComp->PlayAnimation(AnimSequence, bLooping);
	UAnimSingleNodeInstance* SingleNode = MeshComp->GetSingleNodeInstance();
	SingleNode->SetPlayRate(GetDesiredAnimSequencePlayRate(AnimSequence, DesiredAnimDuration));
}

FTransform UBS2FunctionLibrary::GetSightOffset(UAnimInstance* AnimInstance, FTransform SightTransform, float CameraDistance, FTransform CameraTransform)
{
	const FTransform MeshWorldTransform = AnimInstance->GetOwningComponent()->GetComponentTransform();
	CameraTransform.SetScale3D(FVector::OneVector);
	const FTransform MeshRelativeToCamera = MeshWorldTransform.GetRelativeTransform(CameraTransform);

	const FTransform TargetInCameraSpace(FQuat::Identity, FVector(CameraDistance, 0.f, 0.f));

	SightTransform.SetScale3D(FVector::OneVector);
	return SightTransform.Inverse() * TargetInCameraSpace * MeshRelativeToCamera.Inverse();
}

void UBS2FunctionLibrary::ConvertNamesToVehicleTypes(const TArray<FName>& VehicleTypeNames, TArray<EVehicleType>& OutVehicleTypes)
{
	OutVehicleTypes.Empty();
	for (const FName& VehicleTypeName : VehicleTypeNames)
	{
		//FString VehicleTypeString = RowName.ToString();

		//EVehicleType VehicleType = EVehicleType::VE_None; //default/fallback
		
		int64 FoundEnum = StaticEnum<EVehicleType>()->GetValueByName(VehicleTypeName);
		if (FoundEnum != INDEX_NONE)
		{
			OutVehicleTypes.Add(static_cast<EVehicleType>(FoundEnum));
			//return FoundEnum;
		}
		
	}
}

FString UBS2FunctionLibrary::GetVehicleTypeLiteralString(EVehicleType VehicleType)
{
	// Use StaticEnum to look up the name
	UEnum* EnumPtr = StaticEnum<EVehicleType>();
	if (!EnumPtr)
	{
		return FString("Invalid");
	}

	// Get the literal enum name (e.g. "IFV", "Tank", etc.)
	return EnumPtr->GetNameStringByValue(static_cast<int64>(VehicleType));
}

#pragma region Subsystems

UDataManagerSubsystem* UBS2FunctionLibrary::GetDataSubsystem(const UObject* WorldContextObject)
{
	//return WorldContextObject->GetWorld()->GetGameInstance()->GetSubsystem<UDataManagerSubsystem>();
	UDataManagerSubsystem* DS = WorldContextObject->GetWorld()->GetGameInstance()->GetSubsystem<UDataManagerSubsystem>();
	checkf(DS, TEXT("No DataManagerSubsystem - is GameInstanceClass (Maps & Modes) set to BP_GameInstance_Base?"));
	return DS;
}

UHUDSubsystem* UBS2FunctionLibrary::GetHUDSubsystem(const UObject* WorldContextObject)
{
	return WorldContextObject->GetWorld()->GetFirstLocalPlayerFromController()->GetSubsystem<UHUDSubsystem>();
}

USaveSubsystem* UBS2FunctionLibrary::GetSaveSubsystem(const UObject* WorldContextObject)
{
	return WorldContextObject->GetWorld()->GetGameInstance()->GetSubsystem<USaveSubsystem>();
}

UProjectilePoolSubsystem* UBS2FunctionLibrary::GetProjectileSystem(const UObject* WorldContextObject)
{
	return WorldContextObject->GetWorld()->GetSubsystem<UProjectilePoolSubsystem>();
}

IVehicleDataAccessor* UBS2FunctionLibrary::GetVehicleAccessor(AActor* TargetActor)
{
	return Cast<IVehicleDataAccessor>(TargetActor);
}

#pragma endregion

UCameraComponent* UBS2FunctionLibrary::CreateAndAttachCamera(UObject* Owner, USceneComponent* AttachTarget, FName SocketName)
{
	UCameraComponent* Cam = NewObject<UCameraComponent>(Owner);
	Cam->SetAutoActivate(false);
	Cam->SetActive(false);
	//Cam->bCameraMeshHiddenInGame = false;
	Cam->SetupAttachment(AttachTarget, SocketName);
	Cam->RegisterComponent();
	return Cam;
}

TWeakObjectPtr<UStaticMeshComponent> UBS2FunctionLibrary::CreateAndAttachStaticMesh(UObject* Owner, USceneComponent* AttachTarget, UStaticMesh* Mesh, FName SocketName, EFirstPersonPrimitiveType FPPrimitiveType, ECollisionEnabled::Type CollisionEnabled, bool CastShadow)
{
	TWeakObjectPtr<UStaticMeshComponent> NewSM = NewObject<UStaticMeshComponent>(Owner);                                                     
	NewSM->FirstPersonPrimitiveType = FPPrimitiveType;                                                                     
	NewSM->RegisterComponent();                
	NewSM->SetCollisionEnabled(CollisionEnabled);	
	NewSM->CastShadow = CastShadow;
	NewSM->AttachToComponent(AttachTarget, FAttachmentTransformRules::SnapToTargetIncludingScale, SocketName);      
	if (Mesh)
	{
		NewSM->SetStaticMesh(Mesh);   	
	}
	return NewSM.Get();                                                                                 
}

TWeakObjectPtr<USceneCaptureComponent2D> UBS2FunctionLibrary::CreateAndAttach2DSCCOfClass(TSubclassOf<USceneCaptureComponent2D> CaptureClass, UObject* Owner, USceneComponent* AttachTarget, FName SocketName, UTextureRenderTarget2D* TextureRenderTarget, ESceneCaptureSource CaptureSource, bool bCaptureEveryFrame, FName OpticID)
{
	TWeakObjectPtr<USceneCaptureComponent2D> New2DSCC = NewObject<USceneCaptureComponent2D>(Owner, CaptureClass);

	if (AttachTarget)
	{
		New2DSCC->AttachToComponent(AttachTarget, FAttachmentTransformRules::SnapToTargetIncludingScale, SocketName);    
	}
	New2DSCC->TextureTarget = TextureRenderTarget;
	New2DSCC->CaptureSource = CaptureSource;
	New2DSCC->bCaptureEveryFrame = bCaptureEveryFrame;
	if (OpticID != NAME_None)
	{
		New2DSCC->CaptureSource = ESceneCaptureSource::SCS_FinalColorHDR;                // post chain only runs for FinalColor sources
		New2DSCC->ShowFlags.SetPostProcessing(true);                 // on by default; set it explicitly anyway
		New2DSCC->ShowFlags.SetPostProcessMaterial(true);            // needed if FLIR is a post-process material (blendable)
		const FPostProcessSettings& PPSettings = GetDataSubsystem(Owner)->GetOpticDataRow(OpticID)->OpticPPSettings;
		UpdateOptic_PP(PPSettings, 1.f, New2DSCC->PostProcessSettings, New2DSCC->PostProcessBlendWeight);
		New2DSCC->bAlwaysPersistRenderingState = true;    
	}
	New2DSCC->RegisterComponent();
	return New2DSCC.Get();
}

#pragma region WeaponFunctions

UAudioComponent* UBS2FunctionLibrary::CreateAudioComp(const UObject* WorldContextObject, AActor* Owner, USceneComponent* AttachTarget, TSoftObjectPtr<UMetaSoundSource> MetaSound)
{
	UAudioComponent* NewAudioComp = NewObject<UAudioComponent>(Owner);
	NewAudioComp->SetupAttachment(AttachTarget);
	NewAudioComp->RegisterComponent();
	//TSoftObjectPtr<UDA_WeaponDefaults> WeaponDefaults = GetDataSubsystem(WorldContextObject)->WeaponDefaultsDAAsset;
	NewAudioComp->SetSound(MetaSound.LoadSynchronous());
	NewAudioComp->bAutoActivate = false;
	return NewAudioComp;
}

float UBS2FunctionLibrary::GetFireRate(float RateOfFire)
{
	RateOfFire = 60 / RateOfFire;
	return RateOfFire;
}

bool UBS2FunctionLibrary::PerformWeaponSphereTrace(const UObject* WorldContextObject, const FTransform& StartTransform, TArray<FHitResult>& OutHits, TArray<AActor*> ActorsToIgnore, float Radius, bool Debug)
{
	//if calling from any actor, WorldContextObject = this/self
	UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
	FVector Startpoint = StartTransform.GetLocation();
	FVector GetRotationXVector = StartTransform.GetRotation().Rotator().Vector();
	FVector Endpoint = GetRotationXVector * 1000000.0f + Startpoint;			//(1000000 = 6 miles)

	FCollisionQueryParams Params;
	FCollisionShape SphereShape = FCollisionShape::MakeSphere(Radius);
	Params.AddIgnoredActors(ActorsToIgnore);
	EDrawDebugTrace::Type DebugTrace = Debug ? EDrawDebugTrace::ForOneFrame : EDrawDebugTrace::None;

	UKismetSystemLibrary::SphereTraceMulti(WorldContextObject, Startpoint, Endpoint, Radius,UEngineTypes::ConvertToTraceType(ECC_Visibility), false, ActorsToIgnore, DebugTrace, OutHits, true);

	return OutHits.Num() > 0;
	/**
	return UKismetSystemLibrary::SphereTraceSingle(
		WorldContextObject,
		Startpoint,
		Endpoint,
		Radius,
		UEngineTypes::ConvertToTraceType(ECC_Visibility),
		false,              // bTraceComplex
		ActorsToIgnore,
		DebugTrace,
		OutHit,
		true,               // bIgnoreSelf
		FLinearColor::Red,  // Trace Color
		FLinearColor::Green,// Hit Color
		0.0f                // Draw Time
	);
	**/

	//return bDidHit;
}

bool UBS2FunctionLibrary::GetLockOnTrace(TArray<FHitResult>& InHits, FHitResult& OutHit, const FWeaponHomingData& HomingData)
{
	for (const FHitResult& Hit : InHits)          // sorted nearest to farthest, blocker last
	{
		if (GetCanLockOn_Final(HomingData, Hit))
		{
			OutHit = Hit;
			return true;
		}
	}

	OutHit = FHitResult();
	return false;
}

FTransform UBS2FunctionLibrary::GetMuzzleTransform(FName MuzzleSocketName, TWeakObjectPtr<USkeletalMeshComponent> SocketMesh)
{
	FTransform SocketTransform;
	SocketTransform = SocketMesh->GetSocketTransform(MuzzleSocketName, RTS_World);
	return SocketTransform;
}

FVector UBS2FunctionLibrary::CalculateRawAimDirection(FHitResult TraceData, FVector MuzzleLocation)
{
	FVector TargetPoint = TraceData.bBlockingHit ? TraceData.ImpactPoint : TraceData.TraceEnd;
	FVector RawAimDirection = (TargetPoint - MuzzleLocation).GetSafeNormal();
	return RawAimDirection;
}

FVector UBS2FunctionLibrary::CalculateAimDirection(FHitResult TraceData, FTransform MuzzleTransform, float MaxOffAxisAngleDegrees)
{
	FVector RawAimDirection = CalculateRawAimDirection(TraceData, MuzzleTransform.GetLocation());
	
	//clamp raw direction at a max cone angle around the muzzle's forward vector
	//if ideal shot exceeds that cone, cap it at the cone edge
	const FVector MuzzleForward = MuzzleTransform.GetRotation().GetForwardVector();
	const float CosMaxAngle = FMath::Cos(FMath::DegreesToRadians(MaxOffAxisAngleDegrees));
	const float CosCurrentAngle = FVector::DotProduct(RawAimDirection, MuzzleForward);
	
	if (CosCurrentAngle >= CosMaxAngle)
	{
		return RawAimDirection; // within the firing cone, use as-is
	}
	
	const FVector Perpendicular = (RawAimDirection - MuzzleForward * CosCurrentAngle).GetSafeNormal();
	const FVector ClampedDirection = MuzzleForward * CosMaxAngle + Perpendicular * FMath::Sin(FMath::DegreesToRadians(MaxOffAxisAngleDegrees));
	return ClampedDirection;
}

FVector UBS2FunctionLibrary::CalculateFinalAimDirection(FHitResult TraceData, FTransform MuzzleTransform, AActor* FiringActor, float MaxInwardAngleDegrees, float MaxOutwardAngleDegrees)
{
	float InwardSign = GetInwardSign(MuzzleTransform.GetLocation(), FiringActor);
	FVector RawAimDirection = CalculateRawAimDirection(TraceData, MuzzleTransform.GetLocation());
	float MaxOffAxisAngleDegrees = DetermineMaxOffAxisAngle(RawAimDirection, FiringActor->GetActorRightVector(), InwardSign, MaxInwardAngleDegrees, MaxOutwardAngleDegrees);
	FVector FinalAimDirection = CalculateAimDirection(TraceData, MuzzleTransform, MaxOffAxisAngleDegrees);
	
	return FinalAimDirection;
}

float UBS2FunctionLibrary::GetInwardSign(FVector MuzzleLocation, AActor* FiringActor)
{
	const FVector Location = FiringActor->GetActorLocation();
	const FVector RightVector = FiringActor->GetActorRightVector();
	const float LateralOffset = FVector::DotProduct(MuzzleLocation - Location, RightVector);
	const float InwardSign = (LateralOffset > 0.f) ? -1.f : 1.f;
	
	return InwardSign;
	// right-mounted pod: inward = toward vehicle's left (negative right), so InwardSign = -1
	// left-mounted pod: inward = toward vehicle's right (positive), so InwardSign = +1
}

float UBS2FunctionLibrary::DetermineMaxOffAxisAngle(const FVector& RawAimDirection, const FVector& ActorRightVector, float InwardSign, float MaxInwardAngleDegrees, float MaxOutwardAngleDegrees)
{
	const float LateralComponent = FVector::DotProduct(RawAimDirection, ActorRightVector);
	const bool bLeaningInward = FMath::Sign(LateralComponent) == InwardSign;
	return bLeaningInward ? MaxInwardAngleDegrees : MaxOutwardAngleDegrees;
}

FVector UBS2FunctionLibrary::GetAimDirectionFromMuzzle(FHitResult TraceData, FName MuzzleSocketName, TWeakObjectPtr<USkeletalMeshComponent> WeaponMesh)
{
	FVector MuzzleLocation = GetMuzzleTransform(MuzzleSocketName, WeaponMesh).GetLocation();
	FVector AimDirection = CalculateRawAimDirection(TraceData, MuzzleLocation);
	return AimDirection;
}

FVector UBS2FunctionLibrary::GetAimDirectionFromMuzzle_BP(FHitResult TraceData, FName MuzzleSocketName, USkeletalMeshComponent* WeaponMesh)
{
	return GetAimDirectionFromMuzzle(TraceData, MuzzleSocketName, TWeakObjectPtr<USkeletalMeshComponent>(WeaponMesh));
}

FSimMunition_Runtime UBS2FunctionLibrary::CreateSimProjectile(FName MunitionID, class APlayerState* InstigatorPlayerState, TArray<AActor*> IgnoredActors, FVector MuzzleLocation, float MuzzleSpeed, float GravityScale, FVector AimDirection, UProjectilePoolSubsystem* ProjectileSubsystem)
{
	FSimMunition_Runtime NewSimulatedProjectile = FSimMunition_Runtime();
	NewSimulatedProjectile.BaseMunitionState.MunitionID = MunitionID;
	NewSimulatedProjectile.BaseMunitionState.IgnoredActors = IgnoredActors;
	NewSimulatedProjectile.BaseMunitionState.FireOrigin = MuzzleLocation;
	NewSimulatedProjectile.CurrentLocation = MuzzleLocation;
	NewSimulatedProjectile.CurrentVelocity = AimDirection * MuzzleSpeed;
	NewSimulatedProjectile.GravityScale = GravityScale;
	ProjectileSubsystem->AddNewSimProjectile(NewSimulatedProjectile);
	return NewSimulatedProjectile;
}

void UBS2FunctionLibrary::CalculateReload(int32 MagSize, int32 CAM, int32 CRA, int32& OutCAM, int32& OutCRA)
{
	//need max reserve ammo input?
	int32 BulletsFiredFromMag = MagSize - CAM;
	int32 BulletsToLoad = FMath::Min(BulletsFiredFromMag, CRA);
	OutCRA = CRA - BulletsToLoad;
	OutCAM = CAM + BulletsToLoad;
}

int32 UBS2FunctionLibrary::UpdateCurrentAmmoInMag(FWeaponState& CurrentWeapon, int32 AmmoDelta, int32 MagSize)
{
	//can be used for firing or resupplying logic
	return CurrentWeapon.UpdateCurrentAmmoinMag(AmmoDelta, MagSize);
}

int32 UBS2FunctionLibrary::UpdateCurrentReserveAmmo(FWeaponState& CurrentWeapon, int32 CRADelta, int32 MRA)
{
	return CurrentWeapon.UpdateCurrentReserveAmmo(CRADelta, MRA);
}

bool UBS2FunctionLibrary::GetIfWeaponShouldBeAbleToFire(FWeaponState& WeaponState)
{
	//doesnt update can fire and doesnt check canFire
	//can be used to update canFire
	return WeaponState.CanWeaponFire();
}

void UBS2FunctionLibrary::HandleIfWeaponCanFire(FWeaponState& CurrentWeapon)
{
	CurrentWeapon.HandleCanWeaponFire();
}

void UBS2FunctionLibrary::UpdateWeaponIndex(TArray<FWeaponState> Weapons, int32 InCurrentWeaponIndex, int32& OutNewWeaponIndex)
{
	//REPLACE WITH ROTATE LIST
	OutNewWeaponIndex = (InCurrentWeaponIndex + 1) % Weapons.Num();
}

void UBS2FunctionLibrary::UpdateWACData(TWeakObjectPtr<UAudioComponent> WAC, float RPM, FWeaponAudioData WeaponAudioData)
{
	/**
	WAC.Get()->SetFloatParameter(FName("Data_RPM"), RPM);
	WAC.Get()->SetBoolParameter(FName("Data_Multishot"), WeaponAudioData.bMultiShot);
	if (!WeaponAudioData.GunshotLoop.IsEmpty())
	{
		UpdateAudioCompArrayParameter(WAC, WeaponAudioData.GunshotLoop, FName("Data_FireLoopAudio"));
	}
	if (!WeaponAudioData.MechanicalPunch.IsEmpty())
	{
		UpdateAudioCompArrayParameter(WAC, WeaponAudioData.MechanicalPunch, FName("Data_Punch"));
	}
	if (!WeaponAudioData.MetalCycle.IsEmpty())
	{
		UpdateAudioCompArrayParameter(WAC, WeaponAudioData.MetalCycle, FName("Data_Metal"));
	}
	if (!WeaponAudioData.InteriorTail.IsEmpty())
	{
		UpdateAudioCompArrayParameter(WAC, WeaponAudioData.InteriorTail, FName("Data_Tail"));
	}
	**/
}

void UBS2FunctionLibrary::HandleStartWAC(TWeakObjectPtr<UAudioComponent> WAC, FWeaponState& CurrentWeapon)
{
	if (CurrentWeapon.CurrentFireMode == EFireMode::Single)
	{
		StartWAC(WAC, 1);
	}
	else
	{
		StartWAC(WAC, CurrentWeapon.CurrentAmmoinMag);
	}
}

void UBS2FunctionLibrary::StartWAC(TWeakObjectPtr<UAudioComponent> WAC, int32 AvailableShots)
{
	WAC.Get()->Activate();
	WAC.Get()->SetIntParameter(FName("State_AvailableShots"), AvailableShots);
	//WAC.Get()->SetTriggerParameter(FName("Event_StartFire"));
}

int32 UBS2FunctionLibrary::GetMaxMagSize(bool canRoundbeChambered, int32 BaseMagSize)
{
	return canRoundbeChambered ? BaseMagSize + 1 : BaseMagSize;
}

bool UBS2FunctionLibrary::GetIfWeaponCanReload(FWeaponState Weapon, bool canRoundbeChambered, int32 BaseMagSize)
{
	return Weapon.CanWeaponReload(canRoundbeChambered, BaseMagSize);
}

#pragma region LockOn

void UBS2FunctionLibrary::StartLockingOn(UObject* WorldContextObject, FTimerDelegate& LockOnDelegate, float AcquireTime, AActor* HitActor, FLockOnState& LockOnState, bool UpdateHUD, TSubclassOf<UUserWidget> IndicatorReticle)
{
	WorldContextObject->GetWorld()->GetTimerManager().SetTimer(LockOnState.LockOnTimer, LockOnDelegate, AcquireTime, false);			//binding should've happened before hand
	LockOnState.AcquiredTargetComp = HitActor->GetRootComponent();
	LockOnState.CurrentLockStatus = ELockOnState::IsLockingOn;
	if (UpdateHUD)
	{
		if (IndicatorReticle == nullptr)	{ return; }
		GetHUDSubsystem(HitActor)->SpawnLockOnIndicator(IndicatorReticle);
	}
}

void UBS2FunctionLibrary::LockOn(UObject* WorldContextObject, FWeaponState& WeaponState, bool UpdateHUD, EHomingCapability HomingCapability, UAudioComponent* WAC)
{
	WeaponState.LockOnState.CurrentLockStatus = ELockOnState::IsLockedOn;
	WorldContextObject->GetWorld()->GetTimerManager().ClearTimer(WeaponState.LockOnState.LockOnTimer);

	if (GetIfWeaponShouldBeAbleToFire(WeaponState) && HomingCapability == EHomingCapability::RequireLockOn)
	{
		WeaponState.canFire = true;
	}

	if (WAC)
	{
		WAC->SetTriggerParameter(FName("Event_LockOn"));
	}

	if (UpdateHUD)
	{
		GetHUDSubsystem(WorldContextObject)->UpdateLockOnIndicatorStatus(WeaponState.LockOnState.CurrentLockStatus);
	}
}

void UBS2FunctionLibrary::StartCancelLockOn(UObject* WorldContextObject, FTimerDelegate& LockOnDelegate, FLockOnState& LockOnState, float ElapsedTime, bool UpdateHUD)
{
	float FinalElapsedTime = ElapsedTime;
	if (WorldContextObject->GetWorld()->GetTimerManager().IsTimerActive(LockOnState.LockOnTimer))
	{
		FinalElapsedTime = WorldContextObject->GetWorld()->GetTimerManager().GetTimerElapsed(LockOnState.LockOnTimer);
	}
	WorldContextObject->GetWorld()->GetTimerManager().SetTimer(LockOnState.LockOnTimer, LockOnDelegate, FinalElapsedTime, false);
	LockOnState.CurrentLockStatus = ELockOnState::IsLosingLock;
	
	if (UpdateHUD)
	{
		GetHUDSubsystem(WorldContextObject)->UpdateLockOnIndicatorStatus(LockOnState.CurrentLockStatus);
	}
}

void UBS2FunctionLibrary::CancelLockOn(UObject* WorldContextObject, FWeaponState& WeaponState, bool UpdateHUD, EHomingCapability HomingCapability, UAudioComponent* WAC)
{
	WeaponState.LockOnState.CurrentLockStatus = ELockOnState::NotLockingOn;
	WeaponState.LockOnState.AcquiredTargetComp = nullptr;
	WorldContextObject->GetWorld()->GetTimerManager().ClearTimer(WeaponState.LockOnState.LockOnTimer);

	if (GetIfWeaponShouldBeAbleToFire(WeaponState) && HomingCapability == EHomingCapability::RequireLockOn)
	{
		WeaponState.canFire = false;
	}

	if (WAC)
	{
		WAC->SetTriggerParameter(FName("Event_StopLockingOn"));
	}

	if (UpdateHUD)
	{
		GetHUDSubsystem(WorldContextObject)->UpdateLockOnIndicatorStatus(WeaponState.LockOnState.CurrentLockStatus);
		GetHUDSubsystem(WorldContextObject)->RemoveWidget(GetHUDSubsystem(WorldContextObject)->LockOnIndicator);
	}
}

void UBS2FunctionLibrary::PromoteLockOnStatus(UObject* WorldContextObject, FWeaponState& WeaponState, const FWeaponHomingData& HomingData, const FHitResult& LockOnHit, UAudioComponent* WAC, bool UpdateHUD, FTimerDelegate OnLockAcquired)
{
	switch (WeaponState.LockOnState.CurrentLockStatus)
	{
		case ELockOnState::NotLockingOn:
			StartLockingOn(WorldContextObject, OnLockAcquired, HomingData.AcquireTime, LockOnHit.GetActor(), WeaponState.LockOnState, UpdateHUD, HomingData.IndicatorReticle);
			if (WAC)
			{
				HandleStartWAC(WAC, WeaponState);
				WAC->SetTriggerParameter(FName("Event_LockingOn"));
			}
			break;
		case ELockOnState::IsLockingOn:
		case ELockOnState::IsLockedOn:
			UpdateLockOnIndicator(WorldContextObject, LockOnHit, WeaponState.LockOnState, UpdateHUD);
			break;
		case ELockOnState::IsLosingLock:
			//DO SOMETHING HERE!!!!!!!!!!!!!!!!!!!!!!!
			break;
	}
}

void UBS2FunctionLibrary::DemoteLockOnStatus(UObject* WorldContextObject, FLockOnState& LockOnState, UAudioComponent* WAC, bool UpdateHUD, FTimerDelegate OnLockLost)
{
	//null actor or an actor that cant be locked on to
	switch (LockOnState.CurrentLockStatus)
	{
		case ELockOnState::IsLockingOn:
		case ELockOnState::IsLockedOn:
			StartCancelLockOn(WorldContextObject, OnLockLost, LockOnState, 1.0f, UpdateHUD);		//<---make actual data
			if (WAC)
			{
				WAC->SetTriggerParameter(FName("Event_StopLockOn"));
			}
			//interface to target
			//do something to incrementally lose lock, not outright cancel it
			//when completely lost lock, null target, set lock state to notlockingon
			break;
	}
}

void UBS2FunctionLibrary::UpdateLockOnIndicator(UObject* WorldContextObject, const FHitResult& LockOnHit, const FLockOnState& LockOnState, bool UpdateHUD)
{
	if (LockOnHit.GetActor()->GetRootComponent() != LockOnState.AcquiredTargetComp)
	{
		UE_LOG(LogTemp, Warning, TEXT("[BS2FL::UpdateLockOnIndicator] DifferentTarget"));
	}
	if (UpdateHUD)
	{
		GetHUDSubsystem(WorldContextObject)->UpdateLockOnIndicatorPosition(LockOnHit.GetActor()->GetRootComponent()->GetSocketLocation(FName("LockOn")));
	}
}

bool UBS2FunctionLibrary::GetCanLockOn(const FWeaponHomingData& HomingData, AActor* HitActor)
{
	bool canLockOn = false;
	if (HitActor && HitActor->GetClass()->ImplementsInterface(ULockOnTarget::StaticClass()))
	{
		canLockOn = ILockOnTarget::Execute_GetIfCanLockOn(HitActor, HomingData.CanTarget, HomingData.HomingCapability);
	}
	return canLockOn;
}

bool UBS2FunctionLibrary::GetIfLockOnInRange(const FWeaponHomingData& HomingData, float Distance)
{
	bool inRange = HomingData.LockOnRange <= 0 || Distance <= HomingData.LockOnRange;
	return inRange;
}

bool UBS2FunctionLibrary::GetCanLockOn_Final(const FWeaponHomingData& HomingData, FHitResult HitResult)
{
	bool canLockOn = GetCanLockOn(HomingData, HitResult.GetActor());
	bool inRange = GetIfLockOnInRange(HomingData, HitResult.Distance);
	return inRange && canLockOn;
}

#pragma endregion

#pragma region Munitions

void UBS2FunctionLibrary::UpdateManuallyGuidedMunition(FHitResult HitResult, TWeakObjectPtr<AProjectile_Base> Projectile)
{
	FVector TargetLocation = HitResult.bBlockingHit ? HitResult.ImpactPoint : HitResult.TraceEnd;
	Projectile->UpdateManualHoming(TargetLocation);
}

void UBS2FunctionLibrary::HandleInFlightManuallyGuidedMunitions(FWeaponState& WeaponState, FHitResult HitResult)
{
	//handle in flight manually guided munitions
	WeaponState.InFlightProjectiles.RemoveAll([](const TWeakObjectPtr<AProjectile_Base>& Projectile)
	{
		return !Projectile.IsValid() || Projectile->IsHidden();
	});
	for (TWeakObjectPtr<AProjectile_Base> InFlightProjectile : WeaponState.InFlightProjectiles)
	{
		UpdateManuallyGuidedMunition(HitResult, InFlightProjectile);
	}
}

TWeakObjectPtr<AProjectile_Base> UBS2FunctionLibrary::ShootUnmountedMunitionActor(APawn* FiringPawn, TArray<AActor*> ActorsToIgnore, FVector AimDirection, FTransform MuzzleTransform, FName MunitionID, EHomingCapability HomingCapability, FLockOnState LockOnState, FHitResult HitResult)
{
	TWeakObjectPtr<AProjectile_Base> FiredProjectile = GetProjectileSystem(FiringPawn)->AcquireProjectileFromPool(MunitionID);
	//vehicle/character ignore projectile
	Cast<UPrimitiveComponent>(FiringPawn->GetRootComponent())->IgnoreActorWhenMoving(FiredProjectile.Get(), true);
	FiringPawn->MoveIgnoreActorAdd(FiredProjectile.Get());
	FiredProjectile.Get()->MoveIgnoreActorAdd(FiringPawn);
	for (AActor* Actor : ActorsToIgnore)
	{
		//projectile ignore vehicle
		FiredProjectile->UpdateCollisionIgnores(Actor);
		FiredProjectile->MoveIgnoreActorAdd(Actor);
	}
	SetupMunitionGuidance(FiredProjectile, HomingCapability, LockOnState, HitResult);
	FiredProjectile->SetActorTransform(MuzzleTransform);
	FiredProjectile->FireMunition(AimDirection);
	
	return FiredProjectile;
}

void UBS2FunctionLibrary::SetupMunitionGuidance(TWeakObjectPtr<AProjectile_Base> FiredProjectile, EHomingCapability HomingCapability, FLockOnState& LockOnState, FHitResult& HitResult)
{
	switch (HomingCapability)
	{
		case EHomingCapability::GPSGuidance:
			FVector TargetLocation = HitResult.bBlockingHit ? HitResult.ImpactPoint : HitResult.TraceEnd;
			FiredProjectile.Get()->UpdateHomingPoint(TargetLocation);
			break;
	}
	if (LockOnState.AcquiredTargetComp.IsValid())
	{
		FiredProjectile->ProjectileMovementComponent->HomingTargetComponent = LockOnState.AcquiredTargetComp.Get();
	}
}

#pragma endregion 

float UBS2FunctionLibrary::UpdateRotorOffset(float DeltaTime, float RotorRPM, float CurrentOffset)
{
	float A = (DeltaTime * RotorRPM) + CurrentOffset;
	return FMath::Modulo(A, 360);
}

float UBS2FunctionLibrary::UpdateIKAlphaInVehicle(float DeltaTime, float CurrentIKAlpha, TArray<FName> HandSockets, USkeletalMeshComponent* VehicleMesh)
{
	TArray<FName> Sockets;
	if (HandSockets.IsValidIndex(0))	{ Sockets.Add(HandSockets[0]); }
	if (HandSockets.IsValidIndex(1))	{ Sockets.Add(HandSockets[1]); }
	bool PickA = true;
	for (FName Socket : HandSockets)
	{
 		if (!VehicleMesh->DoesSocketExist(Socket))
		{
			PickA = false;
		}
	}
	
	float Target = FMath::FloatSelect(PickA, 1.f, 0.f);
	
	float NewIKAlpha = FMath::FInterpTo(CurrentIKAlpha, Target, DeltaTime, 8.f);
	return NewIKAlpha;
}

FTransform UBS2FunctionLibrary::CalculateIKTargetInVehicle(FName SocketName, USkeletalMeshComponent* VehicleMesh, USkeletalMeshComponent* CharacterMesh)
{
	const FTransform SocketWorld = VehicleMesh->GetSocketTransform(SocketName, RTS_World);
	FTransform SocketRelative = SocketWorld.GetRelativeTransform(CharacterMesh->GetComponentTransform());
	return FTransform (SocketRelative.GetRotation(), SocketWorld.GetLocation(), SocketWorld.GetScale3D());
}

TArray<FVector2D> UBS2FunctionLibrary::CreateTurretStates(AVehicle_Base* Vehicle)
{
	if (!Vehicle || !Vehicle->VehicleLoadoutManager) { return TArray<FVector2D>(); }
	return Vehicle->VehicleLoadoutManager->TurretStates;
}

void UBS2FunctionLibrary::UpdateGadgetInventory(FGadgetState& Gadget, int32 InventoryDelta, int32 MaxInventoryCount)
{
	Gadget.CurrentInventory = FMath::Clamp(Gadget.CurrentInventory + InventoryDelta, 0, MaxInventoryCount);
}

void UBS2FunctionLibrary::HandleUpdateOptic(float inDefaultFOV, float inOpticMagnfication, float& OutOpticFOV, const FPostProcessSettings& inPostProcessData, FPostProcessSettings& OutPostProcessSettings, float& OutPostProcessWeight)
{
	//Handles both Post Process (thermal, night vision, etc.) and FOV changes for optics
	if (inPostProcessData.WeightedBlendables.Array.Num() > 0)
	{
		UpdateOptic_PP(inPostProcessData, 1.f, OutPostProcessSettings, OutPostProcessWeight);
	}
	else
	{
		UpdateOptic_PP(FPostProcessSettings(), 0.f, OutPostProcessSettings, OutPostProcessWeight);
	}
	OutOpticFOV = inDefaultFOV / inOpticMagnfication;
}

void UBS2FunctionLibrary::UpdateOptic_PP(const FPostProcessSettings& inSettings, const float& inWeight, FPostProcessSettings& OutSettings, float& OutWeight)
{
	OutSettings = inSettings;
	OutWeight = inWeight;
}

void UBS2FunctionLibrary::RotateList(int32 ItemTotal, int32& CurrentIndex)
{
	int32 NewIndex = (CurrentIndex + 1) % ItemTotal;
	CurrentIndex = NewIndex;
}

void UBS2FunctionLibrary::UpdateAudioCompArrayParameter(TWeakObjectPtr<UAudioComponent> AC, TArray<TSoftObjectPtr<USoundWave>> AudioList, FName ParameterName)
{
	TArray<UObject*> LoadedWaves;
	for (const TSoftObjectPtr<USoundWave>& SoftWave : AudioList)
	{
		TObjectPtr<USoundWave> Wave = SoftWave.LoadSynchronous();
		LoadedWaves.Add(Wave);
	}
	AC.Get()->SetObjectArrayParameter(ParameterName, LoadedWaves);
}

#pragma region CombatFunctions

void UBS2FunctionLibrary::HandleApplyMunitionDamage(UWorld* World, FBaseMunitionState& BaseMunitionState, FVector CurrentLocation, const FHitResult& HitResult)
{
	const FMunitionDamageData& MunitionDamageData = GetDataSubsystem(World)->GetMunitionDataRow(BaseMunitionState.MunitionID)->MunitionDamageData;
	
	switch (MunitionDamageData.DamageCategory)
	{
		case EDamageCategory::Ballistic:
			{
				//ApplyBallisticMunitionDamage
				float Distance = FVector::Dist(BaseMunitionState.FireOrigin, CurrentLocation);
				FVector Direction = (CurrentLocation - BaseMunitionState.FireOrigin).GetSafeNormal();
				TObjectPtr<AActor> HitActor = HitResult.GetActor();
				float FinalBaseDamage = CalculateMunitionDmg(Distance, HitResult, MunitionDamageData);
				UGameplayStatics::ApplyPointDamage(HitActor, FinalBaseDamage, Direction, HitResult, nullptr, nullptr, UDamageType::StaticClass());
				break;
			}
		case EDamageCategory::Explosive:
			ApplyExplosiveMunitionDamage(World, BaseMunitionState, CurrentLocation, HitResult);
			break;
	}
}

void UBS2FunctionLibrary::ApplyExplosiveMunitionDamage(UWorld* World, FBaseMunitionState& BaseMunitionState, FVector CurrentLocation, const FHitResult& HitResult)
{
	const FMunitionDamageData& MunitionDamageData = GetDataSubsystem(World)->GetMunitionDataRow(BaseMunitionState.MunitionID)->MunitionDamageData;
	
	// 1. gather everything in the outer radius
	TArray<FOverlapResult> Overlaps;
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
	ObjectParams.AddObjectTypesToQuery(ECC_Vehicle);
	ObjectParams.AddObjectTypesToQuery(ECC_PhysicsBody);
	AActor* DirectHitActor = HitResult.GetActor();

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ApplyExplosion), false, nullptr);
	World->OverlapMultiByObjectType(Overlaps, CurrentLocation, FQuat::Identity, ObjectParams, FCollisionShape::MakeSphere(MunitionDamageData.ExplosiveDamageData.OuterRadius), QueryParams);

	// 2. dedupe (one actor can return several components)
	TSet<AActor*> Targets;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		if (AActor* Actor = Overlap.GetActor()) { Targets.Add(Actor); }
	}
	
	float Distance = FVector::Dist(BaseMunitionState.FireOrigin, CurrentLocation);

	// 3. direct hit: full damage * multiplier, then excluded from the radial pass
	if (IsValid(DirectHitActor))
	{
		float CalculatedBaseDamage = CalculateMunitionDmg(Distance, HitResult, MunitionDamageData);
		const float DirectHitDamage = CalculatedBaseDamage * MunitionDamageData.ExplosiveDamageData.DirectHitDamageMultiplier;
		UGameplayStatics::ApplyDamage(DirectHitActor, DirectHitDamage, nullptr, nullptr, UDamageType::StaticClass());
		Targets.Remove(DirectHitActor);
	}

	// 4. radial pass
	for (AActor* Target : Targets)
	{
		const FVector TargetLoc = Target->GetActorLocation();

		// line of sight (gate on Blast.bRequiresLineOfSight once added)
		FHitResult Block;
		FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(ExplosionLOS), false, nullptr);
		TraceParams.AddIgnoredActor(Target);
		if (World->LineTraceSingleByChannel(Block, CurrentLocation, TargetLoc, ECC_Visibility, TraceParams)) { continue; }

		const float FullDamage = MunitionDamageData.BaseDamageData.CalculateFinalBaseDamage(0.f, GetObjectArmorType(Target));
		const float Dist  = FVector::Dist(CurrentLocation, TargetLoc);
		const float Alpha = FMath::Clamp((Dist - MunitionDamageData.ExplosiveDamageData.InnerRadius) / FMath::Max(MunitionDamageData.ExplosiveDamageData.OuterRadius - MunitionDamageData.ExplosiveDamageData.InnerRadius, 1.f), 0.f, 1.f);
		const float FinalExplosiveDamage = FMath::Lerp(FullDamage, MunitionDamageData.ExplosiveDamageData.MinimumDamage, FMath::Pow(1.f - Alpha, MunitionDamageData.ExplosiveDamageData.DamageFalloffExponent));

		if (FinalExplosiveDamage > 0.f)
		{
		    UGameplayStatics::ApplyDamage(Target, FinalExplosiveDamage, nullptr, nullptr, UDamageType::StaticClass());
		}
	}
}

float UBS2FunctionLibrary::CalculateMunitionDmg(float Distance, const FHitResult& HitResult, const FMunitionDamageData& MunitionDamageData)
{
	EArmorType TargetArmorType = EArmorType::Infantry;
	float HitzoneMultiplier = 1.0f;
	TObjectPtr<AActor> HitActor = HitResult.GetActor();
	FString EnumString;
	
	TargetArmorType = GetObjectArmorType(HitActor);
	if (HitActor->GetClass()->ImplementsInterface(UDamageable::StaticClass()))
	{
		HitzoneMultiplier = IDamageable::Execute_GetHitZoneMultiplier(HitActor, HitResult.BoneName, HitResult.ImpactPoint);
		
		const UEnum* EnumPtr = StaticEnum<EArmorType>();
		EnumString = EnumPtr->GetDisplayNameTextByValue((int64)TargetArmorType).ToString();
		UE_LOG(LogTemp, Warning, TEXT("[BS2FunctionLibrary::HandleApplyDamage] ArmoryType = %s, HitzoneMultiplier = %f"), *EnumString, HitzoneMultiplier);
	}
		
	float BaseDamage = MunitionDamageData.BaseDamageData.CalculateFinalBaseDamage(Distance, TargetArmorType);				
	float FinalDamage = BaseDamage * HitzoneMultiplier;
	
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			10.0f,
			FColor::Cyan,
			FString::Printf(TEXT("Damage Dealt = %f, HitzoneMultipler = %f, ArmorType = %s, BaseDmg = %f, "), FinalDamage, HitzoneMultiplier, *EnumString, MunitionDamageData.BaseDamageData.BaseDamage)
		);
	}
	
	return FinalDamage;
}

EArmorType UBS2FunctionLibrary::GetObjectArmorType(AActor* Actor)
{
	if (!IsValid(Actor) || !Actor->Implements<UDamageable>()) { return EArmorType::Infantry; }
	EArmorType TargetArmorType = EArmorType::Infantry;
	if (Actor->GetClass()->ImplementsInterface(UDamageable::StaticClass()))
	{
		TargetArmorType = IDamageable::Execute_GetArmorType(Actor);
	}
	return TargetArmorType;
}

bool UBS2FunctionLibrary::TakeDmg(float Damage, float& CurrentHealth)
{
	//damage should be final damage/damage after all modifiers to it have been calculated.
	Damage = FMath::Abs(Damage);
	UE_LOG(LogTemp, Warning, TEXT("[BS2FunctionLibrary::TakeDmg] Damage = %f"), Damage);

	bool HealthDepleted = false;
	CurrentHealth = FMath::Clamp(CurrentHealth - Damage, 0.0f, CurrentHealth);

	UE_LOG(LogTemp, Warning, TEXT("[BS2FunctionLibrary::TakeDmg] CurrentHealth = %f"), CurrentHealth);
	if (CurrentHealth == 0.0f)
	{
		HealthDepleted = true;
	}
	return HealthDepleted;
}

#pragma endregion

