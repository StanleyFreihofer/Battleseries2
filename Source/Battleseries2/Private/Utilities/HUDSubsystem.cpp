#include "Utilities/HUDSubsystem.h"
#include "Blueprint/UserWidget.h"
#include "Core/UI/CustomizationUI/UW_Customization.h"
#include "Core/UI/GameplayHUDs/UW_HUD_Status_Base.h"
#include "Core/UI/GameplayHUDs/UUW_HUD_LockOnIndicator_Base.h"
#include "Core/UI/VehicleHUDs/UW_HUD_Vehicle_Base.h"
#include "Core/UI/VehicleHUDs/UW_VehicleHUDComp_Reticle.h"
#include "Core/UI/VehicleHUDs/UW_VehicleHUDComp_Rangefinder.h"
#include "Core/UI/VehicleHUDs/UW_VehicleHUDComp_WeaponStatus.h"
#include "Core/UI/VehicleHUDs/UW_VehicleHUDComp_Compass.h"
#include "Core/UI/VehicleHUDs/UW_VehicleHUDComp_TurretLines.h"
#include "Core/UI/VehicleHUDs/UW_VehicleHUDComp_TurretElvGauge.h"
#include "Core/UI/VehicleHUDs/UW_VehicleHUDComp_TurretPitchMeter.h"
#include "Core/UI/VehicleHUDs/UW_VehicleHUDComp_TurretBox.h"
#include "Core/UI/VehicleHUDs/UW_VehicleHUDComp_Speedometer.h"
#include "Data/Items/Weapons/Data_VehicleWeapon.h"
#include "Data/Items/Weapons/WeaponDefaults.h"
#include "Data/Items/Weapons/WeaponEnums.h"
#include "Character_Base.h"
#include "Vehicle_Base.h"
#include  "Core/Vehicles/CharacterVehicleManager.h"
#include "Core/Weapons/VehicleLoadoutManager.h"
#include "Data/Items/Weapons/WeaponDefaults.h"
#include "Utilities/BS2FunctionLibrary.h"
#include "Utilities/DataManagerSubsystem.h"

void UHUDSubsystem::SpawnStatusHUD(TSubclassOf<UUserWidget> HUDClass)
{
	APlayerController* PC = GetLocalPlayer()->GetPlayerController(GetWorld());
	check(PC);
	StatusHUD = CreateWidget<UUW_HUD_Status_Base>(PC, HUDClass);
	StatusHUD->AddToViewport(1000);
}

void UHUDSubsystem::SpawnVehicleSeatHUD(TSubclassOf<UUserWidget> HUDClass)
{
	//called on enter seat
	APlayerController* PC = GetLocalPlayer()->GetPlayerController(GetWorld());

	CurrentVehicleHMD = CreateWidget<UUW_HUD_Vehicle_Base>(PC, HUDClass);
	CurrentVehicleHMD->AddToViewport();

	//do everything at least once maybe?
}

void UHUDSubsystem::SpawnLockOnIndicator(TSubclassOf<UUserWidget> HUDClass)
{
	APlayerController* PC = GetLocalPlayer()->GetPlayerController(GetWorld());
	LockOnIndicator = CreateWidget<UUW_HUD_LockOnIndicator_Base>(PC, HUDClass);
	LockOnIndicator->AddToViewport();
}

void UHUDSubsystem::SpawnScopeHUD(TSubclassOf<UUserWidget> HUDClass)
{
	if (ScopeWidget)
	{
		ScopeWidget->RemoveFromParent();
		ScopeWidget = nullptr;
	}
	APlayerController* PC = GetLocalPlayer()->GetPlayerController(GetWorld());
	ScopeWidget = CreateWidget<UUserWidget>(PC, HUDClass);
	ScopeWidget->AddToViewport();
}

void UHUDSubsystem::SpawnCustomizationUI(TSubclassOf<UUserWidget> HUDClass)
{
	APlayerController* PC = GetLocalPlayer()->GetPlayerController(GetWorld());
	CustomizationWidget = CreateWidget<UUW_Customization>(PC, HUDClass);
	CustomizationWidget->AddToViewport();
}

