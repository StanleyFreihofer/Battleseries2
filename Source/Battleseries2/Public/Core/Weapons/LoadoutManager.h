#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Utilities/DataManagerSubsystem.h"
#include "Data/Items/Weapons/WeaponTypes.h"
#include "Data/Items/Gadgets/GadgetTypes.h"
#include "Data/Core/CoreTypes.h"
#include "Engine/StreamableManager.h"
#include "LoadoutManager.generated.h"

class USkeletalMeshComponent;
class UStaticMeshComponent;
class AProjectile_Base;
class AVehicle_Base;
struct FPlayerLoadoutConfig_Class;
struct FWeaponAnimData_ArmsReload;


//the base component class for handling runtime weapon data and logic
//this class is used by on-foot weapons/characters

USTRUCT(BlueprintType)
struct FAmmoVisualElement_Runtime
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere)					//in socket order, [0] = next round fired. empty for HideBone
	TArray<TWeakObjectPtr<UStaticMeshComponent>> Instances;
};

USTRUCT(BlueprintType)
struct FWeaponAttachmentState
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	FPlayerLoadoutConfig_WeaponAttachment BaseAttachmentState = FPlayerLoadoutConfig_WeaponAttachment();		//attachmentID, railoffset

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	TWeakObjectPtr<UStaticMeshComponent> SpawnedAttachment = nullptr; // The actual mesh on the gun
};

USTRUCT(BlueprintType)
struct FWeaponScopeState
{
	GENERATED_BODY()
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	int32 CurrentOpticIndex = 0;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)		//are we looking through canted sight or is magnifier flipped down?
	bool bScopeAccessoryEngaged = false;
};

USTRUCT(BlueprintType)			
struct FInfantryWeaponState
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	TMap<EAttachmentSlot, FWeaponAttachmentState> WeaponAttachmentStates;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	TWeakObjectPtr<USkeletalMeshComponent> WeaponMesh = nullptr;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)					//parallel to equipped mag's MagazineData.AmmoVisuals
	TArray<FAmmoVisualElement_Runtime> AmmoVisuals;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	FWeaponScopeState WeaponScopeState = FWeaponScopeState();
};

USTRUCT(BlueprintType)
struct FInfantryWeaponSystem
{
	//consider merging this entiere struct onfootweaponsystem!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
	//each array item corresponds to weapon index
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	TArray<FInfantryWeaponState> WeaponState_FP;			//change to be more individual structs?

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	TArray<FInfantryWeaponState> WeaponState_TP;			//change to be more individual structs?

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	TArray<FWeaponStats_Runtime> CurrentWeaponStats;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	TArray<bool> wasEquipped;;
};

USTRUCT(BlueprintType)
struct FOnFootWeaponSystem_Runtime
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FBaseWeaponSystem_Runtime BaseWeaponState = FBaseWeaponSystem_Runtime();			//contains WeaponID, Equipped WeaponState (CWI) and other basic runtime data for both weapons

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FInfantryWeaponSystem InfantryWeaponState = FInfantryWeaponSystem();
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	TWeakObjectPtr<UAudioComponent> WeaponAudioComponent = nullptr; 
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	TObjectPtr<USceneCaptureComponent2D> ScopeCamera = nullptr;
};

//what a loadout slot ACTUALLY holds: which real list (weapons or gadgets) and the index in that list
//weapon slots always resolve to Weapon; gadget slots can resolve to either (eg. a launcher picked as a gadget lives in the weapon list)
USTRUCT(BlueprintType)
struct FResolvedSlot
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, meta = (ToolTip = "weapon or gadget - which list"))
	ECharacterItemType ActualType = ECharacterItemType::Gadget;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, meta = (ToolTip = "the index in that list (INDEX_NONE if the slot is empty)"))
	int32 ResolvedArrayIndex = INDEX_NONE;
};

USTRUCT(BlueprintType) 
struct FLoadoutItemState 
{ 
	GENERATED_BODY() 
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)				//this 1 enum tells what category and slot/index 
	ELoadoutSlot CurrentSlot = ELoadoutSlot::PrimaryWeapon; 
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, meta= (ToolTip = "Weapon System, also contains any 'gadgets' that are Weapons"))				//contains "weapon" gadgets
	FOnFootWeaponSystem_Runtime WeaponSystem = FOnFootWeaponSystem_Runtime(); 
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite) 
	TArray<FGadgetState> Gadgets; 
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, meta = (ToolTip = "caches which list (weapon or gadget) and what index each 'gadget' is in"))		
	TArray<FResolvedSlot> ResolvedGadgetSlots;
	
	//grenade
	//melee
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	int32 PreviousItemIndex = 0;
};

