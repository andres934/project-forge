// Instancia de animación del jugador: la locomoción y los golpes los pone el Animation Blueprint (copia del de Epic,
// creada por Tools/Editor/create_forge_abp.py con esta clase de padre) y aquí se añade encima la pose de carga del
// puñetazo cargado. Caminando solo afecta del torso para arriba (las piernas siguen andando); quieto, a todo el cuerpo.
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "forge/GroundFeet.h"
#include "forge/LowReach.h"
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
	// Piernas del golpe en curso (pasos con movimiento raíz): se copian encima del ajuste de pies al suelo del
	// maniquí, que si no vuelve a pegar al suelo cada pie que la animación levanta.
	const UAnimSequence* LegAnim = nullptr;
	float LegTime = 0.f;
	float LegWeight = 0.f;
	forge::GroundSpot Ground[2];       // Suelo bajo el pie izquierdo y el derecho
	TArray<TPair<FName, FQuat>> Grip;  // Dedos cerrados: hueso y giro local
	forge::LowReach Low;               // Golpe a un enemigo bajo
	float LowWeight = 0.f;

	void Evaluate_Base(FPoseContext& Output, FAnimNode_Base* InRootNode);
	// Pies en cuesta durante los golpes con pasos. Devuelve lo que ha movido la cadera (0 o negativo).
	double PlantFeet(FCompactPose& Pose) const;
	void BendDown(FCompactPose& Pose, double GroundDrop) const;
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

	// Segundos para agacharse al golpear a un enemigo bajo y para volver a incorporarse.
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Golpe bajo") float LowBlendIn = 0.09f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Golpe bajo") float LowBlendOut = 0.2f;

	// Pies en cuesta (forge/GroundFeet.h) mientras las piernas las pone el golpe. Hasta dónde se busca el suelo (cm por encima
	// y por debajo de los pies), lo rápido que se adapta al cambiar (1/s) y lo empinado que puede ser (0,7 = 45°).
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Pies") bool bPlantFeet = true;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Pies") float FootTraceUp = 45.f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Pies") float FootTraceDown = 50.f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Pies") float FootGroundRate = 25.f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Pies") float FootMinNormalZ = 0.7f;

	// Llamado desde el proxy en el hilo de juego: lee del personaje si está cargando y suaviza los pesos.
	void UpdateChargeOverlay(float DeltaSeconds);

	// Cierra la mano derecha sobre un mango, sea cual sea la animación (los enemigos con arma usan las andadas de manos
	// abiertas). false la devuelve a la animación.
	void SetGrip(bool bClosed);
	const TArray<TPair<FName, FQuat>>& GetGrip() const { return Grip; }

	const UAnimSequence* GetOverlayAnim() const { return OverlayAnim; }
	float GetOverlayTime() const { return OverlayTime; }
	float GetOverlayWeight() const { return OverlayWeight; }
	float GetLowerBodyFactor() const { return LowerFactor; }
	const UAnimSequence* GetLegAnim() const { return LegAnim; }
	float GetLegTime() const { return LegTime; }
	float GetLegWeight() const { return LegWeight; }
	const forge::GroundSpot& GetGround(int32 Foot) const { return Ground[Foot]; }
	const forge::LowReach& GetLow() const { return Low; }
	float GetLowWeight() const { return LowWeight; }

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	void UpdateGround(float DeltaSeconds);

	forge::GroundSpot Ground[2];
	TArray<TPair<FName, FQuat>> Grip;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> OverlayAnim;
	float OverlayTime = 0.f;
	float OverlayWeight = 0.f;
	float LowerFactor = 0.f;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> LegAnim;
	float LegTime = 0.f;
	float LegWeight = 0.f;
	forge::LowReach Low;
	float LowWeight = 0.f;
};
