//Data_Seat.h
//move this whole thing into vehicle?
#pragma once

#include "CoreMinimal.h"
#include "Data/Characters/CharacterEnums.h"
#include "Data/Items/Weapons/WeaponEnums.h"
#include "Data/Vehicles/VehicleEnums.h"
#include "Data_Seat.generated.h"


USTRUCT(BlueprintType)
struct FVehicleWeaponCamBehavior
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EVehicleWeaponCamMountMethod MountMethod = EVehicleWeaponCamMountMethod::VehicleMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EVehicleWeaponCamActivationMethod WeaponCamActivationMethod = EVehicleWeaponCamActivationMethod::Equip;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName DefaultWeaponCamOptic = FName("O_60hz");
};

USTRUCT(BlueprintType)
struct FVehicleDecorative
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName SocketName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FTransform TransformOffset = FTransform::Identity;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName AttachmentID = FName();
};

USTRUCT(BlueprintType)
struct FVehicleAttachmentInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (Tooltip = "The mesh for this weapon if not just part of the vehicle mesh"))
	FName AttachmentID = FName();

	UPROPERTY(EditAnywhere, BlueprintReadWrite)				//change sockets to have attachment ID at end so this isnt needed?
	FTransform AttachmentTransform = FTransform::Identity;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (Tooltip = "whether or not to attach the character to a socket on this mesh, would allow the character to move with mesh, like a turret for example"))
	bool bAttachCharacter = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (Tooltip = "relative transform of character on this mesh if attached", EditCondition = "bAttachCharacter", EditConditionHides = true))
	FTransform CharacterTransform = FTransform::Identity;	//NOT NEEDED?
};

USTRUCT(BlueprintType)
struct FVehicleWeaponUIInstanceData
{
	GENERATED_BODY()

	//reticle data
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	UTexture2D* WeaponReticle = nullptr;		//russian reticle for tank shell in t72/t90, etc
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ReticleScale = 1.0f;
};


//move to weapon data/somewhere else?
USTRUCT(BlueprintType)
struct FVehicleWeaponInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EFireMethod FireMethod = EFireMethod::Default;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float MaxInwardAngle = 5.f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float MaxOutwardAngle = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bAreProjectilesMounted = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)		//muzzle type doesnt matter if projectiles are mounted
	EMuzzleType MuzzleType = EMuzzleType::Gun;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ToolTip = "determines what part of the vehicle's hierarchy determines the forward direction for this weapon, only matters for windowed seats"))
	EWindowedAimAnchor WindowedAimAnchor = EWindowedAimAnchor::Hull;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ToolTip = "Recoil multiplier that gets multiplied to angular impulse"))
	float RecoilMultiplier = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bHasSeparateMesh = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "bHasSeparateMesh", EditConditionHides = true))
	FVehicleAttachmentInstanceData AttachmentInstanceData = FVehicleAttachmentInstanceData();

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bHasSpecialCam = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "bHasSpecialCam", EditConditionHides = true))
	FVehicleWeaponCamBehavior WeaponCamBehavior = FVehicleWeaponCamBehavior();

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FVehicleWeaponUIInstanceData WeaponUIInstanceData = FVehicleWeaponUIInstanceData();

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FVehicleDecorative> WeaponDecoratives;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FName> BonesToHide;
};

USTRUCT(BlueprintType)
struct FVehicleWeaponSlotChoices
{
	GENERATED_BODY()

	// This is the map that holds all weapon choices for a single slot.
	//this is its own struct because blueprints dont play nice with maps
	//key = WeaponID
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TMap<FName, FVehicleWeaponInstanceData> WeaponChoices;

	//bSlotThatDrivesWeaponMesh?
};

USTRUCT(BlueprintType)
struct FCountermeasureDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName CountermeasureID = NAME_None;
	//countermeasure instance data
};

USTRUCT(BlueprintType)
struct FOpticDefinition
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName OpticID = NAME_None;
};

USTRUCT(BlueprintType)
struct FUpgradeDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName UpgradeID = NAME_None;
	//upgrade instance data
};


USTRUCT(BlueprintType)
struct FAvailableItems
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (tooltip = "the weapon index that drives the weapon mesh for this seat"))
	int32 WeaponMeshDriverSlotIndex = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FVehicleWeaponSlotChoices> AvailableWeaponSlots; //index 0 is primary, 1 is secondary

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FCountermeasureDefinition> AvailableCountermeasures;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FUpgradeDefinition> AvailableUpgrades;

	TArray<FName> GetDefaultWeaponIDs() const
	{
		TArray<FName> DefaultWeaponIDs;

		for (const FVehicleWeaponSlotChoices& SlotWrapper : AvailableWeaponSlots)
		{
			const TMap<FName, FVehicleWeaponInstanceData>& SlotChoices = SlotWrapper.WeaponChoices;
			if (SlotChoices.Num() > 0)
			{
				auto MapIterator = SlotChoices.CreateConstIterator();
				DefaultWeaponIDs.Add(MapIterator.Key());
			}
			else
			{
				DefaultWeaponIDs.Add(NAME_None);
			}
		}
		return DefaultWeaponIDs;
	}
};

USTRUCT(BlueprintType)
struct FSeatDisplayData
{
	GENERATED_BODY()
	
	//world-space widget layer
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName HUDAttachSocket = NAME_None;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (tooltip = "actual in-word HUD (worldspace widget), leave this blank if none"))
	TSubclassOf<UUserWidget> SeatHUD = nullptr;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (tooltip = "resolution/how many pixels the widget renders in"))
	FVector2D SeatHUDDrawSize = FVector2D(1920.f, 1080.f);		
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ToolTip = "world size"))
	FVector2D SeatHUDScale = FVector2D();	
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (tooltip = "weapon reticle quad attaches to this display, and the windowed rangefinder projects onto its plane"))
	bool bHostsWeaponReticle = false;
	
	//SCREEN LAYER
	
	//render target layer
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName DisplayAttachSocket = NAME_None;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ToolTip = "the scale of the static mesh plane that serves as the render target (dimensions in cm)"))
	FVector2D GaugeScreenSize = FVector2D();
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<UMaterialInterface> ScreenMaterial = nullptr;
	
	//render target camera layer
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName CameraAttachSocket = NAME_None;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName OpticID = NAME_None;;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<UTextureRenderTarget2D> TextureTarget = nullptr;
	
	
};

USTRUCT(BlueprintType)
struct FCharacterSeatContext
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bIsCharacterVisible = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (tooltip = "standard seat HUD/HMD (non-worldspace, added to player screen)"))
	TSubclassOf<UUserWidget> SeatHMD = nullptr;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TSubclassOf<UAnimInstance> SeatABP_FP = nullptr;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TSubclassOf<UAnimInstance> SeatABP_3P = nullptr;
};

USTRUCT(BlueprintType)
struct FSeatData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	E_ViewMethod ViewMethod = E_ViewMethod::Windowed;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ToolTip = "for SC_Sockets not on a bone that pitches", EditCondition = "ViewMethod == E_ViewMethod::Remote", EditConditionHides = true))
	bool bPitchDefaultCamera = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FCharacterSeatContext DefaultCharacterContext = FCharacterSeatContext();
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FSeatDisplayData> SeatDisplays;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName DefaultOptic = FName("O_60hz");

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FAvailableItems AvailableItems;
};
