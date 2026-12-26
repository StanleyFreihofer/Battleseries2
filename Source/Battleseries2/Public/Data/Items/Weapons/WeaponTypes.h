#pragma once

#include "CoreMinimal.h"
#include "NiagaraComponent.h"
#include "Components/AudioComponent.h"
#include "Data/Items/Weapons/WeaponEnums.h"
#include "Data/Items/Weapons/Data_Weapon.h"
#include "WeaponTypes.generated.h"
class AProjectile_Base;
struct FBaseWeaponData;

//shared base layer of weapon runtime data/state

USTRUCT(BlueprintType)
struct FLockOnState
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	ELockOnState CurrentLockStatus = ELockOnState::NotLockingOn;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	TWeakObjectPtr<USceneComponent> AcquiredTargetComp = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)		//for laser-guided targets (JDAM's)
	FVector DesignatedPoint = FVector::ZeroVector;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	FTimerHandle LockOnTimer = FTimerHandle();
};

USTRUCT(BlueprintType)		
struct FWeaponState
{
	GENERATED_BODY()
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	FName WeaponID = NAME_None;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	bool canFire = true;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	bool isFiring = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	bool isReloading = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	bool isWarmingUp = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	bool isEquipped = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	EFireMode CurrentFireMode = EFireMode::Auto;		//defined in weapon config data
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	int32 CurrentAmmoinMag = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	int32 CurrentReserveAmmo = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	int32 CurrentBurstCount = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	FTimerHandle TimerHandle_AutoFire = FTimerHandle();
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)			//currently only used by vehicles
	FTimerHandle TimerHandle_Reload = FTimerHandle();

	UPROPERTY(VisibleAnywhere)
	TArray<TWeakObjectPtr<AProjectile_Base>> InFlightProjectiles;
	
	//current mounted munitions? (RPG?)
	
	UPROPERTY(VisibleAnywhere)
	TArray<TWeakObjectPtr<UNiagaraComponent>> MuzzleFlashVFXPool;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)			//more than 1 muzzle (think of M142, any multi-barrel weapon)
	TArray<int32> CurrentMuzzleIndexes;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	FLockOnState LockOnState = FLockOnState();
	
	int32 UpdateCurrentAmmoinMag(int32 AmmoDelta, int32 MagSize) 
	{
		CurrentAmmoinMag = FMath::Clamp(CurrentAmmoinMag + AmmoDelta, 0, MagSize);
		if (CurrentAmmoinMag == 0)
		{
			canFire = false;
		}
		return CurrentAmmoinMag;
	}
	
	int32 UpdateCurrentReserveAmmo(int32 CRADelta, int32 MRA)
	{
		CurrentReserveAmmo = FMath::Clamp(CurrentReserveAmmo + CRADelta, 0, MRA);
		return CurrentReserveAmmo;
	}
	
	bool CanWeaponFire() const
	{
		if (CurrentAmmoinMag <= 0 || !isEquipped || isReloading)
		{
			return false;
		}
		return true;
	}
	
	void HandleCanWeaponFire()
	{
		canFire = CanWeaponFire();
	}
	
	int32 GetMaxMagSize(bool canRoundBeChambered, int32 BaseMagSize) const
	{
		if (canRoundBeChambered && CurrentAmmoinMag > 0)
		{
			return BaseMagSize + 1;
		}
		return BaseMagSize;
	}

	bool CanWeaponReload(bool canRoundBeChambered, int32 BaseMagSize) const
	{
		const int32 MagSize = GetMaxMagSize(canRoundBeChambered, BaseMagSize);
		if (CurrentReserveAmmo > 0 && CurrentAmmoinMag < MagSize && !isReloading)
		{
			return true;
		}
		return false;
	}
	
	bool HitBurstLimit(const float& BurstSize)
	{
		return CurrentBurstCount >= BurstSize;
	}
	
	void StopWeaponFire(const UObject* WorldContextObject)
	{
		//outside of this any related exterior state and things like audio would have to be stopped as well
		WorldContextObject->GetWorld()->GetTimerManager().SetTimerForNextTick([Pool = MuzzleFlashVFXPool]()
		{
			for (const TWeakObjectPtr<UNiagaraComponent>& VFX : Pool)
			{
				if (VFX.IsValid())
				{
					VFX->Deactivate();
				}
			}
		});
		
		if (CurrentFireMode == EFireMode::Auto || CurrentFireMode == EFireMode::Burst && WorldContextObject->GetWorld()->GetTimerManager().IsTimerActive(TimerHandle_AutoFire))
		{
			WorldContextObject->GetWorld()->GetTimerManager().ClearTimer(TimerHandle_AutoFire);
		}
		
		isFiring = false;
		CurrentBurstCount = 0;
	}
	
	bool UpdateBurst(const float& BurstSize)
	{
		//called on fire, increments burst by exactly 1
		if (CurrentFireMode != EFireMode::Burst)	{ return false; }	//returns didn't hit burst limit by default
		CurrentBurstCount++;
		return HitBurstLimit(BurstSize);
	}
	
	void HandleBurstFire(const UObject* WorldContextObject, const float& TriggerDelay, const float& BurstSize)
	{
		//should be called on fire
		if (CurrentFireMode != EFireMode::Burst)	{ return; }
		CurrentBurstCount++;
		if (HitBurstLimit(BurstSize))
		{
			StopWeaponFire(WorldContextObject);
		}
		if (TriggerDelay > 0.f)
		{
			WorldContextObject->GetWorld()->GetTimerManager().SetTimer(TimerHandle_AutoFire, TriggerDelay, false);
		}
	}
	
	void UpdateMuzzleVFX(UObject* Owner, EFireMethod FireMethod, const TArray<FName>& MuzzleSockets, TWeakObjectPtr<USkeletalMeshComponent> WeaponMesh, float RateOfFire, TSoftObjectPtr<UNiagaraSystem> VFX);
	
	void PlayMuzzleFlash()
	{
		for (int32 MuzzleIndex : CurrentMuzzleIndexes)
		{
			if (!MuzzleFlashVFXPool.IsValidIndex(MuzzleIndex)) { continue; }
			if (UNiagaraComponent* VFX = MuzzleFlashVFXPool[MuzzleIndex].Get())
			{
				VFX->Activate(true);
			}
		}
	}
	
	void CalculateReload(int32 MagSize, int32& OutCAM, int32& OutCRA) const
	{
		int32 BulletsFiredFromMag = MagSize - CurrentAmmoinMag;
		int32 BulletsToLoad = FMath::Min(BulletsFiredFromMag, CurrentReserveAmmo);
		OutCRA = CurrentReserveAmmo - BulletsToLoad;
		OutCAM = CurrentAmmoinMag + BulletsToLoad;
	}
	
	void ReloadWeapon(int32 MagSize)
	{
		CalculateReload(MagSize, CurrentAmmoinMag, CurrentReserveAmmo);
		isReloading = false;
        HandleCanWeaponFire();
	}
	
	template<typename UserClass>
	void StartAutoFire(UserClass* TargetObject, void (UserClass::*FunctionToCall)(), float FireRate)
	{
		if (canFire)
		{
			FTimerDelegate FireDelegate;
			// Binds ANY UObject instance and ANY void() member function on that class
			FireDelegate.BindUObject(TargetObject, FunctionToCall);
			TargetObject->GetWorld()->GetTimerManager().SetTimer(TimerHandle_AutoFire, FireDelegate, FireRate, true);
		}
	}
};

