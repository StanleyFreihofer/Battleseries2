// Fill out your copyright notice in the Description page of Project Settings.

#include "Core/Lighting/LightingPresetSubsystem.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/ReflectionCaptureComponent.h"
#include "Components/SkyLightComponent.h"
#include "Data/Data_LightingPreset.h"
#include "Engine/DataTable.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/Scene.h"
#include "Engine/SkyLight.h"
#include "Engine/SphereReflectionCapture.h"
#include "Engine/TextureCube.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Utilities/BS2DataSettings.h"

DEFINE_LOG_CATEGORY_STATIC(LogLightingPreset, Log, All);

namespace
{
	/**
	 * In the editor world, record the object in the transaction buffer so Ctrl+Z reverts a preset.
	 * Note: editor-world changes are real level edits - saving the map saves the applied preset.
	 */
	void PrepareForWrite(UObject* Object, const UWorld* World)
	{
		if (Object && World && !World->IsGameWorld())
		{
			Object->Modify();
		}
	}
}

bool ULightingPresetSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game
		|| WorldType == EWorldType::PIE
		|| WorldType == EWorldType::Editor;
}

void ULightingPresetSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	const UBS2DataSettings* Settings = UBS2DataSettings::Get();
	if (Settings && Settings->StartupLightingPresetID != NAME_None)
	{
		ApplyPreset(Settings->StartupLightingPresetID);
	}
}

TArray<FName> ULightingPresetSubsystem::GetPresetIds() const
{
	//move to BS2DataSettings
	TArray<FName> Ids;
	if (const UDataTable* Table = UBS2DataSettings::GetDataTable(UBS2DataSettings::Get()->LightingPresetDataTableAsset))
	{
		Ids = Table->GetRowNames();
	}
	Ids.Sort(FNameLexicalLess());
	return Ids;
}

bool ULightingPresetSubsystem::ApplyPreset(FName LightingPresetID)
{
	UWorld* World = GetWorld();

	const FLightingPreset* Preset = UBS2DataSettings::GetDataTableRow<FLightingPreset>(UBS2DataSettings::Get()->LightingPresetDataTableAsset, LightingPresetID);
	if (!Preset)
	{
		TArray<FString> Names;
		for (const FName& Id : GetPresetIds())
		{
			Names.Add(Id.ToString());
		}
		UE_LOG(LogLightingPreset, Warning, TEXT("No lighting preset with id '%s'. Available: %s"),
			*LightingPresetID.ToString(),
			Names.Num() > 0 ? *FString::Join(Names, TEXT(", ")) : TEXT("(none found)"));
		return false;
	}

	ApplySun(World, *Preset);
	ApplyFog(World, *Preset);
	ApplyPostProcess(World, *Preset);
	ApplyReflectionCaptures(World, *Preset);
	ApplySky(World, *Preset);

	UE_LOG(LogLightingPreset, Log, TEXT("Applied lighting preset '%s'."), *LightingPresetID.ToString());
	return true;
}

AActor* ULightingPresetSubsystem::FindActor(UWorld* World, UClass* ActorClass, FName ActorName)
{
	//move to function library?
	if (!World || !ActorClass)
	{
		return nullptr;
	}

	AActor* FirstOfClass = nullptr;
	for (TActorIterator<AActor> It(World, ActorClass); It; ++It)
	{
		if (!FirstOfClass)
		{
			FirstOfClass = *It;
		}
		if (ActorName != NAME_None && It->GetFName() == ActorName)
		{
			return *It;
		}
	}
	return FirstOfClass;
}

void ULightingPresetSubsystem::ApplySun(UWorld* World, const FLightingPreset& Preset)
{
	ADirectionalLight* Sun = Cast<ADirectionalLight>(FindActor(World, ADirectionalLight::StaticClass(), Preset.SunActorName));
	if (!Sun)
	{
		UE_LOG(LogLightingPreset, Warning, TEXT("No directional light in the level."));
		return;
	}

	UDirectionalLightComponent* Light = Cast<UDirectionalLightComponent>(Sun->GetLightComponent());
	if (!Light)
	{
		UE_LOG(LogLightingPreset, Warning, TEXT("Directional light has no UDirectionalLightComponent."));
		return;
	}

	// Static/Stationary lights ignore runtime rotation (and Static ignores intensity/color) in game.
	if (Light->Mobility != EComponentMobility::Movable)
	{
		UE_LOG(LogLightingPreset, Warning, TEXT("Directional light '%s' is not Movable - presets may not apply in game. Set its Mobility to Movable."), *Sun->GetName());
	}

	PrepareForWrite(Sun->GetRootComponent(), World);
	PrepareForWrite(Light, World);

	Sun->SetActorRotation(Preset.SunRotation);
	Light->SetIntensity(Preset.SunIntensity);
	Light->SetLightFColor(Preset.SunColor);
	Light->SetSpecularScale(Preset.SunSpecularScale);
	Light->SetAtmosphereSunLight(Preset.bSunAtmosphereLight);
	Light->MarkRenderStateDirty();
}

