
#include "Core/Weapons/LoadoutManager.h"
#include "Core/Weapons/WeaponFunctions.h"
#include "Character_Base.h"
#include "Vehicle_Base.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Core/Vehicles/CharacterVehicleManager.h"
#include "Core/Weapons/ScopeCaptureComponent.h"
#include "Core/Weapons/Projectiles/Projectile_Base.h"
#include "Core/Gadgets/Gadget_Base.h"
#include "Data/Core/CoreTypes.h"
#include "Data/Items/Weapons/ProjectileTypes.h"
#include "Data/Items/Weapons/WeaponStructs.h"
#include "Data/Items/Weapons/Data_Weapon.h"
#include "Data/Items/Weapons/Data_InfantryWeapon.h"
#include "Data/Items/Weapons/Data_WeaponAttachments.h"
#include "Data/Items/Weapons/Data_Projectile.h"
#include "Data/Items/Weapons/WeaponDefaults.h"
#include "Data/Data_Optics.h"
#include "Data/Items/Gadgets/Data_Gadget.h"
#include "Save/SaveSubsystem.h"
#include "Utilities/BS2FunctionLibrary.h"
#include "Utilities/I_Anims.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "Utilities/HUDSubsystem.h"


namespace LoadoutAssets
{
	//gathers the soft paths of every asset a loadout can use, so Init_Loadout can async load them all under one handle
	//each function mirrors one data struct: when a soft field is added to that struct, add it here
	//only used in this file, so it lives here instead of in BS2FunctionLibrary
	
	
	//shared by weapons and gadgets (FInfantryWeaponAnimData_FP / FGadgetAnimData both contain one)
	static void GatherHeldItemAnims(const FHeldItemAnimData_Base& A, TArray<FSoftObjectPath>& Out)
	{
		Out.Append(UBS2FunctionLibrary::GatherPaths(
			A.EquipMontage, A.UnequipMontage, A.InitialEquipMontage,
			A.MovementBlendspace, A.ProneBlendspace,
			A.FallingLoop, A.Idle, A.JumpLoop, A.SprintLoop, A.SlideLoop,
			A.TacSprintExit, A.TacSprintEnter, A.SprintEnter, A.SprintExit,
			A.TacSprintLoopAdditive, A.SlideEnterAdditive, A.JumpEnterAdditive, A.JumpExitAdditive,
			A.TacSprintExitIdleAdditive, A.ProneEnterAdditive, A.ProneExitAdditive,
			A.SlidingExit, A.TacSprintEnterIdle, A.CrouchEnter, A.CrouchExit));
	}

	//arms reload montages (FWeaponAnimData_ArmsReload) + weapon mesh reload anims (FWeaponAnimData_Reload)
	static void GatherReloadAnims(const FWeaponAnimData_ArmsReload& Arms, const FWeaponAnimData_Reload& Weapon, TArray<FSoftObjectPath>& Out)
	{
		Out.Append(UBS2FunctionLibrary::GatherPaths(
			Arms.ReloadWeaponMontage, Arms.ReloadEmptyWeaponMontage, Arms.EnterReloadMontage, Arms.ExitReloadMontage, Arms.LoopReloadMontage,
			Weapon.WeaponReload, Weapon.WeaponReloadEmpty, Weapon.WeaponReloadEnter, Weapon.WeaponReloadExit));
	}

	static void GatherWeaponAssets(const FInfantryWeaponData& W, TArray<FSoftObjectPath>& Out)
	{
		const FInfantryWeaponAnimData_FP& FP = W.InfantryWeaponAnimData.FPWeaponAnimData;
		const FInfantryWeaponAnimData_Weapon& Gun = W.InfantryWeaponAnimData.WeaponAnimData;
		const FWeaponAudioData& Audio = W.BaseWeaponAudioData;

		GatherHeldItemAnims(FP.BaseItemAnimData, Out);
		GatherReloadAnims(FP.ReloadWeaponAnimData_FP, Gun.WeaponReloadAnims, Out);
		Out.Append(UBS2FunctionLibrary::GatherPaths(
			//mesh
			W.WeaponClassificationData.WeaponMesh,
			//arms montages
			FP.InspectMontage, FP.FireWeaponMontage, FP.DryFireMontage,
			FP.ShoulderRegrip, FP.Regrip, FP.RegripAlternate, FP.RegripADS, FP.ReshoulderAdditive,
			//weapon mesh anims
			Gun.WeaponFire, Gun.WeaponEquip, Gun.WeaponEquipInitial, Gun.WeaponInspect,
			//vfx
			W.WeaponVFXData.MuzzleFlashFX, W.WeaponVFXData.MuzzleSmokeParticle, W.WeaponVFXData.TracerFX,
			//audio 
			Audio.LocalSound, Audio.WorldSound));
	}

	static void GatherAttachmentAssets(const FWeaponAttachmentData& A, TArray<FSoftObjectPath>& Out)
	{
		UBS2FunctionLibrary::AppendPath(Out, A.AttachmentClassification.AttachmentMesh);
		//magazine: ammo visual meshes (Init_AmmoVisuals) + reload overrides (GetWeaponReloadData_FP / GetWeaponReloadData)
		for (const FAmmoVisualElement& Element : A.MagazineData.AmmoVisuals)
		{
			UBS2FunctionLibrary::AppendPath(Out, Element.Mesh);
		}
		GatherReloadAnims(A.MagazineData.ReloadWeaponAnimOverrides_FP, A.MagazineData.WeaponReloadAnimOverrides, Out);
	}

	//the attachments ApplyAttachments will actually put on this weapon: configured ones + the default (index 0) for every unconfigured slot
	static void GatherWeaponAttachments(UDataManagerSubsystem* Data, const FInfantryWeaponData& W, const FPlayerLoadoutConfig_Weapon& Config, TArray<FSoftObjectPath>& Out)
	{
		TArray<FName> AttachmentIDs;
		for (const auto& Slot : Config.WeaponAttachments)
		{
			AttachmentIDs.Add(Slot.Value.AttachmentID);
		}
		for (const auto& Slot : W.GunAttachmentData.AvailableAttachmentSlots)
		{
			if (Config.WeaponAttachments.Contains(Slot.Key))	{ continue; }
			if (Slot.Value.Attachments.Num() > 0)				{ AttachmentIDs.Add(Slot.Value.Attachments[0]); }
		}

		for (const FName& AttachmentID : AttachmentIDs)
		{
			if (AttachmentID.IsNone()) { continue; }
			if (const FWeaponAttachmentData* AttachmentData = Data->GetWeaponAttachmentDataRow(AttachmentID))
			{
				GatherAttachmentAssets(*AttachmentData, Out);
			}
		}
	}

	static void GatherGadgetAssets(const FGadgetData& G, TArray<FSoftObjectPath>& Out)
	{
		GatherHeldItemAnims(G.GadgetAnimData.GadgetArmsAnimData.BaseItemAnimData, Out);
		Out.Append(UBS2FunctionLibrary::GatherPaths(
			G.HeldGadgetMesh,		//held in hand (UpdateGadgetMesh)
			G.GadgetMesh,			//deployed/thrown actor (Gadget_Base::Init_GadgetMesh)
			G.GadgetAnimData.GadgetArmsAnimData.DeployGadget_Arms, G.GadgetAnimData.GadgetArmsAnimData.UseGadget_Arms,	//specific gadget arm animations 
			G.GadgetAnimData.GadgetDeployed, G.GadgetAnimData.GadgetUsed));		//gadget animations
	}

	//everything for a whole loadout, in one list
	static TArray<FSoftObjectPath> GatherLoadoutAssets(UDataManagerSubsystem* Data, const TArray<FName>& WeaponIDs, const TArray<FPlayerLoadoutConfig_Weapon>& WeaponLoadouts, const TArray<FName>& GadgetIDs)
	{
		TArray<FSoftObjectPath> Out;
		for (int32 i = 0; i < WeaponIDs.Num(); i++)
		{
			const FInfantryWeaponData* WeaponData = Data->GetInfantryWeaponDataRow(WeaponIDs[i]);
			if (!WeaponData) { continue; }
			GatherWeaponAssets(*WeaponData, Out);
			GatherWeaponAttachments(Data, *WeaponData, WeaponLoadouts.IsValidIndex(i) ? WeaponLoadouts[i] : FPlayerLoadoutConfig_Weapon(), Out);
		}
		for (const FName& GadgetID : GadgetIDs)
		{
			if (const FGadgetData* GadgetData = Data->GetGadgetDataRow(GadgetID))
			{
				GatherGadgetAssets(*GadgetData, Out);
			}
		}
		return Out;
	}
}

ULoadoutManager::ULoadoutManager()
{
	//PrimaryComponentTick.bCanEverTick = true;
	//PrimaryComponentTick.bStartWithTickEnabled = true;
}

void ULoadoutManager::BeginPlay()
{
	Super::BeginPlay();
}

void ULoadoutManager::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	//Rangefinder();
}

#pragma region Initialization/Factory

void ULoadoutManager::Init_Loadout(FPlayerLoadoutConfig_Class ClassLoadout)
{
	TArray<FName> WeaponIDs = ClassLoadout.Weapons;
	TArray<FPlayerLoadoutConfig_Weapon> FinalWeaponLoadouts = ClassLoadout.WeaponLoadouts;
	TArray<FName> GadgetIDs;
	Loadout.ResolvedGadgetSlots.SetNum(ClassLoadout.Gadgets.Num());
	
	while (FinalWeaponLoadouts.Num() < WeaponIDs.Num())
	{
		FinalWeaponLoadouts.Add(FPlayerLoadoutConfig_Weapon());
	}
	
	//INIT_ResolveWeaponGadgets
	//add any gadgets that are weapons to the weaponID list for weapon initialization
	for (int32 i = 0; i < ClassLoadout.Gadgets.Num(); i++)
	{
		const FGadgetData* NewGadgetData = UBS2FunctionLibrary::GetDataSubsystem(this)->GetGadgetDataRow(ClassLoadout.Gadgets[i]);
		if (NewGadgetData)
		{
			Loadout.ResolvedGadgetSlots[i].ActualType = ECharacterItemType::Gadget;
			Loadout.ResolvedGadgetSlots[i].ResolvedArrayIndex = GadgetIDs.Num();
			GadgetIDs.Add(ClassLoadout.Gadgets[i]);
			continue;
		}
		
		//if a data row isn't found given the id, it might actually be a weapon
		//if the gadgetid is in fact a valid infantry weapon data row, remove the id from the gadget list, add it to the weapon list.
		const FInfantryWeaponData* InfantryWeaponData = UBS2FunctionLibrary::GetDataSubsystem(this)->GetInfantryWeaponDataRow(ClassLoadout.Gadgets[i]);
		if (InfantryWeaponData)
		{
			Loadout.ResolvedGadgetSlots[i].ActualType = ECharacterItemType::Weapon;
			Loadout.ResolvedGadgetSlots[i].ResolvedArrayIndex = WeaponIDs.Num();
			WeaponIDs.Add(ClassLoadout.Gadgets[i]);
			
			FPlayerLoadoutConfig_Weapon GadgetWeaponConfig = ClassLoadout.GadgetWeaponLoadouts.IsValidIndex(i)? ClassLoadout.GadgetWeaponLoadouts[i] : FPlayerLoadoutConfig_Weapon();
			
			//??? meant to apply weapon attachments in weaponloadout list to weapon gadgets, possible bugs
			//if (!FinalWeaponLoadouts.IsValidIndex(i))
			//{
			FinalWeaponLoadouts.Add(GadgetWeaponConfig); 
			//}
		}
	}
	
	//load everything this loadout can use BEFORE building it, so nothing loads mid-game (fire, reload, equip, deploy)
	TArray<FSoftObjectPath> AssetsToLoad = LoadoutAssets::GatherLoadoutAssets(UBS2FunctionLibrary::GetDataSubsystem(this), WeaponIDs, FinalWeaponLoadouts, GadgetIDs);

	//3. build the loadout once everything is in memory (weak lambda: skipped if this component is destroyed before the load finishes)
	//isInitialized = false;
	FStreamableDelegate OnLoadoutAssetsLoaded = FStreamableDelegate::CreateWeakLambda(this, [this, WeaponIDs, FinalWeaponLoadouts, GadgetIDs]()
	{
		UE_LOG(LogTemp, Warning, TEXT("[LoadoutManager::Init_Loadout] loadout assets loaded, building loadout (%d weapons, %d gadgets)"), WeaponIDs.Num(), GadgetIDs.Num());
		//set BEFORE building: the build itself (equip, scope setup, anim BP equip event) calls the guarded getters,
		//and they must return real values here, not the "still loading" defaults
		isInitialized = true;
		Init_WeaponLoadout(WeaponIDs, FinalWeaponLoadouts);
		Init_GadgetLoadout(GadgetIDs);
	});

	//2. request the load and KEEP the handle (replacing an old handle releases the previous loadout's assets,
	//   but only after this request already holds the ones both loadouts share)
	if (AssetsToLoad.IsEmpty())
	{
		LoadoutAssetsHandle.Reset();
		OnLoadoutAssetsLoaded.Execute();
		return;
	}
	//high priority: the player's own loadout should load ahead of everything else spawning at the same time (vehicles, pools)
	LoadoutAssetsHandle = UBS2FunctionLibrary::GetStreamableManager(this)->RequestAsyncLoad(AssetsToLoad, OnLoadoutAssetsLoaded, FStreamableManager::AsyncLoadHighPriority);
}

void ULoadoutManager::Init_WeaponLoadout(TArray<FName> Weapons, TArray<FPlayerLoadoutConfig_Weapon> WeaponLoadouts)
{
	Loadout.WeaponSystem.BaseWeaponState.Weapons.SetNum(Weapons.Num());
	StaticWeaponDataCache.SetNum(Weapons.Num());
	Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP.SetNum(Weapons.Num());
	Loadout.WeaponSystem.InfantryWeaponState.WeaponState_TP.SetNum(Weapons.Num());
	Loadout.WeaponSystem.InfantryWeaponState.CurrentWeaponStats.SetNum(Weapons.Num());
	Loadout.WeaponSystem.InfantryWeaponState.wasEquipped.SetNum(Weapons.Num());

	for (int32 i = 0; i < Weapons.Num(); i++)
	{
		FPlayerLoadoutConfig_Weapon LoadoutConfig = WeaponLoadouts.IsValidIndex(i)? WeaponLoadouts[i] : FPlayerLoadoutConfig_Weapon();
		Init_Weapon(Weapons[i], i, LoadoutConfig);
	}
	Init_WAC();
	Init_ScopeCamera();
	EquipWeapon(0, true);
}

void ULoadoutManager::Init_GadgetLoadout(TArray<FName> Gadgets)
{
	Loadout.Gadgets.SetNum(Gadgets.Num());
	StaticGadgetDataCache.SetNum(Gadgets.Num());
	
	for (int32 i = 0; i < Gadgets.Num(); i++)
	{
		Init_Gadget(Gadgets[i], i);
	}
}

void ULoadoutManager::Init_ScopeCamera()
{
	Loadout.WeaponSystem.ScopeCamera = UBS2FunctionLibrary::CreateAndAttach2DSCC<UScopeCaptureComponent>(this, nullptr, NAME_None,  UKismetRenderingLibrary::CreateRenderTarget2D(this, 256, 256, RTF_RGBA16f), SCS_SceneColorHDR, true, NAME_None);
	UpdateScope(0);
}

void ULoadoutManager::Init_Weapon(FName WeaponID, int32 WeaponIndex, FPlayerLoadoutConfig_Weapon WeaponLoadout)
{
	//Init WeaponSlot		Init Weapon
	FInfantryWeaponState NewFPState;
	Init_WeaponMesh(NewFPState.WeaponMesh);
	SetupWeaponMesh(NewFPState, WeaponID, WeaponIndex, true);
	FInfantryWeaponState NewTPState;
	Init_WeaponMesh(NewTPState.WeaponMesh);
	SetupWeaponMesh(NewTPState, WeaponID, WeaponIndex, false);
	
	Loadout.WeaponSystem.BaseWeaponState.Weapons[WeaponIndex].WeaponID = WeaponID;
	check (UBS2FunctionLibrary::GetDataSubsystem(this)->GetInfantryWeaponDataRow(WeaponID));
	
	StaticWeaponDataCache[WeaponIndex] = UBS2FunctionLibrary::GetDataSubsystem(this)->GetInfantryWeaponDataRow(WeaponID);
	
	SetupCustomWeapon(WeaponIndex, WeaponLoadout);
	
	Init_WeaponState(WeaponIndex);
	UpdateWeaponSlotVisibility(WeaponIndex, true);
}

void ULoadoutManager::Init_WeaponMesh(TWeakObjectPtr<USkeletalMeshComponent>& WeaponMesh)
{
	TWeakObjectPtr<USkeletalMeshComponent> NewWeapon = NewObject<USkeletalMeshComponent>(GetOwner());
	NewWeapon->RegisterComponent();
	NewWeapon->SetCollisionEnabled(ECollisionEnabled::QueryOnly);  
	WeaponMesh = NewWeapon;			
}

void ULoadoutManager::Init_WeaponState(int32 WeaponIndex)
{
	//if using current weapon stats to initialize, the stats need to be valid/setup beforehand
	FWeaponStats_Runtime& CurrentWeaponStats = Loadout.WeaponSystem.InfantryWeaponState.CurrentWeaponStats[WeaponIndex];
	
	Loadout.WeaponSystem.InfantryWeaponState.wasEquipped[WeaponIndex] = false;			//will play initial equip on 1st equip
	FWeaponState& BaseWeaponState = GetBaseWeaponState(WeaponIndex);
	BaseWeaponState.CurrentAmmoinMag = GetMaxMagSize(WeaponIndex);
	BaseWeaponState.CurrentReserveAmmo = CurrentWeaponStats.MaxReserveAmmo;
	BaseWeaponState.CurrentFireMode = CurrentWeaponStats.FireModeData.DefaultFireMode;
}

