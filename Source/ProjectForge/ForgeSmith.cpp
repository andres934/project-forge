#include "ForgeSmith.h"

#include "ForgeCharacter.h"

AForgeSmith::AForgeSmith()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Base"));
	InteractRadius = 200.f;
}

void AForgeSmith::Interact(AActor* User)
{
	if (AForgeCharacter* Hero = Cast<AForgeCharacter>(User))
	{
		Hero->TalkToSmith(this);
	}
}
