#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Engine/DataTable.h"
#include "BS2DataSettings.generated.h"

class UDA_CharacterDefaults;
class UDA_VehicleDefaults;
class UDA_SoldierClassDefaults;
class UDA_WeaponDefaults;
class UDA_CustomizationDefaults;
class UDA_CoreDefaults;

/**
 * Central registry of which data tables / data assets the game uses.
 * Edit in Project Settings -> Game -> BS2 Data (saved to DefaultGame.ini).
 *
 * Config only - no runtime state. UDataManagerSubsystem loads + caches these at game start.
 * GetDefault<UBS2DataSettings>() works in editor and at runtime, so editor code
 * (OnConstruction, editor utility widgets) can use FindRow below without a GameInstance.
 *
 * NOTE: soft refs in ini are NOT followed by the cooker. The data folders must be listed in
 * Project Settings -> Packaging -> Additional Asset Directories to Cook.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "BS2 Data"))
class BATTLESERIES2_API UBS2DataSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:

    // Data tables
    UPROPERTY(Config, EditAnywhere, Category = "Data Tables")
    TSoftObjectPtr<UDataTable> InfantryWeaponDataTableAsset;

    UPROPERTY(Config, EditAnywhere, Category = "Data Tables")
    TSoftObjectPtr<UDataTable> GadgetDataTableAsset;

    UPROPERTY(Config, EditAnywhere, Category = "Data Tables")
    TSoftObjectPtr<UDataTable> WeaponAttachmentDataTableAsset;

    UPROPERTY(Config, EditAnywhere, Category = "Data Tables")
    TSoftObjectPtr<UDataTable> VehicleDataTableAsset;

    UPROPERTY(Config, EditAnywhere, Category = "Data Tables")
    TSoftObjectPtr<UDataTable> VehicleWeaponDataTableAsset;

    UPROPERTY(Config, EditAnywhere, Category = "Data Tables")
    TSoftObjectPtr<UDataTable> ProjectileDataTableAsset;

    UPROPERTY(Config, EditAnywhere, Category = "Data Tables")
    TSoftObjectPtr<UDataTable> VehicleAttachmentDataTableAsset;

    UPROPERTY(Config, EditAnywhere, Category = "Data Tables")
    TSoftObjectPtr<UDataTable> OpticDataTableAsset;

    UPROPERTY(Config, EditAnywhere, Category = "Data Tables")
    TSoftObjectPtr<UDataTable> CamoDataTableAsset;
    
    UPROPERTY(Config, EditAnywhere, Category = "Data Tables")
    TSoftObjectPtr<UDataTable> LightingPresetDataTableAsset;

    // Row of LightingPresetDataTableAsset applied when a world begins play. None leaves the level as authored.
    UPROPERTY(Config, EditAnywhere, Category = "Lighting")          //<--move this to some sort of level or lighting defaults thing
    FName StartupLightingPresetID;

    // Data assets
    UPROPERTY(Config, EditAnywhere, Category = "Data Assets")
    TSoftObjectPtr<UDA_CoreDefaults> CoreDefaultsDefinitionsDAAsset;

    UPROPERTY(Config, EditAnywhere, Category = "Data Assets")
    TSoftObjectPtr<UDA_CharacterDefaults> CharacterDefaultsDAAsset;

    UPROPERTY(Config, EditAnywhere, Category = "Data Assets")
    TSoftObjectPtr<UDA_SoldierClassDefaults> SoldierClassDefaultsDAAsset;

    UPROPERTY(Config, EditAnywhere, Category = "Data Assets")
    TSoftObjectPtr<UDA_WeaponDefaults> WeaponDefaultsDAAsset;

    UPROPERTY(Config, EditAnywhere, Category = "Data Assets")
    TSoftObjectPtr<UDA_VehicleDefaults> VehicleDefaultsDAAsset;

    UPROPERTY(Config, EditAnywhere, Category = "Data Assets")
    TSoftObjectPtr<UDA_CustomizationDefaults> CustomizationDefaultsDAAsset;
    
    
    virtual FName GetCategoryName() const override { return TEXT("Game"); }

    static const UBS2DataSettings* Get() { return GetDefault<UBS2DataSettings>(); }

    // Editor-safe row lookup straight from settings (no subsystem needed).
    // e.g. UBS2DataSettings::FindRow<FVehicleData>(UBS2DataSettings::Get()->VehicleDataTableAsset, VehicleID)
    template <typename RowType>     //<--allows it choose what struct to call function with (eg. FindRow<FVehicleData>  )
    static const RowType* GetDataTableRow(const TSoftObjectPtr<UDataTable>& Table, FName RowName)
    {
        const UDataTable* DT = Table.LoadSynchronous();
        return DT ? DT->FindRow<RowType>(RowName, TEXT("UBS2DataSettings::FindRow")) : nullptr;
    }
    
    static const UDataTable* GetDataTable(const TSoftObjectPtr<UDataTable>& Table) 
    {
        const UDataTable* DT = Table.LoadSynchronous();
        return DT;
    }
};