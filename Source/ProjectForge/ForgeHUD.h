// HUD provisional de pruebas: vida, estamina, estado, carga del golpe, objetivo con vida y ruptura,
// números de daño, avisos de ataque enemigo, textos de defensa, salida y bolsa, plano de la mazmorra,
// pantalla de muerte y panel de pruebas (F10). La interfaz definitiva llega en el hito 15.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"

#include "ForgeHUD.generated.h"

namespace forge
{
class GatherRun;
}

class AForgeCharacter;
class FForgePause;

UCLASS()
class PROJECTFORGE_API AForgeHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	void AddDamageNumber(const FVector& WorldLocation, double Damage, bool bCritical, bool bFinisher, bool bBrokeGuard, bool bCounter = false, bool bWeakPoint = false);
	void AddFloatingText(const FVector& WorldLocation, const FString& Text, const FLinearColor& Color, float Scale);

	// Menú de pausa (Esc, ForgePauseMenu.h).
	FForgePause* GetPause() const { return Pause.Get(); }

private:
	struct FDamageNumber
	{
		FVector Location;
		FString Text;
		FLinearColor Color;
		float Scale = 1.f;
		double SpawnTime = 0.0;
	};

	void DrawBar(float X, float Y, float Width, float Fraction, const FLinearColor& Color, const FString& Label);
	void DrawBossBar(const AForgeCharacter* Hero);
	void DrawTargetInfo(const AForgeCharacter* Hero);
	void DrawDamageNumbers();
	void DrawEnemyWarnings();
	void DrawPanel(const AForgeCharacter* Hero);
	void DrawOuting(const AForgeCharacter* Hero, float X, float Y);
	void DrawDungeon(const AForgeCharacter* Hero);
	void DrawDeathScreen(const AForgeCharacter* Hero);
	void DrawCentered(const FString& Text, const FLinearColor& Color, float Y, float Scale);
	void DrawGathering(const AForgeCharacter* Hero);
	void DrawCrafting(const AForgeCharacter* Hero);
	void DrawStrikeBar(const AForgeCharacter* Hero, const forge::GatherRun& Run, float X, float Y, float W);
	void DrawQuest(const AForgeCharacter* Hero);
	void DrawVillagers(const AForgeCharacter* Hero);
	void DrawProgressNotices(const AForgeCharacter* Hero);
	void DrawAbilityBar(const AForgeCharacter* Hero);
	void DrawDifficultyIcons(const AForgeCharacter* Hero);
	static FLinearColor DifficultyColor(const AForgeCharacter* Hero, int32 EnemyLevel);

	TArray<FDamageNumber> DamageNumbers;
	bool bBossBar = false;  // La barra del jefe ocupa la parte de arriba
	// Menú lateral y barra de habilidades (Slate, ForgeMenu.cpp), encima del lienzo del HUD.
	TSharedPtr<SWidget> UiRoot;
	TSharedPtr<FForgePause> Pause;
};