void ULightingPresetSubsystem::ApplySky(UWorld* World, const FLightingPreset& Preset)
{
	ASkyLight* Sky = Cast<ASkyLight>(FindActor(World, ASkyLight::StaticClass(), Preset.SkyActorName));
	if (!Sky)
	{
		UE_LOG(LogLightingPreset, Warning, TEXT("No sky light in the level."));
		return;
	}

	USkyLightComponent* SkyComponent = Sky->GetLightComponent();
	if (!SkyComponent)
	{
		UE_LOG(LogLightingPreset, Warning, TEXT("Sky light has no USkyLightComponent."));
		return;
	}

	PrepareForWrite(SkyComponent, World);

	// No setter for SourceType or bLowerHemisphereIsBlack; written directly, render state refreshed below.
	SkyComponent->SourceType = Preset.SkySourceType;
	SkyComponent->bLowerHemisphereIsBlack = Preset.bSkyLowerHemisphereIsBlack;

	if (Preset.SkySourceType == SLS_SpecifiedCubemap && !Preset.SkyCubemap.IsNull())
	{
		if (UTextureCube* Cubemap = Preset.SkyCubemap.LoadSynchronous())
		{
			SkyComponent->SetCubemap(Cubemap);
		}
		else
		{
			UE_LOG(LogLightingPreset, Warning, TEXT("Sky cubemap '%s' failed to load."), *Preset.SkyCubemap.ToString());
		}
	}

	SkyComponent->SetIntensity(Preset.SkyIntensity);
	SkyComponent->SetLightColor(FLinearColor(Preset.SkyColor));
	SkyComponent->SetLowerHemisphereColor(Preset.SkyLowerHemisphereColor);
	SkyComponent->MarkRenderStateDirty();

	// Captured-scene sky must re-capture after the sun/fog changed, otherwise ambient keeps the old preset.
	if (Preset.bSkyRecapture && Preset.SkySourceType == SLS_CapturedScene)
	{
		SkyComponent->RecaptureSky();
	}
}

void ULightingPresetSubsystem::ApplyFog(UWorld* World, const FLightingPreset& Preset)
{
	AExponentialHeightFog* Fog = Cast<AExponentialHeightFog>(FindActor(World, AExponentialHeightFog::StaticClass(), Preset.FogActorName));
	if (!Fog)
	{
		UE_LOG(LogLightingPreset, Warning, TEXT("No exponential height fog in the level."));
		return;
	}

	UExponentialHeightFogComponent* FogComponent = Fog->GetComponent();
	if (!FogComponent)
	{
		UE_LOG(LogLightingPreset, Warning, TEXT("Height fog has no UExponentialHeightFogComponent."));
		return;
	}

	PrepareForWrite(FogComponent, World);

	FogComponent->FogDensity = Preset.FogDensity;
	FogComponent->FogHeightFalloff = Preset.FogHeightFalloff;
	FogComponent->FogInscatteringLuminance = Preset.FogInscatteringLuminance;
	FogComponent->DirectionalInscatteringLuminance = Preset.DirectionalInscatteringLuminance;
	FogComponent->DirectionalInscatteringExponent = Preset.DirectionalInscatteringExponent;
	FogComponent->DirectionalInscatteringStartDistance = Preset.DirectionalInscatteringStartDistance;
	FogComponent->FullyDirectionalInscatteringColorDistance = Preset.FullyDirectionalInscatteringColorDistance;
	FogComponent->bEnableVolumetricFog = Preset.bEnableVolumetricFog;
	FogComponent->VolumetricFogDistance = Preset.VolumetricFogDistance;
	FogComponent->VolumetricFogExtinctionScale = Preset.VolumetricFogExtinctionScale;
	FogComponent->VolumetricFogScatteringDistribution = Preset.VolumetricFogScatteringDistribution;
	FogComponent->VolumetricFogAlbedo = Preset.VolumetricFogAlbedo;
	FogComponent->MarkRenderStateDirty();
}

