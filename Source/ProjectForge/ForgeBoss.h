// Jefe de la mazmorra (GDD 2.7 y 5.5, hito 14): la bestia de la anomalía. Qué hace lo decide forge::BossBrain y cómo se
// mueve su cuerpo, forge::bossPose; aquí se desplaza, golpea, invoca a su camada y coloca las piezas.
// Es un AForgeEnemy para que la mazmorra, el botín y las fichas de ataque lo traten como a los demás; de aquel usa las
// cifras comunes (vida, golpes N/R/I, embestida como «Charge», botín) y no su cerebro.
// Todas las cifras, en [/Script/ProjectForge.ForgeBoss] de DefaultGame.ini.
#pragma once

#include "CoreMinimal.h"

#include "ForgeEnemy.h"
#include "forge/Boss.h"
#include "forge/BossRig.h"

#include "ForgeBoss.generated.h"

class AForgeLarva;
class UInstancedStaticMeshComponent;

UCLASS(Config = Game)
class PROJECTFORGE_API AForgeBoss : public AForgeEnemy
{
	GENERATED_BODY()

public:
	AForgeBoss();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	// ---- IForgeCombatant ----
	virtual void ReceiveHit(const forge::HitOutcome& Outcome, const FVector& FromDirection) override;
	virtual void ReceiveParry(double BreakImpact, const FVector& FromDirection) override;
	virtual void ApplyKnock(const FVector& Velocity, bool bKnockdown = false) override {}  // Pesa demasiado: ni vuela ni retrocede
	virtual double GetHealth() const override { return Beast.health(); }
	virtual double GetMaxHealth() const override { return Beast.maxHealth(); }
	virtual const forge::BreakMeter& GetBreak() const override { return Beast.breakMeter(); }
	virtual int32 GetLevel() const override { return Level; }
	virtual FString GetCombatantName() const override { return DisplayName; }
	virtual bool IsAlive() const override { return Beast.alive(); }
	virtual bool IsTelegraphing() const override { return Beast.telegraphing(); }
	virtual bool IsCurrentUnblockable() const override { return Beast.telegraphing() && Beast.currentUnblockable(); }
	virtual bool IsCurrentFast() const override { return Beast.telegraphing() && IsCombo() && Beast.strikeKind() == 'R'; }
	virtual float GetTelegraphFraction() const override { return static_cast<float>(Beast.telegraphFraction()); }
	virtual bool IsAlerting() const override { return false; }
	virtual FString GetDebugState() const override;
	virtual bool IsBoss() const override { return true; }
	virtual bool IsNotable() const override { return true; }
	virtual void Shudder(float Seconds, const FVector& Direction) override {}
	virtual forge::HitMaterial GetHitMaterial() const override { return forge::HitMaterial::Armour; }
	virtual bool CanBeHurt() const override { return Beast.canBeHurt(); }
	virtual bool IsWeakPointExposed() const override { return Beast.weakPointExposed(); }
	virtual float GetBulk(const FVector& From) const override { return FMath::Max(0.f, CapsuleRadius - 60.f); }
	virtual FString GetAttackLabel() const override { return LastAttack; }

	virtual void Respawn() override;
	virtual void SetAIEnabled(bool bEnabled) override { bAIEnabled = bEnabled; }
	virtual void SetDormant(bool bInDormant) override;

