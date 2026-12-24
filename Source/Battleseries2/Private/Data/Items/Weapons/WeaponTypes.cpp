#include "Data/Items/Weapons/WeaponTypes.h"
#include "Components/SkeletalMeshComponent.h"
#include "Utilities/BS2FunctionLibrary.h"

void FWeaponState::UpdateMuzzleVFX(UObject* Owner, EFireMethod FireMethod, const TArray<FName>& MuzzleSockets, TWeakObjectPtr<USkeletalMeshComponent> WeaponMesh, float RateOfFire, const FWeaponVFXData& VFX)
{
	for (const TWeakObjectPtr<UNiagaraComponent>& OldVFX : MuzzleVFXPool)
	{
		if (OldVFX.IsValid()) { OldVFX->DestroyComponent(); }
	}
	MuzzleVFXPool.Reset();
	
	for (const FName& SocketName : MuzzleSockets)
	{
		//map with socket name?
		TWeakObjectPtr<UNiagaraComponent> NewVFX = UBS2FunctionLibrary::CreateAndAttachNiagaraComp(Owner, WeaponMesh.Get(), SocketName, false, TEXT("User.RateOfFire"), UBS2FunctionLibrary::GetFireRate(RateOfFire), VFX.MuzzleFlashFX.Get());
		MuzzleVFXPool.Add(NewVFX);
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
