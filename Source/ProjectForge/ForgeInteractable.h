// Base de todo lo que se usa con la tecla E en el mundo (puertas, vetas y árboles; estaciones de
// fabricación más adelante). El personaje busca el más cercano a su alcance y el HUD enseña su aviso.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "ForgeInteractable.generated.h"

class AForgeCharacter;
class AForgeVillager;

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
	// Lo mismo según quién lo usa: un tronco caído vale en toda su longitud y una veta dice qué te falta.
	virtual FVector GetInteractPointFor(const AActor* User) const;
	virtual FString GetInteractPromptFor(const AActor* User) const { return GetInteractPrompt(); }
	virtual bool CanInteract(const AActor* User) const { return true; }
	virtual void Interact(AActor* User) {}

	bool IsInReach(const AActor* User) const;

	// Vecino que atiende aquí, si hay (se apunta él mismo al empezar): también se usa desde donde está él.
	TWeakObjectPtr<AForgeVillager> Attendant;

protected:
	// Aviso de E: el de quien atiende o, si no hay nadie, este.
	FString PromptOr(const TCHAR* Alone) const;
	void AttendantTalks(const AForgeCharacter& Hero) const;
};