	// Despierta y peleando: el HUD dibuja su barra.
	virtual bool IsFighting() const override { return !bDormant && Beast.alive() && Beast.mode() != forge::BossMode::Asleep; }
	const forge::BossBrain& GetBrain() const { return Beast; }
	// Qué hacer ante lo que está preparando (vacío si no prepara nada).
	FString GetAdvice() const;
	// Panel de pruebas.
	void ForcePhase(int32 Phase) { Beast.forcePhase(Phase); }
	void ForceAttack(forge::BossAttack Attack) { Beast.forceAttack(Attack); }

	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe") float BreakDecayDelay = 4.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe") float BreakDecayPerSecond = 12.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe") float IntroSeconds = 2.4f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe") float RoarSeconds = 1.8f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe") float TokenPatience = 2.5f;

	// Embestida: el aviso, el daño y la velocidad son los «Charge» del enemigo común.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Embestida") float LungeStuckSeconds = 2.f;
	// Combos mixtos de la fase 3 (los de zarpazos son «Combos»).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Combos") FString MixedCombos = TEXT("NRI|RNI|NIR|RRNI");
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Combos") float StepInSpeed = 420.f;

	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Suelo") float SlamTelegraph = 1.2f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Suelo") float SlamDamage = 50.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Suelo") float SlamImpact = 80.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Suelo") float SlamRange = 650.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Suelo") float WaveSpeed = 1000.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Suelo") float WaveRadius = 1400.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Suelo") float WaveThickness = 90.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Suelo") float WaveHeight = 40.f;  // Pies por encima: saltada

	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Camada") float SummonTelegraph = 1.2f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Camada") float ExposedSeconds = 3.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Camada") int32 BroodSize = 4;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Camada") int32 BroodMax = 6;

	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Salto") float LeapTelegraph = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Salto") float LeapDamage = 70.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Salto") float LeapImpact = 100.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Salto") float LeapSeconds = 0.8f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Salto") float LeapHeight = 420.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Salto") float LeapRadius = 380.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Salto") float LeapStuckSeconds = 1.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Salto") float BreakBoost = 2.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Salto") float BreakBoostSeconds = 4.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Salto") int32 CrackCount = 5;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Salto") float CrackLength = 1000.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Salto") float CrackWidth = 130.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Salto") float CrackWarningSeconds = 0.7f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Salto") float CrackSeconds = 6.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Salto") float CrackDamageShare = 0.05f;  // De la vida máxima, cada medio segundo

	// Fases: «vida a la que empieza : ataque de estreno : patrones con | : avisos × : pausas × : velocidad ×».
	// Letras: Z zarpazos, E embestida, I invocar, S golpe de suelo, M combo mixto, D salto.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Fases") TArray<FString> Phases;

	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Aspecto") float RigOffset = -40.f;  // Retrasa el cuerpo: el morro no se mete en el jugador
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Jefe|Aspecto") float StrideLength = 330.f;

protected:
	virtual void BuildBrain() override;
	virtual void ApplyBodyShape() override;

private:
	bool IsCombo() const { return Beast.attack() == forge::BossAttack::Claws || Beast.attack() == forge::BossAttack::Mixed; }
	float FloorZ() const;
	int32 CountBrood();
	void ClearFight();  // Camada, ondas y grietas fuera
	void Act(const forge::BossCommand& Command, AForgeCharacter* Hero);
	void Move(const forge::BossCommand& Command, const AForgeCharacter* Hero, float DeltaSeconds);
	void Turn(const AForgeCharacter* Hero, float DeltaSeconds);
	void Hit(const forge::EnemyStrike& Spec, bool bInReach, AForgeCharacter* Hero);
	void UpdateLunge(AForgeCharacter* Hero);
	void AimLeap(const AForgeCharacter* Hero);
	void UpdateLeap();
	void EndLeap();
	void SetPassThrough(bool bPass);
	void UpdatePassThrough(AForgeCharacter* Hero, float DeltaSeconds);
	void Summon(int32 Count, AForgeCharacter* Hero);
	void Animate(float DeltaSeconds);
	void FeelBeast(const AForgeCharacter* Hero);  // Pisadas, silbidos y avisos (solo aspecto)
	double ModeLength() const;

	forge::BossBrain Beast;
	forge::BossPose Pose;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Bones;               // En el orden de forge::RigBone
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Paints;     // En el orden de forge::RigPaint
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> LandingRing;   // Dónde va a caer
	TArray<TWeakObjectPtr<AForgeLarva>> Brood;
	TArray<TWeakObjectPtr<AActor>> Hazards;

	FString LastAttack;
	forge::EnemyStrike LungeStrike;
	FVector LeapFrom = FVector::ZeroVector;
	FVector LeapTo = FVector::ZeroVector;
	bool bAimed = false;
	bool bPassThrough = false;
	bool bIntro = false;
	float Gait = 0.f;
	float LastGait = 0.f;
	bool bBeastWarned = false;
	bool bBeastWhooshed = false;
	float Flash = 0.f;
};
