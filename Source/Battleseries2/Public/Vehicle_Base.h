// Fill out your copyright notice in the Description page of Project Settings.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
// Interfaces MUST be included for inheritance
#include "Utilities/I_Interact.h"
#include "Utilities/I_VehicleDataAccessor.h"
#include "Utilities/I_Anims.h"
#include "Utilities/I_Damageable.h"
#include "Core/Weapons/I_LockOnTarget.h"
// Structs used by VALUE must be included
#include "Data/Vehicles/Data_Vehicle.h" 
#include "Data/Vehicles/VehicleDefaults.h"
#include "Data/Core/CoreTypes.h"
#include "Data/Vehicles/VehicleTypes.h"
// UBT/UHT requirements
#include "Core/Combat/VehicleHealthComponent.h"
#include "Engine/DataTable.h" 
#include "Vehicle_Base.generated.h"

class UChaosWheeledVehicleMovementComponent;
class UWidgetComponent;
class UCameraComponent;
class USpawnComponent;
class UVehicleLoadoutManager;
class UVehicleHealthComponent;
class USkeletalMeshComponent;
class USkeletalMesh;
class USplineComponent;
class USoundBase;
class ACharacter_Base;
class USaveSubsystem;
class UHUDSubsystem;
class UDataManagerSubsystem;
class UAnimInstance;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSeatsInitialized);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMeshReady);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnVehicleInitialized);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnVehicleYawUpdate, float, Yaw);		//broadcast when vehicle is turned/steered/yawed
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnVehicleSpeedUpdate, float, Speed);		//broadcast on when throttle input




USTRUCT(BlueprintType)
struct FVehicleStartingData
{
	GENERATED_BODY()

	//what this vehicle is on start
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	FName VehicleID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	bool PreviewVehicle = false;

	UPROPERTY(EditAnywhere, BlueprintReadwrite, Category = "Instance", meta = (tooltip = "if placed, vehicle will automatically follow this spline track"))
	USplineComponent* SplineTrack = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance", meta = (tooltip = "use to permanently occupy certain seats for lifetime of vehicle"))			
	TArray<int32> OccupiedSeats;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance", meta = (tooltip = "use to lock characters in seats, don't let them leave"))	
	TArray<int32> LockedSeats;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	FPlayerLoadoutConfig_Vehicle StartingVehicleLoadout = FPlayerLoadoutConfig_Vehicle();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance", meta = (tooltip = "if on, this will prevent any player/custom loadouts from being applied to the vehicle on enter of it for its lifetime"))
	bool LockLoadout = false;													
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")		
	float StartingHealth = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")			
	float KillSwitchTimer = -1.0f;
};

UCLASS()
class BATTLESERIES2_API AVehicle_Base : public APawn, public IInteract, public IVehicleDataAccessor, public ILockOnTarget, public IAnims, public IDamageable
{
	GENERATED_BODY()

public:
	// Sets default values for this pawn's properties
	AVehicle_Base();
	virtual void OnConstruction(const FTransform& Transform) override;

	//COMPONENTS
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Components")
	USkeletalMeshComponent* VehicleMeshComponent = nullptr;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Components")
	UWidgetComponent* InteractionWidgetComponent = nullptr;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Components")
	UChaosWheeledVehicleMovementComponent* ChaosVehicleMovement;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Components")
	UVehicleLoadoutManager* VehicleLoadoutManager;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Components")
	UVehicleHealthComponent* VehicleHealthComponent;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Components")
	USpawnComponent* SpawnComponent;

	//VARIABLES
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ExposeOnSpawn = "true"), Category = "__Instance")
	FVehicleStartingData VehicleStartingData = FVehicleStartingData();
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "__Runtime")
	FVehicleCurrentState VehicleCurrentState = FVehicleCurrentState();

	//Static Data
	const FVehicleData* VehicleData;			
	const FVehicleTypeDefinition* VehicleTypeDefintion;

	UPROPERTY(BlueprintAssignable, Category = "Event Dispatchers")
	FOnSeatsInitialized OnSeatsInitialized;
	UPROPERTY(BlueprintAssignable, Category = "Event Dispatchers")
	FOnMeshReady OnMeshReady;
	UPROPERTY(BlueprintAssignable, Category = "Event Dispatchers")
	FOnVehicleInitialized OnVehicleInitialized;

	UPROPERTY(BlueprintAssignable, Category = "Event Dispatchers")
	FOnVehicleYawUpdate OnVehicleYawUpdate;
	UPROPERTY(BlueprintAssignable, Category = "Event Dispatchers")
	FOnVehicleSpeedUpdate OnVehicleSpeedUpdate;
	

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	bool DebugChaos = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	bool DebugLoadout = false;



	//FUNCTIONS

