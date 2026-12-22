// Veta o árbol que se puede recolectar (hito 9, GDD 1.2.3 y 4.3). Lo coloca create_test_zone.py junto al modelo que
// ya se ve en el mapa (roca o árbol, gris o de terceros): este actor pone las reglas, el mineral de color en las
// vetas, la caída y el tocón de los árboles y la reaparición. Las reglas están en forge::ResourceNode.
#pragma once

#include "CoreMinimal.h"
#include "ForgeInteractable.h"

#include "forge/Gathering.h"

#include "ForgeResourceNode.generated.h"

class AForgeCharacter;
class UStaticMeshComponent;

UCLASS(Config = Game)
class PROJECTFORGE_API AForgeResourceNode : public AForgeInteractable
{
	GENERATED_BODY()

public:
	AForgeResourceNode();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	virtual FVector GetInteractPointFor(const AActor* User) const override;
	virtual FString GetInteractPromptFor(const AActor* User) const override;
	virtual bool CanInteract(const AActor* User) const override;
	virtual void Interact(AActor* User) override;

	// Punto desde el que se mide el alcance si User estuviera en From: tronco, árbol o superficie de la roca.
	FVector GetWorkPoint(const AActor* User, const FVector& From) const;

	const forge::ResourceDef* GetDef() const { return Def; }
	forge::NodeState GetState() const { return Node.state(); }
	bool IsTree() const { return Def && Def->isTree(); }
	double GetPreciseShare() const { return Node.preciseShare(); }
	// Distancia (cm) a la que se planta el personaje para golpear.
	float GetStandDistance() const { return IsTree() ? TreeStandDistance : VeinStandDistance; }

	// Altura (cm sobre la base) de la roca en ese punto, con la forma que se ve; 0 si ahí no hay roca.
	float GetRockHeightAt(const FVector& Where) const;

	// Un golpe de la herramienta ha llegado: el modelo tiembla.
	void OnToolImpact();
	// Secuencia de golpes completada: la veta se agota; el árbol cae hacia el lado contrario al jugador.
	void OnStrikesDone(AForgeCharacter* Hero, double PreciseShare);
	// Tronco procesado: desaparece y queda el tocón.
	void OnProcessed();
	// Panel de pruebas: vuelve a estar entero.
	void ResetNode();

	// ---- Lo rellena el script del mapa ----
	UPROPERTY(EditAnywhere, Category = "Forge|Recurso") FString ResourceId = TEXT("veta_cobre");
	UPROPERTY(EditAnywhere, Category = "Forge|Recurso") TObjectPtr<AActor> Model;  // Roca o árbol que se ve
	UPROPERTY(EditAnywhere, Category = "Forge|Recurso") TObjectPtr<AActor> Trunk;  // Tronco invisible con colisión
	UPROPERTY(EditAnywhere, Category = "Forge|Recurso") float TreeHeight = 1000.f;  // cm

	// ---- Ajustes (DefaultGame.ini) ----
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Recurso") float TreeStandDistance = 110.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Recurso") float VeinStandDistance = 165.f;
	// Tocón: diámetro como fracción de la altura del árbol (el del tronco del modelo). Medido en los Megaplants del mapa.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Recurso") float PineStumpShare = 0.0175f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Recurso") float OakStumpShare = 0.0145f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Recurso") float FallSeconds = 1.6f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Recurso") float FallDamage = 60.f;    // A los enemigos que pille debajo
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Recurso") float FallImpact = 120.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Recurso") float FallHalfWidth = 180.f;  // cm a cada lado del tronco
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Recurso") float RespawnScale = 1.f;   // Multiplica el tiempo del catálogo
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Recurso") float RespawnMinDistance = 2500.f;  // cm al jugador

private:
	void BuildOre();
	void BuildStump();
	void ApplyState();
	void SetModelTilt(float Degrees);
	void HitEnemiesUnderTree();
	bool IsInPlayerView() const;
	float FallenLength() const;
	UStaticMeshComponent* AddPiece(const TCHAR* MeshPath, const FVector& WorldLocation, const FRotator& Rotation, const FVector& SizeCm, const FLinearColor& Color);

	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> OrePieces;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Stump;

	const forge::ResourceDef* Def = nullptr;
	forge::ResourceNode Node;
	FTransform ModelHome = FTransform::Identity;
	FVector FallDirection = FVector::ForwardVector;
	float FallElapsed = 0.f;
	bool bFalling = false;
	float ShakeLeft = 0.f;
};
