// Puerta genérica que se abre y se cierra con E. Las reglas (estado, tiempos, cierre automático) viven en
// forge::Door; aquí solo se ve: marco, hoja que gira sobre la bisagra y colisión que bloquea al estar cerrada.
// Se abre siempre hacia el lado contrario a quien la empuja. Medidas y tiempos PROVISIONALES.
#pragma once

#include "CoreMinimal.h"
#include "ForgeInteractable.h"

#include "forge/Door.h"

#include "ForgeDoor.generated.h"

class UStaticMeshComponent;
class USceneComponent;

UCLASS(Config = Game)
class PROJECTFORGE_API AForgeDoor : public AForgeInteractable
{
	GENERATED_BODY()

public:
	AForgeDoor();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	virtual FString GetInteractPrompt() const override;
	virtual void Interact(AActor* User) override;

	// Hueco de paso (cm). La hoja ocupa el hueco y el marco va alrededor. Los fija el script de la zona.
	UPROPERTY(EditAnywhere, Category = "Forge|Puerta") float DoorWidth = 180.f;
	UPROPERTY(EditAnywhere, Category = "Forge|Puerta") float DoorHeight = 300.f;
	UPROPERTY(EditAnywhere, Category = "Forge|Puerta") float FrameThickness = 120.f;  // Fondo del marco
	UPROPERTY(EditAnywhere, Category = "Forge|Puerta") FLinearColor LeafColor = FLinearColor(0.32f, 0.2f, 0.11f);
	UPROPERTY(EditAnywhere, Category = "Forge|Puerta") FLinearColor FrameColor = FLinearColor(0.12f, 0.12f, 0.13f);

	// Reglas de forge::DoorConfig, ajustables sin recompilar (Config/DefaultGame.ini).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Puerta") float OpenSeconds = 0.8f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Puerta") float AutoCloseSeconds = 0.f;  // 0 = no se cierra sola
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Puerta") float OpenAngle = 100.f;       // Grados al abrirse del todo
	UPROPERTY(EditAnywhere, Category = "Forge|Puerta") bool bStartsOpen = false;

	bool IsPassable() const { return Door.passable(); }

private:
	void ApplySize();
	void ApplyColors();

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> PostLeft;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> PostRight;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Lintel;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Hinge;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Leaf;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Handle;

	forge::Door Door;
	float SwingSign = 1.f;  // +1 o -1: hacia qué lado gira, según desde dónde se abrió
};
