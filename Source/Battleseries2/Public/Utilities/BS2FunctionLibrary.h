#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "Engine/StreamableManager.h"
#include "Engine/AssetManager.h"
#include "Engine/DataTable.h"
#include "Data/Vehicles/Data_Vehicle.h"
#include "Data/Items/Weapons/WeaponTypes.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "TimerManager.h"
#include "BS2FunctionLibrary.generated.h"

class UDataManagerSubsystem;
class UHUDSubsystem;
class USaveSubsystem;
class UProjectilePoolSubsystem;
class IVehicleDataAccessor;
class AProjectile_Base;

// free function in a namespace: belongs to nothing (including this class)
UCLASS()
class BATTLESERIES2_API UBS2FunctionLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:

	// UBS2FunctionLibrary
	UFUNCTION(BlueprintCallable, Category = "Battleseries | Tools")
	static float MetersToUU(float Meters) { return Meters * 100.f; }
	UFUNCTION(BlueprintCallable, Category = "Battleseries | Tools")
	static float UUToMeters(float UU) { return UU / 100.f; }
	
	UFUNCTION(BlueprintCallable, Category = "Battleseries | Tools")
	static FVector CalculateEndpoint(const FTransform StartTransform, float Distance);
	// multi sphere trace (Visibility) along StartTransform's forward vector; OutEndpoint = where the trace ended (use as the aim point when nothing was hit)
	UFUNCTION(BlueprintCallable, Category = "Battleseries | Tools")
	static bool PerformSphereTrace(const UObject* WorldContextObject, const FTransform& StartTransform, TArray<FHitResult>& OutHits, FVector& OutEndpoint, const TArray<AActor*>& ActorsToIgnore, float Radius, float Distance, bool Debug);
	UFUNCTION(BlueprintCallable, Category = "Battleseries | Tools")
	static bool PerformLineTrace(const UObject* WorldContextObject, const FTransform& StartTransform, FHitResult& OutHit, TArray<AActor*> ActorsToIgnore, bool Debug);
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Battleseries | Tools")
	static float GetDesiredAnimMontagePlayRate(UAnimMontage* AnimMontage, float DesiredAnimDuration);
	UFUNCTION(BlueprintCallable, Category = "Battleseries | Tools")
	static void PlayAnimMontageAtDesiredDuration(UAnimInstance* AnimInstance, UAnimMontage* AnimMontage, float DesiredAnimDuration);
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Battleseries | Tools")
	static float GetDesiredAnimSequencePlayRate(UAnimSequence* AnimSequence, float DesiredAnimDuration);
	UFUNCTION(BlueprintCallable, Category = "Battleseries | Tools")
	static void PlayAnimSequenceAtDesiredDuration(USkeletalMeshComponent* MeshComp, UAnimSequence* AnimSequence, float DesiredAnimDuration, bool bLooping);
	UFUNCTION(BlueprintCallable, Category = "Battleseries | Tools")
	static FTransform GetSightOffset(UAnimInstance* AnimInstance, FTransform SightTransform, float CameraDistance, FTransform CameraTransform);
	
#pragma region SoftPath Gathering
	// --- Soft path gathering (C++ only, no UFUNCTION: templates can't be reflected) ---
	static void AppendPath(TArray<FSoftObjectPath>& Out, const FSoftObjectPath& Path)
	{
		if (Path.IsValid()) { Out.AddUnique(Path); }
	}

	template<typename T>
	static void AppendPath(TArray<FSoftObjectPath>& Out, const TSoftObjectPtr<T>& Asset)
	{
		if (!Asset.IsNull()) { Out.AddUnique(Asset.ToSoftObjectPath()); }
	}

	template<typename T>
	static void AppendPath(TArray<FSoftObjectPath>& Out, const TSoftClassPtr<T>& Class)
	{
		if (!Class.IsNull()) { Out.AddUnique(Class.ToSoftObjectPath()); }
	}

	template<typename T>
	static void AppendPath(TArray<FSoftObjectPath>& Out, const TArray<T>& Assets)
	{
		for (const T& Asset : Assets) { AppendPath(Out, Asset); }
	}

	template<typename... TAssets>
	static TArray<FSoftObjectPath> GatherPaths(const TAssets&... Assets)	// "TAssets&..." = function parameter pack: any number of ARGUMENTS, one per type 
	{
		TArray<FSoftObjectPath> Out;
		(AppendPath(Out, Assets), ...);
		return Out;
	}
