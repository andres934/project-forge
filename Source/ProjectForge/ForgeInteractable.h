// Base de todo lo que se usa con la tecla E en el mundo (puertas ahora; palancas, cofres, estaciones de
// fabricación más adelante). El personaje busca el más cercano a su alcance y el HUD enseña su aviso.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "ForgeInteractable.generated.h"

UCLASS(Abstract, Config = Game)
class PROJECTFORGE_API AForgeInteractable : public AActor
{
	GENERATED_BODY()

public:
	// Distancia (cm, en horizontal) desde la que se puede usar.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Interaccion") float InteractRadius = 250.f;

	// Punto desde el que se mide la distancia (por defecto, la posición del actor).
	virtual FVector GetInteractPoint() const { return GetActorLocation(); }
	// Texto del aviso, sin la tecla: «abrir la puerta».
	virtual FString GetInteractPrompt() const { return TEXT("usar"); }
	virtual bool CanInteract(const AActor* User) const { return true; }
	virtual void Interact(AActor* User) {}

	bool IsInReach(const AActor* User) const;
};