void ULoadoutManager::Init_WAC()
{
	Loadout.WeaponSystem.WeaponAudioComponent = UBS2FunctionLibrary::CreateAudioComp(this, GetOwner(), GetOwner()->GetRootComponent(), UBS2FunctionLibrary::GetDataSubsystem(this)->GetWeaponDefaults()->WeaponDefaults.DefaultWeaponMetaSound);
}

void ULoadoutManager::Init_AttachmentMesh(FWeaponAttachmentState& RuntimeSlotState, FInfantryWeaponState& WeaponToApplyTo, EAttachmentSlot AttachmentSlot)
{
	//Initialize/Create Attachment, attach to gun, cache
	RuntimeSlotState.SpawnedAttachment = UBS2FunctionLibrary::CreateAndAttachStaticMesh(GetOwner(), WeaponToApplyTo.WeaponMesh.Get(), nullptr, GetSocketNameForSlot(AttachmentSlot), EFirstPersonPrimitiveType::FirstPerson, ECollisionEnabled::QueryOnly, false);;
}

void ULoadoutManager::Init_AmmoVisuals(int32 WeaponIndex, FName AttachmentID)
{
	FInfantryWeaponState& WeaponState = Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[WeaponIndex];
	const FMagazineData& MagazineData = UBS2FunctionLibrary::GetDataSubsystem(this)->GetWeaponAttachmentDataRow(AttachmentID)->MagazineData;
	
	WeaponState.AmmoVisuals.SetNum(MagazineData.AmmoVisuals.Num());
	
	for (int32 i = 0; i < MagazineData.AmmoVisuals.Num(); i++)
	{
		const FAmmoVisualElement& Element = MagazineData.AmmoVisuals[i];
		if (Element.Behavior == EAmmoVisualBehavior::HideBone)		{ continue; }
		
		const FString Prefix = Element.SocketPrefix.ToString();

		TArray<FName> Sockets;
		for (int32 n = 0; WeaponState.WeaponMesh->DoesSocketExist(FName(FString::Printf(TEXT("S_%s_%d"), *Prefix, n))); n++)
		{
			//S_SocketPrefix_n
			Sockets.Add(FName(FString::Printf(TEXT("S_%s_%d"), *Prefix, n)));
		}
		if (Sockets.IsEmpty())
		{
			Sockets.Add(Element.SocketPrefix);
		}
		
		//Element.Mesh preloaded by Init_Loadout (LoadoutAssets::GatherAttachmentAssets), .Get() below just finds it
		for (const FName& Socket : Sockets)
		{
			WeaponState.AmmoVisuals[i].Instances.Add(UBS2FunctionLibrary::CreateAndAttachStaticMesh(GetOwner(), WeaponState.WeaponMesh.Get(), Element.Mesh.Get(), Socket, EFirstPersonPrimitiveType::FirstPerson, ECollisionEnabled::QueryOnly, false));
		}
	}
}

void ULoadoutManager::Init_Gadget(FName GadgetID, int32 GadgetIndex)
{
	FGadgetState& GadgetState = Loadout.Gadgets[GadgetIndex];
	StaticGadgetDataCache[GadgetIndex] = UBS2FunctionLibrary::GetDataSubsystem(this)->GetGadgetDataRow(GadgetID);
	
	Init_GadgetMesh(GadgetState.HeldMesh_FP);
	GadgetState.HeldMesh_FP->SetOnlyOwnerSee(true);
	UpdateGadgetMesh(GadgetID, GadgetState.HeldMesh_FP);
	
	FString SocketString = FString::Printf(TEXT("Socket_%s"), *GadgetID.ToString());
	FName AttachSocketName = FName(*SocketString);
	Loadout.Gadgets[GadgetIndex].HeldMesh_FP->AttachToComponent(Cast<ACharacter_Base>(GetOwner())->FPArms, FAttachmentTransformRules(EAttachmentRule::SnapToTarget, EAttachmentRule::SnapToTarget, EAttachmentRule::SnapToTarget, true), AttachSocketName);
	
	GadgetState.GadgetID = GadgetID;
	GadgetState.CurrentInventory = StaticGadgetDataCache[GadgetIndex]->DefaultInventoryCount;
	
	UpdateGadgetVisibility(GadgetIndex, true);
}

void ULoadoutManager::Init_GadgetMesh(TWeakObjectPtr<USkeletalMeshComponent>& HeldGadgetMesh)
{
	TWeakObjectPtr<USkeletalMeshComponent> NewGadgetMesh = NewObject<USkeletalMeshComponent>(GetOwner());
	//NewGadgetMesh->SetCollisionProfileName(TEXT("NoCollision"));
	NewGadgetMesh->RegisterComponent();
	NewGadgetMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);  
	HeldGadgetMesh = NewGadgetMesh;
}

#pragma endregion

void ULoadoutManager::SetupWeaponMesh(FInfantryWeaponState& WeaponState, FName WeaponID, int32 WeaponIndex, bool isFP)
{
	WeaponState.WeaponMesh->SetOnlyOwnerSee(isFP);
	UpdateWeaponMesh(WeaponID, WeaponState.WeaponMesh);
	USkeletalMeshComponent* CharacterMeshTarget = nullptr;
	TWeakObjectPtr<USkeletalMeshComponent> WeaponMesh = nullptr;
	EFirstPersonPrimitiveType PrimitiveType = EFirstPersonPrimitiveType::None;
	
	if (isFP)
	{
		Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[WeaponIndex] = WeaponState;
		CharacterMeshTarget = GetOwnerCharacter()->FPArms;
		WeaponMesh = Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[WeaponIndex].WeaponMesh;
		PrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	}
	else
	{
		Loadout.WeaponSystem.InfantryWeaponState.WeaponState_TP[WeaponIndex] = WeaponState;
		CharacterMeshTarget = GetOwnerCharacter()->GetMesh();
		WeaponMesh = Loadout.WeaponSystem.InfantryWeaponState.WeaponState_TP[WeaponIndex].WeaponMesh;
		PrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;
	}
	
	//attach weapon mesh to character
	FString SocketString = FString::Printf(TEXT("Socket_%s"), *WeaponID.ToString());
	FName AttachSocketName = FName(*SocketString);
	WeaponMesh->FirstPersonPrimitiveType = PrimitiveType;
	WeaponMesh->AttachToComponent(CharacterMeshTarget, FAttachmentTransformRules(EAttachmentRule::SnapToTarget, EAttachmentRule::SnapToTarget, EAttachmentRule::SnapToTarget, true), AttachSocketName);
}

void ULoadoutManager::SetupCustomWeapon(int32 WeaponIndex, FPlayerLoadoutConfig_Weapon WeaponLoadout)
{
	//setup custom weapon (attachments, stats, etc)
	const FPlayerLoadoutConfig_Weapon& CustomWeapon = WeaponLoadout;
	ApplyAttachments(CustomWeapon, WeaponIndex);
	UpdateCurrentWeaponStats(WeaponIndex);
}

void ULoadoutManager::SetupAttachment(FInfantryWeaponState& WeaponToApplyTo, int32 WeaponIndex, EAttachmentSlot AttachmentSlot, FName AttachmentID, bool isFP)
{
	FWeaponAttachmentState& RuntimeSlotState = WeaponToApplyTo.WeaponAttachmentStates.FindOrAdd(AttachmentSlot);
	Init_AttachmentMesh(RuntimeSlotState, WeaponToApplyTo, AttachmentSlot);
	UpdateAttachment(RuntimeSlotState, AttachmentID, GetBaseWeaponState(WeaponIndex).WeaponID, AttachmentSlot, isFP);
}

void ULoadoutManager::ApplyAttachment(int32 WeaponIndex, EAttachmentSlot AttachmentSlot, FName AttachmentID)
{
	FInfantryWeaponState& WeaponToApplyTo_FP = Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[WeaponIndex];
	SetupAttachment(WeaponToApplyTo_FP, WeaponIndex, AttachmentSlot, AttachmentID, true);
	FInfantryWeaponState& WeaponToApplyTo_TP = Loadout.WeaponSystem.InfantryWeaponState.WeaponState_TP[WeaponIndex];
	SetupAttachment(WeaponToApplyTo_TP, WeaponIndex, AttachmentSlot, AttachmentID, false);
	
	switch (AttachmentSlot)
	{
		case EAttachmentSlot::Magazine:
			Init_AmmoVisuals(WeaponIndex, AttachmentID);
			break;
	}
}

void ULoadoutManager::ApplyAttachments(const FPlayerLoadoutConfig_Weapon& AttachmentsToApply, int32 WeaponIndex)
{
	FInfantryWeaponState& WeaponToApplyTo_FP = Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[WeaponIndex];
	FInfantryWeaponState& WeaponToApplyTo_TP = Loadout.WeaponSystem.InfantryWeaponState.WeaponState_TP[WeaponIndex];
	TArray<FInfantryWeaponState*> WeaponToApplyTo;
	WeaponToApplyTo.Add(&WeaponToApplyTo_FP);
	WeaponToApplyTo.Add(&WeaponToApplyTo_TP);
	
	for (auto& Slot : AttachmentsToApply.WeaponAttachments)
	{
		const EAttachmentSlot& SlotType = Slot.Key;
		const FPlayerLoadoutConfig_WeaponAttachment& AttachmentConfig = Slot.Value;
		
		ApplyAttachment(WeaponIndex, SlotType, AttachmentConfig.AttachmentID);
	}
	
	//any slots not explicitly configured, fall back to a default attachment
	for (int32 i = 0; i < WeaponToApplyTo.Num(); i++)
	{
		FInfantryWeaponState& IWS = *WeaponToApplyTo[i];
		for (EAttachmentSlot AttachmentSlot : TEnumRange<EAttachmentSlot>())
		{
			if (IWS.WeaponAttachmentStates.Find(AttachmentSlot)) { continue; }

			const FAvailableAttachments* SlotData = StaticWeaponDataCache[WeaponIndex]->GunAttachmentData.AvailableAttachmentSlots.Find(AttachmentSlot);
			if (!SlotData) { continue; }
			if (SlotData->Attachments.Num() == 0)	{ continue;}
			FName DefaultAttachmentID = SlotData->Attachments[0];
			if (DefaultAttachmentID == NAME_None) { continue; } // slot exists but has no attachments configured at all or no attachment is an option
		
			ApplyAttachment(WeaponIndex, AttachmentSlot, DefaultAttachmentID);
		}
	}

}

void ULoadoutManager::UpdateWeaponMesh(FName WeaponID, TWeakObjectPtr<USkeletalMeshComponent>& WeaponMeshComp)
{
	const FInfantryWeaponData& WeaponData = *UBS2FunctionLibrary::GetDataSubsystem(this)->GetInfantryWeaponDataRow(WeaponID);
	TWeakObjectPtr<USkeletalMesh> WeaponMesh = WeaponData.WeaponClassificationData.WeaponMesh.LoadSynchronous();
	WeaponMeshComp->SetSkeletalMesh(WeaponMesh.Get());
}

void ULoadoutManager::UpdateGadgetMesh(FName GadgetID, TWeakObjectPtr<USkeletalMeshComponent>& GadgetMeshComp)
{
	//held gadget mesh
	const FGadgetData& GadgetData = *UBS2FunctionLibrary::GetDataSubsystem(this)->GetGadgetDataRow(GadgetID);
	TWeakObjectPtr<USkeletalMesh> GadgetMesh = GadgetData.HeldGadgetMesh.LoadSynchronous();
	GadgetMeshComp->SetSkeletalMesh(GadgetMesh.Get());
}

void ULoadoutManager::UpdateWeaponData(int32 WeaponIndex, FName WeaponID, FInfantryWeaponState WeaponState)
{
	Loadout.WeaponSystem.BaseWeaponState.Weapons[WeaponIndex].WeaponID = WeaponID;
	StaticWeaponDataCache[WeaponIndex] = UBS2FunctionLibrary::GetDataSubsystem(this)->GetInfantryWeaponDataRow(WeaponID);

	//add a bool or an int if it should fp, tp or both
	Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[WeaponIndex] = WeaponState;
}

void ULoadoutManager::UpdateScopeCamera(EAttachmentSlot ScopeSlot)
{
	//called on equip weapon
	USceneComponent* AttachComponent = nullptr;
	switch (ScopeSlot)
	{
		case EAttachmentSlot::ScopeAccessory:
		//case EAttachmentSlot::Scope:
			AttachComponent = GetCurrentAttachmentInSlot(ScopeSlot).SpawnedAttachment.Get();
			break;
		default:
			AttachComponent = Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[GetCurrentWeaponIndex()].WeaponMesh.Get();
	}
	Loadout.WeaponSystem.ScopeCamera->AttachToComponent(AttachComponent, FAttachmentTransformRules(EAttachmentRule::SnapToTarget, EAttachmentRule::SnapToTarget, EAttachmentRule::SnapToTarget, true), FName("PIP"));

	if (Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[GetCurrentWeaponIndex()].WeaponAttachmentStates.Find(ScopeSlot))
	{
		FWeaponAttachmentState& WeaponAttachmentState = *Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[GetCurrentWeaponIndex()].WeaponAttachmentStates.Find(ScopeSlot);
		if (!WeaponAttachmentState.SpawnedAttachment.IsValid() || !WeaponAttachmentState.SpawnedAttachment->GetStaticMesh())	{ return; }
		if (WeaponAttachmentState.BaseAttachmentState.AttachmentID == NAME_None)	{return;}
		int32 PIPMatIndex = UBS2FunctionLibrary::GetDataSubsystem(this)->GetWeaponAttachmentDataRow(WeaponAttachmentState.BaseAttachmentState.AttachmentID)->WeaponSightData.PIPMaterialIndex;
		if (PIPMatIndex < 0) { return; }
		if (!WeaponAttachmentState.SpawnedAttachment.IsValid())	{ return;}
		UMaterialInstanceDynamic* MID = WeaponAttachmentState.SpawnedAttachment->CreateDynamicMaterialInstance(PIPMatIndex, WeaponAttachmentState.SpawnedAttachment->GetMaterial(PIPMatIndex));
		if (!MID) { return; }
		WeaponAttachmentState.SpawnedAttachment->SetMaterial(PIPMatIndex, MID);
		check (Loadout.WeaponSystem.ScopeCamera.Get());
		MID->SetTextureParameterValue(FName("RenderTarget"), Loadout.WeaponSystem.ScopeCamera->TextureTarget);
	}
}

void ULoadoutManager::UpdateAttachment(FWeaponAttachmentState& RuntimeSlotState, FName AttachmentID, FName WeaponID, EAttachmentSlot AttachmentSlot, bool isFP)
{
	//visual only function?
	const FWeaponAttachmentData& AttachmentData = *UBS2FunctionLibrary::GetDataSubsystem(this)->GetWeaponAttachmentDataRow(AttachmentID);
	
	if (!AttachmentData.AttachmentClassification.AttachmentMesh.IsNull())
	{
		//update attachment mesh
		TWeakObjectPtr<UStaticMesh> AttachmentMesh = AttachmentData.AttachmentClassification.AttachmentMesh.LoadSynchronous();
		//const FVector& AttachmentOffset = GetAttachmentDefaultOffset(WeaponID, AttachmentSlot, AttachmentID);
		RuntimeSlotState.SpawnedAttachment->SetStaticMesh(AttachmentMesh.Get());
		//RuntimeSlotState.SpawnedAttachment->SetRelativeLocation(AttachmentOffset);

		if (isFP)
		{
			RuntimeSlotState.SpawnedAttachment->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
			RuntimeSlotState.SpawnedAttachment->SetOnlyOwnerSee(true);
		}
		else
		{
			RuntimeSlotState.SpawnedAttachment->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;
			RuntimeSlotState.SpawnedAttachment->SetOwnerNoSee(true);
		}
	}
	
	switch (AttachmentSlot)
	{
		case EAttachmentSlot::Magazine:
			if (AttachmentData.MagazineData.SocketOverride != NAME_None)
			{
				USceneComponent* WeaponAttachedTo = RuntimeSlotState.SpawnedAttachment->GetAttachParent();
				RuntimeSlotState.SpawnedAttachment->AttachToComponent(WeaponAttachedTo, FAttachmentTransformRules::SnapToTargetIncludingScale, AttachmentData.MagazineData.SocketOverride);
			}
			break;
	}
	
	RuntimeSlotState.BaseAttachmentState.AttachmentID = AttachmentID;
}

#pragma region Collision&Visibility

#pragma region Collision

void ULoadoutManager::UpdateWeaponCollision(ECollisionChannel CollisionChannel, ECollisionResponse CollisionResponse, int32 WeaponIndex)
{
	Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[WeaponIndex].WeaponMesh->SetCollisionResponseToChannel(CollisionChannel, CollisionResponse);
	Loadout.WeaponSystem.InfantryWeaponState.WeaponState_TP[WeaponIndex].WeaponMesh->SetCollisionResponseToChannel(CollisionChannel, CollisionResponse);

	UpdateAttachmentCollision(CollisionChannel, CollisionResponse, true, WeaponIndex);
	UpdateAttachmentCollision(CollisionChannel, CollisionResponse, false, WeaponIndex);
}

void ULoadoutManager::UpdateAttachmentCollision(ECollisionChannel CollisionChannel, ECollisionResponse CollisionResponse, bool isFP, int32 WeaponIndex)
{
	FInfantryWeaponState& WeaponState = isFP ? Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[WeaponIndex] : Loadout.WeaponSystem.InfantryWeaponState.WeaponState_TP[WeaponIndex];
	for (auto& Attachment : WeaponState.WeaponAttachmentStates)
	{
		Attachment.Value.SpawnedAttachment.Get()->SetCollisionResponseToChannel(CollisionChannel, CollisionResponse);
		
		if (Attachment.Key == EAttachmentSlot::Magazine)
		{
			for (FAmmoVisualElement_Runtime& Element : WeaponState.AmmoVisuals)
			{
				for (TWeakObjectPtr<UStaticMeshComponent> Instance : Element.Instances)
				{
					Instance.Get()->SetCollisionResponseToChannel(CollisionChannel, CollisionResponse);
				}
			}
		}
	}
}