#pragma endregion
	
	UFUNCTION(BlueprintCallable, Category = "Vehicle|HUD")
    static void ConvertNamesToVehicleTypes(const TArray<FName>& VehicleTypeNames, TArray<EVehicleType>& OutVehicleTypes);

    // Convert enum value to its literal string name (not DisplayName)
    UFUNCTION(BlueprintCallable, Category = "Vehicle|HUD")
    static FString GetVehicleTypeLiteralString(EVehicleType VehicleType);

#pragma region SingletonGetters
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Battleseries | Subsystems")
    static UDataManagerSubsystem* GetDataSubsystem(const UObject* WorldContextObject);
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Battleseries | Subsystems")
    static UHUDSubsystem* GetHUDSubsystem(const UObject* WorldContextObject);
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Battleseries | Subsystems")
    static USaveSubsystem* GetSaveSubsystem(const UObject* WorldContextObject);
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Battleseries | Subsystems")
    static UProjectilePoolSubsystem* GetProjectileSystem(const UObject* WorldContextObject);
	static FStreamableManager* GetStreamableManager(const UObject* WorldContextObject);
#pragma endregion
	
    static IVehicleDataAccessor* GetVehicleAccessor(AActor* TargetActor);
	
#pragma region ComponentCreation
	
	UFUNCTION(BlueprintCallable, Category = "Battleseries")
	static UCameraComponent* CreateAndAttachCamera(UObject* Owner, USceneComponent* AttachTarget, FName SocketName);
	UFUNCTION(Category = "Battleseries")
	static TWeakObjectPtr<UStaticMeshComponent> CreateAndAttachStaticMesh(UObject* Owner, USceneComponent* AttachTarget, UStaticMesh* Mesh, FName SocketName, EFirstPersonPrimitiveType FPPrimitiveType, ECollisionEnabled::Type CollisionEnabled, bool CastShadow);
	
	UFUNCTION(Category = "Battleseries")
	static TWeakObjectPtr<USceneCaptureComponent2D> CreateAndAttach2DSCCOfClass(TSubclassOf<USceneCaptureComponent2D> CaptureClass, UObject* Owner, USceneComponent* AttachTarget, FName SocketName, UTextureRenderTarget2D* TextureRenderTarget, ESceneCaptureSource CaptureSource, bool bCaptureEveryFrame, FName OpticID = NAME_None);
	template <typename T = USceneCaptureComponent2D>
	static T* CreateAndAttach2DSCC(UObject* Owner, USceneComponent* AttachTarget, FName SocketName, UTextureRenderTarget2D* TextureRenderTarget, ESceneCaptureSource CaptureSource, bool bCaptureEveryFrame, FName OpticID = NAME_None)
	{
		static_assert(TIsDerivedFrom<T, USceneCaptureComponent2D>::Value, "T must derive from USceneCaptureComponent2D");
		return Cast<T>(CreateAndAttach2DSCCOfClass(T::StaticClass(), Owner, AttachTarget, SocketName, TextureRenderTarget, CaptureSource, bCaptureEveryFrame, OpticID));
	}
	
	
	UFUNCTION(BlueprintCallable, Category = "Battleseries | Weapon Functions")
	static UAudioComponent* CreateAudioComp(const UObject* WorldContextObject, AActor* Owner, USceneComponent* AttachTarget, TSoftObjectPtr<UMetaSoundSource> MetaSound);
	
#pragma endregion
	
