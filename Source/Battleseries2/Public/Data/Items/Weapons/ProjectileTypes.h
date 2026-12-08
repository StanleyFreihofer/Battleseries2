#pragma once

#include "CoreMinimal.h"
#include "ProjectileTypes.generated.h"

class AStaticMeshActor;

USTRUCT(BlueprintType)
struct FMunition_PreFlightContext
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)				// If null, this projectile is unmounted and goes to world 0 when released
	UPrimitiveComponent* AttachedComponent = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)				// Socket or hardpoint name on the attached component
	FName AttachSocket = NAME_None;
};

USTRUCT(BlueprintType)
struct FBaseMunitionState
{
	GENERATED_BODY()
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)			//use to look up damage and what not
	FName MunitionID = NAME_None;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	TWeakObjectPtr<class APlayerState> InstigatorPlayerState = nullptr;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)     //the initial location of the projectile (muzzle location)
	FVector FireOrigin = FVector();
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	TArray<AActor*> IgnoredActors;				//differentiate between actors that can hit/end life and actors to damage?
};

USTRUCT(BlueprintType)
struct FSimMunition_Runtime
{
	GENERATED_BODY()
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	FBaseMunitionState BaseMunitionState = FBaseMunitionState();

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	TWeakObjectPtr<AStaticMeshActor> MunitionMesh = nullptr;

	//movement state (updated everytick)
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	FVector CurrentLocation = FVector();
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	FVector CurrentVelocity = FVector();
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	float GravityScale = 0.0f;
};

USTRUCT(BlueprintType)
struct FMunitionProjectile_Runtime
{
	GENERATED_BODY()
	
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	FBaseMunitionState BaseMunitionState = FBaseMunitionState();

	//movement state (updated everytick)
	UPROPERTY(EditAnywhere, BlueprintReadWrite)     //the initial location of the projectile (usually while flight, the location to compare to)
	FVector InitialLocation = FVector();

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite)
	FVector HomingTargetPoint = FVector();

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float GravityScale = 0.0f;

	//Flight Plan State
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 FlightStageIndex = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float CurrentStageTimer = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FMunition_PreFlightContext PreFlightContext = FMunition_PreFlightContext();
};