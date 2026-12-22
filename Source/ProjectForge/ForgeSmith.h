// Herrero del pueblo (hito 10, GDD 4.1): da el encargo guiado de la primera arma, a elegir, y revela gratis las propiedades
// ocultas del equipo. El cuerpo es la forma gris del mapa hasta que haya personajes (hito 15).
#pragma once

#include "CoreMinimal.h"
#include "ForgeInteractable.h"

#include "ForgeSmith.generated.h"

UCLASS(Config = Game)
class PROJECTFORGE_API AForgeSmith : public AForgeInteractable
{
	GENERATED_BODY()

public:
	AForgeSmith();
	virtual FString GetInteractPrompt() const override { return TEXT("hablar con el herrero"); }
	virtual void Interact(AActor* User) override;
};
