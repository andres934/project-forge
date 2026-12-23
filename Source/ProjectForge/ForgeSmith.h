// Herrero del pueblo (hito 10, GDD 4.1): da el encargo guiado de la primera arma, a elegir, y revela gratis las propiedades
// ocultas del equipo. El cuerpo, el nombre y la frase son los de cualquier vecino.
#pragma once

#include "CoreMinimal.h"
#include "ForgeVillager.h"

#include "ForgeSmith.generated.h"

UCLASS(Config = Game)
class PROJECTFORGE_API AForgeSmith : public AForgeVillager
{
	GENERATED_BODY()

public:
	AForgeSmith();
	virtual void Interact(AActor* User) override;
};
