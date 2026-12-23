#include "ForgeSmith.h"

#include "ForgeCharacter.h"

AForgeSmith::AForgeSmith()
{
	VillagerId = TEXT("herrero");
	InteractRadius = 200.f;
}

void AForgeSmith::Interact(AActor* User)
{
	if (AForgeCharacter* Hero = Cast<AForgeCharacter>(User))
	{
		const bool bWasOpen = Hero->GetMenuTab() == EForgeMenuTab::Smith;
		Hero->TalkToSmith(this);
		if (!bWasOpen)
		{
			Talk(*Hero);
		}
	}
}