USTRUCT(BlueprintType)
struct FWeaponRaycastData_Runtime
{
	GENERATED_BODY()

	FWeaponRaycastData_Runtime()
	{
		// Ensure there is always at least one entry to prevent index out of bounds
		MuzzleAimDirections.Add(FVector::ForwardVector);
	}

	UPROPERTY(BlueprintReadWrite, EditAnywhere)
	FHitResult RangefinderData = FHitResult();

	UPROPERTY(BlueprintReadWrite, EditAnywhere)
	TArray<FVector> MuzzleAimDirections;
};

USTRUCT(BlueprintType)
struct FBaseWeaponSystem_Runtime
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	TArray <FWeaponState> Weapons;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	FWeaponRaycastData_Runtime RaycastData = FWeaponRaycastData_Runtime();
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	TWeakObjectPtr<UAudioComponent> WeaponAudioComponent = nullptr; 

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	int32 CurrentWeaponIndex = 0;		//NOT USED BY INFANTRY, CONSIDER MOVING TO VEHICLE SIDE
	
	FWeaponState& GetCurrentWeapon()
	{
		return Weapons[CurrentWeaponIndex];
	}
	
	int32 GetNumWeapons()
	{
		return Weapons.Num();
	}
	
	void UpdateWeaponIndex()
	{
		CurrentWeaponIndex = (CurrentWeaponIndex + 1) % Weapons.Num();
	}
	
	bool SwitchWeapon()
	{
		//returns if switched weapon or not
		int32 PWI = CurrentWeaponIndex;
		UpdateWeaponIndex();
		return PWI != CurrentWeaponIndex;
	}
	
	void WAC_StopFire()
	{
		if (WeaponAudioComponent.IsValid())
		{
			WeaponAudioComponent->SetTriggerParameter(FName("Event_StopFire"));
		}
	}
	
	void WAC_StartFire()
	{
		if (WeaponAudioComponent.IsValid())
		{
			if (!WeaponAudioComponent.Get()->IsActive())
			{
				WeaponAudioComponent.Get()->Activate();
			}
			WeaponAudioComponent->SetTriggerParameter(FName("Event_StartFire"));
		}
	}
	
	void WAC_DryFire()
	{
		if (WeaponAudioComponent.IsValid())
		{
			WeaponAudioComponent->SetTriggerParameter(FName("Event_DryFire"));
		}
	}
	
	void WAC_SelectFire()
	{
		if (WeaponAudioComponent.IsValid())
		{
			WeaponAudioComponent->SetTriggerParameter(FName("Event_SelectFire"));
		}
	}
	
	void WAC_WeaponReady()
	{
		if (WeaponAudioComponent.IsValid())
		{
			WeaponAudioComponent->SetTriggerParameter(FName("Event_WeaponReady"));
		}
	}
	
	void WAC_WeaponDown()
	{
		if (WeaponAudioComponent.IsValid())
		{
			WeaponAudioComponent->SetTriggerParameter(FName("Event_WeaponDown"));
		}
	}
	
	void WAC_LockOn()
	{
		if (WeaponAudioComponent.IsValid())
		{
			WeaponAudioComponent.Get()->SetTriggerParameter(FName("Event_LockOn"));
		}
	}
	
	void WAC_Reload()
	{
		if (WeaponAudioComponent.IsValid())
		{
			WeaponAudioComponent.Get()->SetTriggerParameter(FName("Event_Reload"));
		}
	}
	
	void SetupWAC()
	{
		if (WeaponAudioComponent.IsValid())
		{
			if (!WeaponAudioComponent.Get()->IsActive())
			{
				WeaponAudioComponent.Get()->Activate();
			}
			if (GetCurrentWeapon().CurrentFireMode == EFireMode::Single)
			{
				WeaponAudioComponent.Get()->SetIntParameter(FName("State_AvailableShots"), 1);
			}
			else
			{
				WeaponAudioComponent.Get()->SetIntParameter(FName("State_AvailableShots"), GetCurrentWeapon().CurrentAmmoinMag);
			}
		}
	}
	
	void UpdateWAC(TSoftObjectPtr<UMetaSoundSource> MetaSoundSource, float ROF)
	{
		if (MetaSoundSource.IsValid() && WeaponAudioComponent.Get()->GetSound() != MetaSoundSource.Get())
		{
			WeaponAudioComponent.Get()->SetSound(MetaSoundSource.Get());	
		}
		WeaponAudioComponent->SetFloatParameter(FName("Data_RPM"), ROF);
	}
	
	void ReloadWeapon(int32 WeaponIndex, int32 MagSize)
	{
		Weapons[WeaponIndex].ReloadWeapon(MagSize);
		if (WeaponIndex == CurrentWeaponIndex && WeaponAudioComponent.IsValid())
		{
			//WeaponAudioComponent.Get()->SetIntParameter(FName("State_AvailableShots"), Weapons[WeaponIndex].CurrentAmmoinMag);
		}
	}
	
	void ReloadCurrentWeapon(int32 MagSize)
	{
		ReloadWeapon(CurrentWeaponIndex, MagSize);
	}
	
	void DryFireCurrentWeapon()
	{
		if (GetCurrentWeapon().canFire)
		{
			GetCurrentWeapon().canFire = false;
		}
		WAC_DryFire();
	}
	
	void StartCurrentWeaponFire()
	{
		SetupWAC();
		WAC_StartFire();
		GetCurrentWeapon().isFiring = true;
	}
	
	void StopWeaponFire(int32 WeaponIndex, UObject* WorldContextObject)
	{
		if (Weapons[WeaponIndex].isFiring)
		{
			WAC_StopFire();
		}
		Weapons[WeaponIndex].StopWeaponFire(WorldContextObject);
	}
	
	void StopCurrentWeaponFire(UObject* WorldContextObject)
	{
		StopWeaponFire(CurrentWeaponIndex, WorldContextObject);
	}
};

USTRUCT(BlueprintType)
struct FWeaponStats_Runtime
{
	//used to cache stats of weapon AFTER ATTACHMENTS/UPGRADES HAVE BEEN APPLIED 
	GENERATED_BODY()

	// --- Aim / Handling Performance (Flattened from FInfantryWeaponAimData) ---
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Weapon | Runtime Stats")
	float AimInSpeed = 0.2f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Weapon | Runtime Stats")
	float AimOutSpeed = 0.2f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Weapon | Runtime Stats")
	float SightDistance = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Weapon | Runtime Stats")
	FWeaponFireModeData FireModeData = FWeaponFireModeData();

	// --- Fire Performance (Flattened from FWeaponFirePerformanceData & FWeaponDamageData) ---
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Weapon | Runtime Stats")
	float RateOfFire = 600.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Weapon | Runtime Stats")
	float BaseDamage = 25.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Weapon | Runtime Stats")
	float MuzzleVelocity = 900.0f;

	// --- Magazine Performance (Flattened from FAmmoData) ---
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Weapon | Runtime Stats")
	int32 MagSize = 30;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Weapon | Runtime Stats")
	int32 MaxReserveAmmo = 30;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Weapon | Runtime Stats")
	float ReloadSpeed = 2.5f;
};