USTRUCT(BlueprintType)
struct FCombatState
{
	GENERATED_BODY()
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	bool isAttemptingToFire = false;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	float SightAlpha = 0.f;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	bool canAim = true;
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	bool isAiming = false;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	bool isSwitchingItems = false;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	FTimerHandle RangefinderTimer = FTimerHandle();
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	FTimerHandle SightTimer = FTimerHandle();
	
	//recoil
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	FTimerHandle TimerHandle_Recoil = FTimerHandle();
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	float RecoilElapsedTime = 0.0f;
};

UCLASS(Blueprintable, BlueprintType)
class BATTLESERIES2_API ULoadoutManager : public UActorComponent
{
	GENERATED_BODY()

	public:
		ULoadoutManager();
		virtual void BeginPlay() override;
		virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

		UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Runtime")
		FLoadoutItemState Loadout = FLoadoutItemState();
		UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Runtime")
		FCombatState CombatState = FCombatState();

		UFUNCTION(BlueprintCallable)
		void Init_Loadout(FPlayerLoadoutConfig_Class ClassLoadout);
		UFUNCTION(BlueprintCallable)
		void Init_WeaponLoadout(TArray<FName> Weapons, TArray<FPlayerLoadoutConfig_Weapon> WeaponLoadouts);
		UFUNCTION(BlueprintCallable)
		void Init_GadgetLoadout(TArray<FName> Gadgets);
		UFUNCTION(BlueprintCallable)
		void Init_ScopeCamera();
		UFUNCTION(BlueprintCallable)
		void Init_Weapon(FName WeaponID, int32 WeaponIndex, FPlayerLoadoutConfig_Weapon WeaponLoadout);
		UFUNCTION()
		void Init_WeaponMesh(TWeakObjectPtr<USkeletalMeshComponent>& WeaponMesh);
		UFUNCTION(BlueprintCallable)
		void Init_WeaponState(int32 WeaponIndex);
		UFUNCTION(BlueprintCallable)
		void Init_WAC();
		UFUNCTION(BlueprintCallable)
		void Init_AttachmentMesh(FWeaponAttachmentState& RuntimeSlotState, FInfantryWeaponState& WeaponToApplyTo, EAttachmentSlot AttachmentSlot);
		UFUNCTION(BlueprintCallable)
		void Init_AmmoVisuals(int32 WeaponIndex, FName AttachmentID);
		UFUNCTION(BlueprintCallable)
		void Init_Gadget(FName GadgetID, int32 GadgetIndex);
		UFUNCTION()
		void Init_GadgetMesh(TWeakObjectPtr<USkeletalMeshComponent>& HeldGadgetMesh);
		UFUNCTION(BlueprintCallable)
		void SetupWeaponMesh(FInfantryWeaponState& WeaponState, FName WeaponID, int32 WeaponIndex, bool isFP);
		UFUNCTION(BlueprintCallable)
		void SetupCustomWeapon(int32 WeaponIndex, FPlayerLoadoutConfig_Weapon WeaponLoadout);
		UFUNCTION(BlueprintCallable)
		void SetupAttachment(FInfantryWeaponState& WeaponToApplyTo, int32 WeaponIndex, EAttachmentSlot AttachmentSlot, FName AttachmentID, bool isFP);
		UFUNCTION(BlueprintCallable)
		void ApplyAttachment(int32 WeaponIndex, EAttachmentSlot AttachmentSlot, FName AttachmentID);
		UFUNCTION(BlueprintCallable)
		void ApplyAttachments(const FPlayerLoadoutConfig_Weapon& AttachmentsToApply, int32 WeaponIndex);
		UFUNCTION()
		void UpdateWeaponMesh(FName WeaponID, TWeakObjectPtr<USkeletalMeshComponent>& WeaponMeshComp);
		UFUNCTION()
		void UpdateGadgetMesh(FName GadgetID, TWeakObjectPtr<USkeletalMeshComponent>& GadgetMeshComp);
		UFUNCTION(BlueprintCallable)
		void UpdateGadgetVisibility(int32 GadgetIndex, bool Hide);
		UFUNCTION(BlueprintCallable)
		void UpdateGadgetCollision(ECollisionChannel CollisionChannel, ECollisionResponse CollisionResponse, int32 GadgetIndex);
		UFUNCTION(BlueprintCallable)
		void UpdateWeaponData(int32 WeaponIndex, FName WeaponID, FInfantryWeaponState WeaponState);
		UFUNCTION(BlueprintCallable)
		void UpdateScopeCamera(EAttachmentSlot ScopeSlot);
		UFUNCTION()
		void UpdateAttachment(FWeaponAttachmentState& RuntimeSlotState, FName AttachmentID, FName WeaponID, EAttachmentSlot AttachmentSlot, bool isFP);
		UFUNCTION(BlueprintCallable)
		void UpdateWeaponCollision(ECollisionChannel CollisionChannel, ECollisionResponse CollisionResponse, int32 WeaponIndex);
		UFUNCTION(BlueprintCallable)
		void UpdateAttachmentCollision(ECollisionChannel CollisionChannel, ECollisionResponse CollisionResponse, bool isFP, int32 WeaponIndex);
		UFUNCTION(BlueprintCallable)
		void UpdateWeaponVisibility(FInfantryWeaponState& InfantryWeaponState, bool Hide);
		UFUNCTION(BlueprintCallable)
		void UpdateWeaponSlotVisibility(int32 WeaponIndex, bool Hide);
		//hides/shows whatever the current slot actually holds (weapon or gadget)
		UFUNCTION(BlueprintCallable)
		void UpdateCurrentItemVisibility(bool Hide);
		UFUNCTION(BlueprintCallable)
		void UpdateWeaponLoadoutVisibility(bool Hide);
		UFUNCTION(BlueprintCallable)
		void ApplyWeaponStateModifiers(const TMap<EWeaponStateType, FWeaponStatModifierData>& Modifiers);
		UFUNCTION(BlueprintCallable)
		void StartAim();
		UFUNCTION(BlueprintCallable)
		void StopAim();
		UFUNCTION(BlueprintCallable)
		void HandleScopeHUD(bool TurnOn);
		UFUNCTION(BlueprintCallable)
		void WeaponRangefinder();
		UFUNCTION(BlueprintCallable)
		void HandleHoming(FTransform TraceTransform);
	
