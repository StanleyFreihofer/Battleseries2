// Fill out your copyright notice in the Description page of Project Settings.

#include "Core/PlayerController_Base.h"
#include "Blueprint/UserWidget.h"
#include "Utilities/HUDSubsystem.h"
#include "Utilities/DataManagerSubsystem.h"
#include "Data/Data_Customization.h"
#include "Utilities/BS2FunctionLibrary.h"

void APlayerController_Base::BeginPlay()
{
	Super::BeginPlay();
	Init_CustomizationScreen();
}

void APlayerController_Base::Init_CustomizationScreen()
{
	UDA_CustomizationDefaults* CustDefaults = UBS2FunctionLibrary::GetDataSubsystem(GetGameInstance())->GetCustomizationDefaults();
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	// This tells Unreal: "Put it exactly where I said, even if it's inside a wall"
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	PreviewStageActor = GetWorld()->SpawnActor<ALoadoutPreviewStage>(CustDefaults->PreviewStageClass, CustDefaults->PreviewSpawnTransform, SpawnParams);
}

void APlayerController_Base::EnterCustomizationScreen()
{
	LastViewTarget = GetViewTarget();

	UDA_CustomizationDefaults* CustDefaults = UBS2FunctionLibrary::GetDataSubsystem(this)->GetCustomizationDefaults();
	UBS2FunctionLibrary::GetHUDSubsystem(GetLocalPlayer())->SpawnCustomizationUI(CustDefaults->CustomizationWidgetClass);
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(UBS2FunctionLibrary::GetHUDSubsystem(GetLocalPlayer())->CustomizationWidget->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	bShowMouseCursor = true;
	UBS2FunctionLibrary::GetHUDSubsystem(GetLocalPlayer())->CustomizationWidget->Init_Customization(PreviewStageActor);		

	SetViewTarget(PreviewStageActor->GetCurrentPreviewCameraActor());
}

void APlayerController_Base::ExitCustomizationScreen()
{
	SetViewTarget(LastViewTarget.Get());
	UBS2FunctionLibrary::GetHUDSubsystem(GetLocalPlayer())->RemoveCustomizationWidget();
	FInputModeGameOnly InputMode;
	SetInputMode(InputMode);
	bShowMouseCursor = false;
}

void APlayerController_Base::EnterSpawnScreen()
{
}
