// coding in UE almost makes me wish for a nuclear winter


#include "Core/Gadgets/Gadget_Base.h"
#include "Components/SphereComponent.h"
#include "Components/BoxComponent.h"
#include "Data/Items/Gadgets/Data_Gadget.h"
#include "Data/Items/Weapons/WeaponTypes.h"
#include "Vehicle_Base.h"
#include "Character_Base.h"
#include "Core/Weapons/LoadoutManager.h"
#include "Core/Weapons/VehicleLoadoutManager.h"
#include "Core/Weapons/Projectiles/Projectile_Base.h"
#include "Utilities/BS2FunctionLibrary.h"
#include "Utilities/DataManagerSubsystem.h"

// Sets default values
AGadget_Base::AGadget_Base()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;
	
	GadgetMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GadgetMeshComponent"));
	SetRootComponent(GadgetMeshComponent); 
	GadgetMeshComponent->SetSimulatePhysics(true);
}

// Called every frame
void AGadget_Base::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}

// Called when the game starts or when spawned
void AGadget_Base::BeginPlay()
{
	Super::BeginPlay();
	
	check (!GadgetInstanceStartingData.GadgetID.IsNone());
	if (UBS2FunctionLibrary::GetDataSubsystem(this)->IsDataReady())
	{
		Init_GadgetData();
	}
	else
	{
		UBS2FunctionLibrary::GetDataSubsystem(this)->OnDataReady.AddDynamic(this, &AGadget_Base::Init_GadgetData);
	}
}

#pragma region Factory/Initialization

void AGadget_Base::Init_GadgetData()
{
	GadgetData = UBS2FunctionLibrary::GetDataSubsystem(this)->GetGadgetDataRow(GadgetInstanceStartingData.GadgetID);
	
	Init_Gadget();
}

void AGadget_Base::Init_Gadget()
{
	Init_GadgetMesh();
	if (GadgetData->GadgetActivationData.bHasTriggerVolume)
	{
		Init_TriggerVolume();
	}
	
	if (GadgetData->TimeLimit > 0.f)
	{
		GetWorld()->GetTimerManager().SetTimer(GadgetState.GadgetTimeLimitTimer, this, &AGadget_Base::DestroyGadget, GadgetData->TimeLimit, false);
	}
	
	if (GadgetData->GadgetActivationData.ActivationMethods.Contains(EGadgetActivation::OnPlaced))
	{
		UseGadget();
	}
}

void AGadget_Base::Init_GadgetMesh()
{
	GadgetMeshComponent->SetStaticMesh(GadgetData->GadgetMesh.LoadSynchronous());
}

void AGadget_Base::Init_TriggerVolume()
{
	const FGadgetTriggerData& TriggerData = GadgetData->GadgetActivationData.TriggerData;
	
	switch (TriggerData.ShapeType)
	{
		case ECustomCollisionShapeType::Sphere:
		{
			TObjectPtr<USphereComponent> Sphere = NewObject<USphereComponent>(this);
			Sphere->SetSphereRadius(TriggerData.SphereRadius);
			GadgetState.TriggerVolume = Sphere;
			break;
		}
		case ECustomCollisionShapeType::Box:
		{
			TObjectPtr<UBoxComponent> Box = NewObject<UBoxComponent>(this);
			Box->SetBoxExtent(TriggerData.BoxExtent);
			GadgetState.TriggerVolume = Box;
			break;
		}
	}
	
	GadgetState.TriggerVolume->SetupAttachment(GadgetMeshComponent);
	GadgetState.TriggerVolume->RegisterComponent();
	
	GadgetState.TriggerVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	GadgetState.TriggerVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	GadgetState.TriggerVolume->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	GadgetState.TriggerVolume->SetGenerateOverlapEvents(true);

	GadgetState.TriggerVolume->OnComponentBeginOverlap.AddDynamic(this, &AGadget_Base::OnTriggerBeginOverlap);
	GadgetState.TriggerVolume->OnComponentEndOverlap.AddDynamic(this, &AGadget_Base::OnTriggerEndOverlap);
}

#pragma endregion

void AGadget_Base::UseGadget()
{
	if (GadgetData->GadgetActivationData.bHasTriggerVolume)
	{
		TArray<AActor*> OverlappingActors;
		GadgetState.TriggerVolume->GetOverlappingActors(OverlappingActors);
		for (AActor* Actor : OverlappingActors)
		{
			if (!GetIsEligibleTarget(Actor))	{ continue; }

			switch (GetActorObjectType(Actor))
			{
				case ECoreObjectType::Character:
					ApplyEffectToCharacter(Cast<ACharacter_Base>(Actor));
					break;
			}
		}
	}
	
	GadgetState.CurrentNumOfUses++;
	if (GadgetData->MaxUsages > 0 && GadgetState.CurrentNumOfUses >= GadgetData->MaxUsages)
	{
		DestroyGadget();
	}
}

void AGadget_Base::DestroyGadget()
{
	K2_DestroyActor();
}

void AGadget_Base::ApplyEffectToCharacter(ACharacter_Base* Character)
{
	for (const FGadgetEffectData& EffectData : GadgetData->GadgetEffects)
	{
		if (!EffectData.WeaponStateModifiers.IsEmpty())
		{
			Character->LoadoutManager->ApplyWeaponStateModifiers(EffectData.WeaponStateModifiers);
		}
	}
}

void AGadget_Base::OnTriggerBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	UE_LOG(LogTemp, Warning, TEXT("[Gadget_Base::OnTriggerBeginOverlap]"));
	//if OtherActor not eligible target, return early
	
	if (!GadgetData->GadgetActivationData.ActivationMethods.Contains(EGadgetActivation::OnOverlap) || !GetIsEligibleTarget(OtherActor)) { return; }
	if (!GetIsEligibleTarget(OtherActor))	{ return; }
	if (GadgetData->GadgetActivationData.TickInterval <= 0.f)
	{
		UseGadget();
		return;
	}
	
	if (!GetWorld()->GetTimerManager().IsTimerActive(GadgetState.GadgetTickTimer))
	{
		GetWorld()->GetTimerManager().SetTimer(GadgetState.GadgetTickTimer, this, &AGadget_Base::UseGadget, GadgetData->GadgetActivationData.TickInterval, true);
	}
}

void AGadget_Base::OnTriggerEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	TArray<AActor*> StillOverlapping;
	GadgetState.TriggerVolume->GetOverlappingActors(StillOverlapping);
	if (StillOverlapping.IsEmpty())
	{
		GetWorld()->GetTimerManager().ClearTimer(GadgetState.GadgetTickTimer);
	}
}

ECoreObjectType AGadget_Base::GetActorObjectType(AActor* Actor)
{
	if (Actor->IsA<ACharacter_Base>()) { return ECoreObjectType::Character; }
	if (Actor->IsA<AVehicle_Base>()) { return ECoreObjectType::Vehicle; }
	if (Actor->IsA<AProjectile_Base>()) { return ECoreObjectType::Munition; }
	
	return ECoreObjectType::None;
}

bool AGadget_Base::GetIsEligibleTarget(AActor* Actor)
{
	check (Actor);
	
	for (ECoreObjectType ObjectType : GadgetData->GadgetActivationData.TriggerData.EligibleObjects)
	{
		if (GetActorObjectType(Actor) == ObjectType)
		{
			return true;
		}
	}
	return false;	
}