		FTimerDelegate MakeLockOnTimerDelegate(int32 WeaponIndex, bool bAcquired);

		UFUNCTION(BlueprintCallable) 
		void HandleStartFire();
		UFUNCTION(BlueprintCallable)
		void StartFire();
		UFUNCTION(BlueprintCallable)
		void StartSingleFire();
		UFUNCTION(BlueprintCallable)
		void StartAutoFire();
		UFUNCTION(BlueprintCallable)
		void ShootSimProjectile();
		UFUNCTION(BlueprintCallable)
		void HandleShootProjectileActor();
		UFUNCTION(BlueprintCallable)
		void TriggerControllerRecoil();
		UFUNCTION(BlueprintCallable)
		void UpdateControllerRecoil();
		UFUNCTION(BlueprintCallable)
		void CeaseFire();
		UFUNCTION(BlueprintCallable)
		void DryFire();
		UFUNCTION(BlueprintCallable)
		void FireWeapon();
		UFUNCTION(BlueprintCallable)
		void HandleAmmoDepletion();
		UFUNCTION(BlueprintCallable)
		void ReloadWeapon();
		UFUNCTION(BlueprintCallable)
		void AutoSwitchItem();
		UFUNCTION(BlueprintCallable)
		void HandleSwitchItem(ELoadoutSlot NewLoadoutSlot);
		UFUNCTION(BlueprintCallable)
		void TransitionFromItem(int32 PreviousItemIndex, ECharacterItemType LoadoutCategory);
		UFUNCTION(BlueprintCallable)
		void TransitionToItem();
		UFUNCTION(BlueprintCallable)
		void UnequipWeapon(int32 PreviousWeaponIndex);
		UFUNCTION(BlueprintCallable)
		void EquipWeapon(int32 WeaponIndex, bool InitalEquip);
		UFUNCTION(BlueprintCallable)
		void ToggleFireMode();
		UFUNCTION(BlueprintCallable)
		void ToggleScope();
		UFUNCTION(BlueprintCallable)
		void ToggleScopeOptic();
		UFUNCTION(BlueprintCallable)
		void ToggleScopeAccessory();
		UFUNCTION(BlueprintCallable)
		void FlipSight(bool bFlipUp);
		UFUNCTION(BlueprintCallable)
		void UpdateScope(int32 NewOpticIndex);
		UFUNCTION(BlueprintCallable)
		void UpdateCurrentWeaponStats(int32 WeaponIndex);
		UFUNCTION(BlueprintCallable)
		void ApplyAttachmentModifier(int32 WeaponIndex, EWeaponStat WeaponStat, const FWeaponStatModifierData& WeaponModifier, const FWeaponStats_Runtime& BaseWeaponStats);
		UFUNCTION(BlueprintCallable)
		float CalculateFinalStatValue(float BaseValue, TArray<FWeaponStatModifierData>& ModifierArray);
	
