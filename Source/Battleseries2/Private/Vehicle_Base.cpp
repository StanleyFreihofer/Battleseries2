// Fill out your copyright notice in the Description page of Project Settings.

#include "Vehicle_Base.h"
#include "GameFramework/PlayerController.h"			//need because we currently call setviewtarget
#include "Engine/TextureRenderTarget2D.h"
#include "Camera/CameraActor.h"
#include "Data/Vehicles/Data_Vehicle.h"				//need to access members
#include "Data/Vehicles/Data_Seat.h"				//need to access members
#include "Data/Data_VehicleAttachments.h"
#include "Data/Data_Optics.h"
#include "Data/Vehicles/VehicleDefaults.h"
#include "Core/Weapons/Projectiles/Projectile_Base.h"
#include "Core/Weapons/VehicleLoadoutManager.h"
#include "Core/Vehicles/ChaosWheel_Base.h"
#include "Core/PlayerController_Base.h"
#include "Core/UI/VehicleHUDs/UW_HUD_Vehicle_Base.h"
#include "Core/SpawnComponent.h"
#include "Save/PlayerSave_Loadout.h"
#include "Save/SaveSubsystem.h"
#include "Utilities/GameInstance_Base.h"
#include "Utilities/DataManagerSubsystem.h"
#include "Utilities//BS2DataSettings.h"
#include "Utilities/ProjectilePoolSubsystem.h"
#include "Utilities/BS2FunctionLibrary.h"
#include "Utilities/HUDSubsystem.h"
#include "Utilities/BS2FunctionLibrary.h"
#include "Utilities/I_Anims.h"
#include "InputAction.h"
#include "Character_Base.h"							//need to access LSI, CSI, NSI... and probably other things
#include "Core/Vehicles/CharacterVehicleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "TimerManager.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Components/AudioComponent.h"
#include "ChaosVehicleMovementComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Core/Combat/VehicleHealthComponent.h"

// Sets default values
AVehicle_Base::AVehicle_Base()
{
 	// Set this pawn to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;
	VehicleMeshComponent = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("VehicleMeshComponent"));
	SetRootComponent(VehicleMeshComponent); 
	ChaosVehicleMovement = CreateDefaultSubobject<UChaosWheeledVehicleMovementComponent>(TEXT("ChaosWheeledVehicleMovementComponent"));
	ChaosVehicleMovement->bAutoRegister = false;			
	ChaosVehicleMovement->bAutoActivate = false;	
	ChaosVehicleMovement->SetUpdatedComponent(VehicleMeshComponent);
	InteractionWidgetComponent = CreateDefaultSubobject<UWidgetComponent>(TEXT("Interaction Widget"));
	VehicleLoadoutManager = CreateDefaultSubobject<UVehicleLoadoutManager>(TEXT("Vehicle Loadout Manager"));
	VehicleHealthComponent = CreateDefaultSubobject<UVehicleHealthComponent>("Vehicle Health Component");
	SpawnComponent = CreateDefaultSubobject<USpawnComponent>(TEXT("Spawn Component"));
	SpawnComponent->SetupAttachment(GetRootComponent());
	InteractionWidgetComponent->SetupAttachment(VehicleMeshComponent, "InteractIcon");
	
	VehicleMeshComponent->bRenderCustomDepth = true;
}

void AVehicle_Base::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	
	if (VehicleStartingData.VehicleID.IsNone()) { return; }
	ChaosVehicleMovement->SetAutoActivate(true);
	const FVehicleData* VData = UBS2DataSettings::GetDataTableRow<FVehicleData>(UBS2DataSettings::Get()->VehicleDataTableAsset, VehicleStartingData.VehicleID);
	if (!VData) { return; }
	if (USkeletalMesh* Mesh = VData->Vehicle_Mesh.LoadSynchronous())
	{
		Init_VehicleMesh(Mesh);
	}
}

// Called when the game starts or when spawned
void AVehicle_Base::BeginPlay()
{
	Super::BeginPlay();

	check(!VehicleStartingData.VehicleID.IsNone());			//enter the ID dummy
	if (UBS2FunctionLibrary::GetDataSubsystem(this)->IsDataReady())
	{
		Init_VehicleData();
	}
	else
	{
		UBS2FunctionLibrary::GetDataSubsystem(this)->OnDataReady.AddDynamic(this, &AVehicle_Base::Init_VehicleData);
	}
}

// Called every frame
void AVehicle_Base::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}

// Called to bind functionality to input
void AVehicle_Base::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
}

#pragma region Initalization/Factory

void AVehicle_Base::Init_Wheels(const FWheelSetup& WheelSetup)
{
	ChaosVehicleMovement->bSuspensionEnabled = WheelSetup.SuspensionEnabled;
	ChaosVehicleMovement->EnableWheelFriction(WheelSetup.WheelFrictionEnabled);
	ChaosVehicleMovement->bLegacyWheelFrictionPosition = WheelSetup.LegacyWheelFrictionPosition;
	
	ChaosVehicleMovement->WheelSetups.Empty();
	ChaosVehicleMovement->Wheels.Empty();
	ChaosVehicleMovement->WheelSetups.SetNum(WheelSetup.WheelData.Num());
	for (int32 i = 0; i < WheelSetup.WheelData.Num(); i++)
	{
		const FChaosWheelSetup& SourceData = WheelSetup.WheelData[i];				//the data we are pulling from
		FChaosWheelSetup& Setup = ChaosVehicleMovement->WheelSetups[i];				//the properties we are applying to
		Setup.WheelClass = SourceData.WheelClass;
		Setup.BoneName = SourceData.BoneName;										//set bone name
		Setup.AdditionalOffset = SourceData.AdditionalOffset;						//set additional offset
	}
}

void AVehicle_Base::Init_GroundVehicle()
{
	if (!ChaosVehicleMovement->IsRegistered())
	{
		ChaosVehicleMovement->RegisterComponent();
	}
	VehicleMeshComponent->RecreatePhysicsState();
	//ChaosVehicleMovement->UnregisterComponent();
	//ChaosVehicleMovement->SetUpdatedComponent(VehicleMeshComponent);
	Init_Wheels(VehicleData->GroundVehicle_Data.WheelSetup);

	//Mechanical Setup
	ChaosVehicleMovement->EnableMechanicalSim(true);	//true by default, not in DTs
	ChaosVehicleMovement->EngineSetup = VehicleData->GroundVehicle_Data.EngineData;
	ChaosVehicleMovement->DifferentialSetup = VehicleData->GroundVehicle_Data.DifferentialData;
	ChaosVehicleMovement->TransmissionSetup = VehicleData->GroundVehicle_Data.TransmissionData;
	ChaosVehicleMovement->SteeringSetup = VehicleData->GroundVehicle_Data.SteeringData;
	
	Init_Chaos_VehicleSetup(VehicleData->GroundVehicle_Data.VehicleSetup);
	Init_Chaos_VehicleInput(VehicleData->GroundVehicle_Data.VehicleInput);

	//allows the vehicle/chaos vehicle to actually simulate physics properly
	HandleChaosMovement(true);
	ChaosVehicleMovement->ResetVehicle();
	//ChaosVehicleMovement->RecreatePhysicsState();;
	VehicleMeshComponent->InitAnim(true);
}

void AVehicle_Base::HandleChaosMovement(bool turnon)
{
	if (turnon)
	{
		ChaosVehicleMovement->Activate();
		ChaosVehicleMovement->SetComponentTickEnabled(true);
	}
	else
	{
		ChaosVehicleMovement->Deactivate();
		ChaosVehicleMovement->SetComponentTickEnabled(false);
	}
}

void AVehicle_Base::Init_Chaos_VehicleSetup(const FVehicleSetup& VehicleSetup)
{
	//inputs custom made data struct of chaos property values into actual chaos properties under "Vehicle Setup" tab
	ChaosVehicleMovement->bReverseAsBrake = VehicleSetup.bReverseAsBrake;
	ChaosVehicleMovement->bThrottleAsBrake = VehicleSetup.bThrottleAsBrake;
	ChaosVehicleMovement->Mass = VehicleSetup.Mass;
	ChaosVehicleMovement->bEnableCenterOfMassOverride = VehicleSetup.bEnableCenterOfMassOverride;
	ChaosVehicleMovement->CenterOfMassOverride = VehicleSetup.CenterOfMassOverride;
	ChaosVehicleMovement->ChassisWidth = VehicleSetup.ChassisWidth;
	ChaosVehicleMovement->ChassisHeight = VehicleSetup.ChassisHeight;
	ChaosVehicleMovement->DragCoefficient = VehicleSetup.DragCoefficient;
	ChaosVehicleMovement->DownforceCoefficient = VehicleSetup.DownforceCoefficient;
	ChaosVehicleMovement->InertiaTensorScale = VehicleSetup.InertiaTensorScale;
	ChaosVehicleMovement->SleepThreshold = VehicleSetup.SleepThreshold;
	ChaosVehicleMovement->SleepSlopeLimit = VehicleSetup.SleepSlopeLimit;
}

void AVehicle_Base::Init_Chaos_VehicleInput(const FVehicleInput& VehicleInput)
{
	ChaosVehicleMovement->ThrottleInputRate = VehicleInput.ThrottleInputRate;			
	ChaosVehicleMovement->BrakeInputRate = VehicleInput.BrakeInputRate;
	ChaosVehicleMovement->SteeringInputRate = VehicleInput.SteeringInputRate;
	ChaosVehicleMovement->HandbrakeInputRate = VehicleInput.HandbrakeInputRate;
	ChaosVehicleMovement->PitchInputRate = VehicleInput.PitchInputRate;
	ChaosVehicleMovement->RollInputRate = VehicleInput.RollInputRate;
	ChaosVehicleMovement->YawInputRate = VehicleInput.YawInputRate;
}

void AVehicle_Base::Init_VehicleAudio()
{
	VehicleCurrentState.GenericVehicleState.EngineAudioComponent = UBS2FunctionLibrary::CreateAudioComp(this, GetOwner(), GetOwner()->GetRootComponent(), VehicleData->GenericVehicleAudio.ExteriorMetaSoundPreset);
	VehicleCurrentState.GenericVehicleState.InteriorAudioComponent = UBS2FunctionLibrary::CreateAudioComp(this, GetOwner(), GetOwner()->GetRootComponent(), VehicleData->GenericVehicleAudio.InteriorMetaSoundPreset);
	VehicleCurrentState.GenericVehicleState.InteriorAudioComponent->bAllowSpatialization = false;
	VehicleCurrentState.GenericVehicleState.InteriorAudioComponent->AttenuationSettings = nullptr;
}

