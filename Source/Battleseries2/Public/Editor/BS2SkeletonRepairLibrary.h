#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BS2SkeletonRepairLibrary.generated.h"

class USkeleton;
class USkeletalMesh;

/**
 * Repair helper for reference-pose data the editor's normal property path cannot touch.
 *
 * Editing a bone transform in the Skeleton Editor runs the NaN diagnostics and then rebuilds
 * the ref bases from the singular matrix being replaced. When the value being replaced IS NaN
 * both of those are fatal, which is why a skeleton carrying NaN in its reference pose cannot
 * be repaired from the Details panel.
 *
 * These functions write the reference pose through FReferenceSkeletonModifier and mark the
 * package dirty WITHOUT PostEditChangeProperty, so neither path runs. Reference bases are
 * rebuilt from the corrected, finite values the next time the asset is loaded.
 */
UCLASS()
class BATTLESERIES2_API UBS2SkeletonRepairLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Writes a finite reference-pose transform onto BoneName.
	 * Rotation is preserved from the existing pose when it is finite, otherwise set to identity.
	 * Returns false if the bone is not in the reference skeleton or the input is non-finite.
	 */
	UFUNCTION(BlueprintCallable, Category = "BS2|Repair")
	static bool SetRefPoseBoneTransform(USkeleton* Skeleton, FName BoneName, FVector Translation, FVector Scale);

	/** True when the bone's reference-pose translation, rotation and scale are all finite. */
	UFUNCTION(BlueprintCallable, Category = "BS2|Repair")
	static bool IsRefPoseBoneTransformFinite(USkeleton* Skeleton, FName BoneName);

	/**
	 * Copies the Skeleton asset's reference pose onto the mesh's OWN embedded ref skeleton.
	 * USkeletalMesh::GetRefSkeleton() returns a per-mesh copy that the Skeleton asset never
	 * feeds (SkeletalMesh.h:2032), so repairing the skeleton alone leaves every mesh holding
	 * its own bad copy - which is what the Skeleton Editor's bone Details panel reads.
	 * Also drops and rebuilds the mesh's ref-basis inverse matrices, which otherwise keep
	 * their stale NaN values because CalculateInvRefMatrices early-outs when the array size
	 * already matches the bone count.
	 * Refuses (returns false) if the two skeletons differ in bone count or bone names.
	 */
	UFUNCTION(BlueprintCallable, Category = "BS2|Repair")
	static bool ResyncMeshRefPoseFromSkeleton(USkeletalMesh* Mesh);
};