		UFUNCTION(BlueprintCallable)
		void UnequipGadget(int32 PreviousGadgetIndex);
		UFUNCTION(BlueprintCallable)	
		void EquipGadget(int32 GadgetIndex);
		UFUNCTION(BlueprintCallable)
		void HandleDeployGadgetInput();
		UFUNCTION(BlueprintCallable)
		void StartDeployGadget();
		UFUNCTION(BlueprintCallable)
		void DeployGadgetType();
		UFUNCTION(BlueprintCallable)
		AGadget_Base* DeployGadget(FName GadgetID, float ThrowForce);
		TObjectPtr<AVehicle_Base> DeployVehicleGadget(FName VehicleID, FGadgetState& GadgetState);
	
		UFUNCTION(BlueprintCallable)
		void UseGadget();
		UFUNCTION()
		void OnDeployedVehicleGadgetReady();
	
		UFUNCTION(BlueprintCallable)
		int32 GetNumWeapons();
		UFUNCTION(BlueprintCallable)
		int32 GetNumGadgets();
		//nominal/inventory category of a slot (Gadget2 is "Gadget" even if it holds a launcher) - use ResolveSlot for what it actually is
		UFUNCTION(BlueprintCallable, BlueprintPure)
		ECharacterItemType GetCategoryForSlot(ELoadoutSlot LoadoutSlot);
		//THE slot resolver: what a slot actually holds (which list + index in it). everything below is built on this
		UFUNCTION(BlueprintCallable, BlueprintPure)
		FResolvedSlot ResolveSlot(ELoadoutSlot LoadoutSlot);
		//index in the weapon list, INDEX_NONE if the slot doesn't hold a weapon
		UFUNCTION(BlueprintCallable, BlueprintPure)
		int32 GetWeaponIndexForSlot(ELoadoutSlot LoadoutSlot);
		//index in the gadget list, INDEX_NONE if the slot doesn't hold a (real) gadget
		UFUNCTION(BlueprintCallable, BlueprintPure)
		int32 GetGadgetIndexForSlot(ELoadoutSlot LoadoutSlot);
		//current slot holds a weapon (weapon slot or weapon-gadget)
		UFUNCTION(BlueprintCallable, BlueprintPure)
		bool GetIsCurrentSlotActuallyWeapon();
		//current slot holds a real gadget
		UFUNCTION(BlueprintCallable, BlueprintPure)
		bool GetIsCurrentSlotActuallyGadget();
		UFUNCTION(BlueprintCallable, BlueprintPure)
		int32 GetMaxMagSize(int32 WeaponIndex);
		UFUNCTION(BlueprintCallable, BlueprintPure)
		FName GetSocketNameForSlot(EAttachmentSlot Slot);
		UFUNCTION()
		FName GetDecorativeSocketName(int32 Index, TWeakObjectPtr<USkeletalMeshComponent> WeaponMeshComponent,  EAttachmentSlot Slot);
		UFUNCTION(BlueprintCallable, BlueprintPure)
		USceneComponent* GetActiveAimpointSource();
		UFUNCTION(BlueprintCallable, BlueprintPure)
		EAttachmentSlot GetActiveAimpointSourceType();
		UFUNCTION(BlueprintCallable, BlueprintPure)
		float GetCurrentCycleSightSpeed();
		UFUNCTION(BlueprintCallable, BlueprintPure)
		float GetCurrentScopeAccessoryMagnification();
		UFUNCTION(BlueprintCallable, BlueprintPure)
		FTransform GetSightTransform();
		UFUNCTION(BlueprintCallable, BlueprintPure)
		float GetSightDistance();
		UFUNCTION(BlueprintCallable, BlueprintPure)
		void GetAimSpeeds(float& AimInSpeed, float& AimOutSpeed);
		UFUNCTION(BlueprintCallable, BlueprintPure)
		FWeaponAnimData_ArmsReload GetWeaponReloadData_FP(int32 WeaponIndex);
		UFUNCTION(BlueprintCallable, BlueprintPure)
		FWeaponAnimData_Reload GetWeaponReloadData(int32 WeaponIndex);
		UFUNCTION(BlueprintCallable, BlueprintPure)
		void GetAllAttachmentModifierDataOfTypeForWeapon(TMap<EAttachmentSlot, FWeaponAttachmentState>& WeaponAttachmentStates, EWeaponStat WeaponStatType, TArray<FWeaponStatModifierData>& OutAttachmentModifierData);
		UFUNCTION(BlueprintCallable, BlueprintPure)
		FWeaponAttachmentState& GetCurrentAttachmentInSlot(EAttachmentSlot Slot);
		UFUNCTION(BlueprintCallable, BlueprintPure)
		FWeaponState& GetBaseWeaponState(int32 WeaponIndex);
		UFUNCTION(BlueprintCallable, BlueprintPure)
		FInfantryWeaponState& GetCurrentInfantryWeaponState_FP();
		UFUNCTION(BlueprintCallable, BlueprintPure)
		FVector GetAttachmentDefaultOffset(FName WeaponID, EAttachmentSlot Slot, FName AttachmentID);
		UFUNCTION(BlueprintCallable, BlueprintPure)
		FInfantryWeaponData GetCurrentWeaponStaticData_BP();
		UFUNCTION(BlueprintCallable, BlueprintPure)
		FWeaponStats_Runtime& GetCurrentWeaponStats();
		//current item index in whichever list the current slot resolved to (weapon OR gadget) - blueprint use; C++ should use GetWeaponIndexForSlot/GetGadgetIndexForSlot
		UFUNCTION(BlueprintCallable, BlueprintPure)
		int32 GetCII();
		UFUNCTION(BlueprintCallable)
		ACharacter_Base* GetOwnerCharacter();
	
