// Campamento o zona de reaparición de un tipo de enemigo (hito 8, GDD 5.1). Lo coloca create_test_zone.py en
// el mapa, lejos del pueblo: al empezar saca a sus miembros alrededor de su centro (con élites si se piden) y,
// cuando caen, los vuelve a poner en su sitio tras un tiempo de juego jugado, con el jugador lejos y sin que lo
// vea. Las zonas por oleadas (larvas) duermen hasta que llega el jugador. Las reglas están en forge::SpawnCamp.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "forge/Camp.h"

#include "ForgeEnemyCamp.generated.h"

class AForgeEnemy;

UCLASS()
class PROJECTFORGE_API AForgeEnemyCamp : public AActor
{
	GENERATED_BODY()

public:
	AForgeEnemyCamp();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void OnMemberDied(AForgeEnemy* Member);
	// Panel de pruebas: todos vuelven ya, vivos y en su puesto (o dormidos, si es de oleadas).
	void ResetCamp();
	FString DescribeState() const;
	// Lo que cuenta el vigía: cuántos hay en pie y el nivel del más bajo.
	int32 CountAlive() const;
	int32 GetZoneLevel() const;

	// ---- Lo rellena el script del mapa (por campamento) ----
	UPROPERTY(EditAnywhere, Category = "Forge|Campamento") FString ZoneName = TEXT("Campamento");
	UPROPERTY(EditAnywhere, Category = "Forge|Campamento") TSubclassOf<AForgeEnemy> EnemyClass;
	UPROPERTY(EditAnywhere, Category = "Forge|Campamento") int32 Count = 4;
	UPROPERTY(EditAnywhere, Category = "Forge|Campamento") float SpreadRadius = 500.f;   // cm alrededor del centro
	UPROPERTY(EditAnywhere, Category = "Forge|Campamento") int32 LevelOverride = 0;      // 0 = el nivel de su tipo
	UPROPERTY(EditAnywhere, Category = "Forge|Campamento") int32 EliteCount = 0;         // Los primeros N son élites
	UPROPERTY(EditAnywhere, Category = "Forge|Campamento") FString EliteTraits;          // «Caudillo», «Acorazado, Inamovible»…
	UPROPERTY(EditAnywhere, Category = "Forge|Campamento") bool bFirstDistracts = false;  // Manada: el primero no flanquea
	UPROPERTY(EditAnywhere, Category = "Forge|Campamento") float RespawnSeconds = 120.f;  // s de juego jugado
	UPROPERTY(EditAnywhere, Category = "Forge|Campamento") float MinPlayerDistance = 3000.f;
	UPROPERTY(EditAnywhere, Category = "Forge|Campamento") int32 Waves = 1;              // >1: zona por oleadas
	UPROPERTY(EditAnywhere, Category = "Forge|Campamento") float WaveDelay = 6.f;
	UPROPERTY(EditAnywhere, Category = "Forge|Campamento") float ActivationRadius = 2500.f;

private:
	bool IsCampVisibleToPlayer() const;
	FVector SlotLocation(int32 Index) const;

	UPROPERTY() TArray<TObjectPtr<AForgeEnemy>> Members;
	forge::SpawnCamp Camp;
	bool bSpawned = false;
};
