// Punto del mapa que suena de vez en cuando: el fuego de la forja, la taberna, las gallinas, la campana… Qué suena está en
// forge::soundCatalog() y cuándo, en forge::AmbientClock. Los coloca Tools/Editor/village_life.py.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "forge/Village.h"

#include "ForgeSoundSpot.generated.h"

UCLASS(Config = Game)
class PROJECTFORGE_API AForgeSoundSpot : public AActor
{
	GENERATED_BODY()

public:
	AForgeSoundSpot();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// ---- Lo rellena el script del mapa ----
	UPROPERTY(EditAnywhere, Category = "Forge|Sonido") FString SoundId = TEXT("fuego");
	UPROPERTY(EditAnywhere, Category = "Forge|Sonido") float MinGap = 5.f;   // s entre un sonido y el siguiente
	UPROPERTY(EditAnywhere, Category = "Forge|Sonido") float MaxGap = 12.f;
	UPROPERTY(EditAnywhere, Category = "Forge|Sonido") float FirstDelay = 0.f;
	UPROPERTY(EditAnywhere, Category = "Forge|Sonido") float Volume = 1.f;

	// Volumen de todo el ambiente del pueblo, también el martillo y la sierra de los vecinos.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Sonido") float AmbienceVolume = 1.f;

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Forge|Sonido") int32 TimesPlayed = 0;  // Para las pruebas

private:
	TOptional<forge::AmbientClock> Clock;
	float Hearing = 0.f;  // cm: más lejos no se oye y no se gasta una voz
	float Wait = 0.f;
};