#pragma region Factory
	//Ground Vehicle init functions
	UFUNCTION()
	void Init_Wheels(const FWheelSetup& WheelSetup);
	UFUNCTION(BlueprintCallable)
	void HandleChaosMovement(bool turnon);
	UFUNCTION()
	void Init_Chaos_VehicleSetup(const FVehicleSetup& VehicleSetup);
	UFUNCTION(BlueprintCallable)
	void Init_Chaos_VehicleInput(const FVehicleInput& VehicleInput);
	UFUNCTION(BlueprintCallable)
	void Init_VehicleAudio();
	UFUNCTION(BlueprintCallable)
	void Init_GroundVehicle();
	UFUNCTION(BlueprintCallable)
	void Init_Helicopter();
	UFUNCTION(BlueprintCallable)
	void Init_Jet_Chaos();

	UFUNCTION(BlueprintCallable)
	void Init_DefaultSeatRemoteCamera(int32 SeatIndex);
	UFUNCTION(BlueprintCallable)
	void Init_SeatDisplays(int32& SeatIndex);
	UFUNCTION(BlueprintCallable)
	void Init_SeatHUDComp(int32& SeatIndex, int32& DisplayIndex);
	UFUNCTION(BlueprintCallable)
	void Init_DisplayScreen(int32& SeatIndex, int32& DisplayIndex);
	UFUNCTION(BlueprintCallable)
	void Init_DisplayCam(int32& SeatIndex, int32& DisplayIndex);
	UFUNCTION(BlueprintCallable)
	void Init_ThirdPerson(int32 SeatIndex);
	UFUNCTION(BlueprintCallable)
	void Init_Seats();
	UFUNCTION(BlueprintCallable)
	void Init_VehicleMesh(USkeletalMesh* LoadedSkeletalMesh);
	UFUNCTION(BlueprintCallable)
	void Init_VehicleAnim(TSubclassOf<UAnimInstance> Anim_Class);
	UFUNCTION(BlueprintCallable)
	void Init_VehicleData();
	UFUNCTION(BlueprintCallable)
	void Init_DetermineVehicleBuildBehavior();
	UFUNCTION(BlueprintCallable)
	void Init_Vehicle();
	UFUNCTION(BlueprintCallable)
	void Init_Horn(USoundBase* HornAudio);
	UFUNCTION(BlueprintCallable)
	void Init_Vehicle_Preview();
	UFUNCTION(BlueprintCallable)
	void Init_VehicleMesh_Preview(USkeletalMesh* LoadedSkeletalMesh);
	
#pragma endregion
	
#pragma region Horn

	UFUNCTION(BlueprintCallable)
	void PlayHorn();
	UFUNCTION(BlueprintCallable)
	void StopHorn();
	
#pragma endregion

	//RUNTIME FUNCTIONS
	//Seats RUNTIME
	UFUNCTION(BlueprintCallable)
	int32 FindNextEmptySeat(int32 CSI);
	UFUNCTION(BlueprintCallable)
	void HandleOccupySeat(bool Occupy, bool LocalPlayer, int32 SeatIndex);

#pragma region Loadout
	UFUNCTION(BlueprintCallable)
	void ApplyLoadoutToSeat(int32 SeatIndex);
	UFUNCTION(BlueprintCallable)
	void ApplySavedOpticToSeat(int32 SeatIndex);
	UFUNCTION(BlueprintCallable)
	void ApplyLoadoutToVehicle();
	UFUNCTION(BlueprintCallable)
	void ApplyCamoToVehicle(FName CamoID);
	UFUNCTION()
	void ApplyCamoToAttachment(TWeakObjectPtr<UMeshComponent> Mesh, FName AttachmentID, FName CamoID);

	UFUNCTION(BlueprintCallable)
	void ClearLoadoutFromSeat(int32 SeatIndex);
	UFUNCTION(BlueprintCallable)
	void ClearEntireLoadoutFromVehicle();
