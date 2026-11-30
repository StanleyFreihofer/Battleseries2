// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Components/SkyLightComponent.h"
#include "Data_LightingPreset.generated.h"

class UTextureCube;

/**
 * One complete lighting state for a level: a row of the lighting preset data table
 * (Project Settings > Game > BS2 Data). The row name is the preset ID.
 *
 * writes onto a level's existing lighting actors:
 * the directional light, the sky light, the exponential height fog, the post process volume
 * and the sphere reflection captures. Applying a preset is a pure property write, so switching
 * between day and night never requires duplicating the map.
 */

USTRUCT(BlueprintType)
struct FLightingPreset : public FTableRowBase	
{
	GENERATED_BODY()

	/** Object name of the directional light. Falls back to the first ADirectionalLight in the level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun")
	FName SunActorName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun")
	FRotator SunRotation = FRotator(-45.f, 0.f, 0.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun", meta = (ClampMin = "0.0", UIMax = "50.0"))
	float SunIntensity = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun")
	FColor SunColor = FColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun", meta = (ClampMin = "0.0", UIMax = "2.0"))
	float SunSpecularScale = 1.f;

	/** Drives sky atmosphere and volumetric cloud scattering. False for a hand-authored night sky. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sun")
	bool bSunAtmosphereLight = true;

	// ------------------------------------------------------------------ Sky

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky")
	FName SkyActorName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky")
	TEnumAsByte<ESkyLightSourceType> SkySourceType = SLS_CapturedScene;

	/** Only used when SkySourceType is SLS_SpecifiedCubemap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky", meta = (EditCondition = "SkySourceType == ESkyLightSourceType::SLS_SpecifiedCubemap", EditConditionHides))
	TSoftObjectPtr<UTextureCube> SkyCubemap;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky", meta = (ClampMin = "0.0", UIMax = "5.0"))
	float SkyIntensity = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky")
	FColor SkyColor = FColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky")
	bool bSkyLowerHemisphereIsBlack = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky")
	FLinearColor SkyLowerHemisphereColor = FLinearColor::Black;

	/** Rebuilds an SLS_CapturedScene cubemap from the level once the new lighting is in place. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sky")
	bool bSkyRecapture = true;

	// ------------------------------------------------------------------ Height fog

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Height Fog")
	FName FogActorName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Height Fog", meta = (ClampMin = "0.0", UIMax = "0.1"))
	float FogDensity = 0.02f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Height Fog", meta = (ClampMin = "0.0", UIMax = "1.0"))
	float FogHeightFalloff = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Height Fog")
	FLinearColor FogInscatteringLuminance = FLinearColor(0.447f, 0.638f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Height Fog")
	FLinearColor DirectionalInscatteringLuminance = FLinearColor(0.25f, 0.25f, 0.125f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Height Fog", meta = (ClampMin = "0.0", UIMax = "16.0"))
	float DirectionalInscatteringExponent = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Height Fog")
	float DirectionalInscatteringStartDistance = 10000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Height Fog")
	float FullyDirectionalInscatteringColorDistance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Height Fog")
	bool bEnableVolumetricFog = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Height Fog")
	float VolumetricFogDistance = 6000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Height Fog", meta = (ClampMin = "0.0", UIMax = "2.0"))
	float VolumetricFogExtinctionScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Height Fog", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float VolumetricFogScatteringDistribution = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Height Fog")
	FColor VolumetricFogAlbedo = FColor::White;

	// ------------------------------------------------------------------ Post process

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Post Process")
	FName PostProcessVolumeName;

	/** Locked EV100. Exposure is the dominant brightness control, so min and max both use this value. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Post Process", meta = (UIMin = "-5.0", UIMax = "10.0"))
	float ExposureEV100 = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Post Process")
	float BloomIntensity = 0.675f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Post Process")
	FLinearColor ColorSaturation = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Post Process")
	FLinearColor ColorContrast = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Post Process")
	FLinearColor ColorGain = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Post Process", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float VignetteIntensity = 0.4f;

	/** Enables the shadow/highlight grade, film grain and sharpen overrides below. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Post Process")
	bool bUseNightGrade = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Post Process", meta = (EditCondition = "bUseNightGrade"))
	FLinearColor ShadowSaturation = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Post Process", meta = (EditCondition = "bUseNightGrade"))
	FLinearColor ShadowGain = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Post Process", meta = (EditCondition = "bUseNightGrade"))
	FLinearColor HighlightGain = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Post Process", meta = (EditCondition = "bUseNightGrade", ClampMin = "0.0", ClampMax = "1.0"))
	float FilmGrainIntensity = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Post Process", meta = (EditCondition = "bUseNightGrade", ClampMin = "0.0", ClampMax = "10.0"))
	float Sharpen = 0.f;

	// ------------------------------------------------------------------ Reflections

	/** Applied to every ASphereReflectionCapture in the level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reflections", meta = (ClampMin = "0.0", UIMax = "2.0"))
	float ReflectionCaptureBrightness = 1.f;

};
