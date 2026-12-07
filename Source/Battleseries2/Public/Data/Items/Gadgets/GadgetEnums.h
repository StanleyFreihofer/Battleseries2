#pragma once

#include "CoreMinimal.h"
#include "GadgetEnums.generated.h"

UENUM(BlueprintType)
enum class EGadgetType : uint8
{
	Vehicle		UMETA(DisplayName = "Vehicle", ToolTip = "Gadget that is a vehicle (EOD Bot, Drone, etc)"),
	Munition	UMETA(DisplayName = "Munition", ToolTip = "Gadget that is a munition/projectile (c4, claymore, AT mines, etc)"),
	Gadget		UMETA(DisplayName = "Gadget", ToolTip = "Every other type of gadget, a placed or thrown actor driven by gadget data")
};

UENUM(BlueprintType) 
enum class EGadgetActivation : uint8
{
	OnPlaced		UMETA(DisplayName = "OnPlaced", ToolTip = "immediately on deploy (smoke, beacon), not called on every 'equip' of gadget"),      
	OnEquip			UMETA(DisplayName = "OnEquip", ToolTip = "immediately on equip of gadget if any are placed (mainly used for auto enter vehicle gadgets)"),
	OnOverlap		UMETA(DisplayName = "OnOverlap", ToolTip = "something eligible enters the trigger (mines, claymore, trophy"),
	OnCommand		UMETA(DisplayName = "OnCommand", ToolTip = "the owner triggers it (c4 detonator)"),    
	OnDestroyed		UMETA(DisplayName = "OnDestroyed", ToolTip = "when shot or blown up (chain reaction)")
};

UENUM(BlueprintType)
enum class EGadgetTriggerEffect : uint8
{
	//used only by actual gadgets? (not munitions/vehicles?)
	//Damage		UMETA(DisplayName = "Damage"),		//damage/destroy grenades and other munitions/projectiles?
	Health		UMETA(DisplayName = "Health"),
	Resupply	UMETA(DisplayName = "Resupply"),
	Alert		UMETA(DisplayName = "Alert"),
};