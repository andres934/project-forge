// Piezas con vida de la mazmorra (hito 13): sellos que cierran el paso, puerta del jefe, cofres y placas de púas.
// Las reglas viven en forge::DungeonRun; las coloca y las mueve AForgeDungeon.
#pragma once

#include "CoreMinimal.h"
#include "ForgeInteractable.h"

#include "forge/DungeonLayout.h"

#include "ForgeDungeonParts.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

// Losa de anomalía que se hunde en el suelo al abrirse el paso. La del jefe se abre con E.
UCLASS()
class PROJECTFORGE_API AForgeDungeonSeal : public AForgeInteractable
{
	GENERATED_BODY()

public:
	AForgeDungeonSeal();
	void Setup(float Width, float Height, bool bInBoss);
	void SetOpen(bool bInOpen, bool bInstant = false);
	bool IsOpen() const { return bOpen; }

	virtual void Tick(float DeltaSeconds) override;
	virtual bool CanInteract(const AActor* User) const override;
	virtual FString GetInteractPrompt() const override { return TEXT("abrir la puerta del jefe"); }
	virtual void Interact(AActor* User) override;

private:
	void ApplyLift();

	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Slab;
	bool bBoss = false;
	bool bOpen = false;
	float SlabHeight = 450.f;
	float Sunk = 0.f;  // 0 cerrada, 1 hundida
};

UCLASS()
class PROJECTFORGE_API AForgeChest : public AForgeInteractable
{
	GENERATED_BODY()

public:
	AForgeChest();
	void Setup(int32 InRoom, bool bAlreadyOpen);

	virtual void Tick(float DeltaSeconds) override;
	virtual bool CanInteract(const AActor* User) const override;
	virtual FString GetInteractPrompt() const override { return TEXT("abrir el cofre"); }
	virtual void Interact(AActor* User) override;

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Box;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Hinge;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Lid;
	int32 Room = -1;
	bool bOpened = false;
	float LidAngle = 0.f;
};

// Placa de púas: aviso naranja, púas arriba un momento y descanso. Se evita esperando, saltando o esquivando.
UCLASS()
class PROJECTFORGE_API AForgeDungeonTrap : public AActor
{
	GENERATED_BODY()

public:
	AForgeDungeonTrap();
	void Setup(const forge::TrapPlate& InPlate, const forge::TrapConfig& InConfig);
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> PlateMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> SpikeRoot;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Spikes;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> PlatePaint;
	forge::TrapPlate Plate;
	forge::TrapConfig Config;
	double Time = 0.0;
	bool bHitThisCycle = false;
	forge::TrapPhase Last = forge::TrapPhase::Safe;
};
