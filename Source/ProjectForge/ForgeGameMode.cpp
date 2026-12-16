#include "ForgeGameMode.h"

#include "ForgeCharacter.h"
#include "ForgeHUD.h"

AForgeGameMode::AForgeGameMode()
{
	DefaultPawnClass = AForgeCharacter::StaticClass();
	HUDClass = AForgeHUD::StaticClass();
}