#pragma region WeaponFunctions

    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Battleseries | Weapon Functions")
    static float GetFireRate(float RateOfFire);

	UFUNCTION(BlueprintCallable)
	static bool GetLockOnTrace(TArray<FHitResult>& InHits, FHitResult& OutHit, const FWeaponHomingData& HomingData);
    UFUNCTION()
    static FTransform GetMuzzleTransform(FName MuzzleSocketName, TWeakObjectPtr<USkeletalMeshComponent> SocketMesh);
	
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Battleseries | Weapon Functions")
    static FVector CalculateRawAimDirection(FHitResult TraceData, FVector MuzzleLocation);
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Battleseries | Weapon Functions")
	static FVector CalculateAimDirection(FHitResult TraceData, FTransform MuzzleTransform, float MaxOffAxisAngleDegrees);
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Battleseries | Weapon Functions")
	static FVector CalculateFinalAimDirection(FHitResult TraceData, FTransform MuzzleTransform, AActor* FiringActor, float MaxInwardAngleDegrees, float MaxOutwardAngleDegrees);
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Battleseries | Weapon Functions")
	static float GetInwardSign(FVector MuzzleLocation, AActor* FiringActor);
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Battleseries | Weapon Functions")
	static float DetermineMaxOffAxisAngle(const FVector& RawAimDirection, const FVector& ActorRightVector, float InwardSign, float MaxInwardAngleDegrees, float MaxOutwardAngleDegrees);
    UFUNCTION()
    static FVector GetAimDirectionFromMuzzle(FHitResult TraceData, FName MuzzleSocketName, TWeakObjectPtr<USkeletalMeshComponent> WeaponMesh);
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Battleseries | Weapon Functions")
	static FVector GetAimDirectionFromMuzzle_BP(FHitResult TraceData, FName MuzzleSocketName, USkeletalMeshComponent* WeaponMesh);
    UFUNCTION(Category = "Battleseries | Weapon Functions")
    static FSimMunition_Runtime CreateSimProjectile(FName MunitionID, class APlayerState* InstigatorPlayerState, TArray<AActor*> IgnoredActors, FVector MuzzleLocation, float MuzzleSpeed, float GravityScale, FVector AimDirection, UProjectilePoolSubsystem* ProjectileSubsystem);
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Battleseries | Weapon Functions")
    static void CalculateReload(int32 MagSize, int32 CAM, int32 CRA, int32& OutCAM, int32& OutCRA);
    UFUNCTION(BlueprintCallable, Category = "Battleseries | Weapon Functions")
    static int32 UpdateCurrentAmmoInMag(FWeaponState& CurrentWeapon, int32 AmmoDelta, int32 MagSize);
	UFUNCTION(BlueprintCallable, Category = "Battleseries | Weapon Functions")
	static int32 UpdateCurrentReserveAmmo(FWeaponState& CurrentWeapon, int32 CRADelta, int32 MRA);
	UFUNCTION(BlueprintCallable, Category = "Battleseries | Weapon Functions")
	static bool GetIfWeaponShouldBeAbleToFire(FWeaponState& WeaponState);
	UFUNCTION(BlueprintCallable, Category = "Battleseries | Weapon Functions")
	static void HandleIfWeaponCanFire(FWeaponState& CurrentWeapon);
    UFUNCTION(BlueprintCallable, Category = "Battleseries | Weapon Functions")
    static void UpdateWeaponIndex(TArray<FWeaponState> Weapons, int32 InCurrentWeaponIndex, int32& OutNewWeaponIndex);
	UFUNCTION(Category = "Battleseries | Weapon Functions")
	static void UpdateWACData(TWeakObjectPtr<UAudioComponent> WAC, float RPM, FWeaponAudioData WeaponAudioData);
	UFUNCTION()
	static void HandleStartWAC(TWeakObjectPtr<UAudioComponent> WAC, FWeaponState& CurrentWeapon);
	UFUNCTION(Category = "Battleseries | Weapon Functions")
	static void StartWAC(TWeakObjectPtr<UAudioComponent> WAC, int32 AvailableShots);
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Battleseries | Weapon Functions")
	static int32 GetMaxMagSize(bool canRoundbeChambered, int32 BaseMagSize);
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Battleseries | Weapon Functions")
	static bool GetIfWeaponCanReload(FWeaponState Weapon, bool canRoundbeChambered, int32 BaseMagSize);

	static void StartLockingOn(UObject* WorldContextObject, FTimerDelegate& LockOnDelegate, float AcquireTime, AActor* HitActor, FLockOnState& LockOnState, bool UpdateHUD, TSubclassOf<UUserWidget> IndicatorReticle);
	static void LockOn(UObject* WorldContextObject, FWeaponState& WeaponState, bool UpdateHUD, EHomingCapability HomingCapability, UAudioComponent* WAC = nullptr);
	static void StartCancelLockOn(UObject* WorldContextObject, FTimerDelegate& LockOnDelegate, FLockOnState& LockOnState, float ElapsedTime, bool UpdateHUD);
	static void CancelLockOn(UObject* WorldContextObject, FWeaponState& WeaponState, bool UpdateHUD, EHomingCapability HomingCapability, UAudioComponent* WAC = nullptr);
	static void PromoteLockOnStatus(UObject* WorldContextObject, FWeaponState& WeaponState, const FWeaponHomingData& HomingData, const FHitResult& LockOnHit, UAudioComponent* WAC, bool UpdateHUD, FTimerDelegate OnLockAcquired);
	static void DemoteLockOnStatus(UObject* WorldContextObject, FLockOnState& LockOnState, UAudioComponent* WAC, bool UpdateHUD, FTimerDelegate OnLockLost);
	static void UpdateLockOnIndicator(UObject* WorldContextObject, const FHitResult& LockOnHit, const FLockOnState& LockOnState, bool UpdateHUD);
	static bool GetCanLockOn(const FWeaponHomingData& HomingData, AActor* HitActor);
	static bool GetIfLockOnInRange(const FWeaponHomingData& HomingData, float Distance);
	static bool GetCanLockOn_Final(const FWeaponHomingData& HomingData, FHitResult HitResult);
	static void UpdateManuallyGuidedMunition(const FHitResult& HitResult, TWeakObjectPtr<AProjectile_Base> Projectile, FVector Endpoint);
	static void HandleInFlightManuallyGuidedMunitions(FWeaponState& WeaponState, const FHitResult& HitResult, FVector Endpoint);
	
	static TWeakObjectPtr<AProjectile_Base> ShootUnmountedMunitionActor(APawn* FiringPawn, TArray<AActor*> ActorsToIgnore, FVector AimDirection, FTransform MuzzleTransform, FName MunitionID, EHomingCapability HomingCapability, FLockOnState LockOnState, FHitResult HitResult);
	
	static void SetupMunitionGuidance(TWeakObjectPtr<AProjectile_Base> FiredProjectile, EHomingCapability HomingCapability, FLockOnState& LockOnState, FHitResult& HitResult);
	