void ULoadoutManager::UpdateGadgetCollision(ECollisionChannel CollisionChannel, ECollisionResponse CollisionResponse, int32 GadgetIndex)
{
	Loadout.Gadgets[GadgetIndex].HeldMesh_FP.Get()->SetCollisionResponseToChannel(CollisionChannel, CollisionResponse);
}

#pragma endregion 

#pragma region Visibility

void ULoadoutManager::UpdateWeaponVisibility(FInfantryWeaponState& InfantryWeaponState, bool Hide)
{
	//FInfantryWeaponState& Weapon = Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[WeaponIndex];
	InfantryWeaponState.WeaponMesh->SetHiddenInGame(Hide);
	for (auto& AttachmentSlot : InfantryWeaponState.WeaponAttachmentStates)
	{
		if (!AttachmentSlot.Value.SpawnedAttachment.Get()) { continue;}
		AttachmentSlot.Value.SpawnedAttachment->SetHiddenInGame(Hide);
		if (AttachmentSlot.Key == EAttachmentSlot::Magazine)
		{
			for (FAmmoVisualElement_Runtime& Element : InfantryWeaponState.AmmoVisuals)
			{
				for (TWeakObjectPtr<UStaticMeshComponent> Instance : Element.Instances)
				{
					Instance.Get()->SetHiddenInGame(Hide);
				}
			}
		}
	}
}

void ULoadoutManager::UpdateWeaponSlotVisibility(int32 WeaponIndex, bool Hide)
{
	UpdateWeaponVisibility(Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[WeaponIndex], Hide);
	UpdateWeaponVisibility(Loadout.WeaponSystem.InfantryWeaponState.WeaponState_TP[WeaponIndex], Hide);
}

void ULoadoutManager::UpdateWeaponLoadoutVisibility(bool Hide)
{
	TArray<FInfantryWeaponState> WeaponStates;
	for (int32 F = 0; F < Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP.Num(); ++F)
	{
		WeaponStates.Add(Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[F]);
	}
	for (int32 T = 0; T < Loadout.WeaponSystem.InfantryWeaponState.WeaponState_TP.Num(); ++T)
	{
		WeaponStates.Add(Loadout.WeaponSystem.InfantryWeaponState.WeaponState_TP[T]);
	}
	
	for (int32 i = 0; i < WeaponStates.Num(); ++i)
	{
		UpdateWeaponVisibility(WeaponStates[i], Hide);
	}
}

void ULoadoutManager::UpdateGadgetVisibility(int32 GadgetIndex, bool Hide)
{
	Loadout.Gadgets[GadgetIndex].HeldMesh_FP->SetHiddenInGame(Hide);
}

void ULoadoutManager::UpdateCurrentItemVisibility(bool Hide)
{
	if (const int32 WeaponIndex = GetCurrentWeaponIndex(); WeaponIndex != INDEX_NONE)
	{
		UpdateWeaponSlotVisibility(WeaponIndex, Hide);
	}
	else if (const int32 GadgetIndex = GetCurrentGadgetIndex(); GadgetIndex != INDEX_NONE)
	{
		UpdateGadgetVisibility(GadgetIndex, Hide);
	}
}

#pragma endregion

#pragma endregion

void ULoadoutManager::ApplyWeaponStateModifiers(const TMap<EWeaponStateType, FWeaponStatModifierData>& Modifiers)
{
	for (const auto& Pair : Modifiers)
	{
		for (int32 i = 0; i < Loadout.WeaponSystem.BaseWeaponState.Weapons.Num(); i++)
		{
			FWeaponState& Weapon = Loadout.WeaponSystem.BaseWeaponState.Weapons[i];
			const FWeaponStats_Runtime& Stats = Loadout.WeaponSystem.InfantryWeaponState.CurrentWeaponStats[i];
			
			float ModifierValue = 0;
			
			switch (Pair.Value.Modifier.EffectValueMode)
			{
				case EEffectValueMode::FlatValue:
					ModifierValue = Pair.Value.Modifier.ModifierValue;
					break;
				case EEffectValueMode::MultipleOfStat:
					ModifierValue = ReadWeaponStatValue(Stats, Pair.Value.ReferenceStat);
					break;
			}

			switch (Pair.Key)
			{
				case EWeaponStateType::CurrentAmmoInMag:
				{
					if (Weapon.CurrentAmmoinMag == Stats.MagSize)	{ continue; }
					UBS2FunctionLibrary::UpdateCurrentAmmoInMag(Weapon, ModifierValue, Stats.MagSize);
					int32 AudioIndex = FMath::RandRange(0, UBS2FunctionLibrary::GetDataSubsystem(this)->GetWeaponDefaults()->WeaponDefaults.ResupplyWeaponAmmoSFX.Num() - 1);
					UGameplayStatics::PlaySound2D(this, UBS2FunctionLibrary::GetDataSubsystem(this)->GetWeaponDefaults()->WeaponDefaults.ResupplyWeaponAmmoSFX[AudioIndex].LoadSynchronous());
					break;
				}
				case EWeaponStateType::CurrentReserveAmmo:
				{
					if (Weapon.CurrentReserveAmmo == Stats.MaxReserveAmmo)	{ continue; }
					UBS2FunctionLibrary::UpdateCurrentReserveAmmo(Weapon, ModifierValue, Stats.MaxReserveAmmo);
					int32 AudioIndex = FMath::RandRange(0, UBS2FunctionLibrary::GetDataSubsystem(this)->GetWeaponDefaults()->WeaponDefaults.ResupplyWeaponAmmoSFX.Num() - 1);
					UGameplayStatics::PlaySound2D(this, UBS2FunctionLibrary::GetDataSubsystem(this)->GetWeaponDefaults()->WeaponDefaults.ResupplyWeaponAmmoSFX[AudioIndex].LoadSynchronous());
					break;
				}
			}
		}
	}
	if (GetOwnerCharacter()->IsLocalHuman() && HasCurrentWeapon())		//ammo HUD only shows a held weapon (resupply can happen while holding a gadget)
	{
		FWeaponState& CurrentWeapon = *GetCurrentWeaponBaseState();
		UBS2FunctionLibrary::GetHUDSubsystem(this)->UpdateStatusHUD_CAMCount(CurrentWeapon.CurrentAmmoinMag);
		UBS2FunctionLibrary::GetHUDSubsystem(this)->UpdateStatusHUD_CRACount(CurrentWeapon.CurrentReserveAmmo);
	}
}

#pragma region Aiming

void ULoadoutManager::StartAim()
{
	if (!isInitialized) { return; }		//loadout assets still loading (see Init_Loadout)
	if (!GetIsCurrentSlotActuallyWeapon())	{ return; }
	if (!CombatState.canAim)
	{
		if (CombatState.isAiming)
		{
			StopAim();
		}
		return;
	}
	const FInfantryWeaponAimData& AimData = GetCurrentWeaponStaticData()->InfantryWeaponAimData;
	CombatState.canAim = AimData.canAim;
	
	if (AimData.HideArms)
	{
		TWeakObjectPtr<ACharacter_Base> Character = Cast<ACharacter_Base>(GetOwner());
		USkeletalMeshComponent* FPArms = Character->FPArms;
		FPArms->SetVisibility(false);
		FString SocketString = FString::Printf(TEXT("Socket_%s_1"), *GetCurrentWeaponBaseState()->WeaponID.ToString());
		FName AttachSocketName = FName(*SocketString);
		if (FPArms->DoesSocketExist(AttachSocketName))
		{
			GetCurrentInfantryWeaponState_FP().WeaponMesh->AttachToComponent(Character->FPArms, FAttachmentTransformRules(EAttachmentRule::SnapToTarget, EAttachmentRule::SnapToTarget, EAttachmentRule::SnapToTarget, true), AttachSocketName);
		}
	}
	HandleScopeHUD(true);
	CombatState.isAiming = true;
}

void ULoadoutManager::StopAim()
{
	if (!HasCurrentWeapon()) { return; }		//input release can arrive while a gadget is held
	HandleScopeHUD(false);
	const FInfantryWeaponAimData& AimData = GetCurrentWeaponStaticData()->InfantryWeaponAimData;

	if (!AimData.canAim) { return; }
	if (!CombatState.isAiming) { return; }
	if (AimData.HideArms)
	{
		TWeakObjectPtr<ACharacter_Base> Character = GetOwnerCharacter();
		USkeletalMeshComponent* FPArms = Character->FPArms;
		FPArms->SetVisibility(true);
		FString SocketString = FString::Printf(TEXT("Socket_%s"), *GetCurrentWeaponBaseState()->WeaponID.ToString());
		FName AttachSocketName = FName(*SocketString);
		GetCurrentInfantryWeaponState_FP().WeaponMesh->AttachToComponent(Character->FPArms, FAttachmentTransformRules(EAttachmentRule::SnapToTarget, EAttachmentRule::SnapToTarget, EAttachmentRule::SnapToTarget, true), AttachSocketName);
	}

	CombatState.isAiming = false;
}

void ULoadoutManager::HandleScopeHUD(bool TurnOn)
{
	if (!GetOwnerCharacter()->IsLocalHuman())	{ return; }
	if (!TurnOn)
	{
		if (UBS2FunctionLibrary::GetHUDSubsystem(this)->ScopeWidget.Get())
		{
			UBS2FunctionLibrary::GetHUDSubsystem(this)->ScopeWidget->RemoveFromParent();
			UBS2FunctionLibrary::GetHUDSubsystem(this)->ScopeWidget = nullptr;
		}
		return;
	}

	if (GetCurrentAttachmentInSlot(EAttachmentSlot::Scope).BaseAttachmentState.AttachmentID != NAME_None && GetOwnerCharacter()->IsLocalHuman())
	{
		FName& ScopeID = GetCurrentAttachmentInSlot(EAttachmentSlot::Scope).BaseAttachmentState.AttachmentID;
		TSubclassOf<UUserWidget> ScopeHUD = UBS2FunctionLibrary::GetDataSubsystem(this)->GetWeaponAttachmentDataRow(ScopeID)->WeaponSightData.ScopeHUD;
		if (!ScopeHUD) { return; }
		UBS2FunctionLibrary::GetHUDSubsystem(this)->SpawnScopeHUD(ScopeHUD);
	}
}

# pragma endregion 

void ULoadoutManager::WeaponRangefinder()
{
	if (!HasCurrentWeapon()) { return; }		//timer can still fire on the frame we switch to a gadget
	FHitResult OutHit = Loadout.WeaponSystem.BaseWeaponState.EquippedWeaponState.RaycastData.RangefinderData;
	FTransform CamTransform = GetOwnerCharacter()->FPCamera->GetComponentTransform();
	bool LockOn = GetCurrentWeaponStaticData()->WeaponFunctionalityData.BaseWeaponFunctionality.HomingFunctionality.HomingCapability != EHomingCapability::NoHoming;
	if (LockOn)
	{
		HandleHoming(CamTransform);
	}
	else
	{
		UBS2FunctionLibrary::PerformLineTrace(this, CamTransform, OutHit, { GetOwner() }, false);
		Loadout.WeaponSystem.BaseWeaponState.EquippedWeaponState.RaycastData.RangefinderData = OutHit;
	}

	TWeakObjectPtr<USkeletalMeshComponent>& WeaponMesh = Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[GetCurrentWeaponIndex()].WeaponMesh;
	Loadout.WeaponSystem.BaseWeaponState.EquippedWeaponState.RaycastData.MuzzleAimDirections[0] = UBS2FunctionLibrary::GetAimDirectionFromMuzzle(OutHit, FName("Muzzle"), WeaponMesh);
}

#pragma region Homing/LockOn

void ULoadoutManager::HandleHoming(FTransform TraceTransform)
{
	FHitResult& RangefinderHitResult = Loadout.WeaponSystem.BaseWeaponState.EquippedWeaponState.RaycastData.RangefinderData;
	const FWeaponHomingData& StaticHomingData = GetCurrentWeaponStaticData()->WeaponFunctionalityData.BaseWeaponFunctionality.HomingFunctionality;
	
	TArray<FHitResult> OutHits;

	bool bHit = UBS2FunctionLibrary::PerformWeaponSphereTrace(this, TraceTransform, OutHits, {GetOwner()}, GetCurrentWeaponStaticData()->WeaponFunctionalityData.BaseWeaponFunctionality.HomingFunctionality.LockOnRadius, true);
	RangefinderHitResult = OutHits.IsEmpty() ? FHitResult() : OutHits[0];
	
	switch (StaticHomingData.HomingCapability)
	{
		case EHomingCapability::RequireLockOn:
		case EHomingCapability::CanLockOn:
		{
			//HandleLockOn
			FWeaponState& WeaponState = *GetCurrentWeaponBaseState();
			UAudioComponent* WAC = Loadout.WeaponSystem.WeaponAudioComponent.Get();
			const bool bUpdateHUD = GetOwnerCharacter()->IsLocalHuman();
			const int32 WeaponIndex = GetCurrentWeaponIndex();

			FHitResult LockOnHit;
			if (CombatState.isAiming && UBS2FunctionLibrary::GetLockOnTrace(OutHits, LockOnHit, StaticHomingData))
			{
				UBS2FunctionLibrary::PromoteLockOnStatus(this, WeaponState, StaticHomingData, LockOnHit, WAC, bUpdateHUD, MakeLockOnTimerDelegate(WeaponIndex, true));
			}
			else
			{
				UBS2FunctionLibrary::DemoteLockOnStatus(this, WeaponState.LockOnState, WAC, bUpdateHUD, MakeLockOnTimerDelegate(WeaponIndex, false));
			}
			break;
		}
		case EHomingCapability::WireGuided1:
		case EHomingCapability::WireGuided2:
			UBS2FunctionLibrary::HandleInFlightManuallyGuidedMunitions(*GetCurrentWeaponBaseState(), RangefinderHitResult);
			break;
	}
}

FTimerDelegate ULoadoutManager::MakeLockOnTimerDelegate(int32 WeaponIndex, bool bAcquired)
{
	return FTimerDelegate::CreateWeakLambda(this, [this, WeaponIndex, bAcquired]()
	{
		if (!Loadout.WeaponSystem.BaseWeaponState.Weapons.IsValidIndex(WeaponIndex) || !StaticWeaponDataCache.IsValidIndex(WeaponIndex)) { return; }

		FWeaponState& Weapon = Loadout.WeaponSystem.BaseWeaponState.Weapons[WeaponIndex];
		const EHomingCapability Capability = StaticWeaponDataCache[WeaponIndex]->WeaponFunctionalityData.BaseWeaponFunctionality.HomingFunctionality.HomingCapability;
		const bool bHUD = GetOwnerCharacter()->IsLocalHuman();
		UAudioComponent* WAC = Loadout.WeaponSystem.WeaponAudioComponent.Get();

		if (bAcquired)
		{
			UBS2FunctionLibrary::LockOn(this, Weapon, bHUD, Capability, WAC);
		}
		else
		{
			UBS2FunctionLibrary::CancelLockOn(this, Weapon, bHUD, Capability, WAC);
		}
	});
}

#pragma endregion

#pragma region WeaponFire

void ULoadoutManager::HandleStartFire()
{
	if (!isInitialized) { return; }		//loadout assets still loading (see Init_Loadout)
	if (!GetIsCurrentSlotActuallyWeapon()) { return; }
	FWeaponState& CurrentWeapon = *GetCurrentWeaponBaseState();

 	if (!CurrentWeapon.canFire)
	{
		if (CurrentWeapon.CurrentAmmoinMag <= 0 && !CombatState.isAttemptingToFire)
		{
			CombatState.isAttemptingToFire = true;
			DryFire();
		}
		return;
	}
	
  	switch (CurrentWeapon.CurrentFireMode)
	{
		case EFireMode::Single:
			StartSingleFire();
			break;
		case EFireMode::Burst:
  			if (CombatState.isAttemptingToFire)		{ return; }
  			CombatState.isAttemptingToFire = true;
  			if (GetWorld()->GetTimerManager().IsTimerActive(CurrentWeapon.TimerHandle_AutoFire))
  			{
  				return; // either autofiring OR still on cooldown from the last shot
  			}
  		
  			StartFire();
  			StartAutoFire();
			break;
		case EFireMode::Auto:
  			if (!GetWorld()->GetTimerManager().IsTimerActive(CurrentWeapon.TimerHandle_AutoFire))
  			{
  				CombatState.isAttemptingToFire = true;
  				StartFire();
				StartAutoFire();
  			}
			break;
	}
}

void ULoadoutManager::StartFire()
{
	//fires exactly once
	//assumes canfire is true
	UBS2FunctionLibrary::HandleStartWAC(Loadout.WeaponSystem.WeaponAudioComponent, *GetCurrentWeaponBaseState());
	Loadout.WeaponSystem.WeaponAudioComponent.Get()->SetTriggerParameter(FName("Event_StartFire"));
	GetCurrentWeaponBaseState()->isFiring = true;
	
	if (GetOwnerCharacter()->CharacterState.CharacterMovementState.CurrentMovementMode == ECharacterMovementMode::Sprinting)
	{
		GetOwnerCharacter()->UpdateMovementMode(ECharacterMovementMode::Walking);
	}
	GetOwnerCharacter()->CharacterState.CharacterMovementState.canSprint = false;
	
	FireWeapon();
}