void AVehicle_Base::Init_Helicopter()
{
	VehicleCurrentState.AircraftState.HelicopterState.RotorRPMs.Add(0.0f);

	/**
	VehicleCurrentState.GenericVehicleState.InteriorAudioComponent = NewObject<UAudioComponent>(this, UAudioComponent::StaticClass());
	VehicleCurrentState.GenericVehicleState.InteriorAudioComponent->SetupAttachment(GetRootComponent());
	VehicleCurrentState.GenericVehicleState.InteriorAudioComponent->RegisterComponent();
	VehicleCurrentState.GenericVehicleState.InteriorAudioComponent->SetActive(true);
	**/
}

void AVehicle_Base::Init_Jet_Chaos()
{
	Init_Wheels(VehicleData->Aircraft_Data.LandingGear);
	HandleChaosMovement(true);
	ChaosVehicleMovement->SetUpdatedComponent(VehicleMeshComponent);
	ChaosVehicleMovement->Aerofoils = VehicleData->Jet_Data.ChaosFlightModelData.Aerofoils;
	ChaosVehicleMovement->Thrusters = VehicleData->Jet_Data.ChaosFlightModelData.Thrusters;
	ChaosVehicleMovement->TorqueControl = VehicleData->Jet_Data.ChaosFlightModelData.TorqueControl;
	ChaosVehicleMovement->TargetRotationControl = VehicleData->Jet_Data.ChaosFlightModelData.TargetRotationControl;
	ChaosVehicleMovement->StabilizeControl = VehicleData->Jet_Data.ChaosFlightModelData.StabilizeControl;
	ChaosVehicleMovement->EnableMechanicalSim(true);
	
	Init_Chaos_VehicleInput(VehicleData->Jet_Data.ChaosFlightModelData.VehicleInput);
	Init_Chaos_VehicleSetup(VehicleData->Jet_Data.ChaosFlightModelData.VehicleSetup);
	
	ChaosVehicleMovement->RegisterComponent();
	ChaosVehicleMovement->RecreatePhysicsState();;
	VehicleMeshComponent->InitAnim(true);
}

#pragma region SeatInitialization

void AVehicle_Base::Init_DefaultSeatRemoteCamera(int32 SeatIndex)
{
	//every seat that is remote should do this
	E_ViewMethod ViewMethod = VehicleData->Seats[SeatIndex].ViewMethod;
	FString CameraSocketString = FString::Printf(TEXT("SC_%02d"), SeatIndex);		//SeatCam_SeatIndex		[SC_00]
	FName CameraSocketName = FName(*CameraSocketString);
	TObjectPtr<UCameraComponent> NewCamera;
	switch (ViewMethod)
	{
		case E_ViewMethod::Remote:
			NewCamera = UBS2FunctionLibrary::CreateAndAttachCamera(this, VehicleMeshComponent, CameraSocketName);
			VehicleCurrentState.SeatStates[SeatIndex].DefaultCamera = NewCamera;
			const FPostProcessSettings& InPP = UBS2FunctionLibrary::GetDataSubsystem(this)->GetOpticDataRow(VehicleLoadoutManager->VehicleOpticSystem.Find(SeatIndex)->CurrentAvailableOptics[VehicleLoadoutManager->VehicleOpticSystem.Find(SeatIndex)->CurrentOpticIndex])->OpticPPSettings;
			FPostProcessSettings& OutPP = GetRemoteActiveCam(SeatIndex)->PostProcessSettings;
			float& OutWeight = GetRemoteActiveCam(SeatIndex)->PostProcessBlendWeight;
			UBS2FunctionLibrary::UpdateOptic_PP(InPP, 1.f, OutPP, OutWeight);
			//UpdateRemoteActiveCamPP(SeatIndex, UBS2FunctionLibrary::GetDataSubsystem(this)->GetOpticDataRow(VehicleLoadoutManager->VehicleOpticSystem.Find(SeatIndex)->CurrentAvailableOptics[VehicleLoadoutManager->VehicleOpticSystem.Find(SeatIndex)->CurrentOpticIndex])->OpticPPSettings, 1.0f, GetRemoteActiveCam(SeatIndex));
			break;
	}
}

void AVehicle_Base::Init_SeatDisplays(int32& SeatIndex)
{
	const FSeatData& SeatInfo = VehicleData->Seats[SeatIndex];
	VehicleCurrentState.SeatStates[SeatIndex].Displays.SetNum(SeatInfo.SeatDisplays.Num());
	for (int32 D = 0; D < SeatInfo.SeatDisplays.Num(); ++D)
	{
		//Init_SeatDisplay
		const FSeatDisplayData& SeatDisplayData = SeatInfo.SeatDisplays[D];

		if (!SeatDisplayData.TextureTarget.IsNull())
		{
			Init_DisplayCam(SeatIndex, D);
		}
		if (!SeatDisplayData.ScreenMaterial.IsNull())
		{
			Init_DisplayScreen(SeatIndex, D);
		}
		if (SeatDisplayData.SeatHUD)
		{
			Init_SeatHUDComp(SeatIndex, D);	
		}
	}
}

void AVehicle_Base::Init_SeatHUDComp(int32& SeatIndex, int32& DisplayIndex)
{
	TObjectPtr<UWidgetComponent> CockpitHUDComponent = NewObject<UWidgetComponent>(this);
	const FSeatDisplayData& SeatDisplayData = VehicleData->Seats[SeatIndex].SeatDisplays[DisplayIndex];
	CockpitHUDComponent->RegisterComponent();
	CockpitHUDComponent->AttachToComponent(VehicleMeshComponent, FAttachmentTransformRules::SnapToTargetIncludingScale, SeatDisplayData.HUDAttachSocket);
	CockpitHUDComponent->SetWidgetClass(SeatDisplayData.SeatHUD);
	CockpitHUDComponent->SetDrawSize(SeatDisplayData.SeatHUDDrawSize);
	CockpitHUDComponent->SetRelativeScale3D(FVector(1.f, SeatDisplayData.SeatHUDScale.X, SeatDisplayData.SeatHUDScale.Y));
	CockpitHUDComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CockpitHUDComponent->SetPivot(FVector2D(0.5f, 0.5f));
	CockpitHUDComponent->SetOwnerNoSee(false);
	VehicleCurrentState.SeatStates[SeatIndex].Displays[DisplayIndex].SeatHUDComponent = CockpitHUDComponent;
}

void AVehicle_Base::Init_DisplayScreen(int32& SeatIndex, int32& DisplayIndex)
{
	const FSeatDisplayData& SeatDisplayData = VehicleData->Seats[SeatIndex].SeatDisplays[DisplayIndex];
	FSeatState& SeatState = VehicleCurrentState.SeatStates[SeatIndex];
	
	TObjectPtr<UStaticMesh> DefaultPlane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	SeatState.Displays[DisplayIndex].Display = UBS2FunctionLibrary::CreateAndAttachStaticMesh(this, VehicleMeshComponent, DefaultPlane, SeatDisplayData.DisplayAttachSocket, EFirstPersonPrimitiveType::None, ECollisionEnabled::NoCollision, false).Get();
	TObjectPtr<UStaticMeshComponent> Display = SeatState.Displays[DisplayIndex].Display;
	
	Display->SetRelativeScale3D(FVector(SeatDisplayData.GaugeScreenSize.X / 100.f, SeatDisplayData.GaugeScreenSize.Y / 100.f, 1.f));
	UMaterialInstanceDynamic* MID = Display->CreateDynamicMaterialInstance(0, SeatDisplayData.ScreenMaterial.LoadSynchronous());
	if (SeatState.Displays[DisplayIndex].DisplayCamera)
	{
		MID->SetTextureParameterValue("RenderTarget", SeatState.Displays[DisplayIndex].DisplayCamera->TextureTarget);
	}
	//Display->SetMaterial(0, MID);
}

void AVehicle_Base::Init_DisplayCam(int32& SeatIndex, int32& DisplayIndex)
{
	const FSeatDisplayData& SeatDisplayData = VehicleData->Seats[SeatIndex].SeatDisplays[DisplayIndex];
	const UTextureRenderTarget2D* Template = SeatDisplayData.TextureTarget.LoadSynchronous();
	UTextureRenderTarget2D* RT = UKismetRenderingLibrary::CreateRenderTarget2D(this, Template->SizeX, Template->SizeY, Template->RenderTargetFormat);
	VehicleCurrentState.SeatStates[SeatIndex].Displays[DisplayIndex].DisplayCamera = UBS2FunctionLibrary::CreateAndAttach2DSCCOfClass(USceneCaptureComponent2D::StaticClass(), this, VehicleMeshComponent, SeatDisplayData.CameraAttachSocket, RT, SCS_SceneColorHDR, false, SeatDisplayData.OpticID).Get();
}

void AVehicle_Base::Init_ThirdPerson(int32 SeatIndex)
{
	if (GetVehicleTypeSeatDefinition(SeatIndex).ThirdPersonDefinition.AlternateViewType != EAlternateViewType::ThirdPerson)		{ return; }
	FSeatState& SeatState = VehicleCurrentState.SeatStates[SeatIndex];
	
	TObjectPtr<USpringArmComponent> NewSpringArmComponent = NewObject<USpringArmComponent>(this);
	FString FormattedString = FString::Printf(TEXT("TP_%02d"), SeatIndex);		//TP_SeatIndex
	NewSpringArmComponent->SetupAttachment(VehicleMeshComponent, FName(*FormattedString));
	NewSpringArmComponent->bDoCollisionTest = false;
	NewSpringArmComponent->TargetArmLength = GetVehicleTypeSeatDefinition(SeatIndex).ThirdPersonDefinition.SpringArmLength;
	NewSpringArmComponent.Get()->RegisterComponent();
	SeatState.TPSpringArm = NewSpringArmComponent;
	
	SeatState.TPCamera = UBS2FunctionLibrary::CreateAndAttachCamera(this, SeatState.TPSpringArm, FName("SpringEndpoint"));
}

