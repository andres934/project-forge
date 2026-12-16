#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"

#include "forge/Enemy.h"

#include "ForgeGameMode.generated.h"

// Modo de juego de la zona de pruebas. Lleva el director de combate (fichas de ataque, GDD 2.5).
UCLASS(Config = Game)
class PROJECTFORGE_API AForgeGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AForgeGameMode();
	virtual void BeginPlay() override;

	forge::AttackDirector& GetDirector() { return Director; }
	const forge::AttackDirector& GetDirector() const { return Director; }

	// Cuántos enemigos pueden atacar a la vez (ilustrativo 2–3, configurable por zona y dificultad).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") int32 MaxAttackTokens = 2;

private:
	forge::AttackDirector Director;
};