void ULoadoutManager::StartSingleFire()
{
	FWeaponState& CurrentWeapon = *GetCurrentWeaponBaseState();
	const float TriggerDelay = GetCurrentWeaponStaticData()->WeaponFunctionalityData.BaseWeaponFunctionality.WeaponFireModeData.TriggerDelay;
	
	if (CombatState.isAttemptingToFire)		{ return; }
	if (GetWorld()->GetTimerManager().IsTimerActive(CurrentWeapon.TimerHandle_AutoFire))
	{
		return; // still on cooldown from the last shot
	}
  		
	CombatState.isAttemptingToFire = true;
  		
	StartFire();
  			
	if (TriggerDelay > 0.f)
	{
		GetWorld()->GetTimerManager().SetTimer(CurrentWeapon.TimerHandle_AutoFire, TriggerDelay, false);
	}
}

void ULoadoutManager::StartAutoFire()
{
	FWeaponState& CurrentWeapon = *GetCurrentWeaponBaseState();

	if (CurrentWeapon.canFire)	//if here so if the first fire changed this state
	{
		float FireRate = UBS2FunctionLibrary::GetFireRate(GetCurrentWeaponStaticData()->WeaponFirePerformanceData.RateOfFire);

		// Create a Weak Lambda
		FTimerDelegate FireDelegate;
		FireDelegate.BindWeakLambda(this, [this]()
		{
			// This code ONLY runs if 'this' is still a valid, non-null pointer
			this->FireWeapon();
		});

		GetWorld()->GetTimerManager().SetTimer(CurrentWeapon.TimerHandle_AutoFire, FireDelegate, FireRate, true);
	}
}

void ULoadoutManager::ShootSimProjectile()
{
	FVector MuzzleLocation = UBS2FunctionLibrary::GetMuzzleTransform(FName("Muzzle"), GetCurrentInfantryWeaponState_FP().WeaponMesh).GetLocation();
	
	const FInfantryWeaponData& StaticWeaponData = *GetCurrentWeaponStaticData();
	FWeaponState& WeaponState = *GetCurrentWeaponBaseState();
	FEquippedWeaponState& EWS = Loadout.WeaponSystem.BaseWeaponState.EquippedWeaponState;
	
	//const FMunitionDamageData& MunitionDamageData = UBS2FunctionLibrary::GetDataSubsystem(this)->GetProjectileDataRow(StaticWeaponData.WeaponFirePerformanceData.MunitionID)->MunitionDamageData;
	
	UBS2FunctionLibrary::CreateSimProjectile
	(
		StaticWeaponData.WeaponFirePerformanceData.MunitionID,
		nullptr,
		{GetOwner()},
		MuzzleLocation,
		StaticWeaponData.WeaponFirePerformanceData.MuzzleVelocity,
		StaticWeaponData.WeaponFirePerformanceData.GravityScale,
		EWS.RaycastData.MuzzleAimDirections[0],
		UBS2FunctionLibrary::GetProjectileSystem(this)
	);
}

void ULoadoutManager::HandleShootProjectileActor()
{
	const FInfantryWeaponData& StaticWeaponData = *GetCurrentWeaponStaticData();
	FLockOnState& LockOnState = GetCurrentWeaponBaseState()->LockOnState;
	FHitResult& HitResult = Loadout.WeaponSystem.BaseWeaponState.EquippedWeaponState.RaycastData.RangefinderData;
	TWeakObjectPtr<AProjectile_Base> FiredProjectile = nullptr;
	if (GetCurrentWeaponStaticData()->InfantryWeaponAmmoData.isProjectileMounted)
	{

	}
	else
	{
		FVector& AimDirection = Loadout.WeaponSystem.BaseWeaponState.EquippedWeaponState.RaycastData.MuzzleAimDirections[0];
		FTransform MuzzleTransform = UBS2FunctionLibrary::GetMuzzleTransform(FName("Muzzle"), GetCurrentInfantryWeaponState_FP().WeaponMesh);
		UBS2FunctionLibrary::ShootUnmountedMunitionActor(Cast<APawn>(GetOwner()), {GetOwner()}, AimDirection, MuzzleTransform, StaticWeaponData.WeaponFirePerformanceData.MunitionID, StaticWeaponData.WeaponFunctionalityData.BaseWeaponFunctionality.HomingFunctionality.HomingCapability, LockOnState, HitResult);
	}
}

#pragma region WeaponRecoil

void ULoadoutManager::TriggerControllerRecoil()
{
	CombatState.RecoilElapsedTime = 0.0f;
	
	FTimerDelegate RecoilDelgate;
	RecoilDelgate.BindWeakLambda(this, [this]()
	{
		UpdateControllerRecoil();
	});
	
	GetWorld()->GetTimerManager().SetTimer(CombatState.TimerHandle_Recoil, RecoilDelgate, 1.0f/60.0f, true);
}

void ULoadoutManager::UpdateControllerRecoil()
{
	const FInfantryWeaponData& StaticWeaponData = *GetCurrentWeaponStaticData();
	const FControllerRecoilData& RecoilData = StaticWeaponData.WeaponRecoilData.ControllerRecoilData;
	TObjectPtr<ACharacter_Base> Character = GetOwnerCharacter();
	
	float PitchValue = 0.f, YawValue = 0.f;
	
	if (RecoilData.PitchControllerRecoil)
	{
		PitchValue = RecoilData.PitchControllerRecoil->GetFloatValue(CombatState.RecoilElapsedTime);
	}
	if (RecoilData.YawControllerRecoil)
	{
		YawValue = RecoilData.YawControllerRecoil->GetFloatValue(CombatState.RecoilElapsedTime);
	}
	
	if (!CombatState.isAiming)
	{
		PitchValue *= RecoilData.HipfireControllerRecoilMultiplier;
		YawValue *= RecoilData.HipfireControllerRecoilMultiplier;
	}
	
	Character->AddControllerPitchInput(PitchValue);
	Character->AddControllerYawInput(YawValue);
	
	CombatState.RecoilElapsedTime += 1.0f/60.0f;	
	
	if (!RecoilData.PitchControllerRecoil)	{ return;}
	
	if (CombatState.RecoilElapsedTime >= RecoilData.PitchControllerRecoil->FloatCurve.GetLastKey().Time)
	{
		GetWorld()->GetTimerManager().ClearTimer(CombatState.TimerHandle_Recoil);
	}
}

#pragma endregion

void ULoadoutManager::CeaseFire()
{
	//just because fire is ceased, it SHOULD NOT be assumed that weapon cannot fire
	CombatState.isAttemptingToFire = false;
	if (!HasCurrentWeapon()) { return; }		//input release can arrive while a gadget is held
	FWeaponState& CurrentWeapon = *GetCurrentWeaponBaseState();
	
	Loadout.WeaponSystem.WeaponAudioComponent->SetTriggerParameter(FName("Event_StopFire"));
	GetOwnerCharacter()->CharacterState.CharacterMovementState.canSprint = true;
	
	CurrentWeapon.StopWeaponFire(this);
	
	/**
	if (CurrentWeapon.CurrentFireMode == EFireMode::Auto || CurrentWeapon.CurrentFireMode == EFireMode::Burst && GetWorld()->GetTimerManager().IsTimerActive(CurrentWeapon.TimerHandle_AutoFire))
	{
		GetWorld()->GetTimerManager().ClearTimer(CurrentWeapon.TimerHandle_AutoFire);
	}
	CurrentWeapon.isFiring = false;
	CurrentWeapon.CurrentBurstCount = 0;
	**/
}

void ULoadoutManager::DryFire()
{
	//play whatever dryfire sound and animation
	FWeaponState& CurrentWeapon = *GetCurrentWeaponBaseState();

	if (CurrentWeapon.canFire)
	{
		CurrentWeapon.canFire = false;
	}
	
	Loadout.WeaponSystem.WeaponAudioComponent->SetTriggerParameter(FName("Event_DryFire"));
}

void ULoadoutManager::FireWeapon()
{
	const FInfantryWeaponData* StaticWeaponData = GetCurrentWeaponStaticData();
	FWeaponState& CurrentWeapon = *GetCurrentWeaponBaseState();	
	FInfantryWeaponState& IWS_FP = GetCurrentInfantryWeaponState_FP();

	switch(StaticWeaponData->WeaponFirePerformanceData.WeaponFireType)
	{
		case EWeaponFireType::Munition:
		{
			EMunitionType MunitionType = UBS2FunctionLibrary::GetDataSubsystem(this)->GetMunitionDataRow(StaticWeaponData->WeaponFirePerformanceData.MunitionID)->MunitionType;
			switch (MunitionType)
			{
				case EMunitionType::SimProjectile:
					ShootSimProjectile();
					break;
				case EMunitionType::ActorProjectile:
					HandleShootProjectileActor();
					break;
			}
			break;
		}
		case EWeaponFireType::VFX:
			break;
		case EWeaponFireType::Hitscan:
			break;
	}
	
	//RECOIL
	TriggerControllerRecoil();
	IAnims::Execute_IKRecoil(GetOwnerCharacter()->FPArms->GetAnimInstance(), StaticWeaponData->WeaponRecoilData.IKProceduralRecoilData);
	
	//TRIGGER EFFECTS
	//preloaded by Init_Loadout: .Get() only finds them in memory
	if (UNiagaraSystem* MuzzleSmoke = StaticWeaponData->WeaponVFXData.MuzzleSmokeParticle.Get())
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetOwner(), MuzzleSmoke, IWS_FP.WeaponMesh->GetSocketLocation(FName("Muzzle")), IWS_FP.WeaponMesh->GetSocketRotation(FName("Muzzle")), FVector::ZeroVector, true, true, ENCPoolMethod::None, true);
	}
	if (UNiagaraSystem* MuzzleFlashFX = StaticWeaponData->WeaponVFXData.MuzzleFlashFX.Get())
	{
		UNiagaraComponent* MuzzleFlash = UNiagaraFunctionLibrary::SpawnSystemAttached(MuzzleFlashFX, IWS_FP.WeaponMesh.Get(), FName("Muzzle"), FVector::ZeroVector, IWS_FP.WeaponMesh->GetSocketRotation(FName("Muzzle")), EAttachLocation::KeepRelativeOffset, false, true, ENCPoolMethod::None, true);
		MuzzleFlash->SetNiagaraVariableBool("User.Trigger", true);
	}
	if (UAnimSequence* WeaponFireAnim = StaticWeaponData->InfantryWeaponAnimData.WeaponAnimData.WeaponFire.Get())
	{
		IWS_FP.WeaponMesh->PlayAnimation(WeaponFireAnim, false);
	}
	//weapon fire anim
	//weapon slide anim (third person)
	//weapon fire audio
	//spawn casing
	
	if (CurrentWeapon.CurrentFireMode == EFireMode::Burst)
	{
		//HandleBurstFire
		CurrentWeapon.CurrentBurstCount++;
		if (CurrentWeapon.HitBurstLimit(StaticWeaponData->WeaponFunctionalityData.BaseWeaponFunctionality.WeaponFireModeData.BurstSize))
		{
			CeaseFire();
			const float& TriggerDelay = StaticWeaponData->WeaponFunctionalityData.BaseWeaponFunctionality.WeaponFireModeData.TriggerDelay;
			if (TriggerDelay > 0.f)
			{
				GetWorld()->GetTimerManager().SetTimer(CurrentWeapon.TimerHandle_AutoFire, TriggerDelay, false);
			}
		}
	}
	
	HandleAmmoDepletion();
}

void ULoadoutManager::HandleAmmoDepletion()
{
	const FInfantryWeaponData* StaticWeaponData = GetCurrentWeaponStaticData();
	FWeaponState& CurrentWeapon = *GetCurrentWeaponBaseState();	
	
	switch (StaticWeaponData->InfantryWeaponAmmoData.BaseAmmoData.AmmoDepletionMethod)
	{
		case EAmmoDepletionMethod::Default:
			UBS2FunctionLibrary::UpdateCurrentAmmoInMag(CurrentWeapon, -1, CurrentWeapon.CurrentAmmoinMag);
			if (GetOwnerCharacter()->IsLocalHuman())
			{
				UBS2FunctionLibrary::GetHUDSubsystem(this)->UpdateStatusHUD_CAMCount(CurrentWeapon.CurrentAmmoinMag);
			}
			if (CurrentWeapon.CurrentAmmoinMag <= 0)
			{
				CeaseFire();
				DryFire();
			}
			break;
		case EAmmoDepletionMethod::Heat:
			break;
		case EAmmoDepletionMethod::None:
			break;
	}
}

#pragma endregion

#pragma region WeaponReload

void ULoadoutManager::ReloadWeapon()
{
	if (!isInitialized) { return; }		//loadout assets still loading (see Init_Loadout)
	if (!GetIsCurrentSlotActuallyWeapon()) { return; }
	int32 WeaponIndex = GetCurrentWeaponIndex();
	FWeaponState& CurrentWeapon = *GetCurrentWeaponBaseState();
	const FInfantryWeaponData* StaticWeaponData = GetCurrentWeaponStaticData();
	FInfantryWeaponState& InfantryWeaponState_FP = Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[WeaponIndex];
	ReloadEndedDelegate.BindWeakLambda(this, [this, WeaponIndex](UAnimMontage* Montage, bool bInterrupted)
	{
		OnReloadFinished(Montage, bInterrupted, WeaponIndex);
	});
	
	if (!UBS2FunctionLibrary::GetIfWeaponCanReload(CurrentWeapon, StaticWeaponData->InfantryWeaponAmmoData.bCanRoundBeChambered, GetCurrentWeaponStats().MagSize))		{ return; }
	if (!StaticWeaponData->WeaponFunctionalityData.canADSReload)
	{
		CombatState.canAim = false;
		if (CombatState.isAiming)
		{
			StopAim();		
		}
	}

	CurrentWeapon.isReloading = true;
	if (CurrentWeapon.isFiring)
	{
		CeaseFire();
	}
	CurrentWeapon.canFire = false;
	
	bool bEmptyMag = CurrentWeapon.CurrentAmmoinMag <= 0;

	/**
	if (!StaticWeaponData->InfantryWeaponAmmoData.ProjectileBoneToHide.IsNone())
	{
		InfantryWeaponState_FP.WeaponMesh->UnHideBoneByName(StaticWeaponData->InfantryWeaponAmmoData.ProjectileBoneToHide);
	}
	**/

	TWeakObjectPtr<ACharacter_Base> Character = GetOwnerCharacter();
	USkeletalMeshComponent* FPArms = Character->FPArms;
	TWeakObjectPtr<UAnimInstance> FPArmsAnimInstance = FPArms->GetAnimInstance();
	float& ReloadSpeed = GetCurrentWeaponStats().ReloadSpeed;
	
	//pick character and weapon reload animation data based on mag attachments
	FWeaponAnimData_ArmsReload ReloadAnimData_FP = GetWeaponReloadData_FP(WeaponIndex);
	FWeaponAnimData_Reload ReloadAnimData_Weapon = GetWeaponReloadData(WeaponIndex);

	TSoftObjectPtr<UAnimMontage>& FPReloadMontage = bEmptyMag ? ReloadAnimData_FP.ReloadEmptyWeaponMontage : ReloadAnimData_FP.ReloadWeaponMontage;
	TSoftObjectPtr<UAnimSequence>& WeaponReloadAnim = bEmptyMag ? ReloadAnimData_Weapon.WeaponReloadEmpty : ReloadAnimData_Weapon.WeaponReload;
	//both preloaded by Init_Loadout (weapon reload anims + magazine overrides), .Get() below just finds them

	//InfantryWeaponState_FP.WeaponMesh->PlayAnimation(WeaponReloadAnim.Get(), false);
	if (WeaponReloadAnim.Get())
	{
		UBS2FunctionLibrary::PlayAnimSequenceAtDesiredDuration(InfantryWeaponState_FP.WeaponMesh.Get(), WeaponReloadAnim.Get(), ReloadSpeed, false);
	}
	
	/**
	if (StaticWeaponData->WeaponFunctionalityData.canADSReload && CombatState.isAiming)
	{
		OnReloadFinished(nullptr, false, WeaponIndex);
		return;
	}
	**/
	
	//FPArmsAnimInstance->Montage_Play(FPReloadMontage.Get(), 1.0f);
	UBS2FunctionLibrary::PlayAnimMontageAtDesiredDuration(FPArmsAnimInstance.Get(), FPReloadMontage.Get(), ReloadSpeed);
	FPArmsAnimInstance->Montage_SetEndDelegate(ReloadEndedDelegate, FPReloadMontage.Get());
}

