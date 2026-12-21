// Mazmorra de anomalía en el mundo (hito 13): coloca las piezas que decide forge::DungeonLayout, saca a los enemigos de
// cada sala cuando se puede llegar a ella y mueve los sellos según forge::DungeonRun. Se construye al entrar y se
// destruye al salir, lejos de la zona y bajo su suelo, así que no toca el mapa.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "forge/DungeonLayout.h"

#include "ForgeDungeon.generated.h"

class AForgeCharacter;
class AForgeChest;
class AForgeDungeonSeal;
class AForgeEnemy;
class AForgeRift;
class UInstancedStaticMeshComponent;

UCLASS(Config = Game)
class PROJECTFORGE_API AForgeDungeon : public AActor
{
	GENERATED_BODY()

public:
	AForgeDungeon();
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	// Levanta la mazmorra en curso del personaje. Se llama una vez, justo después de crear el actor.
	void Build(AForgeCharacter* Hero);
	// El jugador ha muerto: los vivos vuelven a su puesto enteros y los de la arena, todos.
	void ResetEnemies();
	// Panel de pruebas: da por limpia una sala (sin botín).
	void ForceClear(int32 Room);

	// Posición en el mundo de un punto del plano, a la altura del suelo más Up.
	FVector ToWorld(double X, double Y, double Up = 0.0) const { return GetActorLocation() + FVector(X, Y, Up); }

	UPROPERTY(Config, EditAnywhere, Category = "Forge|Mazmorra") FVector Origin = FVector(0.f, 100000.f, -20000.f);
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Mazmorra") float RoomLightCandelas = 80.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Mazmorra") float CorridorLightCandelas = 20.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Mazmorra") float TrapSafeSeconds = 2.2f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Mazmorra") float TrapWarningSeconds = 0.9f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Mazmorra") float TrapActiveSeconds = 0.6f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Mazmorra") float TrapDamageShare = 0.18f;  // De la vida máxima

private:
	struct FMember
	{
		TWeakObjectPtr<AForgeEnemy> Enemy;
		int32 Room = -1;
		bool bFallen = false;
	};

	void BuildPieces(const forge::DungeonLayout& Layout);
	void BuildLights(const forge::DungeonLayout& Layout);
	void AddLight(const FVector& Local, const FLinearColor& Color, float Candelas, float Radius);
	void SpawnEnemies(const forge::DungeonLayout& Layout);
	void WakeRoom(int32 Room);
	void UpdateSeals(bool bInstant);
	void ShowFinish();  // Cofre de la arena y grieta de salida
	template <typename T> T* SpawnPart(const FVector& Where, float Yaw);

	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> PieceMeshes;
	UPROPERTY() TArray<TObjectPtr<AForgeDungeonSeal>> Seals;  // En el orden de los pasillos
	UPROPERTY() TArray<TObjectPtr<AActor>> Parts;             // Todo lo que hay que destruir con ella
	UPROPERTY() TObjectPtr<AForgeChest> FinalChest;
	UPROPERTY() TObjectPtr<AForgeRift> FinalRift;
	TWeakObjectPtr<AForgeCharacter> HeroRef;
	TArray<FMember> Members;
	TSet<int32> Awake;
	bool bBuilt = false;
};
