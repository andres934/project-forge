// Muñeco de pruebas fijable: recibe golpes, tiene vida que se recupera sola, barra de ruptura
// y reacciona al impacto. Desde el hito 4 ataca con avisos previos (GDD 2.3, 2.5):
//   N = golpe normal, R = golpe rápido (aviso corto), I = imparable (solo se esquiva).
// El patrón y todas las cifras vienen de DefaultGame.ini.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "ForgeCombatant.h"
#include "forge/Combat.h"

#include "TargetDummy.generated.h"

class UStaticMeshComponent;
class USceneComponent;
class UMaterialInstanceDynamic;

UCLASS(Config = Game)
class PROJECTFORGE_API ATargetDummy : public AActor, public IForgeCombatant
{
	GENERATED_BODY()

public:
	ATargetDummy();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// ---- IForgeCombatant ----
	virtual void ReceiveHit(const forge::HitOutcome& Outcome, const FVector& FromDirection) override;
	virtual void ReceiveParry(double BreakImpact, const FVector& FromDirection) override;
	virtual double GetHealth() const override { return Health; }
	virtual double GetMaxHealth() const override { return MaxHealth; }
	virtual const forge::BreakMeter& GetBreak() const override { return Break; }
	virtual int32 GetLevel() const override { return Level; }
	virtual FString GetCombatantName() const override { return TEXT("Muneco"); }
	virtual bool IsTelegraphing() const override { return Phase == EPhase::Telegraph; }
	virtual bool IsCurrentUnblockable() const override { return CurrentKind == TEXT('I'); }
	virtual bool IsCurrentFast() const override { return CurrentKind == TEXT('R'); }
	virtual float GetTelegraphFraction() const override;

	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco") float MaxHealth = 3000.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco") float RecoverDelay = 5.f;  // s sin golpes para curarse entero
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco") int32 Level = 1;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco") float BreakResistance = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco") float BreakMaximum = 200.f;     // Impacto para romper la guardia
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco") float VulnerableSeconds = 2.f;  // Ventana de remate

	// Ataques (hito 4).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco|Ataque") bool bAttacks = true;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco|Ataque") FString AttackPattern = TEXT("NNRNI");
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco|Ataque") float AggroRange = 600.f;     // cm: empieza a atacar
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco|Ataque") float AttackReach = 230.f;    // cm de alcance del golpe
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco|Ataque") float AttackHalfAngle = 70.f; // grados a cada lado
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco|Ataque") float AttackPause = 1.6f;     // s entre ataques
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco|Ataque") float TelegraphNormal = 0.9f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco|Ataque") float TelegraphFast = 0.45f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco|Ataque") float TelegraphUnblockable = 1.2f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco|Ataque") float AimLockTime = 0.3f;    // s finales en que deja de girarse
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco|Ataque") float StrikeRecovery = 0.4f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco|Ataque") float ParriedStun = 1.2f;    // s descolocado tras un parry
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco|Ataque") float AttackDamage = 15.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco|Ataque") float AttackImpact = 25.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco|Ataque") float FastDamage = 10.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco|Ataque") float FastImpact = 15.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco|Ataque") float UnblockableDamage = 30.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco|Ataque") float UnblockableImpact = 70.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Muneco|Ataque") int32 Tier = 1;

private:
	bool bWhooshed = false;  // El golpe en curso ya ha silbado
	enum class EPhase : uint8 { Idle, Telegraph, Recover, Stunned };

	void UpdateAttack(float DeltaSeconds);
	void Strike();
	float TelegraphDuration() const;
	void SetColor(const FLinearColor& Color);

	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> ArmPivot;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Arm;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> BodyMaterial;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> ArmMaterial;

	forge::BreakMeter Break;
	double Health = 3000.0;
	float SinceHit = 0.f;

	// Ataque
	EPhase Phase = EPhase::Idle;
	float PhaseTime = 0.f;
	int32 PatternIndex = 0;
	TCHAR CurrentKind = TEXT('N');
	float FacingYaw = 0.f;
	float ArmPitch = 0.f;

	// Reacción: muelle amortiguado que inclina el muñeco en la dirección del golpe.
	FVector2D Tilt = FVector2D::ZeroVector;
	FVector2D TiltVelocity = FVector2D::ZeroVector;
};