void ULoadoutManager::OnReloadFinished(UAnimMontage* Montage, bool bInterrupted, int32 WeaponIndex)
{
	UE_LOG(LogTemp, Warning, TEXT("[WLC::OnReloadFinished"));
	FWeaponStats_Runtime& CurrentWeaponStats = Loadout.WeaponSystem.InfantryWeaponState.CurrentWeaponStats[WeaponIndex];
	FWeaponState& CurrentWeapon = Loadout.WeaponSystem.BaseWeaponState.Weapons[WeaponIndex];
	const FInfantryWeaponData* StaticWeaponData = StaticWeaponDataCache[WeaponIndex];
	FInfantryWeaponState& InfantryWeaponState_FP = Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[WeaponIndex];

	TWeakObjectPtr<ACharacter_Base> Character = GetOwnerCharacter();
	USkeletalMeshComponent* FPArms = Character->FPArms;
	
	/**
	FString ReloadSocketString = FString::Printf(TEXT("Socket_%s_R"), *GetCurrentWeaponRuntime()->WeaponID.ToString());
	FString SocketString = FString::Printf(TEXT("Socket_%s"), *GetCurrentWeaponRuntime()->WeaponID.ToString());
	FName ReloadAttachSocketName = FName(*ReloadSocketString);
	FName AttachSocketName = FName(*SocketString);
	if (FPArms->DoesSocketExist(ReloadAttachSocketName))			//assumes attached to ReloadSocket
	{
		InfantryWeaponState_FP.WeaponMesh->AttachToComponent(Character->FPArms, FAttachmentTransformRules(EAttachmentRule::SnapToTarget, EAttachmentRule::SnapToTarget, EAttachmentRule::SnapToTarget, true), AttachSocketName);
	}
	if (!StaticWeaponData->InfantryWeaponAmmoData.ProjectileBoneToHide.IsNone())
	{
		InfantryWeaponState_FP.WeaponMesh->HideBoneByName(StaticWeaponData->InfantryWeaponAmmoData.ProjectileBoneToHide, EPhysBodyOp::PBO_None);
	}
	**/
	
	CurrentWeapon.isReloading = false;
	CurrentWeapon.canFire = true;
	if (!StaticWeaponData->WeaponFunctionalityData.canADSReload)
	{
		CombatState.canAim = true;
	}
	if (bInterrupted)
	{
		return;		//reload canceled, don't grant ammo for a reload that never finished
	}
	
	int32 NewCAM, NewCRA, MagSize;
	if (GetCurrentWeaponStaticData()->InfantryWeaponAmmoData.bCanRoundBeChambered && FMath::IsWithinInclusive(CurrentWeapon.CurrentAmmoinMag, 1, CurrentWeaponStats.MagSize))
	{
		MagSize = CurrentWeaponStats.MagSize + 1;
	}
	else
	{
		MagSize = CurrentWeaponStats.MagSize;
	}
	UBS2FunctionLibrary::CalculateReload(MagSize, CurrentWeapon.CurrentAmmoinMag, CurrentWeapon.CurrentReserveAmmo, NewCAM, NewCRA);
	CurrentWeapon.CurrentAmmoinMag = NewCAM;
	CurrentWeapon.CurrentReserveAmmo = NewCRA;
	Loadout.WeaponSystem.WeaponAudioComponent.Get()->SetIntParameter(FName("State_AvailableShots"), NewCAM);
	if (GetOwnerCharacter()->IsLocalHuman())
	{
		UBS2FunctionLibrary::GetHUDSubsystem(this)->UpdateStatusHUD_CAMCount(CurrentWeapon.CurrentAmmoinMag);
		UBS2FunctionLibrary::GetHUDSubsystem(this)->UpdateStatusHUD_CRACount(CurrentWeapon.CurrentReserveAmmo);
	}
	UBS2FunctionLibrary::HandleIfWeaponCanFire(CurrentWeapon);
}

#pragma endregion

#pragma region ItemSwitching

void ULoadoutManager::AutoSwitchItem()
{
	//smart switch item instead?
	//use to auto switch/revolve/rotate between items in a list
	switch (Loadout.CurrentSlot)
	{
		case ELoadoutSlot::PrimaryWeapon:
			HandleSwitchItem(ELoadoutSlot::SecondaryWeapon);
			break;
		case ELoadoutSlot::SecondaryWeapon:
		case ELoadoutSlot::Gadget1:
		case ELoadoutSlot::Gadget2:
		case ELoadoutSlot::Gadget3:
			HandleSwitchItem(ELoadoutSlot::PrimaryWeapon);
			break;
	}
}

void ULoadoutManager::HandleSwitchItem(ELoadoutSlot NewLoadoutSlot)
{
	if (!isInitialized) { return; }		//loadout assets still loading (see Init_Loadout)
	//main switch item function, can be used to directly equip a given index (manual) or auto increment (via SwitchWeapon_AutoIncrement)
	if (NewLoadoutSlot == Loadout.CurrentSlot)		{ return;	}
	if (CombatState.isSwitchingItems)	{ return; }

	ELoadoutSlot OldLoadoutSlot = Loadout.CurrentSlot;

	//what each slot ACTUALLY holds (a gadget slot can hold a weapon) and where it lives
	const FResolvedSlot OldResolved = ResolveSlot(OldLoadoutSlot);
	const FResolvedSlot NewResolved = ResolveSlot(NewLoadoutSlot);
	const ECharacterItemType OldItemType = OldResolved.ActualType;
	const ECharacterItemType NewItemType = NewResolved.ActualType;
	const int32 NewItemIndex = NewResolved.ResolvedArrayIndex;
	Loadout.PreviousItemIndex = OldResolved.ResolvedArrayIndex;

	switch (NewItemType)
	{
		case ECharacterItemType::Weapon:
			if (!Loadout.WeaponSystem.BaseWeaponState.Weapons.IsValidIndex(NewItemIndex))	{ return; }
			break;
		case ECharacterItemType::Gadget:
			if (!Loadout.Gadgets.IsValidIndex(NewItemIndex))	{ return;	}
			break;
		default:
			return;		//grenade/melee not implemented yet
	}
	
	if (NewItemType == ECharacterItemType::Gadget)
	{
		if (Loadout.Gadgets[NewItemIndex].CurrentInventory == 0 && Loadout.Gadgets[NewItemIndex].ActivePlacedInstances.Num() == 0)
		{
			return;
		}
	}
	
	CombatState.isSwitchingItems = true;
	Loadout.CurrentSlot = NewLoadoutSlot;
	
	switch (OldItemType)
	{
		case ECharacterItemType::Weapon:
			switch (NewItemType)
			{
				case ECharacterItemType::Weapon:
					UnequipBlendOutDelegate.BindUObject(this, &ULoadoutManager::OnUnequipWeapon_BlendOutToWeapon);
					UnequipWeapon(Loadout.PreviousItemIndex);
					break;
				case ECharacterItemType::Gadget:
					UnequipBlendOutDelegate.BindUObject(this, &ULoadoutManager::OnUnequipWeapon_BlendOutToGadget);
					UnequipWeapon(Loadout.PreviousItemIndex);
					break;
			}
			break;
		case ECharacterItemType::Gadget:
			switch (NewItemType)
			{
				case ECharacterItemType::Gadget:
					UnequipBlendOutDelegate.BindUObject(this, &ULoadoutManager::OnUnequipGadget_BlendOutToGadget);
					UnequipGadget(Loadout.PreviousItemIndex);
					break;
				case ECharacterItemType::Weapon:
					UnequipBlendOutDelegate.BindUObject(this, &ULoadoutManager::OnUnequipGadget_BlendOutToWeapon);
					UnequipGadget(Loadout.PreviousItemIndex);
					break;
			}
			break;
	}
}

void ULoadoutManager::TransitionFromItem(int32 PreviousItemIndex, ECharacterItemType LoadoutCategory)
{
	//basically unequip for everything non-anim related
	TWeakObjectPtr<ACharacter_Base> Character = Cast<ACharacter_Base>(GetOwner());
	Character->FPArms->SetVisibility(false);
	switch (LoadoutCategory)
	{
		case ECharacterItemType::Weapon:
			Loadout.WeaponSystem.BaseWeaponState.Weapons[PreviousItemIndex].isEquipped = false;
			UpdateWeaponSlotVisibility(PreviousItemIndex, true);
			break;
		case ECharacterItemType::Gadget:
			UpdateGadgetVisibility(PreviousItemIndex, true);
			break;
	}
	GetWorld()->GetTimerManager().SetTimer(SwitchItemTimer, [this, Character]()
	{
		Character->FPArms->SetVisibility(true);
	}, 0.05f, false);
	
	TransitionToItem();
}

void ULoadoutManager::TransitionToItem()
{
	//basically equip for everything non-anim related
	//weapon-gadgets resolve to Weapon, so they equip the same as any other weapon
	const FResolvedSlot Current = ResolveSlot(Loadout.CurrentSlot);
	switch (Current.ActualType)
	{
		case ECharacterItemType::Weapon:
			EquipWeapon(Current.ResolvedArrayIndex, false);
			break;
		case ECharacterItemType::Gadget:
			EquipGadget(Current.ResolvedArrayIndex);
			break;
		default:
			break;		//grenade/melee not implemented yet
	}
}

void ULoadoutManager::UnequipWeapon(int32 PreviousWeaponIndex)
{
	TSoftObjectPtr<UAnimMontage> FPUnequipItemMontage = StaticWeaponDataCache[PreviousWeaponIndex]->InfantryWeaponAnimData.FPWeaponAnimData.BaseItemAnimData.UnequipMontage;	//preloaded by Init_Loadout
	ECharacterItemType CurrentItemType = GetCategoryForSlot(Loadout.CurrentSlot);
	TWeakObjectPtr<UAnimInstance> FPArmsAnimInstance = GetOwnerCharacter()->FPArms->GetAnimInstance();
	
	if (GetCategoryForSlot(Loadout.CurrentSlot) != ECharacterItemType::Weapon)
	{
		GetWorld()->GetTimerManager().ClearTimer(CombatState.RangefinderTimer);
	}
	
	if (Loadout.WeaponSystem.BaseWeaponState.Weapons[PreviousWeaponIndex].isReloading)
	{
		TSoftObjectPtr<UAnimMontage> FPReloadMontage = GetWeaponReloadData_FP(PreviousWeaponIndex).ReloadWeaponMontage;	
		FPArmsAnimInstance->Montage_Stop(0.1f, FPReloadMontage.Get());
	}
	
	if (!FPUnequipItemMontage.Get())
	{
		TransitionFromItem(PreviousWeaponIndex, ECharacterItemType::Weapon);
		return;
	}
	FPArmsAnimInstance->Montage_Play(FPUnequipItemMontage.Get(), 1.0f, EMontagePlayReturnType::MontageLength, 0.0f);
	FPArmsAnimInstance->Montage_SetBlendingOutDelegate(UnequipBlendOutDelegate, FPUnequipItemMontage.Get());		//BINDING SHOULDVE HAPPENED BEFORE THIS FUNCTION IS CALLED
}

#pragma region ItemSwitchingAnims

void ULoadoutManager::OnUnequipWeapon_BlendOutToWeapon(UAnimMontage* Montage, bool bInterrupted)
{
	//old slot was weapon, new slot is weapon
	TWeakObjectPtr<ACharacter_Base> Character = GetOwnerCharacter();
	TWeakObjectPtr<UAnimInstance> FPArmsAnimInstance = Character->FPArms->GetAnimInstance();
	TSoftObjectPtr<UAnimMontage> FPUnequipWeaponMontage = StaticWeaponDataCache[Loadout.PreviousItemIndex]->InfantryWeaponAnimData.FPWeaponAnimData.BaseItemAnimData.UnequipMontage;
	if (!FPUnequipWeaponMontage.Get())
	{
		EquipWeapon(GetWeaponIndexForSlot(Loadout.CurrentSlot), false);
		return;
	}
	FPArmsAnimInstance->Montage_Play(FPUnequipWeaponMontage.Get(), 0.0f, EMontagePlayReturnType::MontageLength, FPUnequipWeaponMontage->GetPlayLength());
	TransitionFromItem(Loadout.PreviousItemIndex, ECharacterItemType::Weapon);	//remember, this function calls equip weapon in it
}

void ULoadoutManager::OnUnequipWeapon_BlendOutToGadget(UAnimMontage* Montage, bool bInterrupted)
{
	//old slot was weapon, new slot is gadget
	TWeakObjectPtr<ACharacter_Base> Character = GetOwnerCharacter();
	TWeakObjectPtr<UAnimInstance> FPArmsAnimInstance = Character->FPArms->GetAnimInstance();
	TSoftObjectPtr<UAnimMontage> FPUnequipWeaponMontage = StaticWeaponDataCache[Loadout.PreviousItemIndex]->InfantryWeaponAnimData.FPWeaponAnimData.BaseItemAnimData.UnequipMontage;
	if (!FPUnequipWeaponMontage.Get())
	{
		EquipGadget(GetGadgetIndexForSlot(Loadout.CurrentSlot));	
		return;
	}
	FPArmsAnimInstance->Montage_Play(FPUnequipWeaponMontage.Get(), 0.0f, EMontagePlayReturnType::MontageLength, FPUnequipWeaponMontage->GetPlayLength());
	TransitionFromItem(Loadout.PreviousItemIndex, ECharacterItemType::Weapon);
}

void ULoadoutManager::OnUnequipGadget_BlendOutToWeapon(UAnimMontage* Montage, bool bInterrupted)
{
	TWeakObjectPtr<UAnimInstance> FPArmsAnimInstance = GetOwnerCharacter()->FPArms->GetAnimInstance();
	TSoftObjectPtr<UAnimMontage> FPUnequipGadgetMontage = StaticGadgetDataCache[Loadout.PreviousItemIndex]->GadgetAnimData.GadgetArmsAnimData.BaseItemAnimData.UnequipMontage;
	if (!FPUnequipGadgetMontage.Get())
	{
		EquipWeapon(GetWeaponIndexForSlot(Loadout.CurrentSlot), false);
		return;
	}
	FPArmsAnimInstance->Montage_Play(FPUnequipGadgetMontage.Get(), 0.0f, EMontagePlayReturnType::MontageLength, FPUnequipGadgetMontage->GetPlayLength());
	TransitionFromItem(Loadout.PreviousItemIndex, ECharacterItemType::Gadget);
}

void ULoadoutManager::OnUnequipGadget_BlendOutToGadget(UAnimMontage* Montage, bool bInterrupted)
{
	TWeakObjectPtr<UAnimInstance> FPArmsAnimInstance = GetOwnerCharacter()->FPArms->GetAnimInstance();
	TSoftObjectPtr<UAnimMontage> FPUnequipGadgetMontage = StaticGadgetDataCache[Loadout.PreviousItemIndex]->GadgetAnimData.GadgetArmsAnimData.BaseItemAnimData.UnequipMontage;
	if (!FPUnequipGadgetMontage.Get())
	{
		EquipGadget(GetGadgetIndexForSlot(Loadout.CurrentSlot));	
		return;
	}
	FPArmsAnimInstance->Montage_Play(FPUnequipGadgetMontage.Get(), 0.0f, EMontagePlayReturnType::MontageLength, FPUnequipGadgetMontage->GetPlayLength());
	TransitionFromItem(Loadout.PreviousItemIndex, ECharacterItemType::Gadget);
}

#pragma endregion

void ULoadoutManager::EquipWeapon(int32 WeaponIndex, bool InitialEquip)
{
	const FInfantryWeaponData& StaticWeaponData = *StaticWeaponDataCache[WeaponIndex];
	//FInfantryWeaponState& InfantryWeaponState_FP = Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[WeaponIndex];
	TObjectPtr<USkeletalMeshComponent> NewWeaponMesh = Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[WeaponIndex].WeaponMesh.Get();
	
	UpdateWeaponSlotVisibility(WeaponIndex, false);
	Loadout.WeaponSystem.WeaponAudioComponent.Get()->SetSound(StaticWeaponData.BaseWeaponAudioData.LocalSound.Get());	//preloaded by Init_Loadout
	Loadout.WeaponSystem.WeaponAudioComponent->SetFloatParameter(FName("Data_RPM"), StaticWeaponData.WeaponFirePerformanceData.RateOfFire);
	//UBS2FunctionLibrary::UpdateWACData(Loadout.WeaponSystem.WeaponAudioComponent, StaticWeaponData.WeaponFirePerformanceData.RateOfFire, StaticWeaponData.InfantryWeaponAudioData.BaseWeaponAudioData);

	if (!GetWorld()->GetTimerManager().IsTimerActive(CombatState.RangefinderTimer))
	{
		GetWorld()->GetTimerManager().SetTimer(CombatState.RangefinderTimer, this, &ULoadoutManager::WeaponRangefinder, 0.05f, true);
	}

	//EquipWeapon_Anim
	TWeakObjectPtr<UAnimInstance> FPArmsAnimInstance = GetOwnerCharacter()->FPArms->GetAnimInstance();
	const FInfantryWeaponAnimData& AnimData = StaticWeaponDataCache[WeaponIndex]->InfantryWeaponAnimData;
	TSoftObjectPtr<UAnimMontage> FPEquipWeaponMontage;
	TSoftObjectPtr<UAnimSequence> WeaponEquipAnim;
	if (!Loadout.WeaponSystem.InfantryWeaponState.wasEquipped[WeaponIndex])
	{
		Loadout.WeaponSystem.InfantryWeaponState.wasEquipped[WeaponIndex] = true;
		WeaponEquipAnim = AnimData.WeaponAnimData.WeaponEquipInitial;
		FPEquipWeaponMontage = AnimData.FPWeaponAnimData.BaseItemAnimData.InitialEquipMontage;
	}
	else
	{
		WeaponEquipAnim = AnimData.WeaponAnimData.WeaponEquip;
		FPEquipWeaponMontage = AnimData.FPWeaponAnimData.BaseItemAnimData.EquipMontage;
	}
	
	//both preloaded by Init_Loadout
	if (WeaponEquipAnim.Get())
	{
		NewWeaponMesh->PlayAnimation(WeaponEquipAnim.Get(), false);
	}
	FPArmsAnimInstance->Montage_Play(FPEquipWeaponMontage.Get(), 1.0f);
	IAnims::Execute_OnEquipWeapon_FP(FPArmsAnimInstance.Get(), AnimData.FPWeaponAnimData);
	
	const bool& bMagnifierUp = Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[WeaponIndex].WeaponScopeState.bScopeAccessoryEngaged;		/* engaged && accessory is Flip */;
	UpdateScopeCamera(bMagnifierUp ? EAttachmentSlot::ScopeAccessory : EAttachmentSlot::Scope);
	
	FWeaponState& CurrentWeapon = GetBaseWeaponState(GetCurrentWeaponIndex());
	CurrentWeapon.isEquipped = true;
	CombatState.isSwitchingItems = false;
	if (GetOwnerCharacter()->IsLocalHuman())
	{
		//EquipWeapon_Local
		UBS2FunctionLibrary::GetHUDSubsystem(this)->UpdateStatusHUD_CAMCount(CurrentWeapon.CurrentAmmoinMag);
		UBS2FunctionLibrary::GetHUDSubsystem(this)->UpdateStatusHUD_CRACount(CurrentWeapon.CurrentReserveAmmo);
		TArray<bool> canFires = { StaticWeaponData.WeaponFunctionalityData.BaseWeaponFunctionality.WeaponFireModeData.canFullAuto, StaticWeaponData.WeaponFunctionalityData.BaseWeaponFunctionality.WeaponFireModeData.canBurstFire, StaticWeaponData.WeaponFunctionalityData.BaseWeaponFunctionality.WeaponFireModeData.canSingleFire };
		UBS2FunctionLibrary::GetHUDSubsystem(this)->UpdateStatusHUD_canFireModes(canFires);
		UBS2FunctionLibrary::GetHUDSubsystem(this)->UpdateStatusHUD_FireMode(CurrentWeapon.CurrentFireMode);
	}
}

