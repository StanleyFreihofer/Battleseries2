// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "LightingPresetSubsystem.generated.h"

struct FLightingPreset;

/**
 * Writes an FLightingPreset row onto the lighting actors that already exist in the level.
 *
 * Nothing is baked and no second map is created: a preset is transient property state, so the
 * same level can run as daylight or as darkness-driven night. Presets are rows of the lighting
 * preset data table in Project Settings > Game > BS2 Data (row name = preset ID) and are applied
 * with FOB.Lighting <PresetID>.
 *
 * Rows are read through UBS2DataSettings rather than UDataManagerSubsystem because this
 * subsystem also runs in the editor world, where there is no GameInstance.
 */

UCLASS()
class BATTLESERIES2_API ULightingPresetSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Also runs for the editor world so presets can be flipped while not playing. */
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** Looks up LightingPresetID in the lighting preset data table and applies it to the level's lighting actors. */
	UFUNCTION(BlueprintCallable, Category = "Lighting")
	bool ApplyPreset(FName LightingPresetID);

	/** Row names of the lighting preset data table, sorted. */
	UFUNCTION(BlueprintPure, Category = "Lighting")
	TArray<FName> GetPresetIds() const;

private:
	/** Matches by object name when possible, otherwise falls back to the first actor of the class. */
	static AActor* FindActor(UWorld* World, UClass* ActorClass, FName ActorName);

	static void ApplySun(UWorld* World, const FLightingPreset& Preset);
	static void ApplySky(UWorld* World, const FLightingPreset& Preset);
	static void ApplyFog(UWorld* World, const FLightingPreset& Preset);
	static void ApplyPostProcess(UWorld* World, const FLightingPreset& Preset);
	static void ApplyReflectionCaptures(UWorld* World, const FLightingPreset& Preset);
};
