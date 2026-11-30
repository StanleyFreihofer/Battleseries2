#include "Editor/BS2SkeletonRepairLibrary.h"

#include "Animation/Skeleton.h"
#include "Engine/SkeletalMesh.h"
#include "ReferenceSkeleton.h"

bool UBS2SkeletonRepairLibrary::SetRefPoseBoneTransform(USkeleton* Skeleton, FName BoneName, FVector Translation, FVector Scale)
{
	if (!Skeleton || BoneName.IsNone())
	{
		return false;
	}

	// Refuse to write a second NaN - that is the data being repaired, not an input.
	if (Translation.ContainsNaN() || Scale.ContainsNaN())
	{
		UE_LOG(LogTemp, Error, TEXT("SetRefPoseBoneTransform: non-finite input refused for bone %s"), *BoneName.ToString());
		return false;
	}

	const FReferenceSkeleton& RefSkel = Skeleton->GetReferenceSkeleton();
	const int32 BoneIndex = RefSkel.FindBoneIndex(BoneName);
	if (BoneIndex == INDEX_NONE)
	{
		UE_LOG(LogTemp, Error, TEXT("SetRefPoseBoneTransform: bone %s not found in %s"), *BoneName.ToString(), *Skeleton->GetName());
		return false;
	}

	// Only translation and scale are known bad; keep the original rotation when it is usable.
	const FTransform& Current = RefSkel.GetRefBonePose()[BoneIndex];
	const FQuat Rotation = Current.GetRotation().ContainsNaN() ? FQuat::Identity : Current.GetRotation();

	{
		// The USkeleton* constructor keeps virtual bones valid.
		FReferenceSkeletonModifier Modifier(Skeleton);
		Modifier.UpdateRefPoseTransform(BoneIndex, FTransform(Rotation, Translation, Scale));
	}

	// Deliberately no PostEditChangeProperty: that is the path that asserts on the NaN and
	// rebuilds the reference bases from the singular matrix.
	Skeleton->MarkPackageDirty();

	UE_LOG(LogTemp, Display, TEXT("SetRefPoseBoneTransform: repaired %s on %s"), *BoneName.ToString(), *Skeleton->GetName());
	return true;
}

bool UBS2SkeletonRepairLibrary::IsRefPoseBoneTransformFinite(USkeleton* Skeleton, FName BoneName)
{
	if (!Skeleton)
	{
		return false;
	}

	const FReferenceSkeleton& RefSkel = Skeleton->GetReferenceSkeleton();
	const int32 BoneIndex = RefSkel.FindBoneIndex(BoneName);
	if (BoneIndex == INDEX_NONE)
	{
		return false;
	}

	const FTransform& Pose = RefSkel.GetRefBonePose()[BoneIndex];
	return !Pose.GetTranslation().ContainsNaN()
		&& !Pose.GetRotation().ContainsNaN()
		&& !Pose.GetScale3D().ContainsNaN();
}

bool UBS2SkeletonRepairLibrary::ResyncMeshRefPoseFromSkeleton(USkeletalMesh* Mesh)
{
	if (!Mesh)
	{
		return false;
	}

	USkeleton* Skeleton = Mesh->GetSkeleton();
	if (!Skeleton)
	{
		UE_LOG(LogTemp, Error, TEXT("ResyncMeshRefPoseFromSkeleton: %s has no skeleton asset"), *Mesh->GetName());
		return false;
	}

	const FReferenceSkeleton& Source = Skeleton->GetReferenceSkeleton();
	FReferenceSkeleton& Target = Mesh->GetRefSkeleton();

	// Only safe when the layouts match index for index - the LOD data indexes bones by position.
	if (Source.GetNum() != Target.GetNum())
	{
		UE_LOG(LogTemp, Error, TEXT("ResyncMeshRefPoseFromSkeleton: bone count mismatch on %s (%d mesh vs %d skeleton)"),
			*Mesh->GetName(), Target.GetNum(), Source.GetNum());
		return false;
	}

	for (int32 BoneIndex = 0; BoneIndex < Source.GetNum(); ++BoneIndex)
	{
		if (Source.GetBoneName(BoneIndex) != Target.GetBoneName(BoneIndex))
		{
			UE_LOG(LogTemp, Error, TEXT("ResyncMeshRefPoseFromSkeleton: bone order mismatch on %s at index %d"),
				*Mesh->GetName(), BoneIndex);
			return false;
		}
	}

	Mesh->SetRefSkeleton(Source);

	// CalculateInvRefMatrices early-outs unless the array size differs from the bone count,
	// so the stale inverses have to be dropped first or the NaN survives.
	Mesh->GetRefBasesInvMatrix().Empty();
	Mesh->CalculateInvRefMatrices();

	Mesh->MarkPackageDirty();

	UE_LOG(LogTemp, Display, TEXT("ResyncMeshRefPoseFromSkeleton: resynced %s from %s"),
		*Mesh->GetName(), *Skeleton->GetName());
	return true;
}
