#include "ForgeCounter.h"

#include "ForgeCharacter.h"

AForgeCounter::AForgeCounter()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Base"));
	InteractRadius = 230.f;
}

void AForgeCounter::Interact(AActor* User)
{
	if (AForgeCharacter* Hero = Cast<AForgeCharacter>(User))
	{
		Hero->OpenCounter(this);
		if (Hero->GetMenuTab() != EForgeMenuTab::None)
		{
			AttendantTalks(*Hero);  // Al cerrar con E no repite la frase
		}
	}
}