#pragma endregion

void ULoadoutManager::ToggleFireMode()
{
	if (!GetIsCurrentSlotActuallyWeapon()) { return; }
	FWeaponStats_Runtime& CurrentWeaponStats = GetCurrentWeaponStats();
	FWeaponFireModeData& CurrentFireModeData = CurrentWeaponStats.FireModeData;
	FWeaponState& CurrentWeapon = *GetCurrentWeaponBaseState();
	EFireMode& CurrentFireMode = CurrentWeapon.CurrentFireMode;
	
	bool bSwitched = false;

	switch (CurrentFireMode)
	{
		case EFireMode::Single:
			if (CurrentFireModeData.canFullAuto)
			{
				CurrentFireMode = EFireMode::Auto;
				bSwitched = true;
			}
			else if (CurrentFireModeData.canBurstFire)
			{
				CurrentFireMode = EFireMode::Burst;
				bSwitched = true;
			}
			break;
		case EFireMode::Burst:
			if (CurrentFireModeData.canSingleFire)
			{
				CurrentFireMode = EFireMode::Single;
				bSwitched = true;
			}
			else if (CurrentFireModeData.canFullAuto)
			{
				CurrentFireMode = EFireMode::Auto;
				bSwitched = true;
			}
			break;
		case EFireMode::Auto:
			if (CurrentFireModeData.canBurstFire)
			{
				CurrentFireMode = EFireMode::Burst;
				bSwitched = true;
			}
			else if (CurrentFireModeData.canSingleFire)
			{
				CurrentFireMode = EFireMode::Single;
				bSwitched = true;
			}
			break;
	}
	
	if (bSwitched)
	{
		//UGameplayStatics::PlaySound2D(GetOwner(), GetCurrentWeaponStaticData()->InfantryWeaponAudioData.SelectFireModeSFX.LoadSynchronous());
		Loadout.WeaponSystem.WeaponAudioComponent->SetTriggerParameter(FName("Event_SelectFire"));
		if (GetOwnerCharacter()->IsLocalHuman())
		{
			UBS2FunctionLibrary::GetHUDSubsystem(this)->UpdateStatusHUD_FireMode(CurrentWeapon.CurrentFireMode);
		}
	}
}

#pragma region WeaponScope

void ULoadoutManager::ToggleScope()
{
	//if (!CombatState.isAiming) { return; }
	const FWeaponAttachmentData* WeaponScopeAccessoryData = UBS2FunctionLibrary::GetDataSubsystem(this)->GetWeaponAttachmentDataRow(GetCurrentAttachmentInSlot(EAttachmentSlot::ScopeAccessory).BaseAttachmentState.AttachmentID);
	if (WeaponScopeAccessoryData != nullptr)
	{
		ToggleScopeAccessory();
		return;
	}
	
	ToggleScopeOptic();
}

void ULoadoutManager::ToggleScopeOptic()
{
	const FWeaponAttachmentData* WeaponScopeAttachmentData = UBS2FunctionLibrary::GetDataSubsystem(this)->GetWeaponAttachmentDataRow(GetCurrentAttachmentInSlot(EAttachmentSlot::Scope).BaseAttachmentState.AttachmentID);
	
	int32& CurrentOpticIndex = GetCurrentInfantryWeaponState_FP().WeaponScopeState.CurrentOpticIndex;
	if (WeaponScopeAttachmentData != nullptr && WeaponScopeAttachmentData->WeaponSightData.OpticIDs.Num() > 1)
	{
		//UpdateScopeOptic
		int32 TotalOpticLevels = WeaponScopeAttachmentData->WeaponSightData.OpticIDs.Num();
		UBS2FunctionLibrary::RotateList(TotalOpticLevels, CurrentOpticIndex);
		UpdateScope(CurrentOpticIndex);
	}
	else
	{
		UpdateScope(CurrentOpticIndex);
	}
}

void ULoadoutManager::ToggleScopeAccessory()
{
	const FWeaponAttachmentData* WeaponScopeAccessoryData = UBS2FunctionLibrary::GetDataSubsystem(this)->GetWeaponAttachmentDataRow(GetCurrentAttachmentInSlot(EAttachmentSlot::ScopeAccessory).BaseAttachmentState.AttachmentID);
	if (!WeaponScopeAccessoryData)	{ return; }
	FWeaponAttachmentState& ScopeAccessoryState = GetCurrentAttachmentInSlot(EAttachmentSlot::ScopeAccessory);
	FWeaponScopeState& ScopeState = GetCurrentInfantryWeaponState_FP().WeaponScopeState;
	bool& isAccessoryEngaged = ScopeState.bScopeAccessoryEngaged;
	int32& CurrentOpticIndex = ScopeState.CurrentOpticIndex;
	isAccessoryEngaged = !isAccessoryEngaged;
		
	switch (WeaponScopeAccessoryData->WeaponSightData.SightType)
	{
		case ESightType::Flip:
			{
				FlipSight(isAccessoryEngaged);
			}
			break;
		case ESightType::Canted:
			break;
	}
	
	UpdateScope(CurrentOpticIndex);
}

void ULoadoutManager::FlipSight(bool bFlipUp)
{
	GetWorld()->GetTimerManager().SetTimer(CombatState.SightTimer, [this, bFlipUp]()
	{
		float Duration = UBS2FunctionLibrary::GetDataSubsystem(this)->GetWeaponAttachmentDataRow(GetCurrentAttachmentInSlot(bFlipUp ? EAttachmentSlot::ScopeAccessory : EAttachmentSlot::Scope).BaseAttachmentState.AttachmentID)->WeaponSightData.FlipDuration;
		const float Step = GetWorld()->GetDeltaSeconds() / Duration;		//FlipDuration
		CombatState.SightAlpha = FMath::Clamp(CombatState.SightAlpha + (bFlipUp ? Step : -Step), 0.f, 1.f);

		FWeaponAttachmentState& Accessory = GetCurrentAttachmentInSlot(EAttachmentSlot::ScopeAccessory);
		Accessory.SpawnedAttachment->SetRelativeRotation(FRotator(0.f, 0.f, FMath::Lerp(0.f, -90.f, CombatState.SightAlpha)));

		if (CombatState.SightAlpha == (bFlipUp ? 1.f : 0.f))
		{
			GetWorld()->GetTimerManager().ClearTimer(CombatState.SightTimer);
			UpdateScopeCamera(bFlipUp ? EAttachmentSlot::ScopeAccessory : EAttachmentSlot::Scope);
		}
	}, 0.01f, true);
}

void ULoadoutManager::UpdateScope(int32 NewOpticIndex)
{
	//Scope Cam FOV & Post Process
	float& DefaultFOV = UBS2FunctionLibrary::GetDataSubsystem(this)->GetWeaponDefaults()->WeaponDefaults.ScopeCameraFOV;
	FName& ScopeID = GetCurrentAttachmentInSlot(EAttachmentSlot::Scope).BaseAttachmentState.AttachmentID;
	if (ScopeID == NAME_None) { return; }
	const FWeaponSightData& SightData = UBS2FunctionLibrary::GetDataSubsystem(this)->GetWeaponAttachmentDataRow(ScopeID)->WeaponSightData;
	FName OpticID = SightData.OpticIDs[NewOpticIndex];
	const FOpticData& OpticData = *UBS2FunctionLibrary::GetDataSubsystem(this)->GetOpticDataRow(OpticID);
	const float FinalMagnification = OpticData.ZoomMagnification * GetCurrentScopeAccessoryMagnification();
	
	//if this reads as true, it means the scope does not have a pip and therefore the player cam fov needs to be adjusted instead
	//example: magnifier on red dot sight
	//if (SightData.PIPMaterialIndex < 0)		
	//{
		//GetOwnerCharacter()->UpdateFOV(FinalMagnification);
	//	return;
	//}

	//post process settings for scope camera, if any. If no post process settings are defined, set capture source to HDR scene color to avoid weirdness with the render target.
	if (OpticData.OpticPPSettings.WeightedBlendables.Array.Num() > 0)
	{
		if (Loadout.WeaponSystem.ScopeCamera->CaptureSource != ESceneCaptureSource::SCS_FinalColorLDR)
		{
			Loadout.WeaponSystem.ScopeCamera->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
		}
	}
	else if (Loadout.WeaponSystem.ScopeCamera->CaptureSource != ESceneCaptureSource::SCS_SceneColorHDR)
	{
		Loadout.WeaponSystem.ScopeCamera->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;
	}

	UBS2FunctionLibrary::HandleUpdateOptic(DefaultFOV, FinalMagnification, Loadout.WeaponSystem.ScopeCamera->FOVAngle, OpticData.OpticPPSettings, Loadout.WeaponSystem.ScopeCamera->PostProcessSettings, Loadout.WeaponSystem.ScopeCamera->PostProcessBlendWeight);
}

#pragma endregion

#pragma region WeaponAttachments

void ULoadoutManager::UpdateCurrentWeaponStats(int32 WeaponIndex)
{
	FWeaponStats_Runtime& RuntimeStats = Loadout.WeaponSystem.InfantryWeaponState.CurrentWeaponStats[WeaponIndex];
	FName& WeaponID = Loadout.WeaponSystem.BaseWeaponState.Weapons[WeaponIndex].WeaponID;
	const FInfantryWeaponData* StaticWeaponData = StaticWeaponDataCache[WeaponIndex];
	
	//runtime stats after being modified will be used to fill state
	RuntimeStats.AimInSpeed = StaticWeaponData->InfantryWeaponAimData.DefaultAimInSpeed;
	RuntimeStats.AimOutSpeed = StaticWeaponData->InfantryWeaponAimData.DefaultAimOutSpeed;
	RuntimeStats.SightDistance = StaticWeaponData->InfantryWeaponAimData.DefaultSightDistance;
	RuntimeStats.MagSize = StaticWeaponData->InfantryWeaponAmmoData.BaseAmmoData.MagSize;
	RuntimeStats.MaxReserveAmmo = StaticWeaponData->InfantryWeaponAmmoData.BaseAmmoData.MaxReserveAmmo;
	RuntimeStats.FireModeData = StaticWeaponData->WeaponFunctionalityData.BaseWeaponFunctionality.WeaponFireModeData;
	RuntimeStats.ReloadSpeed = StaticWeaponData->InfantryWeaponAmmoData.BaseAmmoData.ReloadSpeed;
	
	const FWeaponStats_Runtime BaseWeaponStats = RuntimeStats;

	TMap<EAttachmentSlot, FWeaponAttachmentState>& WeaponAttachmentStates = Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[WeaponIndex].WeaponAttachmentStates;
	for (auto& SlotPair : WeaponAttachmentStates)
	{
		FName& AttachmentID = SlotPair.Value.BaseAttachmentState.AttachmentID;
		if (AttachmentID.IsNone()) continue;
		const FWeaponAttachmentData* AttachmentData = UBS2FunctionLibrary::GetDataSubsystem(this)->GetWeaponAttachmentDataRow(AttachmentID);

		for (auto& ModifierPair : AttachmentData->AttachmentModifiers)
		{
			ApplyAttachmentModifier(WeaponIndex, ModifierPair.Key, ModifierPair.Value, BaseWeaponStats);
		}
	}
}

void ULoadoutManager::ApplyAttachmentModifier(int32 WeaponIndex, EWeaponStat WeaponStat, const FWeaponStatModifierData& WeaponModifier, const FWeaponStats_Runtime& BaseWeaponStats)
{
	FWeaponStats_Runtime& RuntimeStats = Loadout.WeaponSystem.InfantryWeaponState.CurrentWeaponStats[WeaponIndex];
	
	const float ReferenceValue = WeaponModifier.Modifier.EffectValueMode == EEffectValueMode::MultipleOfStat ? ReadWeaponStatValue(BaseWeaponStats, WeaponStat) : 0.0f;
	
	const FStatTarget* StatTarget = GetWeaponStatTargets().Find(WeaponStat);

	if (StatTarget->FloatMember)
	{
		float& FloatValue = RuntimeStats.*StatTarget->FloatMember;
		FloatValue = WeaponModifier.Modifier.ApplyToValue(FloatValue, ReferenceValue);
	}
	else if (StatTarget->IntMember)
	{
		int32& IntValue = RuntimeStats.*StatTarget->IntMember;
		IntValue = FMath::RoundToInt(WeaponModifier.Modifier.ApplyToValue((float)IntValue, ReferenceValue));
	}
	else if (StatTarget->BoolMember)
	{
		bool& BoolValue = RuntimeStats.*StatTarget->BoolMember;
		if (WeaponModifier.Modifier.Operation == EModifierOp::Set)
		{
			BoolValue = !FMath::IsNearlyZero(WeaponModifier.Modifier.ModifierValue);
		}
	}
}

float ULoadoutManager::CalculateFinalStatValue(float BaseValue, TArray<FWeaponStatModifierData>& ModifierArray)
{
	float CurrentValue = BaseValue;
	for (FWeaponStatModifierData& WeaponStatModifier : ModifierArray)
	{
		CurrentValue = WeaponStatModifier.Modifier.ApplyToValue(CurrentValue);
	}
	return CurrentValue;
}

#pragma endregion 

#pragma region Gadgets

void ULoadoutManager::UnequipGadget(int32 PreviousGadgetIndex)
{
	TSoftObjectPtr<UAnimMontage> FPUnequipItemMontage = StaticGadgetDataCache[PreviousGadgetIndex]->GadgetAnimData.GadgetArmsAnimData.BaseItemAnimData.UnequipMontage;	//preloaded by Init_Loadout
	ECharacterItemType CurrentItemType = GetCategoryForSlot(Loadout.CurrentSlot);
	if (!FPUnequipItemMontage.Get())
	{
		TransitionFromItem(PreviousGadgetIndex, ECharacterItemType::Gadget);
		return;
	}
	
	TWeakObjectPtr<UAnimInstance> FPArmsAnimInstance = GetOwnerCharacter()->FPArms->GetAnimInstance();
	
	FPArmsAnimInstance->Montage_Play(FPUnequipItemMontage.Get(), 1.0f, EMontagePlayReturnType::MontageLength, 0.0f);
	FPArmsAnimInstance->Montage_SetBlendingOutDelegate(UnequipBlendOutDelegate, FPUnequipItemMontage.Get());		//BINDING SHOULDVE HAPPENED BEFORE THIS FUNCTION IS CALLED
}

void ULoadoutManager::EquipGadget(int32 GadgetIndex)
{
	TWeakObjectPtr<ACharacter_Base> Character = GetOwnerCharacter();
	TWeakObjectPtr<UAnimInstance> FPArmsAnimInstance = Character->FPArms->GetAnimInstance();
	const FGadgetData& GadgetData = *StaticGadgetDataCache[GadgetIndex];
	const FGadgetAnimData& AnimData = GadgetData.GadgetAnimData;
	TObjectPtr<USkeletalMeshComponent> NewGadgetMesh = Loadout.Gadgets[GadgetIndex].HeldMesh_FP.Get();
	if (Loadout.Gadgets[GadgetIndex].CurrentInventory != 0)
	{
		UpdateGadgetVisibility(GadgetIndex, false);
	}
	else
	{
		UpdateGadgetVisibility(GadgetIndex, true);
	}
	NewGadgetMesh->SetRelativeLocation(FVector::ZeroVector);
	
	//EquipMontage preloaded by Init_Loadout
	EquipGadgetBlendOutDelegate.BindUObject(this, &ULoadoutManager::OnEquipGadget_BlendOut);
	FPArmsAnimInstance->Montage_Play(AnimData.GadgetArmsAnimData.BaseItemAnimData.EquipMontage.Get(), 1.0f);
	
	IAnims::Execute_OnEquipGadget(FPArmsAnimInstance.Get(), AnimData);
	
	FPArmsAnimInstance->Montage_SetBlendingOutDelegate(EquipGadgetBlendOutDelegate, AnimData.GadgetArmsAnimData.BaseItemAnimData.EquipMontage.Get());
}

#pragma region DeployGadget

void ULoadoutManager::HandleDeployGadgetInput()
{
	if (!isInitialized) { return; }		//loadout assets still loading (see Init_Loadout)
	//int32 GadgetIndex = GetCII();
	int32 GadgetIndex = GetGadgetIndexForSlot(Loadout.CurrentSlot);
	if (!Loadout.Gadgets.IsValidIndex(GadgetIndex))
	{
		return; // current slot isn't resolved as a gadget — nothing to deploy
	}
	FGadgetState& GadgetState = Loadout.Gadgets[GadgetIndex];
	const FGadgetData& GadgetData = *StaticGadgetDataCache[GadgetIndex];
	
	switch (GadgetData.GadgetType)
	{
		case EGadgetType::Munition:
		case EGadgetType::Gadget:
			StartDeployGadget();
			break;
		case EGadgetType::Vehicle:
			//vehicle is a wierd case where only 1 should be deployed at a time so therefore use it
			if (GadgetState.ActivePlacedInstances.Num() > 0)
			{
				UseGadget();
			}
			else
			{
				StartDeployGadget();
			}
			break;
	}
}

