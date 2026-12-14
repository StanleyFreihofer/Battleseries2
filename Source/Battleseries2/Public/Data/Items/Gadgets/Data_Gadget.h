#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "CollisionShape.h"
#include "Data/Core/CoreEnums.h"
#include "Data/Core/CoreTypes.h"
#include "Data/Items/ItemStructs.h"
#include "Data/Items/Weapons/WeaponEnums.h"
#include "Data/Items/Gadgets/GadgetEnums.h"
#include "Data/Items/Weapons/Data_WeaponAttachments.h"
#include "Data_Gadget.generated.h"


/** 
 * data FOR CLASSIC GADGETS AND VEHICLE GADGETS ONLY
 * gadgets that are weapons should be listed in their respective data
 * WEAPON GADGETS SHOULD NOT BE LISTED HERE
**/

//1. ModifierOp (add, subtract, etc)
//2. EffectValue (how to do non-predefined values (whats the current magsize size for the gun for example?)) 
//3. thing to modify (would have to be state (maybe sometimes current stats)... health, armor, ammo, reload speed)
//4. TickInterval (eg. every x seconds)
//5. what things does it modify (characters, vehicle, projectile)
	
	
//EXAMPLE
//ADD 30 AMMO 5 CHARACTER			(resupply 30 ammo to character every 5 seconds)

struct FWeaponStatModifierData;

USTRUCT(BlueprintType)
struct FGadgetAnimData_Arms
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FHeldItemAnimData_Base BaseItemAnimData = FHeldItemAnimData_Base();

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<UAnimMontage> DeployGadget_Arms = nullptr;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<UAnimMontage> UseGadget_Arms = nullptr;
};

USTRUCT(BlueprintType)
struct FGadgetAnimData 
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FGadgetAnimData_Arms GadgetArmsAnimData = FGadgetAnimData_Arms();
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ToolTip = "should play when gadget touches ground/is deploying"))
	TSoftObjectPtr<UAnimMontage> GadgetDeployed = nullptr;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ToolTip = "plays when ever gadget is activated/used"))
	TSoftObjectPtr<UAnimSequence> GadgetUsed = nullptr;
};

USTRUCT(BlueprintType)
struct FGadgetTriggerData
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	ECustomCollisionShapeType ShapeType = ECustomCollisionShapeType::Sphere;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "ShapeType == ECustomCollisionShapeType::Sphere"))
	float SphereRadius = 200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "ShapeType == ECustomCollisionShapeType::Box"))
	FVector BoxExtent = FVector(100.f);
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ToolTip = "what type of thing is it triggered by"))
	TArray<ECoreObjectType> EligibleObjects;
	
	//offset (for claymores for example)
};

USTRUCT(BlueprintType)
struct FGadgetEffectData
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EEffectCategory EffectCategory = EEffectCategory::StatEffect;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "EffectCategory == EEffectCategory::StatEffect", EditConditionHides, ToolTip = "the weapon states this gadget affects, with its own operation/value/valuemode"))
	TMap<EWeaponStateType, FWeaponStatModifierData> WeaponStateModifiers;
	
	//STAT modifiers (1 for vehicle, character, weapon, etc)
	
	//any further filters
};

USTRUCT(BlueprintType)
struct FGadgetActivationData
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<EGadgetActivation> ActivationMethods; 
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bHasTriggerVolume = false;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "bHasTriggerVolume", EditConditionHides))
	FGadgetTriggerData TriggerData = FGadgetTriggerData();
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ToolTip = "the gadgets activates/triggers every of this value. 0 = one-shot (claymore, mines); >0 = repeating (crates)"))
	float TickInterval = 0.f;		//initial vs. consecutive tick interval?
};

USTRUCT(BlueprintType)
struct FGadgetData : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FText DisplayName = FText();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FText Description = FText();
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	EGadgetType GadgetType = EGadgetType::Gadget;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (ToolTip = "if the gadget is a vehicle, this is the VehicleID, if the gadget is a munition (c4), this is the MunitionID", EditCondition = "GadgetType == EGadgetType::Vehicle || GadgetType == EGadgetType::Munition", EditConditionHides))
	FName ItemID = NAME_None;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carry", meta = (ToolTip = "mesh that you hold"))
	TSoftObjectPtr<USkeletalMesh> HeldGadgetMesh = nullptr;		//<--change to skeletal mesh
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carry", meta = (ToolTip = "placed mesh", EditCondition = "GadgetType == EGadgetType::Gadget", EditConditionHides))
	TSoftObjectPtr<UStaticMesh> GadgetMesh = nullptr;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carry", meta = (ToolTip = "if valid, this will place an actual gadget mesh in addition to the held mesh in the character's hand at this socket assuming current inventory is > 0, (eg. c4 brick)"))
	FName GadgetMeshSocket = NAME_None;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carry")
	FGadgetAnimData GadgetAnimData = FGadgetAnimData();
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category= "Gadget Effects", meta = (ToolTip = "effects for actual gadgets, not item gadgets such as vehicles, weapons, munitions/projectiles, effects for those should be listed in their respective data", EditCondition = "GadgetType == EGadgetType::Gadget", EditConditionHides))
	TArray<FGadgetEffectData> GadgetEffects;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Deploy")
	bool bRequiresPlacementPreview = false;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Deploy", meta = (ToolTip = "the force at which the gadget is thrown at", EditCondition = "bRequiresPlacementPreview == false", EditConditionHides))
	float ThrowForce = 0.f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category= "Deploy", meta = (ToolTip = "if true, will automatically drop gadget on equip"))
	bool AutoDrop = false;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Activation")
	FGadgetActivationData GadgetActivationData = FGadgetActivationData();
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (ToolTip = "if true, this gadget is able to be picked back up when placed"))
	bool AbleToPickup = false;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (ToolTip = "the default amount of the gadget a person gets"))					//same as max active instances?		//max inventory count?
	int32 DefaultInventoryCount = 1;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (ToolTip = "the max  amount of the gadget a person can have"))					
	int32 MaxInventoryCount = 1;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (ToolTip = "if > -1, gadgets 'ammo' count will automatically start replenishing at this rate"))
	float AutoRefillRate = -1.f;
	
	//replenish delay?
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Instance", meta = (TooTip = "the maximum amount of gadget entities/objects that can be placed/active in the world at once. If exceeded the first placed gadget will be deleted and removed from the world"))
	int32 MaxActiveInstances = 1;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Instance", meta = (ToolTip = "time before gadget self-destructs, anything > 0 is considered an active value"))
	float TimeLimit = 0.f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Instance", meta = (ToolTip = "max amount of usages before gadget self-destructs, 0 is considered unlimited usages, 1 is essentially destroy on 1 use/trigger (eg. claymore)"))
	int32 MaxUsages = 0;
};
