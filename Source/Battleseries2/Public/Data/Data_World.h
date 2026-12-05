#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Data_World.generated.h"

//data for levels/maps/worlds

USTRUCT(BlueprintType)
struct FMinimapData
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<UTexture2D> MapTexture2D = nullptr;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)			// world XY at the image's centre
	FVector2D ImageWorldCenter = FVector2D::ZeroVector;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)	  // world cm across one side of the image
	float ImageWorldSize = 200000.f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ViewSize = 30000.f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bRotateWithPlayer = true;
};

USTRUCT(BlueprintType)
struct FWorldData : public FTableRowBase   // row name = map ID
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level")
	TSoftObjectPtr<UWorld> LevelAsset = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Info")
	FText DisplayName = FText::GetEmpty();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Info", meta = (MultiLine = true))
	FText Description = FText::GetEmpty();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Info")
	TSoftObjectPtr<UTexture2D> LoadingScreenImage = nullptr;   // also usable as the map-select thumbnail

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lighting")
	FName DefaultLightingPresetID = NAME_None;                    // replaces StartupLightingPresetID in settings

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Minimap")
	FMinimapData Minimap = FMinimapData();
};

