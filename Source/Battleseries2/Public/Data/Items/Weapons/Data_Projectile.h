// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "NiagaraSystem.h"
#include "Data/Items/Weapons/ProjectileEnums.h"
#include "Data/Core/Combat/Data_Combat.h"
#include "Data_Projectile.generated.h"

/**
 * munitions/projectiles
 */

USTRUCT(BlueprintType)
struct FMunitionVisualData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TSoftObjectPtr<UStaticMesh> MunitionMesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TSoftObjectPtr<UNiagaraSystem> RocketExhaust = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FVector ExhaustLocationOffset = FVector();

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TSoftObjectPtr<UNiagaraSystem> ImpactVFX = nullptr;

	//vfx
	//tracer?
	//UI?
	//audio?
};

USTRUCT(BlueprintType)
struct FMunitionFunctionalityData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool UseMunitionPOV = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool ControlMunition = false;
};

USTRUCT(BlueprintType)
struct FMunitionBehaviorData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EMunitionLimit MunitionLimit = EMunitionLimit::NoLimits;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float InitialLifeSpan = 0.0f;
};

USTRUCT(BlueprintType)
struct FFlightParameters
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float InitialSpeed = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float MaxSpeed = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Acceleration = 0.0f; 

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float GravityScale = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float PitchForce = 0.0f;
};

USTRUCT(BlueprintType)
struct FMunitionFlightStage
{
	GENERATED_BODY()

	// --- BEHAVIOR ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Guidance", meta = (ToolTip = "The algorithm to use (Ballistic, Homing, WireGuided, etc.)"))
	EMunitionBehavior BehaviorType = EMunitionBehavior::BallisticTrajectory;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ToolTip = "what the projectile does when it hits something during this stage"))
	EImpactResponse ImpactResponse = EImpactResponse::Detonate;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Guidance", meta = (ToolTip = "e.g., Thrust duration, Turn Rate, Max Speed"))
	FFlightParameters GuidanceParams = FFlightParameters(); 

	// --- PRIMARY TRANSITION ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Transition", meta = (ToolTip = "under what conditions/when to move to the next stage"))
	ETransitionCondition PrimaryTransitionCondition = ETransitionCondition(); 

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Transition")
	float RequiredValue = 0.0f; // e.g., 5.0 seconds, 100 meters, 0.8 lock quality

	// --- CONTINGENCY (FAILURE) ---
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contingency")
	EContingencyType FailureTrigger = EContingencyType::None; // If Lock is lost, Fuel is empty, etc.

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contingency")
	int32 ContingencyStageIndex = INDEX_NONE; // The index to jump to on failure (e.g., jump to Self-Destruct stage)
};

USTRUCT(BlueprintType)
struct FActorMunitionData
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EMunitionCategory MunitionCategory = EMunitionCategory::Bullet;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FMunitionBehaviorData MunitionBehaviorData = FMunitionBehaviorData();

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray <FMunitionFlightStage> MunitionFlightPlan;
};

USTRUCT(BlueprintType)
struct FBaseMunitionDamageData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ToolTip = "weapons 'raw' damage without any falloff"))
	float BaseDamage = 0.0f;			
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TMap<EArmorType, float> ArmorDamageMultipliers;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<UCurveFloat> DamageDropoffCurve = nullptr;
	
	//penetration

	float GetDamageAtDistance(float Distance) const
	{
		if (DamageDropoffCurve)
		{
			// If the curve exists, it defines the Max/Min behavior entirely
			return DamageDropoffCurve->GetFloatValue(Distance);
		}
		return BaseDamage;
	}
	
	float CalculateFinalBaseDamage(float Distance, EArmorType ArmorTypeHit) const
	{
		const float Damage = GetDamageAtDistance(Distance);
		const float ArmorDmgMultiplier = ArmorDamageMultipliers.FindRef(ArmorTypeHit);
		return Damage * ArmorDmgMultiplier;
	}
	
	//radial/splash damage?
};

USTRUCT(BlueprintType)
struct FExplosiveDamageData
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ToolTip = "full BaseDamage is dealt to anything within this radius of the blast origin"))
	float InnerRadius = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ToolTip = "damage falls off between InnerRadius and this — nothing takes damage beyond it"))
	float OuterRadius = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ToolTip = "damage dealt exactly at OuterRadius, before it drops to zero"))
	float MinimumDamage = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ToolTip = "1.0 = linear falloff between the radii; higher = sharper dropoff near InnerRadius"))
	float DamageFalloffExponent = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ToolTip = "multiplies BaseDamage specifically when this munition directly impacts a target, rather than just being in blast range"))
	float DirectHitDamageMultiplier = 1.0f;
};

USTRUCT(BlueprintType)
struct FMunitionDamageData
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EDamageCategory DamageCategory = EDamageCategory::Ballistic;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FBaseMunitionDamageData BaseDamageData = FBaseMunitionDamageData();
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "DamageCategory == EDamageCategory::Explosive", EditConditionHides))
	FExplosiveDamageData ExplosiveDamageData = FExplosiveDamageData();
};

USTRUCT(BlueprintType)
struct FMunitionData : public FTableRowBase
{
	GENERATED_BODY()
		
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FText MunitionDisplayName = FText::GetEmpty();

	UPROPERTY(EditAnywhere, BlueprintReadOnly)	
	EMunitionType MunitionType = EMunitionType::SimProjectile;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FMunitionVisualData MunitionVisualData = FMunitionVisualData();
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FMunitionDamageData MunitionDamageData = FMunitionDamageData();
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditConition = "MunitionType == EMunitionType::ActorProjectile", EditConditionHides))
	FActorMunitionData ActorMunitionData = FActorMunitionData();

};