#pragma endregion

	UFUNCTION(BlueprintCallable)
	void DropSeat(int32 SeatIndex);
	UFUNCTION(BlueprintCallable)
	void SetupNewSeat(int32 SeatIndex, bool isLocalHuman);
	UFUNCTION(BlueprintCallable)
	void SetupDriver(int32 SeatIndex);
	UFUNCTION()
	void DropDriver();
	UFUNCTION(BlueprintCallable)
	void SetupGunner(int32 SeatIndex);
	UFUNCTION(BlueprintCallable)
	void DropGunner(int32 SeatIndex);

#pragma region Cameras
	UFUNCTION(BlueprintCallable)
	void SyncActiveCameraForSeat(int32 SeatIndex);
	UFUNCTION(BlueprintCallable)
	void UpdateSeatActiveCamera(int32 SeatIndex, UCameraComponent* NewActiveCamera);
	UFUNCTION(BlueprintCallable)
	void DeactivateSeatCameras(int32 SeatIndex, int32 DeactivateCamMode);
	UFUNCTION(BlueprintCallable)
	void UpdateRemoteActiveCamPP(int32 SeatIndex, FPostProcessSettings PPSettings, float BlendWeight, UCameraComponent* Cam);
	UFUNCTION(BlueprintCallable)
	void ToggleRemoteViewMode(int32 SeatIndex);
#pragma endregion
	
	UFUNCTION(BlueprintCallable)
	void UpdateEngineAudio();
	UFUNCTION(BlueprintCallable)
	void RefreshOccupantAudio();
	UFUNCTION(BlueprintCallable)
	void UpdateEngine_GV(bool StartEngine, int32 SeatIndex);
	UFUNCTION(BlueprintCallable)
	void UpdateEngine_Heli(bool Spinup);
	UFUNCTION(BlueprintCallable)
	void UpdateRotorRPM(bool SpinUp);

#pragma region VehicleMovement 
	
	UFUNCTION(BlueprintCallable)
	void Input_HandleApplyThrottle(float ThrottleValue, int32 SeatIndex);		//called from seat
	UFUNCTION(BlueprintCallable)
	void Input_HandleReleaseThrottle(int32 SeatIndex);

	UFUNCTION(BlueprintCallable)
	void StartEngine();
	UFUNCTION(BlueprintCallable)
	void StopEngine();
	
#pragma region GroundVehicleMovement
	UFUNCTION(BlueprintCallable)
	void HandleApplyThrottle_GV(float InputValue, int32 SeatIndex);
	UFUNCTION(BlueprintCallable)
	void UpdateThrottle_GV_Forward(float InputValue);	
	UFUNCTION(BlueprintCallable)
	void UpdateThrottle_GV_Reverse(float InputValue);
	UFUNCTION(BlueprintCallable)
	void UpdateThrottle_GV_Stop(int32 SeatIndex);
	UFUNCTION(BlueprintCallable)
	void Input_UpdateSteering_GV(float SteeringValue, int32 SeatIndex);
#pragma endregion

#pragma region HeliFlight
	UFUNCTION(BlueprintCallable)
	void UpdateThrottle_Heli(float InputValue);
	UFUNCTION(BlueprintCallable)
	void UpdatePitch_Heli(float InputValue, int32 SeatIndex);
	UFUNCTION(BlueprintCallable)
	void UpdateYaw_Heli(float InputValue);
	UFUNCTION(BlueprintCallable)
	void UpdateRoll_Heli(float InputValue);
	UFUNCTION(BlueprintCallable)
	void UpdateMovement_Heli();
#pragma endregion

#pragma region JetFlight
	UFUNCTION(BlueprintCallable)
	void HandleThrottleInput_Jet(float InputValue);
	UFUNCTION(BlueprintCallable)
	void HandlePitchInput_Jet(float InputValue);
	UFUNCTION(BlueprintCallable)
	void HandleRollInput_Jet(float InputValue);

	UFUNCTION(BlueprintCallable)
	void UpdateThrottle_Jet_Chaos();
	UFUNCTION(BlueprintCallable)
	void UpdateThruster_Chaos(float Throttle);
	UFUNCTION(BlueprintCallable)
	void UpdatePitch_Jet_Chaos(float InputValue);
	UFUNCTION(BlueprintCallable)
	void UpdateRoll_Jet_Chaos(float InputValue);
	UFUNCTION(BlueprintCallable)
	void UpdateYaw_Jet_Chaos(float InputValue);
	UFUNCTION(BlueprintCallable)
	void AutoLevel_Jet();

	UFUNCTION(BlueprintCallable)
	void UpdateThrottle_Jet_Arcade();
	UFUNCTION(BlueprintCallable)
	void UpdatePitch_Jet_Arcade(float InputValue);
	UFUNCTION(BlueprintCallable)
	void UpdateRoll_Jet_Arcade(float InputValue);