void UHUDSubsystem::UpdateLockOnIndicatorPosition(FVector Location)
{
	if (LockOnIndicator)
	{
		LockOnIndicator->UpdateIndicatorPosition(Location);
	}
}

void UHUDSubsystem::UpdateLockOnIndicatorStatus(ELockOnState LockOnState)
{
	if (LockOnIndicator)
	{
		LockOnIndicator->UpdateLockIndicatorStatus(LockOnState);
	}
}

#pragma region Status HUD Updates

void UHUDSubsystem::UpdateStatusHUD_CAMCount(int32 CAM)
{
	StatusHUD->UpdateCAMCount(CAM);
}

void UHUDSubsystem::UpdateStatusHUD_CRACount(int32 CRA)
{
	StatusHUD->UpdateCRACount(CRA);
}

void UHUDSubsystem::UpdateStatusHUD_FireMode(EFireMode FireMode)
{
	StatusHUD->UpdateCurrentFireMode(FireMode);
}

void UHUDSubsystem::UpdateStatusHUD_canFireModes(TArray<bool> canFireModes)
{
	StatusHUD->UpdateCanFireModes(canFireModes);
}

void UHUDSubsystem::UpdateStatusHUD_VehicleStatusVisibility(bool Hide)
{
	StatusHUD->UpdateVehicleStatusVisibility(Hide);
}

void UHUDSubsystem::UpdateStatusHUD_VehicleHealth(float NewHealth)
{
	StatusHUD->UpdateVehicleHealth(NewHealth);
}

#pragma endregion

void UHUDSubsystem::UpdateSpeedHUD_Vehicle(float Speed)
{
	if (CurrentVehicleHMD)
	{
		CurrentVehicleHMD->UpdateSpeedometer(Speed);
	}
}

void UHUDSubsystem::UpdateEquippedWeaponHUD_Vehicle(FText WeaponName, UTexture2D* Reticle, float ReticleScale, bool canFire)
{
	//reticle
	UpdateWeaponReticleHUD_Vehicle(Reticle);
	UpdateWeaponReticleSize_Vehicle(ReticleScale);

	//weapon name
	UpdateWeaponNameHUD_Vehicle(WeaponName);

	//weapon status
	UpdateWeaponStatusHUD_Vehicle(canFire);
}

void UHUDSubsystem::UpdateWeaponReticleHUD_Vehicle(UTexture2D* ImageBrush)
{
	if (CurrentVehicleHMD)
	{
		CurrentVehicleHMD->UpdateWeaponReticleHUD(ImageBrush);
	}
}

void UHUDSubsystem::UpdateWeaponReticleSize_Vehicle(float NewScale)
{
	//for zoom optic and initial size
	if (CurrentVehicleHMD)
	{
		CurrentVehicleHMD->UpdateWeaponReticleSize(NewScale);
	}
}

void UHUDSubsystem::UpdateRangefinderHUD_Vehicle(float NewRange)
{
	if (CurrentVehicleHMD)
	{
		CurrentVehicleHMD->UpdateRangefinderHUD(NewRange);
	}
}

void UHUDSubsystem::UpdateWeaponNameHUD_Vehicle(FText WeaponDisplayName)
{
	if (CurrentVehicleHMD)
	{
		CurrentVehicleHMD->UpdateWeaponNameHUD(WeaponDisplayName);
	}
}

void UHUDSubsystem::UpdateWeaponStatusHUD_Vehicle(bool canFire)
{
	if (CurrentVehicleHMD)
	{
		CurrentVehicleHMD->UpdateWeaponStatusHUD(canFire);
	}
}

void UHUDSubsystem::UpdateCompassHUD_Vehicle(float Yaw)
{
	//should be bound to BOTH vehicle steer and control turret events as thats what determines a players compass in a vehicle
	//get seat state, active camera component rotation
	if (CurrentVehicleHMD)
	{
		CurrentVehicleHMD->UpdateCompassHUD(Yaw);
	}
}

