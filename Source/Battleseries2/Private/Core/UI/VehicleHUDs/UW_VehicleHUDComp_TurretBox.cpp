#include "Core/UI/VehicleHUDs/UW_VehicleHUDComp_TurretBox.h"
#include "Components/Image.h"
#include "Components/CanvasPanelSlot.h"

void UUW_VehicleHUDComp_TurretBox::UpdateOrientationPosition_Pitch(float Pitch)
{
	float InversePitch = Pitch * -1.0f;
	Img_OrientationMarker->SetRenderTranslation(FVector2D(Img_OrientationMarker->GetRenderTransform().Translation.X, InversePitch));
}

void UUW_VehicleHUDComp_TurretBox::UpdateOrientationPosition_Rotation(float Rotation)
{
	Img_OrientationMarker->SetRenderTranslation(FVector2D(Rotation, Img_OrientationMarker->GetRenderTransform().Translation.Y));
}