void ULoadoutManager::OnEquipGadget_BlendOut(UAnimMontage* Montage, bool bInterrupted)
{
	CombatState.isSwitchingItems = false;		//before the early-out, so a bad index can never lock switching
	int32 GadgetIndex = GetCurrentGadgetIndex();
	if (GadgetIndex == INDEX_NONE) { return; }
	const FGadgetData& GadgetData = *StaticGadgetDataCache[GadgetIndex];
	FGadgetState& GadgetState = Loadout.Gadgets[GadgetIndex];
	
	if (GadgetData.GadgetType == EGadgetType::Vehicle && GadgetState.ActivePlacedInstances.Num() > 0)
	{
		if (GadgetData.GadgetActivationData.ActivationMethods.Contains(EGadgetActivation::OnEquip))
		{
			UseGadget();
		}
	}
	
	if (GadgetData.AutoDrop)
	{
		StartDeployGadget();
	}
}

void ULoadoutManager::StartDeployGadget()
{
	int32 GadgetIndex = GetCurrentGadgetIndex();
	if (GadgetIndex == INDEX_NONE) { return; }		//current slot doesn't hold a real gadget (weapon-gadget, empty, still loading)
	FGadgetState& GadgetState = Loadout.Gadgets[GadgetIndex];
	const FGadgetData& GadgetData = *StaticGadgetDataCache[GadgetIndex];
	if (GadgetData.GadgetType == EGadgetType::Vehicle && !GadgetState.ActivePlacedInstances.IsEmpty())	{return;}		//if this gadget is a vehicle & there's 1 deployed, dont deploy another
	
	TWeakObjectPtr<ACharacter_Base> Character = GetOwnerCharacter();
	TWeakObjectPtr<UAnimInstance> FPArmsAnimInstance = Character->FPArms->GetAnimInstance();

	const FGadgetAnimData& AnimData = GadgetData.GadgetAnimData;

	if (!AnimData.GadgetArmsAnimData.DeployGadget_Arms.Get())
	{
		DeployGadgetType();   
		return;
	}
	
	UnequipBlendOutDelegate.BindUObject(this, &ULoadoutManager::OnStartDeployGadget_BlendOut);
	FPArmsAnimInstance->Montage_Play(AnimData.GadgetArmsAnimData.DeployGadget_Arms.Get(), 1.0f);
	FPArmsAnimInstance->Montage_SetBlendingOutDelegate(UnequipBlendOutDelegate, AnimData.GadgetArmsAnimData.DeployGadget_Arms.Get());
}

void ULoadoutManager::OnStartDeployGadget_BlendOut(UAnimMontage* Montage, bool bInterrupted)
{
	DeployGadgetType();
}

void ULoadoutManager::DeployGadgetType()
{
	//this gadget is NOT a weapon 
	//this is to place/deploy instances of the gadget (place c4, throw down crate, etc)
	int32 GadgetIndex = GetCurrentGadgetIndex();
	if (GadgetIndex == INDEX_NONE) { return; }
	FGadgetState& GadgetState = Loadout.Gadgets[GadgetIndex];
	const FGadgetData& GadgetData = *StaticGadgetDataCache[GadgetIndex];
	
	TObjectPtr<AActor> NewGadget = nullptr;
	FActorSpawnParameters GadgetSpawnParams;
	GadgetSpawnParams.Owner = GetOwner();
	GadgetSpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	switch (GadgetData.GadgetType)
	{
		case EGadgetType::Gadget:
			NewGadget = DeployGadget(GadgetState.GadgetID, GadgetData.ThrowForce);
			break;
		case EGadgetType::Vehicle:
			NewGadget = DeployVehicleGadget(GadgetData.ItemID, GadgetState);
			break;
		case EGadgetType::Munition:
		{
			//DeployMunitionGadget()
			const FVector AimDir = GetOwnerCharacter()->GetControlRotation().Vector();   // includes pitch, unlike GetActorRotation
			const FTransform Spawn(AimDir.Rotation(), GetOwnerCharacter()->GetPawnViewLocation() + AimDir * 50.f);
			TWeakObjectPtr<AProjectile_Base> Munition = UBS2FunctionLibrary::ShootUnmountedMunitionActor(GetOwnerCharacter(), { GetOwner() }, AimDir, Spawn, GadgetData.ItemID, EHomingCapability::NoHoming, FLockOnState(), FHitResult());
				
			NewGadget = Munition.Get();
			break;
		}
	}
	GadgetState.ActivePlacedInstances.Add(NewGadget);
	UBS2FunctionLibrary::UpdateGadgetInventory(GadgetState, -1, GadgetData.MaxInventoryCount);
	
	if (GadgetState.CurrentInventory == 0)
	{
		UpdateGadgetVisibility(GadgetIndex, true);
		AutoSwitchItem();		//switch back if out of that gadget
	}
}