void AVehicle_Base::Init_Seats()
{
	int32 NumSeats = VehicleTypeDefintion->GetNumSeats();
	VehicleCurrentState.SeatStates.SetNum(NumSeats);
	for (int32 SI = 0; SI < NumSeats; ++SI)
	{
		VehicleLoadoutManager->Init_Optic(SI);
		Init_DefaultSeatRemoteCamera(SI);	
		Init_ThirdPerson(SI);
		Init_SeatDisplays(SI);

		//Init_AutoOccupySeat(SeatIndex)
		for (int32 i = 0; i < VehicleStartingData.OccupiedSeats.Num(); ++i)
		{
			if (VehicleStartingData.OccupiedSeats[i] == SI)
			{
				HandleOccupySeat(true, false, SI);
				break;
			}
		}
	}

	OnSeatsInitialized.Broadcast();		//here so we can guarantee ALL NEW SEATS ARE SETUP (race conditions suck)
	UE_LOG(LogTemp, Error, TEXT("[Vehicle_Base::Init_Seats] STEP 2B FINISHED (end of Init_Seats). old seats destroyed. new seats spawned in, VehicleID = %s"), *VehicleStartingData.VehicleID.ToString());
}

#pragma endregion

void AVehicle_Base::Init_VehicleMesh(USkeletalMesh* LoadedSkeletalMesh)
{
	//assumes the mesh loaded correctly/is valid
	//assumes there is physics asset tied to skelmeh by defaults
	VehicleMeshComponent->SetSkeletalMesh(LoadedSkeletalMesh);
	VehicleMeshComponent->SetSimulatePhysics(true);
	VehicleMeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	VehicleMeshComponent->SetCollisionObjectType(ECollisionChannel::ECC_Vehicle);
	VehicleMeshComponent->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Block);
	VehicleMeshComponent->SetCollisionResponseToChannel(ECollisionChannel::ECC_Pawn, ECollisionResponse::ECR_Block);
}

void AVehicle_Base::Init_VehicleMesh_Preview(USkeletalMesh* LoadedSkeletalMesh)
{
	VehicleMeshComponent->SetSkeletalMesh(LoadedSkeletalMesh);

	if (!VehicleData->Preview_PhysicsAsset.IsNull())
	{
		UE_LOG(LogTemp, Warning, TEXT("Physics Asset is valid"));
		UPhysicsAsset* LoadedAsset = VehicleData->Preview_PhysicsAsset.LoadSynchronous();
		VehicleMeshComponent->SetPhysicsAsset(LoadedAsset, true);
	}
	VehicleMeshComponent->SetSimulatePhysics(true);
	VehicleMeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	VehicleMeshComponent->SetCollisionObjectType(ECollisionChannel::ECC_Vehicle);
	VehicleMeshComponent->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Block);
	OnMeshReady.Broadcast();
}

void AVehicle_Base::Init_VehicleAnim(TSubclassOf<UAnimInstance> Anim_Class)
{
	//assumes mesh and anim class are valid
	VehicleMeshComponent->SetAnimInstanceClass(Anim_Class);
}

void AVehicle_Base::Init_VehicleData()		
{
	VehicleData = UBS2FunctionLibrary::GetDataSubsystem(this)->GetVehicleDataRow(VehicleStartingData.VehicleID);
	VehicleTypeDefintion = UBS2FunctionLibrary::GetDataSubsystem(this)->GetVehicleDefaults()->VehicleTypeDefintions.Find(VehicleData->Vehicle_Type);
	
	TArray<FSoftObjectPath> AssetsToLoad = UBS2FunctionLibrary::GatherPaths(VehicleData->Vehicle_Mesh, VehicleData->Anim_Class);
	UBS2FunctionLibrary::GetStreamableManager(this)->RequestAsyncLoad(AssetsToLoad, FStreamableDelegate::CreateUObject(this, &AVehicle_Base::Init_DetermineVehicleBuildBehavior));
}

void AVehicle_Base::Init_DetermineVehicleBuildBehavior()
{
	if (VehicleStartingData.PreviewVehicle)
	{
		Init_Vehicle_Preview();
	}
	else
	{
		Init_Vehicle();
	}
}

void AVehicle_Base::Init_Vehicle()
{
	Init_VehicleMesh(VehicleData->Vehicle_Mesh.Get());
	Init_VehicleAudio();

	Init_Seats();
	VehicleLoadoutManager->Init_VehicleWeaponSystem(VehicleStartingData.StartingVehicleLoadout.SeatLoadout);		//weapons and turrets
	switch (VehicleTypeDefintion->MovementType)
	{
		case EMovementType::GroundVehicle:
			UE_LOG(LogTemp, Log, TEXT("GROUND VEHICLE SETUP STARTED"));
			Init_GroundVehicle();
			Init_Horn(VehicleData->GroundVehicle_Data.HornAudio);
			break;
		case EMovementType::Helicopter:
			UE_LOG(LogTemp, Log, TEXT("HELICOPTER SETUP STARTED"));
			HandleChaosMovement(false);
			Init_Helicopter();
			break;
		case EMovementType::Jet:
			UE_LOG(LogTemp, Log, TEXT("JET SETUP STARTED"));
			switch (VehicleData->Jet_Data.FlightModelType)
			{
				case EFlightModelType::Chaos:
					Init_Jet_Chaos();
					break;
				case EFlightModelType::Arcade:
					VehicleMeshComponent->SetSimulatePhysics(false);
					VehicleMeshComponent->SetEnableGravity(false);
					break;
			}
			break;
		case EMovementType::Boat:
			UE_LOG(LogTemp, Log, TEXT("BOAT SETUP STARTED"));
			break;
	}
	Init_VehicleAnim(VehicleData->Anim_Class.Get());
	ApplyCamoToVehicle(VehicleStartingData.StartingVehicleLoadout.VehicleCamo);
	SpawnComponent->Init_SpawnData(VehicleData->Vehicle_DisplayName, VehicleData->VehicleIcon.Get(), ESpawnType::Vehicle);
	VehicleHealthComponent->Init_VehicleHealth(VehicleStartingData.StartingHealth);
	
	Init_Vehicle_Finalize();
}

void AVehicle_Base::Init_Horn(USoundBase* HornAudio)
{
	if (!HornAudio)
	{
		return;
	}

	VehicleCurrentState.GenericVehicleState.HornAudioComponent = NewObject<UAudioComponent>(this, UAudioComponent::StaticClass());
	VehicleCurrentState.GenericVehicleState.HornAudioComponent->SetupAttachment(GetRootComponent());
	VehicleCurrentState.GenericVehicleState.HornAudioComponent->RegisterComponent();
	//VehicleCurrentState.GenericVehicleState.HornAudioComponent->AttachToComponent(GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
	VehicleCurrentState.GenericVehicleState.HornAudioComponent->SetSound(Cast<USoundBase>(HornAudio));
}

void AVehicle_Base::Init_Vehicle_Preview()
{
	Init_VehicleMesh_Preview(VehicleData->Vehicle_Mesh.Get());
	Init_Seats();
	VehicleLoadoutManager->SetComponentTickEnabled(false);
	VehicleLoadoutManager->Init_VehicleWeaponSystem(VehicleStartingData.StartingVehicleLoadout.SeatLoadout);		//weapons and turrets
	ApplyCamoToVehicle(VehicleStartingData.StartingVehicleLoadout.VehicleCamo);
	
	Init_Vehicle_Finalize();
}

void AVehicle_Base::Init_Vehicle_Finalize()
{
	VehicleCurrentState.bIsInitialized = true;
	OnVehicleInitialized.Broadcast();
}

void AVehicle_Base::SetVehicleAndInit(FVehicleStartingData InputVehicleStartingData)
{
	UE_LOG(LogTemp, Error, TEXT("VEHICLE REINIT STARTED, SEATS INITIALIZED NOW FALSE"));
	VehicleStartingData = InputVehicleStartingData;
	Init_VehicleData();
}

#pragma endregion

#pragma region Horn

void AVehicle_Base::PlayHorn()
{
	if (!VehicleCurrentState.GenericVehicleState.HornAudioComponent)	{return;}
	VehicleCurrentState.GenericVehicleState.HornAudioComponent = UGameplayStatics::SpawnSoundAttached(VehicleData->GroundVehicle_Data.HornAudio, GetRootComponent());
}

void AVehicle_Base::StopHorn()
{
	if (!VehicleCurrentState.GenericVehicleState.HornAudioComponent)	{return;}
	VehicleCurrentState.GenericVehicleState.HornAudioComponent->Stop();
}

#pragma endregion

#pragma region LoadoutUpdates

void AVehicle_Base::ApplyLoadoutToSeat(int32 SeatIndex)		//this functions applies everything in the loadout (weapons, optics, upgrades, camos (if applicable), etc)
{
	//now only called by ApplyLoadoutToVehicle when enter main seat (driver/drivergunner) and is then applied TO EVERY SEAT
	switch (VehicleTypeDefintion->SeatDefinitions[SeatIndex].SeatRole)
	{
		case ESeatRole::DriverGunner:
		case ESeatRole::Gunner:
			VehicleLoadoutManager->ApplySavedWeaponsToSeat(SeatIndex);
			ApplySavedOpticToSeat(SeatIndex);
			break;
	}
}

void AVehicle_Base::ApplySavedOpticToSeat(int32 SeatIndex)
{
	const FSavedSeatLoadout& SeatLoadoutSave = UBS2FunctionLibrary::GetSaveSubsystem(this)->GetSeatLoadout(VehicleData->Vehicle_Type, SeatIndex);
	if (SeatLoadoutSave.Optic.IsNone())		{ return; }
	TArray<FName>& CurrentAvailableOptics = VehicleLoadoutManager->VehicleOpticSystem.Find(SeatIndex)->CurrentAvailableOptics;
	for (FName Optic : CurrentAvailableOptics)
	{
		//don't hold duplicates of the same optic
		if (Optic == SeatLoadoutSave.Optic)	{ return; }
	}

	VehicleLoadoutManager->VehicleOpticSystem.Find(SeatIndex)->CurrentAvailableOptics.Add(SeatLoadoutSave.Optic);
}

