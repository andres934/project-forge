// Ajustes gráficos en el mundo (25 dic). Las reglas (qué elemento apaga cada calidad) están en forge/Graphics.h; aquí se
// aplican: luz y sombras del motor, un volumen de imagen propio, la niebla de la mazmorra y los parámetros de los
// materiales (colección MPC_Grafica, Tools/Editor/graphics_params.py). No toca el mapa: todo se pone al empezar y se
// deshace al acabar. Se guardan en GameUserSettings.ini, aparte de la partida.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "forge/Graphics.h"

#include "ForgeGraphics.generated.h"

class APostProcessVolume;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UMaterialParameterCollection;
class USkyLightComponent;

UCLASS(Config = Game)
class PROJECTFORGE_API AForgeGraphics : public AActor
{
	GENERATED_BODY()

public:
	AForgeGraphics();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	static AForgeGraphics* Get(const UObject* Context);

	const forge::GraphicsChoice& GetChoice() const { return Choice; }
	forge::GraphicsConfig GetConfig() const { return {MediumOff, LowOff}; }
	// Aplica al momento, también en pausa. bSave: guardarlo para la próxima vez.
	void SetChoice(const forge::GraphicsChoice& Wanted, bool bSave);
	// La imagen anterior a estas mejoras, para comparar (ForgeGraphicsBench).
	void SetOriginal(bool bOn);
	// Fotogramas por segundo reales, suavizados; valen también en pausa.
	float GetFps() const { return SmoothedSeconds > 0.f ? 1.f / SmoothedSeconds : 0.f; }

	// Cuántos elementos, empezando por el que más consume, apaga cada calidad.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Grafica") int32 MediumOff = 2;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Grafica") int32 LowOff = 7;

	// Intensidades con cada elemento activado. PROVISIONALES.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Grafica") float OcclusionStrength = 0.6f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Grafica") float OcclusionRadius = 80.f;     // cm
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Grafica") float BloomStrength = 0.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Grafica") float DecorGlow = 0.75f;          // Ventanas y adornos, para que mande lo importante
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Grafica") float RimStrength = 1.1f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Grafica") float RimStrengthDungeon = 0.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Grafica") float ShadeFillWithBounce = 0.6f; // Relleno a mano del pueblo cuando ya hay luz rebotada
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Grafica") float DungeonFogDensity = 0.03f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Grafica") float DungeonBounce = 0.45f;        // Luz rebotada en la mazmorra: entera, las luces violetas lo tiñen todo
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Grafica") float DungeonFogDistance = 6000.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Grafica") float DungeonBelow = -10000.f;    // Por debajo de esta altura (cm) es la mazmorra

private:
	void Apply();
	void ApplyEngine(bool bBounce, bool bSoftShadows);
	void ApplyImage();
	void ApplyFog();
	void ApplyMaterials();
	void SetCVar(const TCHAR* Name, int32 Value);
	void RestoreEngine();
	bool IsHeroInDungeon() const;
	bool Has(forge::GraphicsElement Element) const { return !bOriginal && Choice.on(Element); }

	forge::GraphicsChoice Choice;
	bool bOriginal = false;
	bool bInDungeon = false;
	float SmoothedSeconds = 0.f;
	double LastTime = 0.0;
	double NextCheck = 0.0;

	UPROPERTY() TObjectPtr<APostProcessVolume> Image;
	UPROPERTY() TObjectPtr<UMaterialParameterCollection> Params;
	TWeakObjectPtr<UExponentialHeightFogComponent> Fog;
	TWeakObjectPtr<UDirectionalLightComponent> Sun;
	TWeakObjectPtr<USkyLightComponent> Sky;

	// Lo que había antes de tocar nada.
	struct FFogBefore
	{
		float Density = 0.f, Start = 0.f, MaxOpacity = 1.f, SunScatter = 1.f, SkyScatter = 1.f;
		bool bVolumetric = false;
	} FogBefore;
	TMap<FString, FString> CVarsBefore;
	TArray<int32> LevelsBefore;
};
