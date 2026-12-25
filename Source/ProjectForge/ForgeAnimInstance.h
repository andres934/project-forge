// Instancia de animación del jugador: la locomoción y los golpes los pone el Animation Blueprint (copia del de Epic,
// creada por Tools/Editor/create_forge_abp.py con esta clase de padre) y aquí se añade encima la pose de carga del
// puñetazo cargado. Caminando solo afecta del torso para arriba (las piernas siguen andando); quieto, a todo el cuerpo.
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "forge/GroundFeet.h"
#include "forge/GuardFit.h"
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
	// Solo con bPlantFeet apagado. Piernas del golpe en curso (pasos con movimiento raíz): se copian encima del ajuste de
	// pies al suelo del maniquí, que si no vuelve a pegar al suelo cada pie que la animación levanta.
	const UAnimSequence* LegAnim = nullptr;
	float LegTime = 0.f;
	float LegWeight = 0.f;
	forge::GroundSpot Ground[2];       // Suelo bajo el pie izquierdo y el derecho
	forge::GroundFeetConfig Feet;
	FVector ToeTip[2] = {FVector::ZeroVector, FVector::ZeroVector};  // Puntera de la suela, respecto al hueso de la bola
	FVector Heel[2] = {FVector::ZeroVector, FVector::ZeroVector};    // Talón de la suela, respecto al hueso del pie
	float PlantWeight = 0.f;           // 1: pisando; 0: en el aire o escalando
	float FootWeight[2] = {0.f, 0.f};  // El mismo, y además 0 en el pie que no tiene suelo debajo
	forge::GroundLean Lean;            // Deslizándose, el cuerpo entero se tumba con la cuesta
	float HipRate = 0.f;
	float LegStretch = 1.f;
	double HipOffset = 0.0;            // Lo que baja ahora la cadera, suavizado (0 o negativo)
	TArray<TPair<FName, FQuat>> Grip;  // Dedos cerrados: hueso y giro local
	forge::LowReach Low;               // Golpe a un enemigo bajo
	float LowWeight = 0.f;
	TSharedPtr<const forge::HeadShape> Head;  // Lo que ocupa la cabeza con lo que lleve puesto
	forge::GuardFitConfig Guard;
	float GuardWeight = 0.f;

	void Evaluate_Base(FPoseContext& Output, FAnimNode_Base* InRootNode);
	// Apoya los pies en el suelo medido. Devuelve cuánto queda el pie más alto sobre el suelo de la animación.
	double PlantFeet(FCompactPose& Pose);
	void BendDown(FCompactPose& Pose, double HighFoot) const;
	// Bloqueando, aparta los brazos de la cabeza o del casco.
	void FitGuard(FCompactPose& Pose) const;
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

	// La guardia se ajusta al casco (forge/GuardFit.h): grosor del puño y del antebrazo con guantelete, aire que queda, hacia dónde
	// se aparta el brazo (0 delante, 90 a su lado) y cm como mucho.
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Guardia") bool bFitGuard = true;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Guardia") float GuardFist = 5.5f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Guardia") float GuardThumb = 2.f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Guardia") float GuardForearm = 7.f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Guardia") float GuardGap = 0.6f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Guardia") float GuardSideAngle = 55.f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Guardia") float GuardMaxMove = 24.f;
	// La X de Cuerpo endurecido, en espejo: grosor (radio, cm) de cada antebrazo donde se cruzan, cuánto cuenta lo que pasen de ahí
	// los brazales que se lleven (0–1), grados que suben los antebrazos y dónde van los codos (cm a su lado y altura).
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Guardia") float GuardCross = 5.5f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Guardia") float GuardBracerShare = 0.9f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Guardia") float GuardCrossAngle = 43.f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Guardia") float GuardCrossElbowSide = 16.f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Guardia") float GuardCrossElbowHeight = 151.f;

	// Pies en el suelo (forge/GroundFeet.h): sustituye en el jugador y en los enemigos al ajuste de pies del maniquí en todo lo que hace pisando.
	// Hasta dónde se busca el suelo (cm por encima y por debajo de los pies), lo rápido que se adapta al cambiar (1/s) y lo
	// empinado que puede ser (0,7 = 45°). Apagado, vuelve el ajuste del maniquí.
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Pies") bool bPlantFeet = true;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Pies") float FootTraceUp = 45.f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Pies") float FootTraceDown = 75.f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Pies") float FootGroundRate = 25.f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Pies") float FootMinNormalZ = 0.7f;
	// cm que sube o baja un pie y que baja la cadera como mucho, y grados que se inclina la suela.
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Pies") float FootClimbMax = 40.f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Pies") float FootHipMax = 32.f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Pies") float FootTiltMax = 40.f;
	// Lo estirada que puede quedar una pierna al bajar la cadera (1 = recta del todo; en llano, de pie, va a 0,98).
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Pies") float FootLegStretch = 0.98f;
	// cm de alto desde los que un pie levantado deja de seguir el suelo y desde los que va como en la animación (patadas).
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Pies") float FootLiftFrom = 25.f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Pies") float FootLiftTo = 60.f;
	// Rapidez (1/s) con la que se mueve la cadera y con la que los pies se sueltan al saltar o al quedarse sin suelo y pisan al caer.
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Pies") float FootHipRate = 48.f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Pies") float FootPlantRate = 12.f;

	// Esquive a ras de suelo: s para tumbarse con la cuesta y para volver, y grados como mucho.
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Pies") float SlideLeanIn = 0.06f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Pies") float SlideLeanOut = 0.2f;
	UPROPERTY(Config, EditDefaultsOnly, Category = "Forge|Pies") float SlideLeanMax = 45.f;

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
	const FVector& GetToeTip(int32 Foot) const { return ToeTip[Foot]; }
	const FVector& GetHeel(int32 Foot) const { return Heel[Foot]; }
	float GetPlantWeight() const { return PlantWeight; }
	float GetFootWeight(int32 Foot) const { return PlantWeight * SpotWeight[Foot]; }
	forge::GroundFeetConfig GetFeetConfig() const;
	const forge::GroundLean& GetLean() const { return Lean; }
	const forge::LowReach& GetLow() const { return Low; }
	float GetLowWeight() const { return LowWeight; }
	const TSharedPtr<const forge::HeadShape>& GetHead() const { return Head; }
	forge::GuardFitConfig GetGuardConfig() const;
	float GetGuardWeight() const { return GuardWeight; }

protected:
	virtual void NativeInitializeAnimation() override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

private:
	void UpdateLean(float DeltaSeconds);
	void UpdateGround(float DeltaSeconds);

	forge::GroundLean Lean;
	FVector LeanNormal = FVector::UpVector;  // Suelo bajo el cuerpo, en el mundo y suavizado
	float LeanWeight = 0.f;

	forge::GroundSpot WorldGround[2];  // Suavizado en el mundo: el personaje puede girar de golpe
	forge::GroundSpot Ground[2];       // El mismo, visto desde la malla
	float SpotWeight[2] = {0.f, 0.f};  // El pie que pierde el suelo se suelta poco a poco del último que tuvo
	FVector ToeTip[2] = {FVector::ZeroVector, FVector::ZeroVector};
	FVector Heel[2] = {FVector::ZeroVector, FVector::ZeroVector};
	float PlantWeight = 0.f;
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
	TSharedPtr<const forge::HeadShape> Head;
	double Bracer = 0.0;  // Grosor de los brazales puestos
	float GuardWeight = 0.f;
};