void ULightingPresetSubsystem::ApplyPostProcess(UWorld* World, const FLightingPreset& Preset)
{
	APostProcessVolume* Volume = Cast<APostProcessVolume>(FindActor(World, APostProcessVolume::StaticClass(), Preset.PostProcessVolumeName));
	if (!Volume)
	{
		UE_LOG(LogLightingPreset, Warning, TEXT("No post process volume in the level."));
		return;
	}

	PrepareForWrite(Volume, World);

	FPostProcessSettings& S = Volume->Settings;

	S.bOverride_AutoExposureMethod = true;
	S.AutoExposureMethod = AEM_Histogram;
	S.bOverride_AutoExposureMinBrightness = true;
	S.AutoExposureMinBrightness = Preset.ExposureEV100;
	S.bOverride_AutoExposureMaxBrightness = true;
	S.AutoExposureMaxBrightness = Preset.ExposureEV100;
	S.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	S.AutoExposureApplyPhysicalCameraExposure = false;

	S.bOverride_BloomIntensity = true;
	S.BloomIntensity = Preset.BloomIntensity;

	S.bOverride_ColorSaturation = true;
	S.ColorSaturation = Preset.ColorSaturation;
	S.bOverride_ColorContrast = true;
	S.ColorContrast = Preset.ColorContrast;
	S.bOverride_ColorGain = true;
	S.ColorGain = Preset.ColorGain;

	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = Preset.VignetteIntensity;

	const bool bNightGrade = Preset.bUseNightGrade;
	S.bOverride_ColorSaturationShadows = bNightGrade;
	S.bOverride_ColorGainShadows = bNightGrade;
	S.bOverride_ColorGainHighlights = bNightGrade;
	S.bOverride_FilmGrainIntensity = bNightGrade;
	S.bOverride_Sharpen = bNightGrade;

	if (bNightGrade)
	{
		S.ColorSaturationShadows = Preset.ShadowSaturation;
		S.ColorGainShadows = Preset.ShadowGain;
		S.ColorGainHighlights = Preset.HighlightGain;
		S.FilmGrainIntensity = Preset.FilmGrainIntensity;
		S.Sharpen = Preset.Sharpen;
	}
}

void ULightingPresetSubsystem::ApplyReflectionCaptures(UWorld* World, const FLightingPreset& Preset)
{
	for (TActorIterator<ASphereReflectionCapture> It(World); It; ++It)
	{
		if (UReflectionCaptureComponent* Capture = It->GetCaptureComponent())
		{
			PrepareForWrite(Capture, World);
			Capture->Brightness = Preset.ReflectionCaptureBrightness;
			Capture->MarkRenderStateDirty();
		}
	}
}

namespace
{
	void FOBLightingConsoleCommand(const TArray<FString>& Args, UWorld* World)
	{
		ULightingPresetSubsystem* Subsystem = World ? World->GetSubsystem<ULightingPresetSubsystem>() : nullptr;
		if (!Subsystem)
		{
			UE_LOG(LogLightingPreset, Warning, TEXT("Lighting preset subsystem is unavailable for this world."));
			return;
		}

		if (Args.Num() < 1)
		{
			TArray<FString> Names;
			for (const FName& Id : Subsystem->GetPresetIds())
			{
				Names.Add(Id.ToString());
			}
			UE_LOG(LogLightingPreset, Log, TEXT("Usage: FOB.Lighting <PresetID>. Available: %s"),
				Names.Num() > 0 ? *FString::Join(Names, TEXT(", ")) : TEXT("(none)"));
			return;
		}

		Subsystem->ApplyPreset(FName(*Args[0]));
	}

	static FAutoConsoleCommandWithWorldAndArgs GFOBLightingCommand(
		TEXT("FOB.Lighting"),
		TEXT("Applies a registered lighting preset. Usage: FOB.Lighting <PresetID> (rows of the lighting preset data table in Project Settings > Game > BS2 Data)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&FOBLightingConsoleCommand));
}