		//nullptr if the current slot doesn't hold a weapon (or the loadout is still loading)
		FWeaponState* GetCurrentWeaponBaseState();
		TArray<const FInfantryWeaponData*> GetStaticWeaponData();

		//C++ shorthands for the current slot: a VALID index into the weapon/gadget list, or INDEX_NONE (wrong type, empty slot, still loading)
		int32 GetCurrentWeaponIndex();
		int32 GetCurrentGadgetIndex();
		bool HasCurrentWeapon() { return GetCurrentWeaponIndex() != INDEX_NONE; }

	protected:
		TArray<const FInfantryWeaponData*> StaticWeaponDataCache;				//includes THE WEAPON DATA of gadgets that are weapons
		TArray<const FGadgetData*> StaticGadgetDataCache;

		//keeps every asset this loadout can use loaded (meshes, anims, VFX, audio) until the loadout is replaced or this component is destroyed
		//access assets through the data rows' soft pointers (.Get()), not through the handle
		TSharedPtr<FStreamableHandle> LoadoutAssetsHandle;


		//nullptr if the current slot doesn't hold a weapon (or the loadout is still loading)
		const FInfantryWeaponData* GetCurrentWeaponStaticData();

		FTimerHandle SwitchItemTimer;

	private:
		void OnReloadFinished(UAnimMontage* Montage, bool bInterrupted, int32 WeaponIndex);
		void OnUnequipWeapon_BlendOutToWeapon(UAnimMontage* Montage, bool bInterrupted);
		void OnUnequipWeapon_BlendOutToGadget(UAnimMontage* Montage, bool bInterrupted);
		void OnUnequipGadget_BlendOutToWeapon(UAnimMontage* Montage, bool bInterrupted);
		void OnUnequipGadget_BlendOutToGadget(UAnimMontage* Montage, bool bInterrupted);
		void OnEquipGadget_BlendOut(UAnimMontage* Montage, bool bInterrupted);
		void OnStartDeployGadget_BlendOut(UAnimMontage* Montage, bool bInterrupted);
		FOnMontageEnded ReloadEndedDelegate;
		FOnMontageBlendingOutStarted UnequipBlendOutDelegate;
		FOnMontageBlendingOutStarted EquipGadgetBlendOutDelegate;
		FOnMontageBlendingOutStarted DeployGadgetBlendOutDelegate;
	
		struct FStatTarget
		{
			float FWeaponStats_Runtime::* FloatMember = nullptr;
			int32 FWeaponStats_Runtime::* IntMember = nullptr;
			bool FWeaponStats_Runtime::* BoolMember = nullptr;
		};
		static const TMap<EWeaponStat, FStatTarget>& GetWeaponStatTargets();
		float ReadWeaponStatValue(const FWeaponStats_Runtime& RuntimeStats, EWeaponStat WeaponStat);
	
		bool isInitialized = false;  //DELETE/REDO THIS
};


