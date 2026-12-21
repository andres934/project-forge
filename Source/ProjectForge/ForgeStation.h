// Estación de fabricación del pueblo (hito 10, GDD 1.2.4.1): horno (fundir), yunque (forjar) y banco de carpintero.
// La coloca create_test_zone.py junto al modelo que se ve; este actor pone el uso con E y las brasas del horno.
#pragma once

#include "CoreMinimal.h"
#include "ForgeInteractable.h"

#include "forge/Crafting.h"

#include "ForgeStation.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;

UCLASS(Config = Game)
class PROJECTFORGE_API AForgeStation : public AForgeInteractable
{
	GENERATED_BODY()

public:
	AForgeStation();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	virtual FString GetInteractPrompt() const override;
	virtual void Interact(AActor* User) override;

	forge::CraftStation GetKind() const;
	// Alguien trabaja aquí: el horno se aviva.
	void SetWorking(bool bWorking) { bBusy = bWorking; }
	// Un golpe del martillo: chispazo de luz en el yunque.
	void OnHammer();

	// ---- Lo rellena el script del mapa ----
	UPROPERTY(EditAnywhere, Category = "Forge|Estacion") FString StationId = TEXT("yunque");  // horno | yunque | banco
	UPROPERTY(EditAnywhere, Category = "Forge|Estacion") float StandDistance = 90.f;           // cm del punto de trabajo
	UPROPERTY(EditAnywhere, Category = "Forge|Estacion") FVector GlowOffset = FVector(0.f, 0.f, 60.f);
	UPROPERTY(EditAnywhere, Category = "Forge|Estacion") FVector EmberSize = FVector(60.f, 60.f, 12.f);

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Glow;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Embers;
	bool bBusy = false;
	float Heat = 0.f;
	float Phase = 0.f;
};