void UHUDSubsystem::UpdateTurretLinesHUD_Vehicle()
{
	APlayerController* PC = GetLocalPlayer()->GetPlayerController(GetWorld());
	ACharacter_Base* Character = (PC) ? Cast<ACharacter_Base>(PC->GetPawn()) : nullptr;
	AVehicle_Base* Vehicle = Character->VehicleManager->GetCurrentVehicle();
	if (CurrentVehicleHMD && CurrentVehicleHMD->TurretLines)
	{
		for (int32 i = 0; i < Vehicle->VehicleLoadoutManager->TurretStates.Num(); i++)
		{
			float RelativeYaw = Vehicle->VehicleLoadoutManager->GetTurretWorldYaw(i);
			CurrentVehicleHMD->TurretLines->UpdateTurretLinePosition(i, RelativeYaw);
		}
	}
}

void UHUDSubsystem::UpdateTurretElevationHUD_Vehicle(float MinPitch, float MaxPitch, float CurrentPitch)
{
	if (CurrentVehicleHMD && CurrentVehicleHMD->TurretElvGauge)
	{
		CurrentVehicleHMD->TurretElvGauge->UpdateElevationGauge(CurrentPitch, MinPitch, MaxPitch);
	}
	if (CurrentVehicleHMD && CurrentVehicleHMD->TurretPitchMeter)
	{
		CurrentVehicleHMD->TurretPitchMeter->UpdatePitchMeter(CurrentPitch);
	}
	if (CurrentVehicleHMD && CurrentVehicleHMD->TurretBox)
	{
		CurrentVehicleHMD->TurretBox->UpdateOrientationPosition_Pitch(CurrentPitch);
	}
}

void UHUDSubsystem::HandleTurretRotationUpdate(float WorldYaw, float RelativeYaw)
{
	//should be bound ONLY to turret rotation
	//TurretState.X holds the turret's yaw relative to the hull: 0 means pointing over the front, and it's clamped or unwound 
	//A compass needs where you're actually looking in the world

	if (CurrentVehicleHMD && CurrentVehicleHMD->Compass)
	{
		UpdateCompassHUD_Vehicle(WorldYaw);
	}

	if (CurrentVehicleHMD && CurrentVehicleHMD->TurretBox)
	{
		CurrentVehicleHMD->TurretBox->UpdateOrientationPosition_Rotation(RelativeYaw);
	}
	// --- EVERYBODY UPDATES TURRET LINES HUD TO REFLECT CHANGE ---
	UpdateTurretLinesHUD_Vehicle();
}

void UHUDSubsystem::HandleTurretPitchUpdate(float MinPitch, float MaxPitch, float CurrentPitch)
{
	UpdateTurretElevationHUD_Vehicle(MinPitch, MaxPitch, CurrentPitch);
}

void UHUDSubsystem::UpdateOpticNameHUD_Vehicle(FText OpticDisplayName)
{
	if (CurrentVehicleHMD)
	{
		CurrentVehicleHMD->UpdateOpticNameHUD(OpticDisplayName);
	}
}

void UHUDSubsystem::UpdateOpticMagnificationHUD_Vehicle(float OpticMagnification)
{
	if (CurrentVehicleHMD)
	{
		CurrentVehicleHMD->UpdateOpticMagnificationHUD(OpticMagnification);
	}
}

void UHUDSubsystem::UpdateAltitudeHUD_Vehicle(float Pitch)
{
	if (CurrentVehicleHMD)
	{
		CurrentVehicleHMD->UpdateAltitudeGaugeHUD(Pitch);
	}
}

void UHUDSubsystem::RemoveWidget(UUW_HUD_LockOnIndicator_Base* UserWidget)
{
	if (!UserWidget) return;
	UserWidget->RemoveFromParent();
	LockOnIndicator = nullptr; //HARDCODED FOR NOW, CHANGE THIS
}

void UHUDSubsystem::UpdateVehicleHUD_Color(FLinearColor NewColor)
{
	if (CurrentVehicleHMD)
	{
		CurrentVehicleHMD->UpdateVehicleHUDGlobal_Color(NewColor);
	}
}

void UHUDSubsystem::RemoveCustomizationWidget()
{
	CustomizationWidget->RemoveFromParent();
	CustomizationWidget = nullptr;
}