AGadget_Base* ULoadoutManager::DeployGadget(FName GadgetID, float ThrowForce)
{
	FVector SpawnLocation = GetOwner()->GetActorLocation() + GetOwner()->GetActorForwardVector() * 50.f;
	FTransform SpawnTransform(GetOwner()->GetActorRotation(), SpawnLocation);
	AGadget_Base* NewGadgetActor = GetWorld()->SpawnActorDeferred<AGadget_Base>(AGadget_Base::StaticClass(), SpawnTransform, GetOwner(), GetOwnerCharacter(), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	NewGadgetActor->GadgetInstanceStartingData.GadgetID = GadgetID;
	NewGadgetActor->FinishSpawning(SpawnTransform);
	NewGadgetActor->GadgetMeshComponent->SetSimulatePhysics(true);
	NewGadgetActor->GadgetMeshComponent->AddImpulse(GetOwnerCharacter()->GetActorRotation().Vector() * ThrowForce, NAME_None, true);
	
	return NewGadgetActor;
}

TObjectPtr<AVehicle_Base> ULoadoutManager::DeployVehicleGadget(FName VehicleID, FGadgetState& GadgetState)
{
	//vehicle is a weird case where only 1 should be deployed at a time so therefore dont deploy 1 if 1 is already deployed/placed
	if (!GadgetState.ActivePlacedInstances.IsEmpty())
	{
		return nullptr;
	}
	FVector SpawnLocation = GetOwner()->GetActorLocation() + GetOwner()->GetActorForwardVector() * 50.f;
	FTransform SpawnTransform(GetOwner()->GetActorRotation(), SpawnLocation);
	TObjectPtr<AVehicle_Base> VehicleGadget = GetWorld()->SpawnActorDeferred<AVehicle_Base>(AVehicle_Base::StaticClass(), SpawnTransform, GetOwner(), GetOwnerCharacter(), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	VehicleGadget->VehicleStartingData.VehicleID = VehicleID;
	VehicleGadget->FinishSpawning(GetOwner()->GetActorTransform());
	check(VehicleGadget);
	
	return VehicleGadget;
}

#pragma endregion

void ULoadoutManager::UseGadget()
{
	//manual usage of gadget
	//better word is "Activate"?
	//gadget is NOT a weapon
	//calls whatever event on every active placed instance (detonate c4 or control drone for example)
	int32 GadgetIndex = GetCurrentGadgetIndex();
	if (GadgetIndex == INDEX_NONE) { return; }	
	FGadgetState& GadgetState = Loadout.Gadgets[GadgetIndex];
	const FGadgetData& GadgetData = *StaticGadgetDataCache[GadgetIndex];
	
	if (GadgetState.HeldMesh_FP.Get())
	{
		if (GadgetData.GadgetAnimData.GadgetArmsAnimData.UseGadget_Arms.Get())
		{
			GetOwnerCharacter()->FPArms->GetAnimInstance()->Montage_Play(GadgetData.GadgetAnimData.GadgetArmsAnimData.UseGadget_Arms.Get());
		}
		if (GadgetData.GadgetAnimData.GadgetUsed.Get())
		{
			GadgetState.HeldMesh_FP->PlayAnimation(GadgetData.GadgetAnimData.GadgetUsed.Get(), false);
		}
	}
	
	if (GadgetState.ActivePlacedInstances.IsEmpty())	{ return; }
	
	switch (GadgetData.GadgetType)
	{
		case EGadgetType::Munition:
		{
			//DetonateMunitions
			for (TWeakObjectPtr<AActor> GadgetInstance : GadgetState.ActivePlacedInstances)
			{
				TWeakObjectPtr<AProjectile_Base> Munition = Cast<AProjectile_Base>(GadgetInstance);
				Munition.Get()->RemoteDetonate();
			}
			break;
		}
		case EGadgetType::Gadget:
			break;
		case EGadgetType::Vehicle:
			TObjectPtr<AVehicle_Base> VehicleGadget = Cast<AVehicle_Base>(GadgetState.ActivePlacedInstances[0]);
			if (VehicleGadget->IsInitialized())
			{
				GetOwnerCharacter()->VehicleManager->AttemptEnterVehicle(VehicleGadget);
			}
			else
			{
				VehicleGadget->OnVehicleInitialized.AddDynamic(this, &ULoadoutManager::OnDeployedVehicleGadgetReady);
			}
			break;
	}
	
}

void ULoadoutManager::OnDeployedVehicleGadgetReady()
{
	int32 GadgetIndex = GetCurrentGadgetIndex();
	if (GadgetIndex == INDEX_NONE) { return; }
	FGadgetState& GadgetState = Loadout.Gadgets[GadgetIndex];
	TObjectPtr<AVehicle_Base> VehicleGadget = Cast<AVehicle_Base>(GadgetState.ActivePlacedInstances[0]);
	check (VehicleGadget);
	VehicleGadget->OnVehicleInitialized.RemoveDynamic(this, &ULoadoutManager::OnDeployedVehicleGadgetReady);
	GetOwnerCharacter()->VehicleManager->AttemptEnterVehicle(VehicleGadget);
}

#pragma endregion

#pragma region Getters

int32 ULoadoutManager::GetNumWeapons()
{
	return Loadout.WeaponSystem.BaseWeaponState.Weapons.Num();
}

int32 ULoadoutManager::GetNumGadgets()
{
	return Loadout.Gadgets.Num();
}

#pragma region SlotGetters

ECharacterItemType ULoadoutManager::GetCategoryForSlot(ELoadoutSlot LoadoutSlot)
{
	switch (LoadoutSlot)
	{
		case ELoadoutSlot::PrimaryWeapon:
		case ELoadoutSlot::SecondaryWeapon:
			return ECharacterItemType::Weapon;
		case ELoadoutSlot::Gadget1:
		case ELoadoutSlot::Gadget2:
		case ELoadoutSlot::Gadget3:
			return ECharacterItemType::Gadget;		//this is for inventory purposes, so even if gadget is "actually" a weapon this should still return gadget
		case ELoadoutSlot::Grenade:
			return ECharacterItemType::Grenade;
		case ELoadoutSlot::Melee:
			return ECharacterItemType::Melee;
	}
	return ECharacterItemType::Weapon;
}

FResolvedSlot ULoadoutManager::ResolveSlot(ELoadoutSlot LoadoutSlot)
{
	//single source of truth for "what does this slot actually hold and where does it live"
	switch (LoadoutSlot)
	{
		case ELoadoutSlot::PrimaryWeapon:			return FResolvedSlot(ECharacterItemType::Weapon, 0);		//return MakeResolvedSlot(ECharacterItemType::Weapon, 0);
		case ELoadoutSlot::SecondaryWeapon:			return FResolvedSlot(ECharacterItemType::Weapon, 1);						//MakeResolvedSlot(ECharacterItemType::Weapon, 1);
		case ELoadoutSlot::Gadget1:
		case ELoadoutSlot::Gadget2:
		case ELoadoutSlot::Gadget3:
		{
			//position within the gadget slots (Gadget1 = 0, Gadget2 = 1, Gadget3 = 2), resolved in Init_Loadout
			const int32 GadgetSlotPosition = static_cast<int32>(LoadoutSlot) - static_cast<int32>(ELoadoutSlot::Gadget1);
			if (Loadout.ResolvedGadgetSlots.IsValidIndex(GadgetSlotPosition))
			{
				return Loadout.ResolvedGadgetSlots[GadgetSlotPosition];
			}
			return FResolvedSlot(ECharacterItemType::Gadget, INDEX_NONE);	//class has fewer gadgets than this slot
		}
		default:
			return FResolvedSlot(GetCategoryForSlot(LoadoutSlot), INDEX_NONE);	//grenade/melee: not implemented yet
	}
}

int32 ULoadoutManager::GetWeaponIndexForSlot(ELoadoutSlot LoadoutSlot)
{
	const FResolvedSlot Resolved = ResolveSlot(LoadoutSlot);
	return (Resolved.ActualType == ECharacterItemType::Weapon) ? Resolved.ResolvedArrayIndex : INDEX_NONE;
}

int32 ULoadoutManager::GetGadgetIndexForSlot(ELoadoutSlot LoadoutSlot)
{
	const FResolvedSlot Resolved = ResolveSlot(LoadoutSlot);
	return (Resolved.ActualType == ECharacterItemType::Gadget) ? Resolved.ResolvedArrayIndex : INDEX_NONE;
}

bool ULoadoutManager::GetIsCurrentSlotActuallyWeapon()
{
	return GetWeaponIndexForSlot(Loadout.CurrentSlot) != INDEX_NONE;
}

bool ULoadoutManager::GetIsCurrentSlotActuallyGadget()
{
	return GetGadgetIndexForSlot(Loadout.CurrentSlot) != INDEX_NONE;
}

int32 ULoadoutManager::GetCII()
{
	//index of the current item in WHICHEVER list it resolved to. only meaningful if you also know the type
	return ResolveSlot(Loadout.CurrentSlot).ResolvedArrayIndex;
}

int32 ULoadoutManager::GetCurrentWeaponIndex()
{
	if (!isInitialized) { return INDEX_NONE; }		//loadout still loading (see Init_Loadout)
	const int32 WeaponIndex = GetWeaponIndexForSlot(Loadout.CurrentSlot);
	return Loadout.WeaponSystem.BaseWeaponState.Weapons.IsValidIndex(WeaponIndex) ? WeaponIndex : INDEX_NONE;
}

int32 ULoadoutManager::GetCurrentGadgetIndex()
{
	if (!isInitialized) { return INDEX_NONE; }		//loadout still loading (see Init_Loadout)
	const int32 GadgetIndex = GetGadgetIndexForSlot(Loadout.CurrentSlot);
	return Loadout.Gadgets.IsValidIndex(GadgetIndex) ? GadgetIndex : INDEX_NONE;
}

#pragma endregion

int32 ULoadoutManager::GetMaxMagSize(int32 WeaponIndex)
{
	const bool& bCanBeChambered = StaticWeaponDataCache[WeaponIndex]->InfantryWeaponAmmoData.bCanRoundBeChambered;
	const int32 MagSize = Loadout.WeaponSystem.InfantryWeaponState.CurrentWeaponStats[WeaponIndex].MagSize;
	return bCanBeChambered ? MagSize + 1 : MagSize;
}

FName ULoadoutManager::GetSocketNameForSlot(EAttachmentSlot Slot)
{
	FString SocketName = FString();
	FString FinalSocketName = FString();
	switch (Slot)
	{
		case EAttachmentSlot::FrontSight:
			SocketName = TEXT("S_FrontSight");
			break;
		case EAttachmentSlot::RearSight:
			SocketName = TEXT("S_RearSight");
			break;
		case EAttachmentSlot::Scope:       
			SocketName = TEXT("S_Optic");
			break;
		case EAttachmentSlot::ScopeAccessory:
			SocketName = TEXT("S_OpticAccessory");
			break;
		case EAttachmentSlot::Handguard:
			SocketName = TEXT("S_Handguard");
			break;
		case EAttachmentSlot::Muzzle:			
			SocketName = TEXT("S_Muzzle");
			break;
		case EAttachmentSlot::Underbarrel:		
			SocketName = TEXT("S_Underbarrel");
			break;
		case EAttachmentSlot::LeftRail:	    
			SocketName = TEXT("S_Rail_L");
			break;
		case EAttachmentSlot::RightRail:   
			SocketName = TEXT("S_Rail_R");
			break;
		case EAttachmentSlot::PistolGrip:
			SocketName = TEXT("S_PistolGrip");	
			break;
		case EAttachmentSlot::Magazine:    
			SocketName = TEXT("S_Mag");
			break;
		case EAttachmentSlot::Stock:       
			SocketName = TEXT("S_Stock");
			break;
	}
	return FName(*SocketName);
}

FName ULoadoutManager::GetDecorativeSocketName(int32 Index, TWeakObjectPtr<USkeletalMeshComponent> WeaponMeshComponent, EAttachmentSlot Slot)
{
	FName BaseSocketName = GetSocketNameForSlot(Slot);
	FString BaseSocketString = BaseSocketName.ToString();
	FName SocketName = (*BaseSocketString.Append(FString::FromInt(Index)));
	if (WeaponMeshComponent->DoesSocketExist(SocketName))
	{
		return SocketName;
	}
	return NAME_None;
}

#pragma region AimGetters

USceneComponent* ULoadoutManager::GetActiveAimpointSource()
{
	if (!HasCurrentWeapon()) { return nullptr; }		//still loading, or current slot isn't a weapon (gadget held)
	FInfantryWeaponState& WeaponState = GetCurrentInfantryWeaponState_FP();

	// priority: scope > rear sight > weapon's own (integrated irons)
	TArray<EAttachmentSlot> SightPriority = { EAttachmentSlot::Scope, EAttachmentSlot::RearSight };    
	if (WeaponState.WeaponScopeState.bScopeAccessoryEngaged)
	{
		SightPriority = { EAttachmentSlot::ScopeAccessory, EAttachmentSlot::Scope, EAttachmentSlot::RearSight};
	}

	for (EAttachmentSlot Slot : SightPriority)
	{
		if (FWeaponAttachmentState* SightState = WeaponState.WeaponAttachmentStates.Find(Slot))
		{
			if (SightState->SpawnedAttachment.IsValid() && SightState->SpawnedAttachment->DoesSocketExist(FName("Aimpoint")))
			{
				return SightState->SpawnedAttachment.Get();
			}
		}
	}
	return WeaponState.WeaponMesh.Get();
}

EAttachmentSlot ULoadoutManager::GetActiveAimpointSourceType()
{
	if (!HasCurrentWeapon()) { return EAttachmentSlot::RearSight; }		//still loading, or current slot isn't a weapon (gadget held)
	FInfantryWeaponState& WeaponState = GetCurrentInfantryWeaponState_FP();

	// priority: scope > rear sight > weapon's own (integrated irons)
	TArray<EAttachmentSlot> SightPriority = { EAttachmentSlot::Scope, EAttachmentSlot::RearSight };    
	if (WeaponState.WeaponScopeState.bScopeAccessoryEngaged)
	{
		SightPriority = { EAttachmentSlot::ScopeAccessory, EAttachmentSlot::Scope, EAttachmentSlot::RearSight};
	}

	for (EAttachmentSlot Slot : SightPriority)
	{
		if (FWeaponAttachmentState* SightState = WeaponState.WeaponAttachmentStates.Find(Slot))
		{
			if (SightState->SpawnedAttachment.IsValid() && SightState->SpawnedAttachment->DoesSocketExist(FName("Aimpoint")))
			{
				return Slot;
			}
		}
	}
	
	return EAttachmentSlot::RearSight;
}

float ULoadoutManager::GetCurrentCycleSightSpeed()
{
	if (!HasCurrentWeapon()) { return 1.f; }		//still loading, or current slot isn't a weapon (gadget held)
	FName AttachmentID = GetCurrentAttachmentInSlot(GetActiveAimpointSourceType()).BaseAttachmentState.AttachmentID;
	if (AttachmentID.IsNone()) { return 1.f; }
	return UBS2FunctionLibrary::GetDataSubsystem(this)->GetWeaponAttachmentDataRow(AttachmentID)->WeaponSightData.FlipDuration;
}

float ULoadoutManager::GetCurrentScopeAccessoryMagnification()
{
	if (!HasCurrentWeapon()) { return 1.f; }		//still loading, or current slot isn't a weapon (gadget held)
	if (!GetCurrentInfantryWeaponState_FP().WeaponScopeState.bScopeAccessoryEngaged) { return 1.f; }
	const FName& AttachmentID = GetCurrentAttachmentInSlot(EAttachmentSlot::ScopeAccessory).BaseAttachmentState.AttachmentID;
	if (AttachmentID.IsNone()) { return 1.f; }
	
	const FWeaponSightData& Sight = UBS2FunctionLibrary::GetDataSubsystem(this)->GetWeaponAttachmentDataRow(AttachmentID)->WeaponSightData;
	return Sight.SightType == ESightType::Flip ? Sight.FlipSightData.Magnification : 1.f;
}

FTransform ULoadoutManager::GetSightTransform()
{
	if (!HasCurrentWeapon()) { return FTransform::Identity; }		//still loading, or current slot isn't a weapon (gadget held)
	FInfantryWeaponState& InfantryWeaponState = GetCurrentInfantryWeaponState_FP();	
	USkeletalMeshComponent* WeaponMesh = InfantryWeaponState.WeaponMesh.Get();

	// aimpoint relative to the BONE the weapon's socket hangs off (the bone the sight IK moves)
	// includes the socket's own offset/rotation, so any attach setup works
	USkinnedMeshComponent* AttachParent = Cast<USkinnedMeshComponent>(WeaponMesh->GetAttachParent());
	const FName ParentBone = AttachParent->GetSocketBoneName(WeaponMesh->GetAttachSocketName());
	const FTransform ParentBoneWorld = AttachParent->GetSocketTransform(ParentBone);		//bone names work here too

	const FTransform AimpointWorld = GetActiveAimpointSource()->GetSocketTransform(FName("Aimpoint"), RTS_World);          //WeaponMesh->GetSocketTransform(FName("Aimpoint"), RTS_World);
	return AimpointWorld.GetRelativeTransform(ParentBoneWorld);
}

float ULoadoutManager::GetSightDistance()
{
	if (!HasCurrentWeapon()) { return 0.f; }		//still loading, or current slot isn't a weapon (gadget held)
	FName& WeaponID = Loadout.WeaponSystem.BaseWeaponState.Weapons[GetCurrentWeaponIndex()].WeaponID;
	const float& DefaultSightDistance = UBS2FunctionLibrary::GetDataSubsystem(this)->GetInfantryWeaponDataRow(WeaponID)->InfantryWeaponAimData.DefaultSightDistance;
	FInfantryWeaponState& InfantryWeaponState = Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[GetCurrentWeaponIndex()];
	FName AttachmentID = NAME_None;
	if (FWeaponAttachmentState* OpticState = InfantryWeaponState.WeaponAttachmentStates.Find(EAttachmentSlot::Scope))
	{
		AttachmentID = OpticState->BaseAttachmentState.AttachmentID;
	}
	else if (FWeaponAttachmentState* RearSightState = InfantryWeaponState.WeaponAttachmentStates.Find(EAttachmentSlot::RearSight))
	{
		AttachmentID = RearSightState->BaseAttachmentState.AttachmentID;
	}
	else
	{
		return DefaultSightDistance;
	}
	const float& SightDistanceOffset = UBS2FunctionLibrary::GetDataSubsystem(this)->GetWeaponAttachmentDataRow(AttachmentID)->WeaponSightData.SightDistanceOffset;
	float FinalSightDistance = DefaultSightDistance + SightDistanceOffset;
	return FinalSightDistance;
}

void ULoadoutManager::GetAimSpeeds(float& AimInSpeed, float& AimOutSpeed)
{
	if (!HasCurrentWeapon()) { AimInSpeed = 1.f; AimOutSpeed = 1.f; return; }		//still loading, or current slot isn't a weapon (gadget held)
	FName& WeaponID = Loadout.WeaponSystem.BaseWeaponState.Weapons[GetCurrentWeaponIndex()].WeaponID;
	const float& DefaultAimInSpeed = UBS2FunctionLibrary::GetDataSubsystem(this)->GetInfantryWeaponDataRow(WeaponID)->InfantryWeaponAimData.DefaultAimInSpeed;
	const float& DefaultAimOutSpeed = UBS2FunctionLibrary::GetDataSubsystem(this)->GetInfantryWeaponDataRow(WeaponID)->InfantryWeaponAimData.DefaultAimOutSpeed;
	TMap<EAttachmentSlot, FWeaponAttachmentState>& WeaponAttachmentStates = Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[GetCurrentWeaponIndex()].WeaponAttachmentStates;
	TArray<FWeaponStatModifierData> ADSModifiers;
	GetAllAttachmentModifierDataOfTypeForWeapon(WeaponAttachmentStates, EWeaponStat::ADSInSpeed, ADSModifiers);
	float CurrentAimInSpeed = CalculateFinalStatValue(DefaultAimInSpeed, ADSModifiers);
	AimInSpeed = CurrentAimInSpeed;
	AimOutSpeed = DefaultAimOutSpeed;
}

#pragma endregion

FWeaponAnimData_ArmsReload ULoadoutManager::GetWeaponReloadData_FP(int32 WeaponIndex)
{
	const FInfantryWeaponData* StaticWeaponData = StaticWeaponDataCache[WeaponIndex];
	const FWeaponAnimData_ArmsReload& StaticReloadAnimData_FP = StaticWeaponData->InfantryWeaponAnimData.FPWeaponAnimData.ReloadWeaponAnimData_FP;
	FWeaponAnimData_ArmsReload ReloadAnimData_FP = StaticReloadAnimData_FP;
	if (Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[WeaponIndex].WeaponAttachmentStates.Contains(EAttachmentSlot::Magazine))
	{
		if (Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[WeaponIndex].WeaponAttachmentStates.Find(EAttachmentSlot::Magazine)->BaseAttachmentState.AttachmentID != NAME_None)
		{
			FName& MagID = Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[WeaponIndex].WeaponAttachmentStates.Find(EAttachmentSlot::Magazine)->BaseAttachmentState.AttachmentID;
			//FP Anims
			const FWeaponAnimData_ArmsReload& ReloadAnimOverrides_FP = UBS2FunctionLibrary::GetDataSubsystem(this)->GetWeaponAttachmentDataRow(MagID)->MagazineData.ReloadWeaponAnimOverrides_FP;
			if (!ReloadAnimOverrides_FP.ReloadWeaponMontage.IsNull())
			{
				ReloadAnimData_FP.ReloadWeaponMontage = ReloadAnimOverrides_FP.ReloadWeaponMontage;
			}
			if (!ReloadAnimOverrides_FP.ReloadEmptyWeaponMontage.IsNull())
			{
				ReloadAnimData_FP.ReloadEmptyWeaponMontage = ReloadAnimOverrides_FP.ReloadEmptyWeaponMontage;
			}
		}
	}
	
	return ReloadAnimData_FP;
}

FWeaponAnimData_Reload ULoadoutManager::GetWeaponReloadData(int32 WeaponIndex)
{
	const FInfantryWeaponData* StaticWeaponData = StaticWeaponDataCache[WeaponIndex];
	const FWeaponAnimData_Reload& StaticWeaponReloadData = StaticWeaponData->InfantryWeaponAnimData.WeaponAnimData.WeaponReloadAnims;
	FWeaponAnimData_Reload ReloadAnimData_Weapon = StaticWeaponReloadData;
	
	if (Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[WeaponIndex].WeaponAttachmentStates.Contains(EAttachmentSlot::Magazine))
	{
		if (Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[WeaponIndex].WeaponAttachmentStates.Find(EAttachmentSlot::Magazine)->BaseAttachmentState.AttachmentID != NAME_None)
		{
			FName& MagID = Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[WeaponIndex].WeaponAttachmentStates.Find(EAttachmentSlot::Magazine)->BaseAttachmentState.AttachmentID;
			const FWeaponAnimData_Reload& ReloadAnimOverrides_Weapon = UBS2FunctionLibrary::GetDataSubsystem(this)->GetWeaponAttachmentDataRow(MagID)->MagazineData.WeaponReloadAnimOverrides;
			if (!ReloadAnimOverrides_Weapon.WeaponReload.IsNull())
			{
				ReloadAnimData_Weapon.WeaponReload = ReloadAnimOverrides_Weapon.WeaponReload;
			}
			if (!ReloadAnimOverrides_Weapon.WeaponReloadEmpty.IsNull())
			{
				ReloadAnimData_Weapon.WeaponReloadEmpty = ReloadAnimOverrides_Weapon.WeaponReloadEmpty;
			}
		}
	}
	return ReloadAnimData_Weapon;
}

void ULoadoutManager::GetAllAttachmentModifierDataOfTypeForWeapon(TMap<EAttachmentSlot, FWeaponAttachmentState>& WeaponAttachmentStates, EWeaponStat WeaponStatType, TArray<FWeaponStatModifierData>& OutAttachmentModifierData)
{
	//consider doing this on start or pickup of a weapon and gather/cache a source of truth/data struct for THE CURRENT STATS of the weapon with all of its attachments
	//that way we may not have to do expensive lookups
	for (auto& AttachmentSlot : WeaponAttachmentStates)
	{
		FWeaponAttachmentState& AttachmentState = AttachmentSlot.Value;
		FName& AttachmentID = AttachmentState.BaseAttachmentState.AttachmentID;
		const FWeaponStatModifierData* NewAttachmentModifierData = UBS2FunctionLibrary::GetDataSubsystem(this)->GetWeaponAttachmentDataRow(AttachmentID)->AttachmentModifiers.Find(WeaponStatType);
		if (NewAttachmentModifierData)
		{
			OutAttachmentModifierData.Add(*NewAttachmentModifierData);
		}
	}
}

FWeaponAttachmentState& ULoadoutManager::GetCurrentAttachmentInSlot(EAttachmentSlot Slot)
{
	//index can be invalid while the loadout is still loading (see Init_Loadout), Blueprint calls these every frame
	if (Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP.IsValidIndex(GetCurrentWeaponIndex()) && Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[GetCurrentWeaponIndex()].WeaponAttachmentStates.Contains(Slot))
	{
		return Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[GetCurrentWeaponIndex()].WeaponAttachmentStates[Slot];
	}
	else
	{
		static FWeaponAttachmentState DefaultAttachmentState;
		return DefaultAttachmentState;
	}
}

FWeaponState& ULoadoutManager::GetBaseWeaponState(int32 WeaponIndex)
{
	//index can be invalid while the loadout is still loading (see Init_Loadout), Blueprint calls these every frame
	if (!Loadout.WeaponSystem.BaseWeaponState.Weapons.IsValidIndex(WeaponIndex))
	{
		static FWeaponState DefaultWeaponState;
		DefaultWeaponState = FWeaponState();
		return DefaultWeaponState;
	}
	return Loadout.WeaponSystem.BaseWeaponState.Weapons[WeaponIndex];
}

FInfantryWeaponState& ULoadoutManager::GetCurrentInfantryWeaponState_FP()
{
	//index can be invalid while the loadout is still loading (see Init_Loadout), Blueprint calls these every frame
	if (!Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP.IsValidIndex(GetCurrentWeaponIndex()))
	{
		static FInfantryWeaponState DefaultInfantryWeaponState;
		DefaultInfantryWeaponState = FInfantryWeaponState();
		return DefaultInfantryWeaponState;
	}
	return Loadout.WeaponSystem.InfantryWeaponState.WeaponState_FP[GetCurrentWeaponIndex()];
}

FVector ULoadoutManager::GetAttachmentDefaultOffset(FName WeaponID, EAttachmentSlot Slot, FName AttachmentID)
{
	UE_LOG(LogTemp, Warning, TEXT("[WeaponLogicComponent::GetAttachmentDefaultOffset] WeaponID %s, AttachmentID %s"), *WeaponID.ToString(), *AttachmentID.ToString());
	return FVector::ZeroVector;
	//return UBS2FunctionLibrary::GetDataSubsystem(this)->GetInfantryWeaponDataRow(WeaponID)->GunAttachmentData.AvailableAttachmentSlots.Find(Slot)->Attachments.Find(AttachmentID)->LocationOffset;
}

FWeaponState* ULoadoutManager::GetCurrentWeaponBaseState()
{
	//nullptr if the current slot isn't a weapon - callers in weapon-only paths (fire/reload/aim) are guarded by GetIsCurrentSlotActuallyWeapon
	const int32 WeaponIndex = GetCurrentWeaponIndex();
	return (WeaponIndex != INDEX_NONE) ? &Loadout.WeaponSystem.BaseWeaponState.Weapons[WeaponIndex] : nullptr;
}

TArray<const FInfantryWeaponData*> ULoadoutManager::GetStaticWeaponData()
{
	return StaticWeaponDataCache;
}

const FInfantryWeaponData* ULoadoutManager::GetCurrentWeaponStaticData() 
{
	//nullptr if the current slot isn't a weapon
	const int32 WeaponIndex = GetCurrentWeaponIndex();
	return StaticWeaponDataCache.IsValidIndex(WeaponIndex) ? StaticWeaponDataCache[WeaponIndex] : nullptr;
}

FInfantryWeaponData ULoadoutManager::GetCurrentWeaponStaticData_BP()
{
	if (!HasCurrentWeapon()) { return FInfantryWeaponData(); }		//still loading, or current slot isn't a weapon (gadget held)
	const FInfantryWeaponData* StaticWeaponData = GetCurrentWeaponStaticData();
	return *StaticWeaponData;
}

FWeaponStats_Runtime& ULoadoutManager::GetCurrentWeaponStats()
{
	//index can be invalid while the loadout is still loading (see Init_Loadout)
	if (!Loadout.WeaponSystem.InfantryWeaponState.CurrentWeaponStats.IsValidIndex(GetCurrentWeaponIndex()))
	{
		static FWeaponStats_Runtime DefaultWeaponStats;
		DefaultWeaponStats = FWeaponStats_Runtime();
		return DefaultWeaponStats;
	}
	return Loadout.WeaponSystem.InfantryWeaponState.CurrentWeaponStats[GetCurrentWeaponIndex()];
}

const TMap<EWeaponStat, ULoadoutManager::FStatTarget>& ULoadoutManager::GetWeaponStatTargets()
{
	static const TMap<EWeaponStat, FStatTarget> StatTargets =
	{
		{ EWeaponStat::ADSInSpeed,      { &FWeaponStats_Runtime::AimInSpeed, nullptr, nullptr } },
		{ EWeaponStat::ADSOutSpeed,     { &FWeaponStats_Runtime::AimOutSpeed, nullptr, nullptr } },
		{ EWeaponStat::MuzzleVelocity,  { &FWeaponStats_Runtime::MuzzleVelocity, nullptr, nullptr } },
		{ EWeaponStat::BaseDamage,      { &FWeaponStats_Runtime::BaseDamage, nullptr, nullptr } },
		{ EWeaponStat::MagSize,         { nullptr, &FWeaponStats_Runtime::MagSize, nullptr } },
		{ EWeaponStat::MaxReserveAmmo,  { nullptr, &FWeaponStats_Runtime::MaxReserveAmmo, nullptr } },
		{ EWeaponStat::ReloadSpeed,	 { &FWeaponStats_Runtime::ReloadSpeed, nullptr, nullptr } },
	};
	return StatTargets;
}

float ULoadoutManager::ReadWeaponStatValue(const FWeaponStats_Runtime& RuntimeStats, EWeaponStat WeaponStat)
{
	const FStatTarget* StatTarget = GetWeaponStatTargets().Find(WeaponStat);
	if (!StatTarget) { return 0.f; }
	if (StatTarget->FloatMember) { return RuntimeStats.*StatTarget->FloatMember; }
	if (StatTarget->IntMember)   { return static_cast<float>(RuntimeStats.*StatTarget->IntMember); }
	if (StatTarget->BoolMember)  { return (RuntimeStats.*StatTarget->BoolMember) ? 1.f : 0.f; }
	return 0.f;
}

ACharacter_Base* ULoadoutManager::GetOwnerCharacter()
{
	return Cast<ACharacter_Base>(GetOwner());
}

#pragma endregion

