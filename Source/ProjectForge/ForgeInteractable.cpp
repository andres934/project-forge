#include "ForgeInteractable.h"

#include "ForgeVillager.h"

FVector AForgeInteractable::GetInteractPointFor(const AActor* User) const
{
	const FVector Own = GetInteractPoint();
	if (const AForgeVillager* Who = User ? Attendant.Get() : nullptr)
	{
		const FVector From = User->GetActorLocation();
		if (FVector::DistSquared2D(Who->GetActorLocation(), From) < FVector::DistSquared2D(Own, From))
		{
			return Who->GetActorLocation();
		}
	}
	return Own;
}

FString AForgeInteractable::PromptOr(const TCHAR* Alone) const
{
	const AForgeVillager* Who = Attendant.Get();
	return Who ? Who->GetInteractPrompt() : FString(Alone);
}

void AForgeInteractable::AttendantTalks(const AForgeCharacter& Hero) const
{
	if (AForgeVillager* Who = Attendant.Get())
	{
		Who->Talk(Hero);
	}
}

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