void AVehicle_Base::ApplyLoadoutToVehicle()
{
	if (VehicleStartingData.LockLoadout)
	{
		return;
	}

	if (!VehicleCurrentState.GenericVehicleState.LoadoutApplied)
	{
		for (int32 i = 0; i < VehicleTypeDefintion->GetNumSeats(); i++)
		{
			ApplyLoadoutToSeat(i);
		}
		ApplyCamoToVehicle(UBS2FunctionLibrary::GetSaveSubsystem(this)->GetVehicleLoadout(VehicleData->Vehicle_Type).VehicleCamo);
		VehicleCurrentState.GenericVehicleState.LoadoutApplied = true;
	}
}

#pragma region ApplyCamo

void AVehicle_Base::ApplyCamoToVehicle(FName CamoID)
{
	for (int32 i = 0; i < VehicleMeshComponent->GetNumMaterials(); i++)
	{
		VehicleMeshComponent->SetMaterial(i, nullptr);
	}

	if (CamoID == NAME_None) return;

	const FVehicleCamoData* CamoDataPtr = VehicleData->AvailableCamos.Find(CamoID);
	if (!CamoDataPtr)
	{
		//here for current crash sake (certain vehicles of type simply dont have a camo that might be saved
		//consider redoing how vehicle loadouts are saved (save by id instead of type)
		return;
	}
	const FVehicleCamoData& CamoData = *CamoDataPtr;
	//apply camo to main body
	for (auto& CamoMeshPair : CamoData.MaterialElementIndexMap)
	{
		int32 MaterialIndex = CamoMeshPair.Key;
		UMaterialInstance* Camo = CamoMeshPair.Value;
		VehicleMeshComponent->CreateDynamicMaterialInstance(MaterialIndex, Camo);
	}
	
	//apply camo to WEAPON attachments (main weapon mesh + decorative attachments)
	for (auto& SeatWeaponSystem : VehicleLoadoutManager->VehicleWeaponSystem)
	{
		FSeatWeaponSystem_Runtime& WeaponSystem = SeatWeaponSystem.Value;
		//main weapon mesh attachment
		if (SeatWeaponSystem.Value.SeatWeaponSystemState.WeaponSystemMesh.IsValid())
		{
			ApplyCamoToAttachment(WeaponSystem.SeatWeaponSystemState.WeaponSystemMesh.Get(), WeaponSystem.SeatWeaponSystemState.WSAttachmentID, CamoID);
		}

		//weapon decorative attachments
		for (FVehicleWeapon_Runtime& WeaponSlot : WeaponSystem.Weapons)
		{
			for (FDecorative_Runtime& Decorative : WeaponSlot.VehicleWeaponState.VehicleWeaponDecoratives)
			{
				ApplyCamoToAttachment(Decorative.DecorativeMesh.Get(), Decorative.DecorativeAttachmentID, CamoID);
			}
		}
	}
	VehicleCurrentState.GenericVehicleState.CurrentCamo = CamoID;
}

void AVehicle_Base::ApplyCamoToAttachment(TWeakObjectPtr<UMeshComponent> Mesh, FName AttachmentID, FName CamoID)
{
	if (!Mesh.IsValid() || AttachmentID == NAME_None || CamoID == NAME_None) return;

	const FVehicleAttachmentData& AttachmentData = *UBS2FunctionLibrary::GetDataSubsystem(this)->GetVehicleAttachmentDataRow(AttachmentID);
	const FAttachmentCamoData* CamoData = AttachmentData.AvailableCamos.Find(CamoID);
	if (!CamoData)
	{
		// This happens if this specific attachment doesn't have the selected Camo assigned
		return;
	}
	for (const auto& MatPair : CamoData->MaterialElementIndexMap)
	{
		Mesh->CreateDynamicMaterialInstance(MatPair.Key, MatPair.Value);
	}
}

#pragma endregion

#pragma region ClearLoadout

void AVehicle_Base::ClearLoadoutFromSeat(int32 SeatIndex)
{
	VehicleLoadoutManager->ClearWeaponSystemFromSeat(SeatIndex, true);
	//countermeasures
	//optics
	//upgrades
}

void AVehicle_Base::ClearEntireLoadoutFromVehicle()
{
	VehicleLoadoutManager->ClearEntireWeaponSystemFromVehicle();
	//clear camo
	VehicleCurrentState.GenericVehicleState.CurrentCamo = NAME_None;
}

#pragma endregion

#pragma endregion

#pragma region SeatManagement

void AVehicle_Base::Interact_Implementation(ACharacter_Base* CharacterInteracting)
{
	if (VehicleData->bCanRemoteControl)		{ return; }		//cant enter an RC Vehicle via in person interaction
	CharacterInteracting->VehicleManager->AttemptEnterVehicle(this);
	InteractionWidgetComponent->SetVisibility(false, false);
}

int32 AVehicle_Base::FindNextEmptySeat(int32 CSI)
{
	const int32 TotalSeats = VehicleTypeDefintion->GetNumSeats();
	const int32 CurrentSeat = CSI;
	const bool bEntering = CurrentSeat == INDEX_NONE;		//<--if index = -1, means wasn't in a seat which means entering for the first time
	
	//entering: check every seat starting at 0 
	//changing: check every OTHER seat, starting after the current one and wrapping around
	const int32 FirstIndex = bEntering ? 0 : CurrentSeat + 1;
	const int32 NumToCheck = bEntering? TotalSeats : TotalSeats - 1;
	
	for (int32 i = 0; i < NumToCheck; ++i)
	{
		const int32 CheckIndex = (FirstIndex + i) % TotalSeats;
		if (!VehicleCurrentState.SeatStates[CheckIndex].isOccupied)
		{
			return CheckIndex;
		}
	}
	return -1;	//<--didn't find seat
}

void AVehicle_Base::HandleOccupySeat(bool Occupy, bool LocalHuman, int32 SeatIndex)
{
	VehicleCurrentState.SeatStates[SeatIndex].isOccupied = Occupy;
	VehicleCurrentState.SeatStates[SeatIndex].UpdateHUD = LocalHuman;
	RefreshOccupantAudio();
}

void AVehicle_Base::DropSeat(int32 SeatIndex)
{
	//should usually be LSI
	if (SeatIndex == -1)
	{
		SeatIndex = 0;
	}
	const FVehicleTypeSeatDefinition& SeatData = VehicleTypeDefintion->SeatDefinitions[SeatIndex];

	HandleOccupySeat(false, false, SeatIndex);
	DeactivateSeatCameras(SeatIndex, 2);

	switch (SeatData.SeatRole)
	{
		case ESeatRole::Driver:
			DropDriver();
			break;
		case ESeatRole::Gunner:
			DropGunner(SeatIndex);
			break;
		case ESeatRole::DriverGunner:
			DropDriver();
			DropGunner(SeatIndex);
			break;
	}
}

void AVehicle_Base::SetupNewSeat(int32 SeatIndex, bool isLocalHuman)
{
	//split last part into finish setupnewseat (rename this to StartSetupSeat maybe)?
	const FVehicleTypeSeatDefinition& SeatData = VehicleTypeDefintion->SeatDefinitions[SeatIndex];
	
	HandleOccupySeat(true, isLocalHuman, SeatIndex);

	switch (SeatData.SeatRole)
	{
		case ESeatRole::Driver:
			ApplyLoadoutToVehicle();
			SetupDriver(SeatIndex);
			break;
		case ESeatRole::Gunner:
			SetupGunner(SeatIndex);
			break;
		case ESeatRole::DriverGunner:
			ApplyLoadoutToVehicle();
			SetupDriver(SeatIndex);
			SetupGunner(SeatIndex);
			break;
		case ESeatRole::Passenger:
			break;
	}
	
	if (VehicleMeshComponent->GetAnimInstance()->GetClass()->ImplementsInterface(UAnims::StaticClass()))
	{
		IAnims::Execute_OnEnterSeat_Vehicle(VehicleMeshComponent->GetAnimInstance(), SeatIndex);
	}
}

#pragma region DriverSeats

void AVehicle_Base::SetupDriver(int32 SeatIndex)
{
	StartEngine();		

	switch (VehicleTypeDefintion->MovementType)
	{
		case EMovementType::GroundVehicle:
			UpdateEngine_GV(true, SeatIndex);
			break;
		case EMovementType::Helicopter:
			UpdateEngine_Heli(true);
			break;
		case EMovementType::Jet:
			break;
	}
}

void AVehicle_Base::DropDriver()
{
	StopEngine();	//clears movement timer
	
	switch (VehicleTypeDefintion->MovementType)
	{
		case EMovementType::Helicopter:
			UpdateEngine_Heli(false);
			break;
		case EMovementType::GroundVehicle:
			Input_UpdateSteering_GV(0, 0);
			UpdateThrottle_GV_Stop();
			break;
	}
}

#pragma endregion

#pragma region GunnerSeats

void AVehicle_Base::SetupGunner(int32 SeatIndex)
{
	VehicleLoadoutManager->EquipWeapon(SeatIndex, 0);
	VehicleLoadoutManager->GetWAC(SeatIndex)->Activate();
}

void AVehicle_Base::DropGunner(int32 SeatIndex)
{
	VehicleLoadoutManager->UnequipWeapon(SeatIndex, VehicleLoadoutManager->GetCWIForSeat(SeatIndex), VehicleLoadoutManager->GetEquippedWeaponInSeat(SeatIndex).VehicleWeaponState.BaseWeaponState.isFiring);
	VehicleLoadoutManager->GetWAC(SeatIndex)->Deactivate();
}

#pragma endregion

#pragma region SeatCameraManagement

void AVehicle_Base::SyncActiveCameraForSeat(int32 SeatIndex)
{
	const FVehicleTypeSeatDefinition& SeatTypeData = VehicleTypeDefintion->SeatDefinitions[SeatIndex];
	const FSeatData& SeatData = VehicleData->Seats[SeatIndex];
	if (SeatTypeData.SeatRole == ESeatRole::Gunner || SeatTypeData.SeatRole == ESeatRole::DriverGunner)
	{
		if (UCameraComponent* WeaponCam = GetSeatWeaponCam(SeatIndex))
		{
			UpdateSeatActiveCamera(SeatIndex, WeaponCam);
			return;
		}
	}
	if (SeatData.ViewMethod == E_ViewMethod::Remote)
	{
		UpdateSeatActiveCamera(SeatIndex, VehicleCurrentState.SeatStates[SeatIndex].DefaultCamera);
	}
	// Windowed with no special cam: nothing to activate — FPCamera already handles it, and there's no vehicle-side default to fall back to.
}

