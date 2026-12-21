// Mostrador del pueblo (hito 11, GDD 3.2 y 9.4): el puesto del comerciante o el almacén, que se usan con E.
// Lo coloca create_test_zone.py; el cuerpo del comerciante es la forma gris del mapa hasta que haya personajes (hito 15).
#pragma once

#include "CoreMinimal.h"
#include "ForgeInteractable.h"

#include "ForgeCounter.generated.h"

UCLASS(Config = Game)
class PROJECTFORGE_API AForgeCounter : public AForgeInteractable
{
	GENERATED_BODY()

public:
	AForgeCounter();
	virtual FString GetInteractPrompt() const override { return IsMerchant() ? TEXT("comerciar") : TEXT("abrir el almacen"); }
	virtual void Interact(AActor* User) override;

	bool IsMerchant() const { return CounterId == TEXT("comerciante"); }

	UPROPERTY(EditAnywhere, Category = "Forge|Mostrador") FString CounterId = TEXT("comerciante");  // comerciante | almacen
};
