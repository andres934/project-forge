#include "ForgeGameMode.h"

#include "ForgeCharacter.h"
#include "ForgeHUD.h"

AForgeGameMode::AForgeGameMode()
{
	DefaultPawnClass = AForgeCharacter::StaticClass();
	HUDClass = AForgeHUD::StaticClass();
}

void AForgeGameMode::BeginPlay()
{
	Super::BeginPlay();
	Director.setCapacity(MaxAttackTokens);
}