void AVehicle_Base::UpdateSeatActiveCamera(int32 SeatIndex, UCameraComponent* NewActiveCamera)
{
	FSeatState& SeatState = VehicleCurrentState.SeatStates[SeatIndex];
	//first turn off any cam for seat thats not new active camera
	if (SeatState.DefaultCamera && SeatState.DefaultCamera != NewActiveCamera)
	{
		SeatState.DefaultCamera->SetActive(false);
	}
	if (SeatState.TPCamera && SeatState.TPCamera != NewActiveCamera)
	{
		SeatState.TPCamera->SetActive(false);
	}
	if (UCameraComponent* WeaponCam = GetSeatWeaponCam(SeatIndex); WeaponCam && WeaponCam != NewActiveCamera)
	{
		WeaponCam->SetActive(false);
	}
	//turn on new camera
	if (NewActiveCamera)
	{
		NewActiveCamera->SetActive(true);
	}
}

void AVehicle_Base::DeactivateSeatCameras(int32 SeatIndex, int32 DeactivateCamMode)
{
	//0 = deactivate default cam		1 = deactivate TPCAm		//2 = deactivate both
	//weapon cam gets deactivated regardless
	FSeatState& SeatState = VehicleCurrentState.SeatStates[SeatIndex];
	TArray<UCameraComponent*> CamsToDeactivate;
	
	switch (DeactivateCamMode)
	{
		case 0:
		{
			if (SeatState.DefaultCamera)
			{
				CamsToDeactivate.Add(SeatState.DefaultCamera);
			}
			break;
		}
		case 1:
		{
			if (SeatState.TPCamera)
			{
				CamsToDeactivate.Add(SeatState.TPCamera);
			}
			break;
		}
		case 2:
		{
			if (SeatState.DefaultCamera)
			{
				CamsToDeactivate.Add(SeatState.DefaultCamera);
			}				
			if (SeatState.TPCamera)
			{
				CamsToDeactivate.Add(SeatState.TPCamera);
			}
		}
	}
	
	for (UCameraComponent* Cam : CamsToDeactivate)
	{
		Cam->SetActive(false);
	}
	if (UCameraComponent* WeaponCam = GetSeatWeaponCam(SeatIndex))
	{
		WeaponCam->SetActive(false);
	}
}

#pragma endregion

#pragma endregion

void AVehicle_Base::UpdateEngineAudio()
{
	switch (VehicleTypeDefintion->MovementType)
	{
		case EMovementType::GroundVehicle:
			{
				const float Throttle = ChaosVehicleMovement->GetCurrentGear() < 0 ? ChaosVehicleMovement->GetBrakeInput() : ChaosVehicleMovement->GetThrottleInput();
				const float Speed = GetCurrentSpeed_Chaos() / 60.f;
				const float RPM = ChaosVehicleMovement->GetEngineRotationSpeed() / ChaosVehicleMovement->EngineSetup.MaxRPM;
				//exterior
				VehicleCurrentState.GenericVehicleState.EngineAudioComponent->SetFloatParameter(FName("State_RPM"), FMath::Clamp(RPM, 0.f, 1.f));
				VehicleCurrentState.GenericVehicleState.EngineAudioComponent->SetFloatParameter(FName("State_Speed"), FMath::Clamp(Speed, 0.f, 1.f));
				VehicleCurrentState.GenericVehicleState.EngineAudioComponent->SetFloatParameter(FName("State_Throttle"), FMath::Clamp(FMath::Abs(Throttle), 0.f, 1.f));
				//INTERIOR
				VehicleCurrentState.GenericVehicleState.InteriorAudioComponent->SetFloatParameter(FName("State_RPM"), FMath::Clamp(RPM, 0.f, 1.f));
				VehicleCurrentState.GenericVehicleState.InteriorAudioComponent->SetFloatParameter(FName("State_Speed"), FMath::Clamp(Speed, 0.f, 1.f));
				VehicleCurrentState.GenericVehicleState.InteriorAudioComponent->SetFloatParameter(FName("State_Throttle"), FMath::Clamp(FMath::Abs(Throttle), 0.f, 1.f));
				break;
			}
		case EMovementType::Helicopter:
			//update rotor audio
			VehicleCurrentState.GenericVehicleState.EngineAudioComponent->SetFloatParameter(FName("Volume"), VehicleCurrentState.AircraftState.HelicopterState.RotorRPMs[0]);			//GetVelocity().Size()
			VehicleCurrentState.GenericVehicleState.InteriorAudioComponent->SetFloatParameter(FName("Pitch"), VehicleCurrentState.AircraftState.HelicopterState.RotorRPMs[0]);
			break;
	}
}

void AVehicle_Base::RefreshOccupantAudio()
{
	UAudioComponent* Ext = VehicleCurrentState.GenericVehicleState.EngineAudioComponent;
	UAudioComponent* Int = VehicleCurrentState.GenericVehicleState.InteriorAudioComponent;
	const bool bHearInterior = IsLocalHumanAboard() && !IsLocalHumanInThirdPerson();;

	if (Int && bHearInterior)
	{
		if (!Int->IsPlaying())
		{
			Int->Play();
			Int->SetTriggerParameter(FName("Event_Start"));
		}
		Int->AdjustVolume(0.3f, 1.f);
	}
	else if (Int)
	{
		Int->AdjustVolume(0.3f, 0.f);
	}
	if (Ext)
	{
		Ext->SetVolumeMultiplier(bHearInterior ? 0.f : 1.f);
	}
	if (Ext && !bHearInterior && !Ext->IsPlaying())
	{
		Ext->Play(); 
		Ext->SetTriggerParameter(FName("Event_Start"));
	}
}

void AVehicle_Base::UpdateEngine_GV(bool StartEngine, int32 SeatIndex)
{
	FTimerDelegate EngineUpdateDelegate;
	EngineUpdateDelegate.BindWeakLambda(this, [this, SeatIndex]()
	{
		this->UpdateEngineAudio();
		if (VehicleCurrentState.SeatStates[SeatIndex].UpdateHUD)
		{
			UBS2FunctionLibrary::GetHUDSubsystem(this)->UpdateSpeedHUD_Vehicle(GetVelocity().Size());	
		}
	});
	GetWorldTimerManager().SetTimer(EngineUpdateTimer, EngineUpdateDelegate, GetWorld()->GetDeltaSeconds(), true);
}

void AVehicle_Base::UpdateEngine_Heli(bool Spinup)
{
	//should only be called once on enter driver seat/startup heli
	FTimerDelegate RotorDelegate;
	RotorDelegate.BindWeakLambda(this, [this, Spinup]()
	{
		this->UpdateRotorRPM(Spinup);
		this->UpdateEngineAudio();
		if (Spinup)
		{
			this->UpdateMovement_Heli();	//flight controller
		}
	});
	GetWorldTimerManager().SetTimer(EngineUpdateTimer, RotorDelegate, GetWorld()->GetDeltaSeconds(), true);
}

void AVehicle_Base::UpdateRotorRPM(bool SpinUp)
{
	const FHelicopterData& HeliData = VehicleData->Helicopter_Data;
	const FRotorData& RotorData = HeliData.RotorData;
	float CurrentTarget = SpinUp ? HeliData.RotorData.TargetRPM : 0;

	float& RPM = VehicleCurrentState.AircraftState.HelicopterState.RotorRPMs[0];
	float Alpha = FMath::Clamp(RPM / RotorData.TargetRPM, 0.0f, 1.0f);

	float SpeedMult = FMath::InterpEaseIn(
		RotorData.MinMaxAccelerationSpeed.GetLowerBoundValue(),
		RotorData.MinMaxAccelerationSpeed.GetUpperBoundValue(),
		Alpha,
		RotorData.AccelerationCurve
	);

	RPM = FMath::FInterpConstantTo(RPM, CurrentTarget, 0.016f, SpeedMult);

	if (FMath::IsNearlyEqual(RPM, CurrentTarget, 0.1f) )
	{
		VehicleCurrentState.AircraftState.canFly = SpinUp;
	}
}

#pragma region MovementInput

#pragma region GroundVehicleInput

#pragma region GroundVehicleThrottleInput

void AVehicle_Base::HandleApplyThrottle_GV(float RawInputValue, int32 SeatIndex)
{
    const bool bInDeadzone = FMath::IsNearlyZero(RawInputValue, 0.15);		//hardcode for now but should be throttle deadzone
    const bool bGearMidShift = ChaosVehicleMovement->GetTargetGear() != ChaosVehicleMovement->GetCurrentGear();

    if (bInDeadzone)
    {
        UpdateThrottle_GV_Stop();
        return; 
    }

    if (ChaosVehicleMovement->GetHandbrakeInput())
    {
        ChaosVehicleMovement->SetHandbrakeInput(false);
    }

    if (RawInputValue > 0.f)
    {
        UpdateThrottle_GV_Forward(RawInputValue);
    }
    else
    {
        UpdateThrottle_GV_Reverse(RawInputValue);
    }
}

void AVehicle_Base::UpdateThrottle_GV_Forward(float InputValue)
{
	switch (ChaosVehicleMovement->GetTargetGear())
	{
		case -1:
			ChaosVehicleMovement->SetTargetGear(0, true);
			break;
		case 0:
			ChaosVehicleMovement->SetTargetGear(1, true);
			break;
	}
	ChaosVehicleMovement->SetBrakeInput(0.f);   // clear what Reverse leaves behind (line 948)
	ChaosVehicleMovement->SetThrottleInput(InputValue);
}

void AVehicle_Base::UpdateThrottle_GV_Reverse(float RawInputValue)
{
	float ThrottleValue = FMath::Abs(RawInputValue);
	switch (ChaosVehicleMovement->GetCurrentGear())
	{
		case 0:
			ChaosVehicleMovement->SetTargetGear(-1, true);
			break;
		case 1:
			ChaosVehicleMovement->SetTargetGear(0, true);
			break;
	}
	ChaosVehicleMovement->SetBrakeInput(ThrottleValue);
	ChaosVehicleMovement->SetThrottleInput(0.0f);
}

