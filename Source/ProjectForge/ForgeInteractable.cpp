#include "ForgeInteractable.h"

bool AForgeInteractable::IsInReach(const AActor* User) const
{
	if (!User || !CanInteract(User))
	{
		return false;
	}
	const FVector Point = GetInteractPointFor(User);
	const FVector From = User->GetActorLocation();
	return FVector::Dist2D(Point, From) <= InteractRadius && FMath::Abs(Point.Z - From.Z) < 250.f;
}
