#include "Data/Items/Weapons/WeaponTypes.h"
#include "Components/SkeletalMeshComponent.h"
#include "Utilities/BS2FunctionLibrary.h"

void FWeaponState::UpdateMuzzleVFX(UObject* Owner, EFireMethod FireMethod, const TArray<FName>& MuzzleSockets, TWeakObjectPtr<USkeletalMeshComponent> WeaponMesh, float RateOfFire, TSoftObjectPtr<UNiagaraSystem> VFX)
{
	for (const TWeakObjectPtr<UNiagaraComponent>& OldVFX : MuzzleFlashVFXPool)
	{
		if (OldVFX.IsValid()) { OldVFX->DestroyComponent(); }
	}
	MuzzleFlashVFXPool.Reset();
	
	for (const FName& SocketName : MuzzleSockets)
	{
		//map with socket name?
		TWeakObjectPtr<UNiagaraComponent> NewVFX = UBS2FunctionLibrary::CreateAndAttachNiagaraComp(Owner, WeaponMesh.Get(), SocketName, false, TEXT("User.RateOfFire"), UBS2FunctionLibrary::GetFireRate(RateOfFire), VFX.Get());
		MuzzleFlashVFXPool.Add(NewVFX);
	}
	switch (FireMethod)
	{
		case EFireMethod::Default:
		case EFireMethod::Sequential:
			CurrentMuzzleIndexes.SetNum(1);
			CurrentMuzzleIndexes[0] = 0;
			break;
		case EFireMethod::Dual:
			CurrentMuzzleIndexes.SetNum(2);
			CurrentMuzzleIndexes[0] = 0;
			CurrentMuzzleIndexes[1] = 1;
			break;
	}
};