#pragma endregion
	
#pragma endregion

	//Applying

	UFUNCTION(BlueprintCallable)
	void SetVehicleAndInit(FVehicleStartingData InputVehicleStartingData);		//used to hook in during runtime i guess? (also calls init/kicks off vehicle setup)

	UFUNCTION(BlueprintCallable)
	virtual void Interact_Implementation(ACharacter_Base* CharacterInteracting);
	

#pragma region Getters
	
	UFUNCTION(BlueprintCallable, BlueprintPure)
	int32 GetControlledTurret(int32 SeatIndex);
	UFUNCTION(BlueprintCallable, BlueprintPure)
	void GetTurretPitchRange(int32 TurretIndex, float& OutMin, float& OutMax, float& OutCurrent);
	UFUNCTION(BlueprintCallable, BlueprintPure)
	UCameraComponent* GetSeatWeaponCam(int32 SeatIndex);
	UFUNCTION(BlueprintCallable, BlueprintPure)
	UCameraComponent* GetRemoteActiveCam(int32 SeatIndex);
	UFUNCTION(BlueprintCallable, BlueprintPure)
	const FVehicleTypeSeatDefinition& GetVehicleTypeSeatDefinition(int32 SeatIndex);
	UFUNCTION(BlueprintCallable, BlueprintPure)
	const FSeatData& GetSeatData(int32 SeatIndex);

	TObjectPtr<UWidgetComponent> GetReticleSeatHUDComp(int32 SeatIndex);
	
	UFUNCTION(BlueprintCallable, BlueprintPure)
	bool IsLocalHumanAboard() const;
	UFUNCTION(BlueprintCallable)
	float GetCurrentSpeed();
	UFUNCTION(BlueprintCallable, BlueprintPure)
	float GetCurrentSpeed_Chaos();
	UFUNCTION(BlueprintCallable, BlueprintPure)
	float GetVehicleHealth()	{ return VehicleHealthComponent->VehicleHealthState.BaseHealthState.CurrentHealth; }
	UFUNCTION(BlueprintCallable, BlueprintPure)
	bool GetIsVehicleDestroyed()	{ return GetVehicleHealth() <= 0;}
	UFUNCTION(BlueprintCallable, BlueprintPure)
	bool IsInitialized() const { return VehicleCurrentState.bIsInitialized; }

#pragma region InterfaceGetters
	virtual USkeletalMeshComponent* GetMesh() const override;
	virtual FName GetVehicleID() const override;
	virtual const FVehicleData& GetVehicleData() const override;
	virtual const FVehicleCurrentState& GetVehicleState() const override;
	virtual AVehicle_Base& GetVehicle() override;
	virtual EActionType GetActionType_Implementation() override { return EActionType::Enter; };
	virtual EInteractType GetInteractionType_Implementation() override { return EInteractType::Hold; };
	virtual void GetInteractObjectInfo_Implementation(FText& ObjectName, TSoftObjectPtr<UTexture2D>& ObjectIcon) override;

	virtual bool GetIfCanLockOn_Implementation(const TArray<ETargetingCategory>& TargetingCategories, EHomingCapability HomingCapability) override;
	virtual EArmorType GetArmorType_Implementation() override;
	virtual float GetHitZoneMultiplier_Implementation(FName BoneName, FVector HitLocation) override;
#pragma endregion

#pragma region BlueprintWrapperGetters
	UFUNCTION(BlueprintCallable, BlueprintPure)
	FVehicleData GetVehicleData_BP() { return GetVehicleData(); }
	UFUNCTION(BlueprintCallable, BlueprintPure)
	FVehicleCurrentState GetVehicleState_BP() { return GetVehicleState(); }
#pragma endregion

#pragma endregion

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	
	void Init_Vehicle_Finalize();

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

private:
	FTimerHandle EngineUpdateTimer;
	FTimerHandle ThrottleTimer;
	

};
