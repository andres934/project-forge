// Instancia de animación del jugador: la locomoción y los golpes los pone el Animation Blueprint (copia del de Epic,
// creada por Tools/Editor/create_forge_abp.py con esta clase de padre) y aquí se añade encima la pose de carga del
// puñetazo cargado. Caminando solo afecta del torso para arriba (las piernas siguen andando); quieto, a todo el cuerpo.
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "ForgeAnimInstance.generated.h"

class UAnimSequence;

USTRUCT()
struct FForgeAnimInstanceProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FForgeAnimInstanceProxy() = default;
	explicit FForgeAnimInstanceProxy(UAnimInstance* InInstance) : FAnimInstanceProxy(InInstance) {}

protected:
	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate_WithRoot(FPoseContext& Output, FAnimNode_Base* InRootNode) override;

private:
	// Copia del hilo de juego (PreUpdate) para la evaluación, que puede ir en otro hilo.
	const UAnimSequence* OverlayAnim = nullptr;
	float OverlayTime = 0.f;
	float UpperWeight = 0.f;   // Torso, brazos y cabeza
	float LowerWeight = 0.f;   // Pelvis y piernas (solo quieto)
};

UCLASS(Transient, Blueprintable, Config = Game)
class PROJECTFORGE_API UForgeAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	// Segundos para entrar en la pose de carga y para salir de ella al soltar (la descarga parte de la pose completa).
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Carga") float ChargeBlendIn = 0.12f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Carga") float ChargeBlendOut = 0.08f;
	// Por debajo de StillSpeed (cm/s) la pose de carga mueve también las piernas; por encima de MoveSpeed, solo el torso.
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Carga") float StillSpeed = 40.f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Carga") float MoveSpeed = 140.f;

	// Llamado desde el proxy en el hilo de juego: lee del personaje si está cargando y suaviza los pesos.
	void UpdateChargeOverlay(float DeltaSeconds);

	const UAnimSequence* GetOverlayAnim() const { return OverlayAnim; }
	float GetOverlayTime() const { return OverlayTime; }
	float GetOverlayWeight() const { return OverlayWeight; }
	float GetLowerBodyFactor() const { return LowerFactor; }

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> OverlayAnim;
	float OverlayTime = 0.f;
	float OverlayWeight = 0.f;
	float LowerFactor = 0.f;
};