void AVehicle_Base::UpdateThrottle_GV_Stop()
{
	ChaosVehicleMovement->SetTargetGear(0, true);
	ChaosVehicleMovement->SetHandbrakeInput(true);
	ChaosVehicleMovement->SetThrottleInput(0.0f);
	ChaosVehicleMovement->SetBrakeInput(0.0f);
}

#pragma endregion

void AVehicle_Base::Input_UpdateSteering_GV(float SteeringValue, int32 SeatIndex)
{
	if (VehicleData->GroundVehicle_Data.IdleTurnData.canIdleTurn)
	{
		FVector CurrentAngularVelocity = VehicleMeshComponent->GetPhysicsAngularVelocityInRadians();
		float CurrentYawSpeed = CurrentAngularVelocity.Z;
		
		const float& TargetTorqueScale = VehicleData->GroundVehicle_Data.IdleTurnData.TargetTorqueScale;  // Power of the turn (increased since drag will fight it)
		const float& AngularDragScale = VehicleData->GroundVehicle_Data.IdleTurnData.AngularDragScale;   // How hard the tank fights its own rotation speed
		
		float DrivingTorque = SteeringValue * TargetTorqueScale;
		float DampingTorque = -CurrentYawSpeed * AngularDragScale;
		float FinalYawTorque = DrivingTorque + DampingTorque;
		FVector TorqueVector = FVector(0.0f, 0.0f, FinalYawTorque);
		VehicleMeshComponent->AddTorqueInRadians(TorqueVector, NAME_None, true);
	}
	else
	{
		ChaosVehicleMovement->SetSteeringInput(SteeringValue);
	}
	if (UCameraComponent* ActiveCam = GetRemoteActiveCam(SeatIndex); ActiveCam && VehicleCurrentState.SeatStates[SeatIndex].UpdateHUD)
	{
		UBS2FunctionLibrary::GetHUDSubsystem(this)->UpdateCompassHUD_Vehicle(ActiveCam->GetComponentRotation().Yaw);
	}
}

#pragma endregion

#pragma region HeliInput

void AVehicle_Base::UpdateThrottle_Heli(float InputValue)
{
	if (!VehicleCurrentState.AircraftState.canFly)	{ return; }
	float& CurrentHoverVelocity = VehicleCurrentState.AircraftState.HelicopterState.CurrentHoverVelocity;
	const FHelicopterData& HeliData = VehicleData->Helicopter_Data;
	if (InputValue != 0.0f)
	{
		const float Target = InputValue * HeliData.MaxThrust;
		CurrentHoverVelocity = FMath::FInterpTo(CurrentHoverVelocity, Target, GetWorld()->GetDeltaSeconds(), 2.0f);
	}
	else
	{
		CurrentHoverVelocity = FMath::FInterpTo(CurrentHoverVelocity, HeliData.HoverPower, GetWorld()->GetDeltaSeconds(), 4.0f);
	}
}