#pragma endregion
	
	UFUNCTION(BlueprintCallable, BlueprintPure)
	static float UpdateRotorOffset(float DeltaTime, float RotorRPM, float CurrentOffset);
	UFUNCTION(BlueprintCallable, BlueprintPure)
	static float UpdateIKAlphaInVehicle(float DeltaTime, float CurrentIKAlpha, TArray<FName> HandSockets, USkeletalMeshComponent* VehicleMesh);
	UFUNCTION(BlueprintCallable, BlueprintPure)
	static FTransform CalculateIKTargetInVehicle(FName SocketName, USkeletalMeshComponent* VehicleMesh, USkeletalMeshComponent* CharacterMesh);
	
	UFUNCTION(BlueprintCallable)
	static TArray<FVector2D> CreateTurretStates(AVehicle_Base* Vehicle);
	
	UFUNCTION(BlueprintCallable)
	static void UpdateGadgetInventory(FGadgetState& Gadget, int32 InventoryDelta, int32 MaxInventoryCount);
	
#pragma region OpticFunctions
	UFUNCTION(BlueprintCallable, Category = "Battleseries | Optic Functions")
    static void HandleUpdateOptic(float inDefaultFOV, float inOpticMagnfication, float& OutOpticFOV, const FPostProcessSettings& inPostProcessData, FPostProcessSettings& OutPostProcessSettings, float& OutPostProcessWeight);
	UFUNCTION(BlueprintCallable, Category = "Battleseries | Optic Functions")
	static void UpdateOptic_PP(const FPostProcessSettings& inSettings, const float& inWeight, FPostProcessSettings& OutSettings, float& OutWeight);
	
#pragma endregion

	
	
    UFUNCTION(BlueprintCallable, Category = "Battleseries | Optic Functions")
    static void RotateList(int32 ItemTotal, int32& CurrentIndex);
	
	UFUNCTION(Category = "Battleseries")
	static void UpdateAudioCompArrayParameter(TWeakObjectPtr<UAudioComponent> AC, TArray<TSoftObjectPtr<USoundWave>> AudioList, FName ParameterName);
	
	UFUNCTION(BlueprintCallable, Category = "Battleseries | Combat")
	static void HandleApplyMunitionDamage(UWorld* World, FBaseMunitionState& BaseMunitionState, FVector CurrentLocation, const FHitResult& HitResult);
	UFUNCTION(BlueprintCallable, Category = "Battleseries | Combat")
	static void ApplyExplosiveMunitionDamage(UWorld* World, FBaseMunitionState& BaseMunitionState, FVector CurrentLocation, const FHitResult& HitResult);
	
	UFUNCTION(BlueprintCallable, Category = "Battleseries | Combat")
	static float CalculateMunitionDmg(float Distance, const FHitResult& HitResult, const FMunitionDamageData& MunitionDamageData);
	UFUNCTION(BlueprintCallable, Category = "Battleseries | Combat")
	static EArmorType GetObjectArmorType(AActor* Actor);
	

	UFUNCTION(BlueprintCallable, Category = "Battleseries | Combat")
	static bool TakeDmg(float Damage, float& CurrentHealth);
};
