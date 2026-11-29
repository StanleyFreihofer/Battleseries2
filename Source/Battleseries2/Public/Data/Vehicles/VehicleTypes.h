#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Components/WidgetComponent.h"
#include "VehicleTypes.generated.h"

USTRUCT(BlueprintType)
struct FSeatDisplayState
{
	GENERATED_BODY()
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	TObjectPtr<UWidgetComponent> SeatHUDComponent = nullptr;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	TObjectPtr<USceneCaptureComponent2D> DisplayCamera = nullptr;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	TObjectPtr<UStaticMeshComponent> Display = nullptr;
};

USTRUCT(BlueprintType)
struct FSeatState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)			//occupant name string instead?
	bool isOccupied = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool UpdateHUD = false;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)		//matches static data list in order
	TArray<FSeatDisplayState> Displays;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	int32 ReticleHostIndex = -1;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Components")
	UCameraComponent* DefaultCamera = nullptr;		
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Components")
	USpringArmComponent* TPSpringArm = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Components")
	UCameraComponent* TPCamera = nullptr;
	//current POV mode?

};

USTRUCT(BlueprintType)
struct FGroundVehicleState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float CurrentSpeed = 0.0f;
	//current steering angle
};

USTRUCT(BlueprintType)
struct FHelicopterState
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	TArray<float> RotorRPMs; //first 1 should be main rotor

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	float CurrentHoverVelocity = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	float CurrentPitchSpeed = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	float CurrentYawSpeed = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	float CurrentRollSpeed = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	float CurrentForwardMomentum = 0.0f;
};

USTRUCT(BlueprintType)
struct FJetState
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)			//raw input value
	float CurrentThrottle = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	float CurrentPitch = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	float CurrentRoll = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	float CurrentYaw = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	float CurrentThrust = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	float CurrentElevator = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	float CurrentFlaperon = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	float CurrentRudder = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	float CurrentGForce = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	bool isBoostActive = false;
	
	//arcade only (so far)
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	float CurrentSpeed = 0.0f;			//test if getvelocity or something matches this value (get rid of this/replace if thats the case)
};

USTRUCT(BlueprintType)
struct FAircraftState
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	bool bLandingGearIsDown = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	bool canFly = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	FHelicopterState HelicopterState = FHelicopterState();

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	FJetState JetState = FJetState();
};

USTRUCT(BlueprintType)
struct FGenericVehicleState
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Audio")
	TObjectPtr<UAudioComponent> EngineAudioComponent = nullptr;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Audio")
	TObjectPtr<UAudioComponent> InteriorAudioComponent = nullptr;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Audio")
	TObjectPtr<UAudioComponent> HornAudioComponent = nullptr;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	FName CurrentCamo = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool LoadoutApplied = false;			//<--- change to string, denote WHO's loadout it is? (might be good for comparing if different people hop into the main seat)
};

USTRUCT(BlueprintType)
struct FVehicleCurrentState
{
	GENERATED_BODY()
	//health?

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FSeatState> SeatStates;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGenericVehicleState GenericVehicleState = FGenericVehicleState();
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGroundVehicleState GroundVehicleState = FGroundVehicleState();
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FAircraftState AircraftState = FAircraftState();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "__Runtime")
	bool bIsInitialized = false;
	//combat state (is lazed/designated?)
	//armor?
	//countermeasure?
	//upgrade?
	//camo?
	//current faction?
};