void AVehicle_Base::UpdatePitch_Heli(float InputValue, int32 SeatIndex)
{
	if (!VehicleCurrentState.AircraftState.canFly)	{ return; }
	float& CurrentPitchSpeed = VehicleCurrentState.AircraftState.HelicopterState.CurrentPitchSpeed;
	const FHelicopterData& HeliData = VehicleData->Helicopter_Data;

	const float Target = InputValue * HeliData.MaxPitchSpeed;
	CurrentPitchSpeed = FMath::FInterpTo(CurrentPitchSpeed, Target, GetWorld()->GetDeltaSeconds(), 2.0f);

	AddActorLocalRotation(FRotator(CurrentPitchSpeed, 0.0f, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);

	UBS2FunctionLibrary::GetHUDSubsystem(this)->UpdateAltitudeHUD_Vehicle(GetActorRotation().Pitch);
}

void AVehicle_Base::UpdateYaw_Heli(float InputValue)
{
	if (!VehicleCurrentState.AircraftState.canFly)	{ return; }
	FHelicopterState& HeliState = VehicleCurrentState.AircraftState.HelicopterState;
	float& CurrentYawSpeed = HeliState.CurrentYawSpeed;
	const FHelicopterData& HeliData = VehicleData->Helicopter_Data;

	CurrentYawSpeed = FMath::FInterpTo(CurrentYawSpeed, InputValue * HeliData.MaxYawSpeed, GetWorld()->GetDeltaSeconds(), 2.0f);
	// Yaw is world rotation, scaled by DeltaSeconds * 100 (matching BP)
	const float YawThisFrame = HeliState.CurrentYawSpeed * GetWorld()->GetDeltaSeconds() * 100.0f;
	AddActorWorldRotation(FRotator(0.0f, YawThisFrame, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
}

void AVehicle_Base::UpdateRoll_Heli(float InputValue)
{
	if (!VehicleCurrentState.AircraftState.canFly)	{ return; }
	FHelicopterState& HeliState = VehicleCurrentState.AircraftState.HelicopterState;
	float& CurrentRollSpeed = HeliState.CurrentRollSpeed;
	const FHelicopterData& HeliData = VehicleData->Helicopter_Data;

	CurrentRollSpeed = FMath::FInterpTo(CurrentRollSpeed, InputValue * HeliData.MaxRollSpeed, GetWorld()->GetDeltaSeconds(), 2.0f);
	AddActorLocalRotation(FRotator(0.0f, 0.0f, CurrentRollSpeed), false, nullptr, ETeleportType::TeleportPhysics);

	//turning bleeds/adds momentum (drift mechanic from EA3D)
	const float MomentumAdjust = (HeliState.CurrentForwardMomentum * 2.0f) + InputValue;
	const float Target = FMath::Clamp(MomentumAdjust, -50.0f, 50.0f);
	HeliState.CurrentForwardMomentum = FMath::FInterpTo(HeliState.CurrentForwardMomentum, Target, GetWorld()->GetDeltaSeconds(), 2.0f);
}

void AVehicle_Base::UpdateMovement_Heli()
{
	if (!VehicleCurrentState.AircraftState.canFly)		{return; }
	auto& State = VehicleCurrentState.AircraftState.HelicopterState;
	const auto& Data = VehicleData->Helicopter_Data;
	const float DeltaTime = GetWorld()->GetDeltaSeconds();

	//update momentum heli
	const float PitchDeg = FMath::Clamp(GetActorRotation().Pitch, -50.0f, 50.0f);
	const float NormalizedPitch = (PitchDeg + 50.0f) / 100.0f; // NormalizeToRange(-50, 50, 0, 1)
	const float CurveValue = Data.PitchCurve ? Data.PitchCurve->GetFloatValue(NormalizedPitch) : NormalizedPitch;
	State.CurrentForwardMomentum += CurveValue * Data.Acceleration * DeltaTime;
	State.CurrentForwardMomentum = FMath::Clamp(State.CurrentForwardMomentum, Data.MinMomentum, Data.MaxMomentum);

	//calculate target velocity from momentum
	// Forward component: actor yaw only (strip pitch/roll from direction)
	const FRotator YawOnly(0.0f, GetActorRotation().Yaw, 0.0f);
	const FVector ForwardDir = YawOnly.Vector();
	const FVector RightDir = FRotationMatrix(YawOnly).GetScaledAxis(EAxis::Y);
	
	// Forward: pitch * -1 (nose-down = positive thrust along yaw direction)
	const FVector ForwardComp = ForwardDir * ((GetActorRotation().Pitch * State.CurrentForwardMomentum) * -1.0f); 													///State.CurrentForwardMomentum * (PitchDeg * -1.0f);
	// Right: momentum scaled by roll angle (bank = lateral drift)
	const FVector RightComp = RightDir * (State.CurrentForwardMomentum * GetActorRotation().Roll);
	const FVector UpComp = GetActorUpVector() * State.CurrentHoverVelocity;
	const FVector TargetVel = ForwardComp + RightComp + UpComp;
	// Smooth velocity interpolation
	const FVector CurrentVel = VehicleMeshComponent->GetPhysicsLinearVelocity();
	FVector NewVel = FMath::VInterpTo(CurrentVel, TargetVel, DeltaTime, 3.0f);
	NewVel = NewVel.GetClampedToMaxSize(Data.MaxVelocity);

	VehicleMeshComponent->SetPhysicsLinearVelocity(NewVel, false, NAME_None);

	const float UpZ = VehicleMeshComponent->GetUpVector().Z;
	float LerpUpZ = FMath::Lerp(-1.f, 0.f, UpZ);
	const float GravityDeltaV =	 LerpUpZ * Data.Gravity;					//(UpZ - 1.0f) * Data.Gravity;	// 0 when level, -Gravity at 90deg bank

	if (GravityDeltaV <= -0.75f)	// skips gravity only while the airframe is level
	{
		VehicleMeshComponent->AddImpulse(FVector(0.0f, 0.0f, GravityDeltaV * 10.0f * DeltaTime), NAME_None, true);
	}
}

#pragma endregion

#pragma region JetInput

void AVehicle_Base::HandleThrottleInput_Jet(float InputValue)
{
	auto& AircraftState = VehicleCurrentState.AircraftState;
	auto& JetState = AircraftState.JetState;
	auto& JetData = VehicleData->Jet_Data;
	JetState.CurrentThrottle = InputValue;
	float UnclampedThrust;

	switch (JetData.FlightModelType)
	{
		case EFlightModelType::Arcade:
			UnclampedThrust = (InputValue * GetWorld()->GetDeltaSeconds() * JetData.JetFlightData_Arcade.ThrustMultiplier) + JetState.CurrentThrust;
			JetState.CurrentThrust = FMath::Clamp(UnclampedThrust, 0, JetData.JetFlightData_Arcade.MaxThrustSpeed);
			if (!GetWorldTimerManager().IsTimerActive(ThrottleTimer))
			{
				GetWorldTimerManager().SetTimer(ThrottleTimer, this, &AVehicle_Base::UpdateThrottle_Jet_Arcade, GetWorld()->GetDeltaSeconds(), true);
			}
			break;
		case EFlightModelType::Chaos:
			if (!GetWorldTimerManager().IsTimerActive(ThrottleTimer))
			{
				GetWorldTimerManager().SetTimer(ThrottleTimer, this, &AVehicle_Base::UpdateThrottle_Jet_Chaos, GetWorld()->GetDeltaSeconds(), true);
			}
			break;
	}
}

void AVehicle_Base::HandlePitchInput_Jet(float InputValue)
{
	auto& AircraftState = VehicleCurrentState.AircraftState;
	auto& JetState = AircraftState.JetState;
	auto& JetData = VehicleData->Jet_Data;
	switch (JetData.FlightModelType)
	{
		case EFlightModelType::Arcade:
			UpdatePitch_Jet_Arcade(InputValue);
			break;
		case EFlightModelType::Chaos:
			UpdatePitch_Jet_Chaos(InputValue);
			break;
	}
}

void AVehicle_Base::HandleRollInput_Jet(float InputValue)
{
	auto& AircraftState = VehicleCurrentState.AircraftState;
	auto& JetData = VehicleData->Jet_Data;
	switch (JetData.FlightModelType)
	{
		case EFlightModelType::Arcade:
			UpdateRoll_Jet_Arcade(InputValue);
			break;
		case EFlightModelType::Chaos:
			UpdateRoll_Jet_Chaos(InputValue);
			break;
	}
}

void AVehicle_Base::UpdateThrottle_Jet_Chaos()
{
	auto& AircraftState = VehicleCurrentState.AircraftState;
	auto& JetState = AircraftState.JetState;
	JetState.CurrentThrust = FMath::FInterpTo(JetState.CurrentThrust, JetState.CurrentThrottle, GetWorld()->GetDeltaSeconds(), VehicleData->Jet_Data.JetFlightData_Chaos.ThrottleInterpSpeed);

	//do landing gear bool to select divide thruster by value here

	UpdateThruster_Chaos(JetState.CurrentThrust);
	if (JetState.CurrentThrottle == JetState.CurrentThrust)
	{
		GetWorldTimerManager().ClearTimer(ThrottleTimer);
	}
}

void AVehicle_Base::UpdateThruster_Chaos(float Throttle)
{
	auto& AircraftState = VehicleCurrentState.AircraftState;
	//ChaosVehicleMovement->SetThrottleInput(JetState.CurrentThrottle / GearDivider);
	ChaosVehicleMovement->SetThrottleInput(Throttle);

	if (Throttle != -1.0f && !AircraftState.bLandingGearIsDown)
	{
		ChaosVehicleMovement->SetHandbrakeInput(false);
	}
	else
	{
		ChaosVehicleMovement->SetHandbrakeInput(true);
	}
}

void AVehicle_Base::UpdatePitch_Jet_Chaos(float InputValue)
{
	auto& AircraftState = VehicleCurrentState.AircraftState;
	auto& JetState = AircraftState.JetState;
	const auto& JetData = VehicleData->Jet_Data;
	const float DeltaTime = GetWorld()->GetDeltaSeconds();
	const float& CurrentSpeed = GetCurrentSpeed_Chaos();

	//const bool bSlow = (CurrentSpeed <= JetData.JetFlightData_Arcade.ControlAuthoritySpeedThreshold);

	const float ClampValue = JetData.JetFlightData_Chaos.PitchClampCurve->GetFloatValue(CurrentSpeed);

	JetState.CurrentPitch = FMath::Clamp(InputValue, -0.6, 0.6);

	JetState.CurrentElevator = FMath::FInterpTo(JetState.CurrentElevator, JetState.CurrentPitch, DeltaTime, JetData.JetFlightData_Chaos.ControlInterpSpeed);

	if (CurrentSpeed > JetData.JetFlightData_Chaos.TakeoffVelocity)
	{
		ChaosVehicleMovement->SetPitchInput(JetState.CurrentElevator);
	}
}

void AVehicle_Base::UpdateRoll_Jet_Chaos(float InputValue)
{
	auto& AircraftState = VehicleCurrentState.AircraftState;
	auto& JetState = AircraftState.JetState;
	const auto& JetData = VehicleData->Jet_Data;
	const float DeltaTime = GetWorld()->GetDeltaSeconds();

	JetState.CurrentRoll = InputValue;

	JetState.CurrentFlaperon = FMath::FInterpTo(JetState.CurrentFlaperon, InputValue, DeltaTime, JetData.JetFlightData_Chaos.ControlInterpSpeed);

	const float Effectiveness = FMath::GetMappedRangeValueClamped(FVector2D(0.0f, JetData.JetFlightData_Chaos.FlaperonFullEffectSpeed), FVector2D(0.0f, 1.0f), GetCurrentSpeed_Chaos());

	const float RollInput = FMath::Clamp(JetState.CurrentFlaperon * Effectiveness, -1.0f, 1.0f);

	ChaosVehicleMovement->SetRollInput(RollInput);
}

void AVehicle_Base::UpdateYaw_Jet_Chaos(float InputValue)
{
	auto& AircraftState = VehicleCurrentState.AircraftState;
	auto& JetState = AircraftState.JetState;
	const auto& JetData = VehicleData->Jet_Data;
	const float DeltaTime = GetWorld()->GetDeltaSeconds();
	const float CurrentSpeed = GetVelocity().Size();

	JetState.CurrentYaw = InputValue;

	JetState.CurrentRudder = FMath::FInterpTo(JetState.CurrentRudder, InputValue, DeltaTime, JetData.JetFlightData_Chaos.ControlInterpSpeed);

	const bool bAirborne = CurrentSpeed > JetData.JetFlightData_Chaos.TakeoffVelocity;

	if (bAirborne)
	{
		const bool bSlow = (CurrentSpeed <= JetData.JetFlightData_Chaos.ControlAuthoritySpeedThreshold);
		const float YawClamp = bSlow ? JetData.JetFlightData_Chaos.YawMax_Slow : 1.0f;

		const float YawInput = FMath::Clamp(InputValue, -YawClamp, YawClamp);
		ChaosVehicleMovement->SetYawInput(YawInput);
	}
	else
	{
		const float RudderInput = FMath::Clamp(JetState.CurrentRudder, -JetData.JetFlightData_Chaos.RudderGroundClamp, JetData.JetFlightData_Chaos.RudderGroundClamp);
		ChaosVehicleMovement->SetYawInput(RudderInput);
	}
}

void AVehicle_Base::AutoLevel_Jet()
{
}

void AVehicle_Base::UpdateThrottle_Jet_Arcade()
{
	const FJetFlightModel_Arcade& FlightModelData = VehicleData->Jet_Data.JetFlightData_Arcade;
	auto& AircraftState = VehicleCurrentState.AircraftState;
	auto& JetState = AircraftState.JetState;

	float NewCurrentSpeed = FMath::FInterpTo(JetState.CurrentSpeed, JetState.CurrentThrust, GetWorld()->GetDeltaSeconds(), FlightModelData.ThrustDrag);
	if (JetState.CurrentThrust < JetState.CurrentSpeed)
	{
		JetState.CurrentSpeed = NewCurrentSpeed;
	}
	else
	{
		JetState.CurrentSpeed = JetState.CurrentThrust;
	}

	FVector NewPosition = ((JetState.CurrentSpeed * GetWorld()->GetDeltaSeconds()) * GetActorForwardVector());
	float Gravity = 981.0f;
	float AppliedGravity = FMath::GetMappedRangeValueClamped(FVector2D(0.0f, FlightModelData.TakeOffSpeedReq), FVector2D(Gravity, 0.0f), JetState.CurrentSpeed);
	float NewZ = NewPosition.Z - (AppliedGravity * GetWorld()->GetDeltaSeconds());
	FVector DeltaLocation = FVector(NewPosition.X, NewPosition.Y, NewZ);
	bool bSweep = true;
	FHitResult* HitResult = nullptr;
	AddActorWorldOffset(DeltaLocation, bSweep, HitResult, ETeleportType::None);
}

void AVehicle_Base::UpdatePitch_Jet_Arcade(float InputValue)
{
	const auto& JetData = VehicleData->Jet_Data;
	auto& AircraftState = VehicleCurrentState.AircraftState;
	auto& JetState = AircraftState.JetState;
	if (JetState.CurrentThrust < JetData.JetFlightData_Arcade.TakeOffSpeedReq) { return; }

	float TargetPitch = InputValue;

	JetState.CurrentPitch = FMath::FInterpTo(JetState.CurrentPitch, TargetPitch, GetWorld()->GetDeltaSeconds(), JetData.JetFlightData_Arcade.PitchSpeed);
	float NewDeltaPitch = JetState.CurrentPitch * GetWorld()->GetDeltaSeconds() * JetData.JetFlightData_Arcade.PitchMultiplier;

	AddActorLocalRotation(FRotator(NewDeltaPitch, 0.0f, 0.0f));
}

void AVehicle_Base::UpdateRoll_Jet_Arcade(float InputValue)
{
	const auto& JetData = VehicleData->Jet_Data;
	auto& AircraftState = VehicleCurrentState.AircraftState;
	auto& JetState = AircraftState.JetState;

	float TargetRoll = InputValue;

	JetState.CurrentRoll = FMath::FInterpTo(JetState.CurrentRoll, TargetRoll, GetWorld()->GetDeltaSeconds(), JetData.JetFlightData_Arcade.RollSpeed);
	float NewDeltaRoll = JetState.CurrentRoll * GetWorld()->GetDeltaSeconds() * JetData.JetFlightData_Arcade.RollMultipler;

	AddActorLocalRotation(FRotator(0.0f, 0.0f, NewDeltaRoll));
}

#pragma endregion

#pragma region Throttle

void AVehicle_Base::Input_HandleApplyThrottle(float ThrottleValue, int32 SeatIndex)
{
	const EMovementType& MovementType = VehicleTypeDefintion->MovementType;
	switch (MovementType)
	{
		case EMovementType::GroundVehicle:
			HandleApplyThrottle_GV(ThrottleValue, SeatIndex);
			break;
		case EMovementType::Helicopter:
			UpdateThrottle_Heli(ThrottleValue);
			break;
		case EMovementType::Jet:
			HandleThrottleInput_Jet(ThrottleValue);
			break;
	}
}

void AVehicle_Base::Input_HandleReleaseThrottle()
{
	const EMovementType& MovementType = VehicleTypeDefintion->MovementType;
	switch (MovementType)
	{
		case EMovementType::GroundVehicle:
			UpdateThrottle_GV_Stop();
			break;
	}
}

#pragma endregion

void AVehicle_Base::ToggleRemoteViewMode(int32 SeatIndex)
{
	//ITS ASSUMED IF THIS IS CALLED THE THING CALLING IT IS A LOCALHUMAN
	if (VehicleData->Seats[SeatIndex].ViewMethod != E_ViewMethod::Remote)	{return; }
	FSeatState& SeatState = VehicleCurrentState.SeatStates[SeatIndex];
	if (SeatState.DefaultCamera && SeatState.DefaultCamera->IsActive())
	{
		//FP --> TP
		UpdateSeatActiveCamera(SeatIndex, SeatState.TPCamera);
		if (UBS2FunctionLibrary::GetHUDSubsystem(this)->CurrentVehicleHMD.Get())
		{
			UBS2FunctionLibrary::GetHUDSubsystem(this)->CurrentVehicleHMD.Get()->SetVisibility(ESlateVisibility::Hidden);
		}
	}
	else if (SeatState.TPCamera && SeatState.TPCamera->IsActive())
	{
		//TP --> FP
		UpdateSeatActiveCamera(SeatIndex, SeatState.DefaultCamera);
		if (UBS2FunctionLibrary::GetHUDSubsystem(this)->CurrentVehicleHMD.Get())
		{
			UBS2FunctionLibrary::GetHUDSubsystem(this)->CurrentVehicleHMD.Get()->SetVisibility(ESlateVisibility::Visible);
		}
	}
}

void AVehicle_Base::StartEngine()
{
	//start engine audio
	UGameplayStatics::SpawnSoundAttached(Cast<USoundBase>(VehicleData->GenericVehicleAudio.EngineStartupAudio), GetRootComponent());		//move to metasound?
	
	VehicleCurrentState.GenericVehicleState.EngineAudioComponent.Get()->Activate();
	VehicleCurrentState.GenericVehicleState.EngineAudioComponent.Get()->SetTriggerParameter(FName("Event_Start"));
	VehicleCurrentState.GenericVehicleState.InteriorAudioComponent.Get()->Activate();
	VehicleCurrentState.GenericVehicleState.InteriorAudioComponent.Get()->SetTriggerParameter(FName("Event_Start"));
	RefreshOccupantAudio();
}

void AVehicle_Base::StopEngine()
{
	//shutdown engine audio
	//add thing somewhere that allows for engine to stay on when exit seat?
	VehicleCurrentState.GenericVehicleState.EngineAudioComponent.Get()->SetTriggerParameter(FName("Event_Stop"));
	VehicleCurrentState.GenericVehicleState.InteriorAudioComponent.Get()->SetTriggerParameter(FName("Event_Stop"));
	GetWorldTimerManager().ClearTimer(EngineUpdateTimer);
	UGameplayStatics::SpawnSoundAttached(VehicleData->GenericVehicleAudio.EngineShutdownAudio, GetRootComponent());		//move to metasound?
	RefreshOccupantAudio();
}

#pragma endregion

int32 AVehicle_Base::GetControlledTurret(int32 SeatIndex)
{
	return VehicleTypeDefintion->SeatDefinitions[SeatIndex].ControlledTurretIndexes[0];
}

void AVehicle_Base::GetTurretPitchRange(int32 TurretIndex, float& OutMin, float& OutMax, float& OutCurrent)
{
	OutMin = VehicleData->Turrets[TurretIndex].TurretPitch.TurretMinMax.GetLowerBoundValue();
	OutMax = VehicleData->Turrets[TurretIndex].TurretPitch.TurretMinMax.GetUpperBoundValue();
	OutCurrent = VehicleLoadoutManager->TurretStates[TurretIndex].Y;
}

UCameraComponent* AVehicle_Base::GetSeatWeaponCam(int32 SeatIndex)
{
	const FVehicleTypeSeatDefinition& SeatTypeData = VehicleTypeDefintion->SeatDefinitions[SeatIndex];
	if (SeatTypeData.SeatRole != ESeatRole::Gunner && SeatTypeData.SeatRole != ESeatRole::DriverGunner)
	{
		return nullptr;
	}
	FSeatWeaponSystem_Runtime* WeaponSystem = VehicleLoadoutManager->VehicleWeaponSystem.Find(SeatIndex);
	if (!WeaponSystem)
	{
		return nullptr;   // weapon system for this seat hasn't been set up yet
	}

	int32 CWI = VehicleLoadoutManager->GetCWIForSeat(SeatIndex);
	if (!WeaponSystem->Weapons.IsValidIndex(CWI))
	{
		return nullptr;
	}

	FVehicleWeapon_Runtime& CurrentWeapon = VehicleLoadoutManager->VehicleWeaponSystem.Find(SeatIndex)->Weapons[CWI];
	const FVehicleWeaponInstanceData& VWID = VehicleLoadoutManager->GetVWID(SeatIndex, CWI, CurrentWeapon.VehicleWeaponState.BaseWeaponState.WeaponID);
	return VWID.bHasSpecialCam ? CurrentWeapon.VehicleWeaponState.WeaponTurretCamera : nullptr;
}

UCameraComponent* AVehicle_Base::GetRemoteActiveCam(int32 SeatIndex)
{
	UCameraComponent* WeaponCam = GetSeatWeaponCam(SeatIndex);
	return WeaponCam ? WeaponCam : VehicleCurrentState.SeatStates[SeatIndex].DefaultCamera;
}

const FVehicleTypeSeatDefinition& AVehicle_Base::GetVehicleTypeSeatDefinition(int32 SeatIndex)
{
	return VehicleTypeDefintion->SeatDefinitions[SeatIndex];
}

const FSeatData& AVehicle_Base::GetSeatData(int32 SeatIndex)
{
	return VehicleData->Seats[SeatIndex];
}

TObjectPtr<UWidgetComponent> AVehicle_Base::GetReticleSeatHUDComp(int32 SeatIndex)
{
	if (VehicleCurrentState.SeatStates[SeatIndex].ReticleHostIndex != INDEX_NONE)
	{
		int32& ReticleIndex = VehicleCurrentState.SeatStates[SeatIndex].ReticleHostIndex;
		if (VehicleCurrentState.SeatStates[SeatIndex].Displays[ReticleIndex].SeatHUDComponent)
		{
			return VehicleCurrentState.SeatStates[SeatIndex].Displays[ReticleIndex].SeatHUDComponent;
		}
		return nullptr;
	}
	return nullptr;
}

bool AVehicle_Base::IsLocalHumanAboard() const
{
	for (const FSeatState& Seat : VehicleCurrentState.SeatStates)
	{
		if (Seat.UpdateHUD) { return true; }
	}
	return false;
}

bool AVehicle_Base::IsLocalHumanInThirdPerson() const
{
	for (const FSeatState& Seat : VehicleCurrentState.SeatStates)
	{
		if (Seat.UpdateHUD && Seat.TPCamera && Seat.TPCamera->IsActive())
		{
			return true;
		}
	}
	return false;
}

float AVehicle_Base::GetCurrentSpeed()
{
	return GetVelocity().Size();
}

float AVehicle_Base::GetCurrentSpeed_Chaos()
{
	//returns KM/H
	return FMath::Floor(FMath::Abs(ChaosVehicleMovement->GetForwardSpeed() * 0.036f));
}

USkeletalMeshComponent* AVehicle_Base::GetMesh() const
{
	return VehicleMeshComponent;
}

FName AVehicle_Base::GetVehicleID() const
{
	return VehicleStartingData.VehicleID;
}

const FVehicleData& AVehicle_Base::GetVehicleData() const
{
	return *VehicleData;
}

const FVehicleCurrentState& AVehicle_Base::GetVehicleState() const
{
	return VehicleCurrentState;
}

void AVehicle_Base::GetInteractObjectInfo_Implementation(FText& ObjectName, TSoftObjectPtr<UTexture2D>& ObjectIcon)
{
	if (GetIsVehicleDestroyed())	{ return; }
	ObjectName = VehicleData->Vehicle_DisplayName;
	ObjectIcon = VehicleData->VehicleIcon;
}

bool AVehicle_Base::GetIfCanLockOn_Implementation(const TArray<ETargetingCategory>& TargetingCategories, EHomingCapability HomingCapability)
{
	if (GetIsVehicleDestroyed())	{ return false; }
	switch (HomingCapability)
	{
		case EHomingCapability::NoHoming:
			return false;
		case EHomingCapability::WireGuided1:
			break;
		case EHomingCapability::WireGuided2:	//(the 1 that allows for some form of homing)
		case EHomingCapability::CanLockOn:
		case EHomingCapability::RequireLockOn:
			for (ETargetingCategory TargetingCategory : TargetingCategories)
			{
				switch (TargetingCategory)
				{
					case ETargetingCategory::GroundVehicle:
						if (VehicleTypeDefintion->MovementType == EMovementType::GroundVehicle || VehicleTypeDefintion->MovementType == EMovementType::Boat)
						{
							return true;
						}
						break;
					case ETargetingCategory::Aircraft:
						if (VehicleTypeDefintion->MovementType == EMovementType::Helicopter || VehicleTypeDefintion->MovementType == EMovementType::Jet)
						{
							return true;
						}
						break;
					case ETargetingCategory::LazedTarget:
						//if this vehicle is currently lazed
						break;
					}
			}
			return false;
	}
	return false;
}

EArmorType AVehicle_Base::GetArmorType_Implementation()
{
	//cache vehicle type definition as ptr?
	return UBS2FunctionLibrary::GetDataSubsystem(this)->GetVehicleDefaults()->VehicleTypeDefintions.Find(VehicleData->Vehicle_Type)->VehicleHealthDefinition.BaseHealthData.ArmorType;
}

float AVehicle_Base::GetHitZoneMultiplier_Implementation(FName BoneName, FVector HitLocation)
{
	FName ArmorName = VehicleHealthComponent->GetVehicleArmorZone(HitLocation);
	float ArmorMultiplier = *UBS2FunctionLibrary::GetDataSubsystem(this)->GetVehicleDefaults()->VehicleTypeDefintions.Find(VehicleData->Vehicle_Type)->VehicleCombatDefinition.ArmorHitMultipliers.Find(ArmorName);
	return ArmorMultiplier;
}





