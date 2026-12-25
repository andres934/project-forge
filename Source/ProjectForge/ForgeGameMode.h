#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"

#include "forge/Enemy.h"
#include "forge/Loot.h"

#include "ForgeGameMode.generated.h"

class AForgeFeel;
class AForgeGraphics;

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

	// Efectos y sonidos del combate (ForgeFeel.h); nullptr al cargar.
	AForgeFeel* GetFeel() const { return Feel; }
	// Ajustes gráficos (ForgeGraphics.h); nullptr al cargar.
	AForgeGraphics* GetGraphics() const { return Graphics; }

	// Cuántos enemigos pueden atacar a la vez (ilustrativo 2–3, configurable por zona y dificultad).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") int32 MaxAttackTokens = 2;

	// Élites (5.3, hito 8): mejoras comunes y efecto de cada rasgo. PROVISIONAL.
	forge::EliteConfig GetEliteConfig() const;
	forge::LootConfig GetLootConfig() const;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Elites") float EliteHealthMultiplier = 1.8f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Elites") float EliteBreakMultiplier = 1.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Elites") int32 EliteTokenCost = 2;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Elites") int32 EliteLevelBonus = 2;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Elites") float ArmoredDamageTaken = 0.7f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Elites") float ArmoredBreakResistance = 1.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Elites") float FrenziedTelegraphScale = 0.8f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Elites") float FrenziedGapScale = 0.6f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Elites") float FrenziedRecoverScale = 0.6f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Elites") float ImmovableStabilityBonus = 40.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Elites") float ImmovableUnblockableChance = 0.35f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Elites") int32 VengefulHits = 3;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Elites") float WarlordRecoverScale = 0.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Elites") float EliteLootChanceMultiplier = 2.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Elites") int32 EliteLootExtraCount = 1;
	// Iconos de dificultad sobre los enemigos (5.2): hasta qué distancia se dibujan (cm).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Combate") float DifficultyIconRange = 4500.f;

private:
	UPROPERTY() TObjectPtr<AForgeFeel> Feel;
	UPROPERTY() TObjectPtr<AForgeGraphics> Graphics;
	forge::AttackDirector Director;
};
